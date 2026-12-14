#!/usr/bin/env python3
"""Run BetterPullReview's architecture boundary gates (RFC-BPR-0135).

    python3 scripts/verify_architecture_boundaries.py --root . --gate architecture|core

The engine is the AgentSkills skill ``cpp-architecture-rules``, a pinned
MASK install deployed under ``.agents/skills``; BetterPullReview's rules live
in ``scripts/architecture_boundaries``. Exit 0 pass, 1 violations, 2 usage,
an incomplete check, or an engine that is missing or not the version
``.mask.lock.json`` pins. The deployed files are hashed as MASK hashes a
payload and compared with the lock's ``payload_digest``, so a stale install,
a dev-link to edited sources or a copy all refuse the same way.

A gate whose port is unfinished refuses to run (exit 2) unless
``--allow-partial-port`` is given, so a partial table can never stand in for
the gate.

The Windows test boundary is an AppContainer that reads the checkout but not
the MASK store the deployed link points into. Configure therefore runs

    python3 scripts/verify_architecture_boundaries.py --stage-engine DIR

uncontained, which copies the verified deployment into the build tree and
records the checkout and the link it came from, and the contained rows name
DIR in ``BPR_ARCHITECTURE_ENGINE_STAGE``. That copy is read only when the
deployment itself cannot be, the link still exists and still names what was
staged, and the copy is the payload the lock pins; otherwise the gate refuses
as it would without the copy.
"""

import sys
from pathlib import Path

# Keep this block free of syntax newer than the version it refuses, so an
# older interpreter reports the floor instead of failing to parse.
MINIMUM_PYTHON = (3, 13)

if sys.version_info < MINIMUM_PYTHON:
    sys.stderr.write(
        "verify_architecture_boundaries.py requires Python {}.{} or newer; this is "
        "{}.{}.{} at {}.\n".format(
            MINIMUM_PYTHON[0],
            MINIMUM_PYTHON[1],
            sys.version_info[0],
            sys.version_info[1],
            sys.version_info[2],
            sys.executable,
        )
    )
    raise SystemExit(2)

import hashlib
import json
import os
import shutil

REPOSITORY_ROOT = Path(__file__).resolve().parents[1]
ENGINE_SKILL = "cpp-architecture-rules"
ENGINE_ROOT = REPOSITORY_ROOT / ".agents" / "skills" / ENGINE_SKILL
LOCK = REPOSITORY_ROOT / ".mask.lock.json"
PARTIAL_PORT_FLAG = "--allow-partial-port"
STAGE_FLAG = "--stage-engine"
STAGE_VARIABLE = "BPR_ARCHITECTURE_ENGINE_STAGE"
STAGE_RECORD = "stage.json"


def payload_digest(root: Path) -> str:
    """MASK's payload identity for the files under ``root``: SHA-256 over the
    canonical JSON of each file's path, mode, size and SHA-256, sorted by path.
    Interpreter caches are not payload. Windows has no executable bit, so
    every file counts as 100644 there, as MASK reads it."""
    entries = []
    for directory, directories, names in os.walk(root):
        directories[:] = [name for name in directories if name != "__pycache__"]
        for name in names:
            if name.endswith((".pyc", ".pyo")):
                continue
            path = Path(directory) / name
            data = path.read_bytes()
            executable = os.name != "nt" and bool(path.stat().st_mode & 0o111)
            entries.append(
                {
                    "path": path.relative_to(root).as_posix(),
                    "mode": "100755" if executable else "100644",
                    "size": len(data),
                    "sha256": hashlib.sha256(data).hexdigest(),
                }
            )
    entries.sort(key=lambda entry: entry["path"])
    canonical = json.dumps(entries, sort_keys=True, ensure_ascii=False, separators=(",", ":"))
    return "sha256:" + hashlib.sha256(canonical.encode("utf-8")).hexdigest()


def locked_digest(lock: Path) -> str | None:
    try:
        packages = json.loads(lock.read_text(encoding="utf-8"))["packages"]
    except (OSError, ValueError, KeyError, TypeError):
        return None
    for package in packages if isinstance(packages, list) else ():
        if isinstance(package, dict) and package.get("id") == ENGINE_SKILL:
            digest = package.get("payload_digest")
            return digest if isinstance(digest, str) else None
    return None


def _deployed(engine_root: Path) -> bool:
    return (engine_root / "scripts" / "cpp_architecture_rules" / "__init__.py").is_file()


def _same_path(left: str, right: str) -> bool:
    return os.path.normcase(os.path.normpath(left)) == os.path.normcase(os.path.normpath(right))


def _link_target(path: Path) -> str | None:
    try:
        return os.readlink(path)
    except (OSError, ValueError):
        return None


def staged_engine(
    stage: str | None,
    deployed: Path = ENGINE_ROOT,
    repository_root: Path = REPOSITORY_ROOT,
) -> tuple[Path | None, str | None]:
    """The build tree's copy of the engine when it may stand in for
    ``deployed``, else None and why not (None when no stage was named)."""
    if not stage:
        return None, None
    record_path = Path(stage) / STAGE_RECORD
    try:
        record = json.loads(record_path.read_text(encoding="utf-8"))
    except (OSError, ValueError):
        return None, f"{record_path} is missing or unreadable"
    if not isinstance(record, dict):
        return None, f"{record_path} is not a stage record"
    staged_root = record.get("repository_root")
    if not isinstance(staged_root, str) or not _same_path(staged_root, str(repository_root)):
        return None, f"it was staged for {staged_root!r}, not {repository_root}"
    target = _link_target(deployed)
    if target is None:
        return None, "the deployment it was staged from is gone"
    staged_target = record.get("deployment")
    if not isinstance(staged_target, str) or staged_target != target:
        return None, (
            f"it was staged from {staged_target!r} and the deployment now links to "
            f"{target!r}; configure again to restage it"
        )
    return Path(stage) / ENGINE_SKILL, None


def chosen_engine(
    deployed: Path = ENGINE_ROOT,
    repository_root: Path = REPOSITORY_ROOT,
    environment: dict[str, str] | None = None,
) -> Path:
    """The engine this run reads: the deployment when it can be read, else
    the build tree's staged copy of that same deployment when one applies."""
    if _deployed(deployed):
        return deployed
    stage = (os.environ if environment is None else environment).get(STAGE_VARIABLE)
    staged, _ = staged_engine(stage, deployed, repository_root)
    return staged if staged is not None else deployed


def engine_problem(
    engine_root: Path | None = None,
    lock: Path = LOCK,
    deployed: Path = ENGINE_ROOT,
) -> str | None:
    """Why the engine (by default the one ``chosen_engine()`` picks) cannot run
    this gate, or None."""
    if engine_root is None:
        engine_root = chosen_engine(deployed, deployed.parents[2])
    if engine_root == deployed:
        where = f".agents/skills/{ENGINE_SKILL} in {deployed.parents[2]}"
    else:
        where = f"{engine_root}, staged from .agents/skills/{ENGINE_SKILL} in {deployed.parents[2]}"
    if not _deployed(engine_root):
        if engine_root == deployed and os.path.lexists(deployed):
            problem = f"the {ENGINE_SKILL} skill at {where} cannot be read here"
        else:
            problem = f"the {ENGINE_SKILL} skill is not deployed at {where}"
        _, unused = staged_engine(os.environ.get(STAGE_VARIABLE), deployed, deployed.parents[2])
        return problem if unused is None else f"{problem} (its build-tree copy is not used: {unused})"
    expected = locked_digest(lock)
    if expected is None:
        return f"{lock.name} pins no {ENGINE_SKILL} payload"
    try:
        found = payload_digest(engine_root)
    except OSError as error:
        return f"the {ENGINE_SKILL} skill at {where} cannot be read ({error})"
    if found != expected:
        return (
            f"the {ENGINE_SKILL} skill at {where} is not the version {lock.name} pins "
            f"(payload {found}, pinned {expected})"
        )
    return None


def _remove_tree(path: Path) -> None:
    def writable(function, name, _error) -> None:
        os.chmod(name, 0o700)
        function(name)

    shutil.rmtree(path, onexc=writable)


def stage_engine(
    destination: Path,
    deployed: Path = ENGINE_ROOT,
    lock: Path = LOCK,
    repository_root: Path = REPOSITORY_ROOT,
) -> str | None:
    """Copy the verified deployment to ``destination`` for runs that cannot
    read the deployment's target, or say why not. Any earlier stage there is
    removed first, so a refusal leaves no copy to fall back on."""
    record_path = destination / STAGE_RECORD
    if destination.exists():
        if not record_path.is_file() and any(destination.iterdir()):
            return f"{destination} exists and is not an engine stage; refusing to replace it"
        _remove_tree(destination)
    partial = destination.with_name(destination.name + ".partial")
    if partial.exists():
        _remove_tree(partial)
    problem = engine_problem(deployed, lock, deployed)
    if problem is not None:
        return problem
    target = _link_target(deployed)
    if target is None:
        # A deployment that is not a link lies inside the checkout, which
        # every run that reads the checkout can read; nothing to stage.
        return None
    for directory, directories, names in os.walk(deployed):
        directories[:] = [name for name in directories if name != "__pycache__"]
        for name in names:
            if name.endswith((".pyc", ".pyo")):
                continue
            source = Path(directory) / name
            copy = partial / ENGINE_SKILL / source.relative_to(deployed)
            copy.parent.mkdir(parents=True, exist_ok=True)
            # Bytes and the executable bit only: a store payload is read-only,
            # and a copy that kept that could not be restaged.
            copy.write_bytes(source.read_bytes())
            copy.chmod(0o755 if source.stat().st_mode & 0o111 else 0o644)
    problem = engine_problem(partial / ENGINE_SKILL, lock, deployed)
    if problem is not None:
        return f"the staged copy does not verify: {problem}"
    record = {"repository_root": str(repository_root), "deployment": target}
    (partial / STAGE_RECORD).write_text(json.dumps(record, indent=2) + "\n", encoding="utf-8")
    partial.rename(destination)
    return None


def _stage_main(argv: list[str]) -> int:
    if len(argv) != 2 or argv[0] != STAGE_FLAG:
        sys.stderr.write(f"usage: verify_architecture_boundaries.py {STAGE_FLAG} DIRECTORY\n")
        return 2
    destination = Path(argv[1]).absolute()
    problem = stage_engine(destination)
    if problem is not None:
        sys.stderr.write(
            f"verify_architecture_boundaries.py: {problem}; run `mask repair` in "
            f"{REPOSITORY_ROOT}. Nothing is staged at {destination}.\n"
        )
        return 2
    if (destination / STAGE_RECORD).is_file():
        print(f"verify_architecture_boundaries.py: staged {ENGINE_SKILL} at {destination}")
    else:
        print(f"verify_architecture_boundaries.py: {ENGINE_SKILL} is deployed in the checkout; nothing to stage")
    return 0


def main(argv: list[str]) -> int:
    if STAGE_FLAG in argv:
        return _stage_main(argv)
    engine = chosen_engine()
    problem = engine_problem(engine)
    if problem is not None:
        sys.stderr.write(
            f"verify_architecture_boundaries.py: {problem}; run `mask repair` in "
            f"{REPOSITORY_ROOT}. The gate cannot run without it.\n"
        )
        return 2
    sys.path.insert(0, str(engine / "scripts"))
    sys.path.insert(0, str(REPOSITORY_ROOT / "scripts"))
    from architecture_boundaries import GATES, UNPORTED
    from cpp_architecture_rules import cli

    allow_partial = PARTIAL_PORT_FLAG in argv
    arguments = [argument for argument in argv if argument != PARTIAL_PORT_FLAG]
    gate = _gate_argument(arguments)
    if gate in UNPORTED and not allow_partial and "--list-rules" not in arguments:
        sys.stderr.write(
            f"verify_architecture_boundaries.py: the {gate} gate is not fully ported "
            f"({UNPORTED[gate]}). "
            f"Pass {PARTIAL_PORT_FLAG} to run the ported rules alone.\n"
        )
        return 2
    return cli.main(arguments, GATES, prog="verify_architecture_boundaries.py")


def _gate_argument(arguments: list[str]) -> str | None:
    for index, argument in enumerate(arguments):
        if argument == "--gate" and index + 1 < len(arguments):
            return arguments[index + 1]
        if argument.startswith("--gate="):
            return argument.partition("=")[2]
    return None


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
