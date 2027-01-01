#!/usr/bin/env python3
from __future__ import annotations

import argparse
import hashlib
import json
import re
import subprocess
import sys
from pathlib import Path


# The tree's Python floor, ``BPR_PYTHON_MINIMUM_VERSION`` in
# ``cmake/BprDependencies.cmake`` (3.13 since RFC-BPR-0135). This module also
# needs 3.10 library behaviour itself, most visibly ``zip(..., strict=True)``
# in ``closeout_table``: without this guard an older interpreter fails deep
# inside a table parser with ``TypeError: zip() takes no keyword arguments``,
# which reads like a malformed closeout card rather than the wrong ``python3``
# on PATH. Keep this block free of syntax newer than the version it refuses, or
# it cannot report anything.
MINIMUM_PYTHON = (3, 13)

if sys.version_info < MINIMUM_PYTHON:
    sys.stderr.write(
        "verify_documentation.py requires Python {}.{} or newer; this is {}.{}.{} "
        "at {}.\n".format(
            MINIMUM_PYTHON[0],
            MINIMUM_PYTHON[1],
            sys.version_info[0],
            sys.version_info[1],
            sys.version_info[2],
            sys.executable,
        )
    )
    raise SystemExit(2)


# The portable board model owns card parsing and board invariants. RFC and
# closeout callers consume decoded values, including canonical relationship arrays.
sys.path.insert(0, str(Path(__file__).resolve().parents[1] / ".agents/skills/spec-toolkit-core/scripts"))
import board_model  # noqa: E402
import project_config  # noqa: E402

LINK_RE = re.compile(r"!?\[[^\]]+\]\(([^)]+)\)")
FENCED_CODE_RE = re.compile(r"```.*?```", re.S)
INLINE_CODE_RE = re.compile(r"`[^`]*`")
CLOSEOUT_TITLE_RE = re.compile(r"^Verify and close (RFC-BPR-\d{4})$")
CLOSEOUT_FILENAME_RE = re.compile(r"^BPR-(\d{4})-close-rfc-(\d{4})\.md$")
RFC_BASE_RE = re.compile(r"^RFC base: `([0-9a-f]{40})`\.$", re.M)
ACCEPTANCE_HEADING_RE = re.compile(
    r"^## (?:\d+\.\s+)?Acceptance criteria\s*$",
    re.I,
)
# The closeout checklist is a light contract: a table under one
# `## Closeout checklist` heading with a `Criterion` column and at least one
# more, covering every canonical acceptance criterion with non-empty cells.
# The eight-column schema, its gate-class and live-blocker tokens, anchored
# evidence links, per-row procedure links, and the final-replay statement were
# retired on 2026-09-01: they policed the shape of the record rather than the
# truth of the acceptance, and a closeout cost a full replay to satisfy them.
CLOSEOUT_SECTION_HEADING = "## Closeout checklist"
CLOSEOUT_CRITERION_COLUMN = "Criterion"
OPEN_ISSUE_LANES = (
    "00-inbox", "10-backlog", "40-parked", "50-blocked", "20-ready", "30-in-progress",
)
DONE_ISSUE_LANE = "60-done"
# The RFC statuses this repository recognises. `Auto-Verified` and `Rejected`
# are terminal. `Rejected` is permanent (owner, 2026-11-15, on RFC-BPR-0109:
# "it shouldnt be deferred it should be rejected or something stronger so it
# doesnt come back"): no open card and no milestone plan may name a Rejected
# RFC, and a card closed because its work was rejected carries
# `metadata.resolution: "rejected"` and never counts as delivered.
RFC_STATUSES = ("Proposed", "In Progress", "Auto-Verified", "Deferred", "Rejected")
REJECTED_RFC_STATUS = "Rejected"
REJECTED_RESOLUTION = "rejected"
PLAN_ROOT = "docs/rfcs/plans"
REVIEW_ROOT = "docs/verification/reviews"
OPERATOR_PACKET_NAME = "operator-packet.md"
OPERATOR_RESPONSE_NAME = "operator-response.md"
PACKET_VERSION_RE = re.compile(
    r"(?P<family>.+)-v(?P<version>\d{3})(?:-[A-Za-z0-9-]+)?"
)
PACKET_REFERENCE_RE = re.compile(
    r"(?P<family>[a-z0-9][a-z0-9-]*?)-v(?P<version>\d{3})\b"
)
PACKET_STATUS_RE = re.compile(r"^Status:\s*\*\*(.+?)\*\*", re.M | re.S)
PACKET_PENDING_RE = re.compile(r"pending\b", re.I)
RESPONSE_PACKET_SHA_RE = re.compile(
    r"^Packet SHA-256: `([0-9a-f]{64})`(?: \([^\r\n]*\))?$", re.M
)


def fail(message: str) -> None:
    print(f"ERROR: {message}", file=sys.stderr)
    raise SystemExit(1)


def front_matter(path: Path) -> dict[str, object]:
    try:
        return board_model.parse_matter(path.read_bytes(), path).values
    except board_model.BoardError as error:
        fail(str(error))


def require_files(root: Path) -> None:
    required = [
        "AGENTS.md",
        "README.md",
        "CONTRIBUTING.md",
        "docs/AGENTS.md",
        "docs/README.md",
        "docs/rfcs/README.md",
        "docs/issues/README.md",
        "docs/issues/NEXT_ID",
        "docs/architecture/product-contract.md",
        "docs/architecture/system-architecture.md",
        "docs/architecture/foundation-implementation.md",
        "docs/architecture/github-host-implementation.md",
        "docs/development/build-and-test.md",
        "docs/security/foundation-security.md",
        "docs/verification/RFC-BPR-0002.md",
        "docs/verification/RFC-BPR-0003.md",
        "src/core/AGENTS.md",
        "src/application/AGENTS.md",
        "src/adapters/AGENTS.md",
        "src/adapters/github/AGENTS.md",
        "src/adapters/qt/AGENTS.md",
        "src/app/AGENTS.md",
        "tests/AGENTS.md",
        "packaging/AGENTS.md",
    ]
    for relative in required:
        if not (root / relative).is_file():
            fail(f"missing required documentation: {relative}")


def verify_rfc_index(root: Path) -> None:
    rfc_root = root / "docs/rfcs"
    if (rfc_root / "future").exists():
        fail("live RFCs belong directly in docs/rfcs; remove the future folder")
    index = (rfc_root / "README.md").read_text(encoding="utf-8")
    rfc_files = sorted(rfc_root.glob("RFC-BPR-*.md"))
    # The original pack remains required; later live RFCs use the same folder
    # and index instead of encoding their status in a separate directory.
    required_pack = {f"RFC-BPR-{number:04d}" for number in range(1, 15)}
    seen: set[str] = set()

    for path in rfc_files:
        metadata = front_matter(path)
        rfc_id = metadata.get("id")
        status = metadata.get("status")
        if not rfc_id or not re.fullmatch(r"RFC-BPR-\d{4}", rfc_id) or not status:
            fail(f"RFC id/status missing: {path}")
        if status not in RFC_STATUSES:
            fail(
                f"unknown RFC status in {path}: {status!r}; expected one of "
                f"{', '.join(RFC_STATUSES)}"
            )
        if not path.name.startswith(f"{rfc_id}-"):
            fail(f"RFC filename/id mismatch: {path} -> {rfc_id}")
        if rfc_id in seen:
            fail(f"duplicate canonical RFC id: {rfc_id}")
        seen.add(rfc_id)
        row = re.compile(
            rf"\| \[{re.escape(rfc_id)}\]\({re.escape(path.name)}\) \|[^\n]*\| "
            rf"{re.escape(status)} \|"
        )
        if not row.search(index):
            fail(f"RFC index status mismatch: {rfc_id} -> {status}")
    if missing := required_pack - seen:
        fail(f"missing original-pack RFCs: {', '.join(sorted(missing))}")


def verify_issue_board(root: Path) -> None:
    _, errors = board_model.validate_board(root.resolve(), project_config.load(repo_root=root.resolve()))
    if errors:
        fail("\n".join(map(str, errors)))


def rejected_rfcs(root: Path) -> set[str]:
    rejected: set[str] = set()
    for path in sorted((root / "docs/rfcs").glob("RFC-BPR-*.md")):
        metadata = front_matter(path)
        if metadata.get("status") == REJECTED_RFC_STATUS:
            rejected.add(str(metadata.get("id")))
    return rejected


def card_resolution(metadata: dict[str, object]) -> object:
    descriptive = metadata.get("metadata")
    if isinstance(descriptive, dict):
        return descriptive.get("resolution")
    return None


def verify_rejected_work(root: Path) -> None:
    """A Rejected RFC stays rejected, and rejected work is never delivered.

    A plan or a card cannot bring a Rejected RFC back: no open card may name
    one in `rfcs` or `closeout_for`, a Done card that names one must be closed
    as `resolution: "rejected"`, and no milestone plan may carry one in its
    scope. A card closed with `resolution: "rejected"` sits in Done because
    Done is the only terminal lane, not because its work was delivered, so no
    card that claims delivery may depend on it.
    """
    rejected = rejected_rfcs(root)
    issue_root = root / "docs/issues"
    cards: dict[str, tuple[Path, str, dict[str, object]]] = {}
    for lane in (*OPEN_ISSUE_LANES, DONE_ISSUE_LANE):
        for path in sorted((issue_root / lane).glob("BPR-*.md")):
            metadata = front_matter(path)
            cards[str(metadata.get("id"))] = (path, lane, metadata)

    rejected_cards = set()
    for issue_id, (path, lane, metadata) in cards.items():
        resolution = card_resolution(metadata)
        if resolution == REJECTED_RESOLUTION:
            if lane != DONE_ISSUE_LANE or metadata.get("status") != "Done":
                fail(
                    f"{path} has resolution {REJECTED_RESOLUTION!r} but is not Done "
                    f"in {DONE_ISSUE_LANE}; rejected work is closed, not left open"
                )
            rejected_cards.add(issue_id)
        named = set(metadata.get("rfcs", []) or []) | set(
            metadata.get("closeout_for", []) or []
        )
        for rfc_id in sorted(named & rejected):
            if lane != DONE_ISSUE_LANE:
                fail(
                    f"{path} is open and names Rejected {rfc_id}; a Rejected RFC "
                    "cannot be reactivated by a card"
                )
            if resolution != REJECTED_RESOLUTION:
                fail(
                    f"{path} is Done and names Rejected {rfc_id} without "
                    f'metadata.resolution "{REJECTED_RESOLUTION}"; work for a '
                    "Rejected RFC is never delivered"
                )

    for issue_id, (path, _, metadata) in cards.items():
        if issue_id in rejected_cards:
            continue
        for dependency in metadata.get("depends_on", []) or []:
            if dependency in rejected_cards:
                fail(
                    f"{path} depends on {dependency}, which was closed as "
                    f"{REJECTED_RESOLUTION!r} and was never delivered"
                )

    for plan in sorted((root / PLAN_ROOT).glob("*/milestone-plan.json")):
        try:
            document = json.loads(plan.read_text(encoding="utf-8"))
        except json.JSONDecodeError as error:
            fail(f"invalid milestone plan {plan}: {error}")
        scope = document.get("scope") if isinstance(document, dict) else None
        planned = scope.get("rfcs", []) if isinstance(scope, dict) else []
        for rfc_id in sorted(set(planned) & rejected):
            fail(
                f"{plan} includes Rejected {rfc_id}; a Rejected RFC cannot be "
                "reactivated by a plan"
            )


def normalize_whitespace(value: str) -> str:
    return " ".join(value.split())


def normalize_markdown_code(value: str) -> str:
    return normalize_whitespace(
        INLINE_CODE_RE.sub(lambda match: match.group(0)[1:-1], value)
    )


def markdown_table_cells(line: str, path: Path) -> list[str]:
    stripped = line.strip()
    if not stripped.startswith("|") or not stripped.endswith("|"):
        fail(f"invalid closeout checklist table row in {path}: {line}")

    cells: list[str] = []
    current: list[str] = []
    escaped = False
    for character in stripped[1:-1]:
        if escaped:
            current.append(character)
            escaped = False
        elif character == "\\":
            escaped = True
        elif character == "|":
            cells.append("".join(current).strip())
            current = []
        else:
            current.append(character)
    if escaped:
        current.append("\\")
    cells.append("".join(current).strip())
    return cells


def canonical_acceptance_criteria(path: Path) -> list[str]:
    lines = path.read_text(encoding="utf-8").splitlines()
    heading_index = next(
        (
            index
            for index, line in enumerate(lines)
            if ACCEPTANCE_HEADING_RE.fullmatch(line)
        ),
        None,
    )
    if heading_index is None:
        fail(f"missing acceptance criteria heading: {path}")

    criteria: list[str] = []
    current: list[str] | None = None
    for line in lines[heading_index + 1 :]:
        if line.startswith("## "):
            break
        bullet = re.fullmatch(r"- (?:\[[ xX]\] )?(.*)", line)
        if bullet:
            if current is not None:
                criteria.append(normalize_whitespace(" ".join(current)))
            current = [bullet.group(1)]
        elif current is not None and line[:1].isspace() and line.strip():
            current.append(line.strip())
    if current is not None:
        criteria.append(normalize_whitespace(" ".join(current)))
    if not criteria:
        fail(f"empty acceptance criteria section: {path}")
    return criteria


def closeout_table(text: str, path: Path) -> list[dict[str, str]]:
    if text.count(CLOSEOUT_SECTION_HEADING) != 1:
        fail(f"expected exactly one closeout checklist in {path}")
    section = text.split(CLOSEOUT_SECTION_HEADING, 1)[1]
    next_heading = re.search(r"^## ", section, re.M)
    if next_heading:
        section = section[: next_heading.start()]

    table_lines = [line for line in section.splitlines() if line.startswith("|")]
    if len(table_lines) < 3:
        fail(f"missing closeout checklist table in {path}")

    columns = markdown_table_cells(table_lines[0], path)
    if CLOSEOUT_CRITERION_COLUMN not in columns or len(columns) < 2:
        fail(
            f"closeout checklist needs a {CLOSEOUT_CRITERION_COLUMN!r} column and "
            f"at least one more in {path}"
        )
    separator = markdown_table_cells(table_lines[1], path)
    if len(separator) != len(columns) or any(
        not re.fullmatch(r":?-{3,}:?", cell) for cell in separator
    ):
        fail(f"invalid closeout checklist separator in {path}")

    rows: list[dict[str, str]] = []
    for line in table_lines[2:]:
        values = markdown_table_cells(line, path)
        if len(values) != len(columns):
            fail(f"wrong closeout checklist row width in {path}: {line}")
        if any(not normalize_whitespace(value) for value in values):
            fail(f"empty closeout checklist cell in {path}: {line}")
        rows.append(dict(zip(columns, values, strict=True)))
    return rows


def verify_closeout_card(
    root: Path,
    path: Path,
    metadata: dict[str, str],
    rfc_id: str,
) -> None:
    """The light closeout contract.

    An open closeout card records, for every canonical acceptance criterion of
    its RFC, the check run, its result, and the commit. This checks that the
    card anchors the immutable RFC base and covers every criterion; it does not
    prescribe columns, tokens, links, or replay. Order and extra rows are the
    card's business.
    """
    text = path.read_text(encoding="utf-8")
    rfc_matches = sorted((root / "docs/rfcs").glob(f"{rfc_id}-*.md"))
    if len(rfc_matches) != 1:
        fail(f"expected one canonical RFC for {path}: {rfc_id}")

    bases = RFC_BASE_RE.findall(text)
    if len(bases) != 1:
        fail(f"expected exactly one immutable RFC base marker in {path}")

    rows = closeout_table(text, path)
    canonical = canonical_acceptance_criteria(rfc_matches[0])
    recorded = {
        normalize_markdown_code(row[CLOSEOUT_CRITERION_COLUMN]) for row in rows
    }
    for criterion in canonical:
        if normalize_markdown_code(criterion) not in recorded:
            fail(
                f"closeout checklist lacks canonical criterion in {path}: "
                f"{criterion}"
            )


def verify_terminal_closeout_cards(root: Path) -> None:
    for lane in OPEN_ISSUE_LANES:
        for path in sorted((root / "docs/issues" / lane).glob("BPR-*.md")):
            metadata = front_matter(path)
            title_match = CLOSEOUT_TITLE_RE.fullmatch(metadata.get("title", ""))
            filename_match = CLOSEOUT_FILENAME_RE.fullmatch(path.name)
            if not title_match and not filename_match and not metadata.get("closeout_for"):
                continue
            if not title_match or not filename_match:
                fail(f"closeout filename/title mismatch: {path}")

            filename_issue_id = f"BPR-{filename_match.group(1)}"
            filename_rfc_id = f"RFC-BPR-{filename_match.group(2)}"
            title_rfc_id = title_match.group(1)
            if (
                metadata.get("id") != filename_issue_id
                or filename_rfc_id not in metadata.get("rfcs", [])
                or filename_rfc_id not in metadata.get("closeout_for", [])
                or title_rfc_id != filename_rfc_id
            ):
                fail(f"closeout filename/title/front-matter mismatch: {path}")
            for linked_rfc in metadata["closeout_for"]:
                verify_closeout_card(root, path, metadata, linked_rfc)


def operator_packets(root: Path) -> dict[tuple[str, int], Path]:
    """Every review directory holding an operator packet, keyed by family and version."""
    packets: dict[tuple[str, int], Path] = {}
    for directory in sorted((root / REVIEW_ROOT).glob("*")):
        packet = directory / OPERATOR_PACKET_NAME
        if not packet.is_file():
            continue
        match = PACKET_VERSION_RE.fullmatch(directory.name)
        if not match:
            fail(f"operator packet directory is not versioned: {directory}")
        packets[(match.group("family"), int(match.group("version")))] = packet
    return packets


def packet_status(path: Path) -> str:
    match = PACKET_STATUS_RE.search(path.read_text(encoding="utf-8"))
    if not match:
        fail(f"operator packet has no bolded Status line: {path}")
    return normalize_whitespace(match.group(1))


def frozen_packets(root: Path) -> set[Path]:
    """Packets an answered artifact binds by digest; never edit these bytes."""
    frozen: set[Path] = set()
    for record in sorted((root / REVIEW_ROOT).glob("*/validation-record.json")):
        try:
            recorded = json.loads(record.read_text(encoding="utf-8"))
        except json.JSONDecodeError as error:
            fail(f"invalid validation record {record}: {error}")
        for key, entry in recorded.items():
            if not isinstance(entry, dict) or "path" not in entry:
                continue
            bound = root / entry["path"]
            # Only artifacts inside the record's own review directory are frozen.
            # A reference outside it, such as the validator that produced the
            # record, is a historical attribution anchored by `validated_commit`
            # and is expected to move as that tool evolves.
            if bound.parent != record.parent:
                continue
            if not bound.is_file():
                fail(f"{record} binds a missing artifact: {entry['path']}")
            content = bound.read_bytes()
            digest = f"sha256:{hashlib.sha256(content).hexdigest()}"
            if entry.get("sha256") != digest or entry.get("byte_length") != len(content):
                fail(
                    f"{record} binds {key} at {entry.get('sha256')} "
                    f"({entry.get('byte_length')} bytes) but {entry['path']} is now "
                    f"{digest} ({len(content)} bytes); an answered packet's bytes are "
                    "the record of what the operator was shown and must not be edited"
                )
            if bound.name == OPERATOR_PACKET_NAME:
                frozen.add(bound)

    for response in sorted((root / REVIEW_ROOT).glob(
        f"*/{OPERATOR_RESPONSE_NAME}"
    )):
        packet = response.parent / OPERATOR_PACKET_NAME
        if not packet.is_file():
            continue
        digests = RESPONSE_PACKET_SHA_RE.findall(
            response.read_text(encoding="utf-8"))
        if len(digests) != 1:
            continue
        actual = hashlib.sha256(packet.read_bytes()).hexdigest()
        if digests[0] != actual:
            continue
        frozen.add(packet)
    return frozen


def verify_pending_packet_manifests(root: Path) -> None:
    """A pending packet's source manifest must describe the tree it claims to.

    `frozen_packets` re-hashes artifacts bound by an answered validation record
    or exact digest-bearing response. That leaves the window in which a packet
    is most dangerous unchecked: written, pending, and being put in front of an
    operator.

    `designated-live-review-publication-v002` went through exactly that window
    stale at birth. Six of its 31 entries did not match the tree and three did
    not match at the commit that introduced it, and nothing noticed until a
    reviewer hashed the files by hand. A stale manifest is invisible by
    construction — same shape, same 64-hex values, same byte count — so this is
    a gate rather than a matter of diligence. BPR-0411.
    """
    review_root = root / REVIEW_ROOT
    if not review_root.is_dir():
        return
    answered = frozen_packets(root)
    for manifest in sorted(review_root.glob("*/source-manifest.txt")):
        packet = manifest.parent / OPERATOR_PACKET_NAME
        if not packet.is_file():
            continue
        # Only an unanswered *pending* packet is checked. An answered,
        # superseded, or invalidated one describes the tree as it was on purpose.
        if packet in answered or not PACKET_PENDING_RE.search(packet_status(packet)):
            continue
        for number, line in enumerate(
            manifest.read_text(encoding="utf-8").splitlines(), start=1
        ):
            if not line.strip():
                continue
            relative, separator, expected = line.partition("=")
            if not separator or len(expected) != 64:
                fail(f"{manifest}:{number} is not a path=sha256 entry")
            bound = root / relative
            if not bound.is_file():
                fail(f"{manifest}:{number} names a missing file: {relative}")
            actual = hashlib.sha256(bound.read_bytes()).hexdigest()
            if actual != expected:
                fail(
                    f"{manifest}:{number} does not match the tree: {relative} "
                    f"is {actual}, the manifest says {expected}"
                )


def verify_operator_packet_records(root: Path) -> None:
    review_root = root / REVIEW_ROOT
    if not review_root.is_dir():
        return

    packets = operator_packets(root)
    frozen = frozen_packets(root)

    live: dict[str, int] = {}
    for family, version in packets:
        live[family] = max(version, live.get(family, version))

    for (family, version), path in sorted(packets.items()):
        status = packet_status(path)
        if version == live[family] or path in frozen:
            continue
        if PACKET_PENDING_RE.match(status):
            fail(
                f"{path} is superseded by v{live[family]:03d} but its Status line still "
                f"claims to be pending: {status!r}"
            )

    for lane in OPEN_ISSUE_LANES:
        for card in sorted((root / "docs/issues" / lane).glob("BPR-*.md")):
            text = card.read_text(encoding="utf-8")
            named: dict[str, set[int]] = {}
            for match in PACKET_REFERENCE_RE.finditer(text):
                family = match.group("family")
                version = int(match.group("version"))
                if (family, version) in packets:
                    named.setdefault(family, set()).add(version)
            for family, versions in sorted(named.items()):
                if live[family] not in versions:
                    fail(
                        f"{card} names {family}-v{max(versions):03d} but not the live "
                        f"{family}-v{live[family]:03d}; an open card that discusses a "
                        "packet family must carry its current pointer"
                    )


def markdown_files(root: Path) -> list[Path]:
    files = [
        root / "AGENTS.md",
        root / "README.md",
        root / "CONTRIBUTING.md",
    ]
    files.extend((root / "docs").rglob("*.md"))
    files.extend((root / "src").rglob("AGENTS.md"))
    files.extend((root / "tests").rglob("*.md"))
    files.extend((root / "packaging").rglob("*.md"))
    for skill_root in (SHARED_SKILL_ROOT, CLAUDE_SKILL_ROOT):
        # A fixture root outside Git has no repository skills to scan.
        for name in tracked_skill_names(root, skill_root, require_git=False):
            files.extend((root / skill_root / name).rglob("*.md"))
    return sorted(set(files))


def review_manifest_binds(root: Path, source: Path) -> bool:
    """Whether a review packet's source manifest pins `source` by hash.

    A pinned file outside `docs/verification/reviews` (BPR-0653's evidence
    index pins a link to BPR-0974) is as byte-stable as the packet itself, so
    its card links are historical locators too.
    """
    reviews = root / "docs/verification/reviews"
    if not reviews.is_dir():
        return False
    try:
        relative = source.resolve().relative_to(root.resolve()).as_posix()
    except ValueError:
        return False
    for manifest in reviews.glob("*/source-manifest.txt"):
        for line in manifest.read_text(encoding="utf-8").splitlines():
            if line.partition("=")[0].strip() == relative:
                return True
    return False


def relocated_review_card_link(root: Path, source: Path, target: Path) -> bool:
    """Keep signed review packets byte-stable when a board card changes lane.

    The old path is a historical locator, not a second card. Accept it only
    when exactly one current board file has the same canonical card filename.
    All other broken links remain errors.
    """
    reviews = root / "docs/verification/reviews"
    board = root / "docs/issues"
    if target.parent.parent != board or not board.is_dir():
        return False
    if not source.is_relative_to(reviews) and not review_manifest_binds(root, source):
        return False
    if not re.fullmatch(r"BPR-[0-9]{4}-.+\.md", target.name):
        return False
    matches = [
        lane / target.name
        for lane in board.iterdir()
        if lane.is_dir() and (lane / target.name).is_file()
        and not (lane / target.name).is_symlink()
    ]
    return len(matches) == 1


CONFLICT_MARKER_RE = re.compile(r"^(<{7}|\|{7}|>{7})(?: |$)", re.MULTILINE)


def verify_no_conflict_markers(root: Path) -> None:
    """A merge must not leave its markers in a document.

    `=======` alone is a valid setext underline, so only the opening, base and
    closing markers are refused. Two card merges left a diff3 base line that
    nothing caught (BPR-1290 and BPR-1265, removed in a7d9b1da3).
    """
    for path in markdown_files(root):
        if not path.is_file():
            continue
        text = path.read_text(encoding="utf-8")
        match = CONFLICT_MARKER_RE.search(text)
        if match:
            line = text.count("\n", 0, match.start()) + 1
            fail(f"{path}:{line} holds a merge conflict marker")


def verify_links(root: Path) -> None:
    for path in markdown_files(root):
        text = path.read_text(encoding="utf-8")
        text = FENCED_CODE_RE.sub("", text)
        text = INLINE_CODE_RE.sub("", text)
        for target in LINK_RE.findall(text):
            if (
                "://" in target
                or target.startswith("#")
                or target.startswith("mailto:")
            ):
                continue
            clean = target.split("#", 1)[0]
            if not clean:
                continue
            resolved = (path.parent / clean).resolve()
            try:
                resolved.relative_to(root)
            except ValueError:
                fail(f"link escapes repository in {path}: {target}")
            if not resolved.exists() and not relocated_review_card_link(root, path, resolved):
                fail(f"broken relative link in {path}: {target}")


RELEASE_REPOSITORY_URL = "https://github.com/MikeMarcin/BetterPullReview"
PINNED_RELEASE_LINK_RE = re.compile(
    r"github\.com/MikeMarcin/BetterPullReview/releases/(?!latest(?:[/)#?\s]|$))[^\s)]*"
)
RELEASE_VERSION_RE = re.compile(r"(?<![\w.])v?\d+\.\d+\.\d+(?:-build\.\d+)?(?![\w.])")
INSTALL_HEADING_RE = re.compile(r"^## Install[ \t]*$", re.M)
NEXT_SECTION_RE = re.compile(r"^## ", re.M)


def verify_readme_install_tracks_latest(root: Path) -> None:
    """README sends new users to the latest stable release, whatever it is.

    The Install section pointed at 0.4.2 for three releases after 0.5.0 had
    shipped a security fix (owner, 2026-11-26: "Let's make sure it just points
    to the latest stable release always"). Release asset names carry the
    version and build, so README links the `releases/latest` page, which GitHub
    resolves to the newest release that is not a prerelease, and names no
    release version. Any README link to one exact release is refused, and the
    Install section may name no `X.Y.Z` version at all; minimum OS and tool
    versions there are written `X.Y`.
    """
    path = root / "README.md"
    text = path.read_text(encoding="utf-8")
    for match in PINNED_RELEASE_LINK_RE.finditer(text):
        line = text.count("\n", 0, match.start()) + 1
        fail(
            f"{path}:{line} links one release ({match.group(0)}); link "
            f"{RELEASE_REPOSITORY_URL}/releases/latest so README follows the latest stable release"
        )
    heading = INSTALL_HEADING_RE.search(text)
    if heading is None:
        fail(f"{path} has no '## Install' section to check for a pinned release")
    following = NEXT_SECTION_RE.search(text, heading.end())
    section = text[heading.end() : following.start() if following else len(text)]
    if f"{RELEASE_REPOSITORY_URL}/releases/latest" not in section:
        fail(f"{path} Install section must link {RELEASE_REPOSITORY_URL}/releases/latest")
    version = RELEASE_VERSION_RE.search(section)
    if version:
        line = text.count("\n", 0, heading.end() + version.start()) + 1
        fail(
            f"{path}:{line} Install section names version {version.group(0)}; "
            "describe the latest release without a version so it cannot go stale"
        )


def verify_github_actions_not_selected(root: Path) -> None:
    workflow_root = root / ".github/workflows"
    if not workflow_root.exists():
        return

    workflows: list[Path] = []
    for pattern in ("*.yml", "*.yaml"):
        workflows.extend(workflow_root.glob(pattern))
    if workflows:
        selected = ", ".join(
            str(path.relative_to(root)) for path in sorted(workflows)
        )
        fail(
            "GitHub Actions is not selected for BetterPullReview: "
            f"{selected}"
        )


SHARED_SKILL_ROOT = ".agents/skills"
CLAUDE_SKILL_ROOT = ".claude/skills"
SKILL_FIELD_RE = re.compile(r"^(name|description):[ \t]*(.*?)[ \t]*$", re.M)


def tracked_skill_names(root: Path, skill_root: str, *, require_git: bool = True) -> set[str]:
    """The skills this repository commits under `skill_root`.

    MASK deploys its shared skills into the same folders, as links on macOS
    and possibly as copies elsewhere, and `.gitignore` names each one. Only
    what Git tracks is the repository's own, so a deployment never counts.
    """
    result = subprocess.run(
        ["git", "-C", str(root), "ls-files", "-z", "--", f"{skill_root}/*/SKILL.md"],
        capture_output=True,
        check=False,
    )
    if result.returncode != 0:
        if not require_git:
            return set()
        fail(f"cannot list tracked skills under {skill_root}: {result.stderr.decode(errors='replace').strip()}")
    names = set()
    for entry in result.stdout.decode("utf-8").split("\0"):
        parts = entry.split("/")
        if len(parts) == len(skill_root.split("/")) + 2:
            names.add(parts[-2])
    return names


def skill_fields(path: Path) -> dict[str, str]:
    text = path.read_text(encoding="utf-8")
    if not text.startswith("---\n"):
        fail(f"{path} has no front matter")
    end = text.find("\n---\n", 4)
    if end < 0:
        fail(f"{path} front matter is not closed")
    return dict(SKILL_FIELD_RE.findall(text[4:end + 1]))


def verify_shared_skill_pointers(root: Path) -> None:
    """Each repository skill reaches Codex and Claude Code from one copy.

    The skill itself lives in `.agents/skills/<name>/`, which Codex reads.
    Claude Code reads `.claude/skills/<name>/SKILL.md`, which is a pointer:
    the same name and description, and a body naming the real file. A
    symlink would be simpler but checks out as a text file on a Windows host
    without symlink support, and releases run there.
    """
    shared = tracked_skill_names(root, SHARED_SKILL_ROOT)
    pointers = tracked_skill_names(root, CLAUDE_SKILL_ROOT)
    for name in sorted(shared - pointers):
        fail(f"{SHARED_SKILL_ROOT}/{name} has no Claude Code pointer at {CLAUDE_SKILL_ROOT}/{name}/SKILL.md")
    for name in sorted(pointers - shared):
        fail(
            f"{CLAUDE_SKILL_ROOT}/{name}/SKILL.md points at no skill: commit the skill "
            f"under {SHARED_SKILL_ROOT}/{name}/ and keep only a pointer here"
        )
    for name in sorted(shared):
        skill_path = root / SHARED_SKILL_ROOT / name / "SKILL.md"
        pointer_path = root / CLAUDE_SKILL_ROOT / name / "SKILL.md"
        skill = skill_fields(skill_path)
        pointer = skill_fields(pointer_path)
        if skill.get("name") != name:
            fail(f"{skill_path} must be named {name}")
        for field in ("name", "description"):
            if pointer.get(field) != skill.get(field):
                fail(f"{pointer_path} {field} differs from {skill_path}; copy it across")
        target = f"{SHARED_SKILL_ROOT}/{name}/SKILL.md"
        if target not in pointer_path.read_text(encoding="utf-8"):
            fail(f"{pointer_path} must tell the reader to follow {target}")
        if len([path for path in pointer_path.parent.rglob("*") if path.is_file()]) != 1:
            fail(f"{pointer_path.parent} must hold only its SKILL.md pointer")


def main() -> int:
    parser = argparse.ArgumentParser(
        description="Validate BetterPullReview documentation and tracker structure."
    )
    parser.add_argument(
        "--root",
        type=Path,
        default=Path.cwd(),
        help="repository root (default: current directory)",
    )
    arguments = parser.parse_args()
    root = arguments.root.resolve()

    require_files(root)
    verify_rfc_index(root)
    verify_issue_board(root)
    verify_terminal_closeout_cards(root)
    verify_rejected_work(root)
    verify_operator_packet_records(root)
    verify_pending_packet_manifests(root)
    verify_links(root)
    verify_no_conflict_markers(root)
    verify_readme_install_tracks_latest(root)
    verify_github_actions_not_selected(root)
    verify_shared_skill_pointers(root)

    print("DOCUMENTATION_OK")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
