#!/usr/bin/env python3
from __future__ import annotations

import argparse
import concurrent.futures
from contextlib import nullcontext
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import unittest


sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
from scripts.contained_temporary_support import contained_temporary_directory  # noqa: E402

REPOSITORY_ROOT = Path(__file__).resolve().parents[2]
SOURCE_SUFFIXES = frozenset({".c", ".cc", ".cpp", ".cxx", ".h", ".hpp"})
CONCRETE_SELECTION_PATTERNS = (
    re.compile(r"\bmake_github_provider\s*\("),
    re.compile(r"\bmake_macos_keychain_vault\s*\("),
    re.compile(r"\bmake_windows_credential_manager_vault\s*\("),
    re.compile(r"\bmake_linux_secret_service_vault\s*\("),
    re.compile(r"\bnative_github_wire_transport_factory\b"),
    re.compile(r"\bworker_executor\b"),
    # BPR-0142's factory, forbidden here before it exists. This list covers a
    # curated subset of src/, so it is not the whole guarantee: clause (C) of
    # `live_mutation_isolation` walks the entire tree with a two-path
    # allowlist. This entry is the part that fails in the same suite that
    # already owns concrete-selection policy.
    re.compile(r"\bmake_live_review_mutation_provider\s*\("),
    re.compile(r"\bmake_live_review_submission_provider\s*\("),
)
RELEASE_BINARY_FORBIDDEN_BYTES = (
    b"--github-fixture",
    b"--epoch-fixture-root",
    b"--epoch-fixture-phase",
    b"--native-appearance-probe",
    b"--changed-render-evidence",
    b"--diff-workbench-probe",
    b"--diff-workbench-shutdown-probe",
    b"--diff-interaction-evidence",
    b"EPOCH_FIXTURE_SEED_OK",
    b"EPOCH_FIXTURE_REUSE_OK",
    b"EPOCH_FIXTURE_SEED_FAILED",
    b"EPOCH_FIXTURE_REUSE_FAILED",
    b"GITHUB_FIXTURE_OK",
    b"GITHUB_FIXTURE_FAILED",
    b"GITHUB_FIXTURE_EVIDENCE",
    b"REVIEW_MUTATION_PROVIDER:fixture",
    b"NATIVE_APPEARANCE_",
    b"DIFF_WORKBENCH_",
    b"DIFF_INTERACTION_EVIDENCE_",
    b"AppleInterfaceStyle",
    b"CFPreferencesCopyValue",
    b"CFPreferencesSynchronize",
    b"Recorded native HTTPS",
    b"PRRT_fixture_1",
    b"github_application_fixture_access",
    b"fail_next_epoch_job_admission",
    b"clear_epoch_job_admission_failure",
    b"probe_private_descriptor",
    b"github_public_path_fixture",
    b"tests/fixtures/github/",
    b"tests\\fixtures\\github\\",
    b"tests/fixtures/github/contracts/v1",
    b"tests/fixtures/github/capabilities/v1",
    # [[BPR-0797]], [[BPR-0802]]. The automated-test boundary marker. A shipped
    # build has no boundary to be inside, so it must carry no reader that a
    # stray environment variable could reach; the composition reads the name
    # only in the tests-enabled graph.
    b"BPR_AUTOMATED_TEST_BOUNDARY",
)
# [[BPR-0982]]. The UTF-8 `gh sign-in` label went with the precomposed CLI
# rows ([[BPR-0909]]); the release self-test below now observes the Use
# GitHub CLI entry the shipped graph offers.


def parse_arguments() -> tuple[argparse.Namespace, list[str]]:
    parser = argparse.ArgumentParser(add_help=False)
    parser.add_argument(
        "--cmake",
        default=shutil.which("cmake") or "cmake",
    )
    parser.add_argument(
        "--cxx",
        default=shutil.which("c++") or "c++",
    )
    parser.add_argument("--qt-root", default="")
    parser.add_argument("--qt-dir", default="")
    parser.add_argument("--cpm-source-cache", default="")
    parser.add_argument("--release-build-dir", type=Path)
    return parser.parse_known_args()


ARGUMENTS, UNITTEST_ARGUMENTS = parse_arguments()


def composition_build_jobs() -> int:
    # The producer's CMAKE_BUILD_PARALLEL_LEVEL wins. Without it, the complete
    # suite runner names how wide a row it schedules alone may build
    # (BPR_EXCLUSIVE_ROW_BUILD_JOBS); a standalone run keeps two, because
    # nothing then says the machine is this row's.
    for variable in ("CMAKE_BUILD_PARALLEL_LEVEL", "BPR_EXCLUSIVE_ROW_BUILD_JOBS"):
        configured = os.environ.get(variable)
        if configured:
            if not re.fullmatch(r"[1-9][0-9]*", configured):
                raise ValueError(f"{variable} must be a positive integer")
            return min(int(configured), 8)
    return 2


# What a diagnostic must say for a hostile snippet to have been stopped by the
# seal it targets rather than by an unrelated mistake. `review_mutation_-
# execution_authority` is only forward-declared in the public header, so both
# GCC and Clang reject its construction for incompleteness before access
# control is ever consulted; the entity is unusable either way.
ACCESS_CONTROLLED = r"private"
# Each reason carries the Clang/GCC spelling and MSVC's: an incomplete type
# is "use of undefined type" there, and an unknown name is an "undeclared
# identifier" (BPR-0440).
UNCONSTRUCTIBLE = r"(private|incomplete type|undefined type)"
UNDECLARED = r"(no member named|not a member|undeclared identifier)"
REDEFINED = r"(private|incomplete type|undefined type|redefinition)"

SNIPPET_INCLUDE_ARGUMENTS = (
    f"-I{REPOSITORY_ROOT / 'src/application/include'}",
    f"-I{REPOSITORY_ROOT / 'src/core/include'}",
)

# Every snippet is its own translation unit in its own compiler process, and
# none reads what another wrote. MSVC spends five to eight seconds parsing the
# application headers for one syntax-only check, so one after another a test's
# checks took 101 s of this row's 180 s limit on an idle Windows station and
# timed out in a full suite (BPR-2583). They run side by side instead.
SNIPPET_COMPILE_JOBS = 4
# One child of a side-by-side batch only bounds a hang and names the child
# that hung; the row's own limit bounds the work. On a loaded machine one
# header parse among four has taken more than 30 s on macOS.
SIDE_BY_SIDE_CHILD_TIMEOUT_SECONDS = 120


def msvc_compiler() -> bool:
    return Path(ARGUMENTS.cxx).name.lower() in {"cl", "cl.exe"}


def compile_snippet(
    temporary_root: Path,
    name: str,
    source: str,
) -> subprocess.CompletedProcess[str]:
    path = temporary_root / f"{name}.cpp"
    path.write_text(source, encoding="utf-8")
    if msvc_compiler():
        # cl has no -std or -fsyntax-only; /Zs is the syntax-only check, and
        # the language level is the one the build itself selects (BPR-0440).
        arguments = [
            ARGUMENTS.cxx,
            "/nologo",
            "/std:c++latest",
            "/permissive-",
            "/EHsc",
            "/utf-8",
            "/Zs",
        ]
    else:
        arguments = [
            ARGUMENTS.cxx,
            "-std=c++23",
            "-fsyntax-only",
            "-D_LIBCPP_ENABLE_EXPERIMENTAL",
        ]
    return subprocess.run(
        [
            *arguments,
            *SNIPPET_INCLUDE_ARGUMENTS,
            str(path),
        ],
        check=False,
        capture_output=True,
        text=True,
        timeout=SIDE_BY_SIDE_CHILD_TIMEOUT_SECONDS,
    )


def compile_snippets(
    temporary_root: Path,
    snippets: dict[str, str],
) -> dict[str, subprocess.CompletedProcess[str]]:
    """Compile each named snippet separately and return every result by name."""
    with concurrent.futures.ThreadPoolExecutor(
        max_workers=min(SNIPPET_COMPILE_JOBS, len(snippets))
    ) as pool:
        pending = {
            name: pool.submit(compile_snippet, temporary_root, name, source)
            for name, source in snippets.items()
        }
        return {name: future.result() for name, future in pending.items()}

def diagnostic_messages(
    completed: subprocess.CompletedProcess[str],
) -> list[str]:
    """The lowercased message of every reported error, without its location.

    Everything before `error:` on a diagnostic line is the source path, and a
    path is not evidence about the code. Keeping it lets a directory name
    satisfy an assertion about what the compiler said: the temporary root on
    macOS lands under `/private/var/folders`, so a search of the raw output for
    `private` succeeded there however the seal behaved. Compiling the same
    hostile snippet from a directory named `/private/var/folders/xy` on Linux
    reproduces that directly.
    """
    combined = completed.stdout + completed.stderr
    # Clang and GCC write `path:line:col: error: message`; cl writes
    # `path(line): error C2039: message`. Both end at the same message.
    return [
        match.group(1).strip().lower()
        for line in combined.splitlines()
        if (match := re.search(r"error(?: C\d+)?:(.*)$", line))
    ]


def read(relative_path: str) -> str:
    return (REPOSITORY_ROOT / relative_path).read_text(encoding="utf-8")


# The composition root is `github_application.cpp` and the responsibility files
# split out of it under `github_application/` ([[BPR-1905]] onward). A scan of
# what the composition composes reads all of them, in a fixed order.
COMPOSITION_ROOT_PATH = "src/app/src/github_application.cpp"
COMPOSITION_ROOT_DIRECTORY = "src/app/src/github_application"


def composition_root_paths() -> list[str]:
    directory = REPOSITORY_ROOT / COMPOSITION_ROOT_DIRECTORY
    parts = sorted(
        path.relative_to(REPOSITORY_ROOT).as_posix()
        for path in directory.iterdir()
        if path.suffix in (".cpp", ".hpp")
    )
    return [COMPOSITION_ROOT_PATH, *parts]


def read_composition_source() -> str:
    return "\n".join(read(path) for path in composition_root_paths())


def strip_cxx_comments(source: str) -> str:
    """Blank out C++ comments, keeping string and character literals intact.

    A rule about what a translation unit compiles must not trip on prose that
    names the thing it forbids ([[BPR-0821]]). Newlines survive so a caller's
    line numbers and multi-line patterns keep their shape.

    One regular-expression pass rather than a character loop: the tests run
    it over all of `src/` (over 30 MB), which a Python loop took most of the
    suite's clock to do on a loaded host.
    """
    return CXX_COMMENT_OR_LITERAL.sub(_blank_comment, source)


# Leftmost first, so a comment opener inside a literal stays literal text and
# a quote inside a comment is blanked with it. An unterminated comment or
# literal runs to the end of the source.
CXX_COMMENT_OR_LITERAL = re.compile(
    r"//[^\n]*"
    r"|/\*[^*]*(?:\*(?!/)[^*]*)*(?:\*/)?"
    r'|"[^"\\]*(?:\\[\s\S]?[^"\\]*)*"?'
    # A quote after a digit is a C++14 digit separator (`1'024U`), not the
    # start of a character literal; as before, any letter or digit counts.
    # The look behind follows the quote so it is only tried at a quote.
    r"|'(?<![^\W_]')[^'\\]*(?:\\[\s\S]?[^'\\]*)*'?"
)


def _blank_comment(match: re.Match[str]) -> str:
    text = match.group(0)
    if text.startswith("//"):
        return " " * len(text)
    if text.startswith("/*"):
        return re.sub(r"[^\n]", " ", text)
    return text


def ninja_build_edges(build_graph: str) -> list[str]:
    """Return the `build` statements that make or consume build products.

    The diagnostic build identity (`src/adapters/logging/CMakeLists.txt`)
    hashes every file under `src/`, so each one is a configure dependency: the
    generator names it in the `RERUN_CMAKE` statement and in the `phony`
    statement that declares those dependencies. Neither compiles, links or
    runs anything. Every other statement is kept, `$` line continuations
    joined, so a file that feeds a compile, link or custom command is found
    ([[BPR-1228]]).
    """
    statements: list[str] = []
    current = ""
    for line in build_graph.splitlines():
        if current:
            current += " " + line.strip()
        elif line.startswith("build "):
            current = line
        else:
            continue
        if current.endswith("$"):
            current = current[:-1]
            continue
        statements.append(current)
        current = ""
    edges: list[str] = []
    for statement in statements:
        rule_and_inputs = re.split(r"(?<!\$):", statement, maxsplit=1)
        if len(rule_and_inputs) != 2:
            edges.append(statement)
            continue
        words = rule_and_inputs[1].split()
        rule = words[0] if words else ""
        if rule == "RERUN_CMAKE" or (rule == "phony" and len(words) == 1):
            continue
        edges.append(statement)
    return edges


def cli_platform() -> bool:
    """[[BPR-1791]]. Whether this host's build composes the GitHub CLI way in."""
    return (
        sys.platform == "darwin"
        or sys.platform.startswith("linux")
        or sys.platform == "win32"
    )


# [[BPR-1791]]. The one switch the CLI gates below ask: macOS, Windows and
# Linux, and nothing else.
CLI_PLATFORM_DEFINITION = re.compile(
    r"#\s*if\s+defined\(__APPLE__\)\s*\|\|\s*defined\(_WIN32\)\s*\|\|\s*"
    r"defined\(__linux__\)\s*#\s*define\s+BPR_GITHUB_CLI_PLATFORM\s+1\s*#\s*endif"
)
# [[BPR-0797]] moved both GitHub CLI consent gates from the preprocessor to
# one run-time question. What the contract protects did not move: a graph on a
# CLI platform that can reach the configured `gh` shows the reader's trust
# warning and the per-publication confirmation, and a run inside the automated
# test boundary cannot reach either ([[BPR-0821]]).
CLI_READ_OFFERED_DEFINITION = re.compile(
    r"auto\s+cli_read_offered\(\s*\[\[maybe_unused\]\]\s*const\s+bool\s+"
    r"aInsideAutomatedTestBoundary\s*\)\s*noexcept\s*->\s*bool\s*\{\s*"
    r"#\s*if\s+defined\(BPR_GITHUB_CLI_PLATFORM\)\s*"
    r"#\s*if\s+defined\(BPR_BUILD_TESTING\)\s*return\s+!aInsideAutomatedTestBoundary\s*;\s*"
    r"#\s*else\s*return\s+true\s*;\s*#\s*endif\s*"
    r"#\s*else\s*return\s+false\s*;\s*#\s*endif\s*\}"
)
# [[BPR-0982]]. [[BPR-0909]] let a tests-enabled run on a CLI platform that
# carries fixture-discovered CLI accounts offer the read, so its discovery
# courses meet the real read opt-in. That only widens where the question is
# asked; the accounts exist only with a fixture (checked below), other graphs
# still answer false, and the shipped graph still asks its one question.
CLI_READ_OFFERED_HERE_DEFINITION = re.compile(
    r"auto\s+(?:[A-Za-z_]\w*::)*cli_read_offered_here\(\s*\)\s*const\s+noexcept\s*->\s*bool\s*\{\s*"
    r"#\s*if\s+defined\(BPR_BUILD_TESTING\)\s*"
    r"#\s*if\s+defined\(BPR_GITHUB_CLI_PLATFORM\)\s*"
    r"return\s+GithubCliDiscoveryAccounts\.has_value\(\)\s*\|\|\s*"
    r"cli_read_offered\(\s*InsideAutomatedTestBoundary\s*\)\s*;\s*"
    r"#\s*else\s*return\s+false\s*;\s*#\s*endif\s*"
    r"#\s*else\s*return\s+cli_read_offered\(\s*false\s*\)\s*;\s*#\s*endif\s*\}"
)
CLI_DISCOVERY_ACCOUNTS_ASSIGNMENT = re.compile(
    r"GithubCliDiscoveryAccounts\s*=\s*aFixture\.has_value\(\)\s*"
    r"\?\s*aFixtureOptions\.GithubCliDiscoveryAccounts\s*:\s*std::nullopt\s*;"
)
# RFC0079 retains read trust and replaces the per-write CLI warning with
# strict exact-operation admission. Remembered consent skips only this read
# gate; it never substitutes for the ordinary one-use publication grant.
# RFC-BPR-0032 amendment r1: an unchosen or unconsented gh account goes to the
# account setup, whose Connect as LOGIN is the consent; no question opens.
CLI_READ_CONSENT_GATE = re.compile(
    r"#\s*if\s+defined\(BPR_GITHUB_CLI_PLATFORM\)\s*"
    r"const\s+auto\s+remembered\s*=\s*Profile->selected_connection\(profile->hostname\(\)\);\s*"
    r"if\s*\(\s*profile->cli_account_login\(\s*\)\.empty\(\s*\)\s*\|\|\s*"
    r"\(\s*Profile->cli_read_offered_here\(\s*\)\s*&&\s*"
    r"!Profile->CliConsent\.contains\(aValue\.Profile\)\s*&&\s*"
    r"\(!remembered\s*\|\|\s*remembered->Profile\s*!=\s*aValue\.Profile\)\s*\)\s*\)\s*\{\s*"
    r"begin_account_setup_for\(\s*\*profile\s*\)\s*;\s*return\s*;\s*\}"
)
# The setup's Connect records the consent for exactly the account it names.
CLI_SETUP_CONSENT = re.compile(
    r"void\s+(?:[A-Za-z_]\w*::)*connect_github_cli\(\s*const\s+core::host_profile_id\s+aProfile\s*\)\s*\{\s*"
    r"Profile->CliConsent\.insert\(\s*aProfile\s*\)\s*;\s*"
    r"Window->connect_github_profile\(\s*aProfile\s*\)\s*;\s*\}"
)


def cli_consent_gate_findings(composition_source: str) -> list[str]:
    """Name every way the composition source loses a GitHub CLI consent gate."""
    code = strip_cxx_comments(composition_source)
    findings: list[str] = []
    if len(CLI_READ_OFFERED_DEFINITION.findall(code)) != 1:
        findings.append(
            "cli_read_offered must answer !inside-boundary in the tests-enabled "
            "graph of a CLI platform, true in its shipped graph and false elsewhere"
        )
    if len(CLI_READ_OFFERED_HERE_DEFINITION.findall(code)) != 1:
        findings.append(
            "cli_read_offered_here must pass the run's boundary answer in the "
            "tests-enabled graph of a CLI platform, widened only by fixture-discovered "
            "accounts, and the unconditional answer in the shipped graph"
        )
    if (
        len(CLI_DISCOVERY_ACCOUNTS_ASSIGNMENT.findall(code)) != 1
        or len(re.findall(r"GithubCliDiscoveryAccounts\s*=[^=]", code)) != 1
    ):
        findings.append(
            "fixture-discovered CLI accounts must be assigned once, and only "
            "from a fixture"
        )
    if len(CLI_READ_CONSENT_GATE.findall(code)) != 1 or len(CLI_SETUP_CONSENT.findall(code)) != 1:
        findings.append("first-use read consent must retain the CLI-platform runtime and remembered-choice gates")
    if "ask_github_cli_read_consent" in code:
        findings.append("the GitHub CLI read consent is the account setup's Connect, never a modal question")
    if '"Confirm GitHub CLI publication"' in code:
        findings.append("ordinary strict CLI publication must not restore the transport warning")
    admission = re.search(
        r"auto\s+(?:[A-Za-z_]\w*::)*admit_cli_publication\(.*?\n\s*->\s*std::expected<void,\s*application::review_mutation_failure>\s*\{(?P<body>.*?)\n\t\}",
        code, re.DOTALL,
    )
    body = admission.group("body") if admission else ""
    if not re.search(r"if\s*\(\s*!lease\s*\|\|\s*!lease->strict_cli\(\)\s*\)", body):
        findings.append("CLI publication admission must refuse a lease without strict capability")
    if "session.Viewer.Account != aActor.Account" not in body or "aTarget.Semantic.ExpectedHead != *head" not in body:
        findings.append("strict publication admission must retain the exact actor and head checks")
    return findings


# [[BPR-0802]]. The automated-test boundary has one reader, and it is the
# composition, where the browser and the GitHub CLI factory are chosen. While
# `src/app/main.cpp` read it and passed it in, the seam covered the application
# binary and no other composition root: a test composing `github_application`
# in process, with no fixture, was outside the boundary whatever its CTest row
# said. A second reader would bring that back for whichever root it missed.
#
# [[BPR-0983]]. The updater and the update lifetime had become second readers,
# in every graph: a stray variable in a person's shipped build stopped installs
# and the update lifetime, and the tests-disabled binary carried the name the
# Release scan forbids. The one reader is now a function the composition
# defines, `inside_automated_test_boundary`, which reads the marker only in the
# tests-enabled graph and answers false in a tests-disabled one; a profile's
# composition, the updater and the update lifetime all ask it.
AUTOMATED_TEST_BOUNDARY_LITERAL = '"BPR_AUTOMATED_TEST_BOUNDARY"'
AUTOMATED_TEST_BOUNDARY_READER_PATH = "src/app/src/github_application.cpp"
AUTOMATED_TEST_BOUNDARY_READER = re.compile(
    r"auto\s+inside_automated_test_boundary\(\s*\)\s*->\s*bool\s*\{\s*"
    r"#if\s+defined\(\s*BPR_BUILD_TESTING\s*\)\s*"
    r"return\s+!qEnvironmentVariableIsEmpty\(\s*"
    + re.escape(AUTOMATED_TEST_BOUNDARY_LITERAL)
    + r"\s*\)\s*;\s*#else\s*return\s+false\s*;\s*#endif\s*\}"
)
AUTOMATED_TEST_BOUNDARY_PROFILE_ANSWER = re.compile(
    r"InsideAutomatedTestBoundary\s*=\s*inside_automated_test_boundary\(\s*\)"
    r"\s*\|\|\s*aFixture\.has_value\(\s*\)\s*;"
)


def automated_test_boundary_reader_findings(sources: dict[str, str]) -> list[str]:
    """Name every way `src/` stops reading the boundary marker in one place."""
    counts = {
        path: strip_cxx_comments(text).count(AUTOMATED_TEST_BOUNDARY_LITERAL)
        for path, text in sources.items()
    }
    findings: list[str] = []
    elsewhere = sorted(
        path
        for path, count in counts.items()
        if count and path != AUTOMATED_TEST_BOUNDARY_READER_PATH
    )
    if elsewhere:
        findings.append(
            "the automated-test boundary marker is read outside the "
            f"composition: {elsewhere!r}"
        )
    composition = strip_cxx_comments(
        sources.get(AUTOMATED_TEST_BOUNDARY_READER_PATH, "")
    )
    if (
        counts.get(AUTOMATED_TEST_BOUNDARY_READER_PATH, 0) != 1
        or len(AUTOMATED_TEST_BOUNDARY_READER.findall(composition)) != 1
    ):
        findings.append(
            "the composition must read the marker exactly once, in "
            "inside_automated_test_boundary, and only in the tests-enabled graph"
        )
    profile_composition = strip_cxx_comments(
        "\n".join(
            text
            for path, text in sorted(sources.items())
            if path == AUTOMATED_TEST_BOUNDARY_READER_PATH
            or path.startswith(COMPOSITION_ROOT_DIRECTORY + "/")
        )
    )
    if len(AUTOMATED_TEST_BOUNDARY_PROFILE_ANSWER.findall(profile_composition)) != 1:
        findings.append(
            "a profile's composition must take InsideAutomatedTestBoundary "
            "from the one reader together with the fixture"
        )
    return findings


def source_files(relative_root: str) -> list[Path]:
    root = REPOSITORY_ROOT / relative_root
    # A named root that does not exist yields nothing from `rglob` without
    # raising, so a renamed directory turns this scan into a guard that reads
    # no files and reports success. `src/adapters/ai` was listed here for as
    # long as the directory had been called `agent`, and nothing said so.
    if not root.is_dir():
        raise AssertionError(
            f"{relative_root} is not a directory, so scanning it would examine "
            f"no files and pass. Repair the name rather than the expectation."
        )
    return sorted(
        path
        for path in root.rglob("*")
        if path.is_file() and path.suffix in SOURCE_SUFFIXES
    )


class CompositionContractTests(unittest.TestCase):
    def assert_language_sealed(
        self,
        completed: subprocess.CompletedProcess[str],
        sealed: str | tuple[str, ...],
        reason: str,
    ) -> None:
        """Assert a hostile snippet was rejected by the seal it targets.

        Three things must hold together. The snippet must fail; some
        diagnostic must name the sealed entity; and that same diagnostic must
        give a reason the entity was unusable. A bare exit-status check would
        accept a snippet that failed over a typo, and naming without a reason
        would accept one that merely mentioned the entity on its way to an
        unrelated error.
        """
        names = (sealed,) if isinstance(sealed, str) else sealed
        rendered = completed.stdout + completed.stderr
        self.assertNotEqual(
            completed.returncode,
            0,
            f"the snippet compiled, so the seal is gone:\n{rendered}",
        )
        messages = diagnostic_messages(completed)
        self.assertTrue(
            messages,
            f"a rejected snippet must report an error:\n{rendered}",
        )
        naming = [
            message
            for message in messages
            if any(name in message for name in names)
        ]
        self.assertTrue(
            naming,
            f"no diagnostic names any of {names}, so the snippet may have "
            f"failed for an unrelated reason:\n{rendered}",
        )
        self.assertTrue(
            any(re.search(reason, message) for message in naming),
            f"no diagnostic naming {names} matches {reason!r}, so nothing "
            f"proves the entity was unusable:\n{rendered}",
        )

    def test_production_mutation_authority_issuers_are_language_sealed(self) -> None:
        with contained_temporary_directory() as temporary_directory:
            temporary_root = Path(temporary_directory)
            compiled = compile_snippets(
                temporary_root,
                {
                    "production-baseline": (
                        '#include "bpr/application/review_mutation_application_host.hpp"\n'
                        '#include "bpr/application/epoch_application_host.hpp"\n'
                        "int main() { return 0; }\n"
                    ),
                    "testing-baseline": (
                        "#define BPR_APPLICATION_TESTING 1\n"
                        '#include "bpr/application/review_mutation_application_host.hpp"\n'
                        '#include "bpr/application/epoch_application_host.hpp"\n'
                        "void test_issuers_are_declared() {\n"
                        "  auto endpoint = "
                        "bpr::application::make_workbench_selected_diff_endpoint_for_testing(\n"
                        "    {}, bpr::core::diff_side::right, {}, {});\n"
                        "  auto grant = bpr::application::make_review_mutation_testing_grant(\n"
                        "    {}, {}, {}, {});\n"
                        "  auto one_shot = "
                        "bpr::application::make_review_mutation_one_shot_testing_grant(\n"
                        "    {}, std::chrono::steady_clock::now());\n"
                        "  static_cast<void>(endpoint);\n"
                        "  static_cast<void>(grant);\n"
                        "  static_cast<void>(one_shot);\n"
                        "}\n"
                    ),
                    "hostile-endpoint": (
                        '#include "bpr/application/workbench_runtime_ports.hpp"\n'
                        "auto hostile_endpoint(\n"
                        "  bpr::application::workbench_selected_diff_request request) {\n"
                        "  return bpr::application::workbench_selected_diff_endpoint{\n"
                        "    request, bpr::core::diff_side::right, {}, {}};\n"
                        "}\n"
                    ),
                    "hostile-grant": (
                        '#include "bpr/application/review_mutation_application_host.hpp"\n'
                        "namespace bpr::application {\n"
                        "auto make_review_mutation_testing_grant(\n"
                        "  core::application_session_id, core::request_generation,\n"
                        "  core::review_mutation_target, core::github_account_id)\n"
                        "  -> review_mutation_execution_grant {\n"
                        "  return review_mutation_execution_grant{\n"
                        "    new review_mutation_execution_authority{\n"
                        "      review_mutation_execution_scope{}}};\n"
                        "}\n"
                        "}\n"
                    ),
                    "hostile-grant-call": (
                        '#include "bpr/application/review_mutation_application_host.hpp"\n'
                        "void hostile_grant_call() {\n"
                        "  auto grant = "
                        "bpr::application::make_review_mutation_testing_grant(\n"
                        "    {}, {}, {}, {});\n"
                        "  static_cast<void>(grant);\n"
                        "}\n"
                    ),
                    "hostile-attended-authority": (
                        '#include "bpr/application/review_mutation_application_host.hpp"\n'
                        "auto hostile_attended_authority() {\n"
                        "  return bpr::application::review_mutation_execution_grant{\n"
                        "    new bpr::application::review_mutation_execution_authority{\n"
                        "      std::chrono::steady_clock::now()}};\n"
                        "}\n"
                    ),
                    "hostile-bootstrap-definition": (
                        '#include "bpr/application/review_mutation_application_host.hpp"\n'
                        "namespace bpr::application {\n"
                        "class designated_review_authority_bootstrap final {\n"
                        "public:\n"
                        "  static auto mint() {\n"
                        "    return review_mutation_execution_grant{\n"
                        "      new review_mutation_execution_authority{\n"
                        "        std::chrono::steady_clock::now()}};\n"
                        "  }\n"
                        "};\n"
                        "}\n"
                    ),
                    "hostile-one-shot-factory-call": (
                        '#include "bpr/application/review_mutation_application_host.hpp"\n'
                        "void hostile_one_shot_factory_call() {\n"
                        "  auto grant = bpr::application::"
                        "make_review_mutation_one_shot_testing_grant(\n"
                        "    {}, std::chrono::steady_clock::now());\n"
                        "  static_cast<void>(grant);\n"
                        "}\n"
                    ),
                },
            )
            production_baseline = compiled["production-baseline"]
            self.assertEqual(
                production_baseline.returncode,
                0,
                production_baseline.stdout + production_baseline.stderr,
            )

            testing_baseline = compiled["testing-baseline"]
            self.assertEqual(
                testing_baseline.returncode,
                0,
                testing_baseline.stdout + testing_baseline.stderr,
            )

            hostile_endpoint = compiled["hostile-endpoint"]
            self.assert_language_sealed(
                hostile_endpoint,
                "workbench_selected_diff_endpoint",
                ACCESS_CONTROLLED,
            )

            hostile_grant = compiled["hostile-grant"]
            self.assert_language_sealed(
                hostile_grant,
                "review_mutation_execution_authority",
                UNCONSTRUCTIBLE,
            )

            hostile_grant_call = compiled["hostile-grant-call"]
            self.assert_language_sealed(
                hostile_grant_call,
                "make_review_mutation_testing_grant",
                UNDECLARED,
            )

            hostile_attended_authority = compiled["hostile-attended-authority"]
            self.assert_language_sealed(
                hostile_attended_authority,
                "review_mutation_execution_authority",
                UNCONSTRUCTIBLE,
            )

            hostile_bootstrap_definition = compiled["hostile-bootstrap-definition"]
            self.assert_language_sealed(
                hostile_bootstrap_definition,
                (
                    "review_mutation_execution_authority",
                    "designated_review_authority_bootstrap",
                ),
                REDEFINED,
            )

            hostile_one_shot_factory_call = compiled["hostile-one-shot-factory-call"]
            self.assert_language_sealed(
                hostile_one_shot_factory_call,
                "make_review_mutation_one_shot_testing_grant",
                UNDECLARED,
            )

    def test_whole_review_authority_is_distinct_and_test_factory_is_private(self) -> None:
        header = '#include "bpr/application/review_submission_application_host.hpp"\n'
        # Both testing overloads, each named by its typed third argument: a
        # braced `{}` there is ambiguous between the request and the staged plan.
        factory_calls = (
            'auto fixture() { return bpr::application::make_review_submission_testing_grant('
            '{}, {}, bpr::application::review_submission_request{}); }\n'
            'auto staged() { return bpr::application::make_review_submission_testing_grant('
            '{}, {}, bpr::application::staged_review_plan{}); }\n')
        private_header = (REPOSITORY_ROOT / "src/application/src/review_submission_execution_authority.hpp").as_posix()
        with contained_temporary_directory() as temporary_directory:
            root = Path(temporary_directory)
            compiled = compile_snippets(root, {
                "whole-review-baseline": header +
                    '#include "bpr/application/review_mutation_application_host.hpp"\n'
                    '#include <type_traits>\n'
                    'static_assert(!std::is_convertible_v<bpr::application::review_mutation_execution_grant, '
                    'bpr::application::review_submission_execution_grant>);\n'
                    'int main() { return 0; }\n',
                "whole-review-test-declaration": '#define BPR_APPLICATION_TESTING 1\n' + header + factory_calls,
                "whole-review-forbidden-test-factory": header + factory_calls,
                "whole-review-forbidden-construction": f'#include "{private_header}"\n' +
                    'auto fixture() { return new bpr::application::review_submission_execution_authority{'
                    '{}, {}, {}, std::chrono::steady_clock::time_point{}}; }\n',
            })
            baseline = compiled["whole-review-baseline"]
            self.assertEqual(baseline.returncode, 0, baseline.stdout + baseline.stderr)
            testing = compiled["whole-review-test-declaration"]
            self.assertEqual(testing.returncode, 0, testing.stdout + testing.stderr)
            forbidden_factory = compiled["whole-review-forbidden-test-factory"]
            self.assert_language_sealed(forbidden_factory, "make_review_submission_testing_grant", UNDECLARED)
            construction = compiled["whole-review-forbidden-construction"]
            self.assert_language_sealed(construction, "review_submission_execution_authority", ACCESS_CONTROLLED)

    def test_build_edges_keep_compiles_and_drop_only_regeneration(self) -> None:
        """A fixture named by a compile edge must still be found.

        Only the regeneration statements are dropped; a compile, link or
        custom command that names a file is an edge ([[BPR-1228]]).
        """
        graph = (
            "rule CXX_COMPILER\n"
            "build src/a.o: CXX_COMPILER /s/src/app/src/github_application.cpp || x $\n"
            "    y\n"
            "  FLAGS = -O2\n"
            "build src/f.o: CXX_COMPILER /s/src/app/src/github_public_path_fixture.cpp\n"
            "build lib.a: LINK src/a.o\n"
            "build build.ninja: RERUN_CMAKE | /s/src/app/src/github_public_path_fixture.cpp $\n"
            "    /s/CMakeLists.txt\n"
            "build /s/src/app/src/github_public_path_fixture.cpp /s/CMakeLists.txt: phony\n"
            "build all: phony lib.a\n"
        )
        edges = ninja_build_edges(graph)
        self.assertEqual(
            [edge.split(":", 1)[0] for edge in edges],
            ["build src/a.o", "build src/f.o", "build lib.a", "build all"],
        )
        self.assertIn("y", edges[0])
        self.assertTrue(
            any("github_public_path_fixture.cpp" in edge for edge in edges)
        )
        regeneration_only = "\n".join(
            line for line in graph.splitlines() if "src/f.o" not in line
        )
        self.assertFalse(
            [
                edge
                for edge in ninja_build_edges(regeneration_only)
                if "github_public_path_fixture.cpp" in edge
            ]
        )

    def test_language_seal_assertion_rejects_what_does_not_prove_a_seal(
        self,
    ) -> None:
        """The seal assertion must fail on both ways of not proving a seal.

        A snippet that compiles means the seal is gone, and a snippet that
        fails over a typo proves nothing about the entity it names. Both must
        make `assert_language_sealed` fail, or a removed seal could keep the
        contract green.
        """
        sealed = "review_mutation_execution_authority"
        header = '#include "bpr/application/review_mutation_application_host.hpp"\n'
        with contained_temporary_directory() as temporary_directory:
            temporary_root = Path(temporary_directory)

            compiled = compile_snippets(
                temporary_root,
                {
                    "seal-control-compiles": header + "int main() { return 0; }\n",
                    "seal-control-typo": header + "int main() { retrun 0; }\n",
                    "seal-control-unrelated": header
                    + "namespace bpr::application {\n"
                    + "auto unrelated() -> review_mutation_execution_grant;\n"
                    + "}\n"
                    + "int main() { retrun 0; }\n",
                },
            )
            compiles = compiled["seal-control-compiles"]
            self.assertEqual(
                compiles.returncode,
                0,
                compiles.stdout + compiles.stderr,
            )
            with self.assertRaises(AssertionError):
                self.assert_language_sealed(compiles, sealed, UNCONSTRUCTIBLE)

            typo = compiled["seal-control-typo"]
            self.assertNotEqual(
                typo.returncode,
                0,
                typo.stdout + typo.stderr,
            )
            with self.assertRaises(AssertionError):
                self.assert_language_sealed(typo, sealed, UNCONSTRUCTIBLE)

            # The reason must be checked against the diagnostic that names the
            # entity, not against the output as a whole.
            unrelated = compiled["seal-control-unrelated"]
            self.assertNotEqual(
                unrelated.returncode,
                0,
                unrelated.stdout + unrelated.stderr,
            )
            with self.assertRaises(AssertionError):
                self.assert_language_sealed(unrelated, sealed, UNCONSTRUCTIBLE)

    def assert_release_self_test(
        self,
        executable: Path,
        runtime_environment: dict[str, str],
        expected_vault_selection: str,
        expected_cards: int,
        *extra_arguments: str,
    ) -> None:
        completed = subprocess.run(
            [str(executable), "--self-test", *extra_arguments],
            check=False,
            capture_output=True,
            text=True,
            timeout=30,
            env=runtime_environment,
        )
        self.assertEqual(
            completed.returncode,
            0,
            completed.stdout + completed.stderr,
        )
        self.assertIn("AUTOMATED_PROFILE_PRIVATE_OK", completed.stdout)
        # [[BPR-0982]], [[BPR-1791]]. The shipped graph of a CLI platform
        # offers the Use GitHub CLI entry and precomposes no CLI row;
        # elsewhere the entry is absent.
        cli_marker = (
            "CLI_ENTRY_OFFERED_OK"
            if cli_platform()
            else "CLI_ENTRY_ABSENT_OK"
        )
        self.assertRegex(
            completed.stdout,
            (
                r"PUBLIC_PATH_OK[\r\n]+"
                r"NATIVE_PLATFORM_VAULT_SELECTED:"
                + expected_vault_selection
                + rf"[\r\n]+{cli_marker}"
                + rf"[\r\n]+CLI_ENTRY_CARDS:{expected_cards}"
            ),
        )
        self.assertNotIn("GITHUB_FIXTURE", completed.stdout)

    def test_concrete_github_selection_is_owned_by_composition(self) -> None:
        composition_source = read_composition_source()
        required_selection = (
            "make_github_provider(",
            "native_github_wire_transport_factory",
            "make_live_review_mutation_provider(",
            "make_platform_vault(",
        )
        for selection in required_selection:
            with self.subTest(selection=selection):
                self.assertIn(selection, composition_source)
        # [[BPR-0983]]. 65dd7dd4 moved the platform vault selection into its
        # own file in the composition root. The composition asks it for the
        # vault above, it names every platform's vault, and nothing outside
        # it and the adapter that defines them names one.
        vault_path = "src/app/src/platform_credential_vault.cpp"
        vault_source = strip_cxx_comments(read(vault_path))
        platform_vaults = (
            "make_macos_keychain_vault(",
            "make_windows_credential_manager_vault(",
            "make_linux_secret_service_vault(",
        )
        for selection in platform_vaults:
            with self.subTest(platform_vault=selection):
                self.assertIn(selection, vault_source)
        naming = sorted(
            path.relative_to(REPOSITORY_ROOT).as_posix()
            for path in source_files("src")
            if not path.relative_to(REPOSITORY_ROOT)
            .as_posix()
            .startswith("src/adapters/github/")
            and any(
                selection in strip_cxx_comments(path.read_text(encoding="utf-8"))
                for selection in platform_vaults
            )
        )
        self.assertEqual(naming, [vault_path])
        self.assertRegex(composition_source, r"worker_executor\s+ProviderEffects;")
        self.assertRegex(composition_source, r"worker_executor\s+VaultEffects;")
        self.assertIn("make_github_cli_process_runner", composition_source)
        self.assertEqual(cli_consent_gate_findings(composition_source), [])
        # [[BPR-1791]]. The gates ask one switch, defined for exactly the
        # three platforms the owner enabled.
        runtime_header = strip_cxx_comments(read("src/app/src/github_cli_runtime.hpp"))
        self.assertEqual(len(CLI_PLATFORM_DEFINITION.findall(runtime_header)), 1)
        self.assertIn('#include "github_cli_runtime.hpp"', composition_source)
        read_gate = CLI_READ_CONSENT_GATE.search(strip_cxx_comments(composition_source))
        self.assertIsNotNone(read_gate)
        hostile_consent_sources = {
            "read-consent-compiled-out-of-tests-enabled-graphs": composition_source.replace(
                "#if defined(BPR_GITHUB_CLI_PLATFORM)\n\t\t\t\t\t\t// RFC-BPR-0032 amendment r1",
                "#if defined(BPR_GITHUB_CLI_PLATFORM) && !defined(BPR_BUILD_TESTING)\n\t\t\t\t\t\t// RFC-BPR-0032 amendment r1",
                1,
            ),
            "strict-capability-admission-disabled": composition_source.replace(
                "if (!lease || !lease->strict_cli()) {", "if (false) {", 1,
            ),
            "exact-actor-admission-removed": composition_source.replace(
                "session.Viewer.Account != aActor.Account", "false", 1,
            ),
            "cli-publication-warning-restored": composition_source + '\nconst auto warningTitle = "Confirm GitHub CLI publication";\n',
            # A suite run whose CLI offer stays open can spend somebody's gh sign-in.
            "offer-open-inside-the-boundary": composition_source.replace(
                "return !aInsideAutomatedTestBoundary;", "return true;", 1
            ),
            "boundary-answer-dropped": composition_source.replace(
                "cli_read_offered(InsideAutomatedTestBoundary);",
                "cli_read_offered(false);",
                1,
            ),
            # [[BPR-0982]]. Discovered accounts must come only with a fixture.
            "discovery-accounts-without-a-fixture": composition_source.replace(
                "GithubCliDiscoveryAccounts = aFixture.has_value()",
                "GithubCliDiscoveryAccounts = true",
                1,
            ),
            "read-consent-gate-removed": composition_source.replace(
                "Profile->cli_read_offered_here() && !Profile->CliConsent.contains(aValue.Profile)",
                "false && !Profile->CliConsent.contains(aValue.Profile)",
                1,
            ),
            # The setup's Connect must still be the consent, and the only one.
            "consent-recorded-for-the-reviewer": composition_source.replace(
                "Profile->CliConsent.insert(aProfile);\n\t\tWindow->connect_github_profile(aProfile);",
                "Window->connect_github_profile(aProfile);",
                1,
            ),
            "modal-question-restored": composition_source + "\nconst auto consent = qt::ask_github_cli_read_consent(nullptr);\n",
        }
        for name, hostile_source in hostile_consent_sources.items():
            with self.subTest(hostile_consent=name):
                self.assertNotEqual(hostile_source, composition_source)
                self.assertNotEqual(cli_consent_gate_findings(hostile_source), [])

        provider_source = read(
            "src/adapters/github/src/live_review_mutation_provider.cpp"
        )
        factory = re.search(
            r"auto make_live_review_mutation_provider\((?P<body>.*?)\n\t}\n",
            provider_source,
            re.DOTALL,
        )
        self.assertIsNotNone(factory, "live provider factory definition is required")
        factory_body = factory.group("body") if factory is not None else ""
        self.assertIn("detail::admit_review_mutation_provider(", factory_body)
        self.assertNotIn("dynamic_pointer_cast", factory_body)

    def test_the_automated_test_boundary_has_one_reader(self) -> None:
        sources = {
            path.relative_to(REPOSITORY_ROOT).as_posix(): path.read_text(
                encoding="utf-8"
            )
            for path in source_files("src")
        }
        self.assertEqual(automated_test_boundary_reader_findings(sources), [])
        composition = sources[AUTOMATED_TEST_BOUNDARY_READER_PATH]
        reader = AUTOMATED_TEST_BOUNDARY_READER.search(composition)
        self.assertIsNotNone(reader)
        reader_text = reader.group(0) if reader is not None else ""
        profile_answer = AUTOMATED_TEST_BOUNDARY_PROFILE_ANSWER.search(
            "\n".join(sources[path] for path in composition_root_paths())
        )
        self.assertIsNotNone(profile_answer)
        profile_answer_text = (
            profile_answer.group(0) if profile_answer is not None else ""
        )
        profile_answer_path = next(
            path for path in composition_root_paths() if profile_answer_text in sources[path]
        )
        # [[BPR-0983]]. The updater and the update lifetime ask the reader.
        for asker in (
            "src/app/src/release_update_desktop.cpp",
            "src/app/src/profile_desktop.cpp",
        ):
            with self.subTest(asks_the_one_reader=asker):
                self.assertIn(
                    "inside_automated_test_boundary()",
                    strip_cxx_comments(sources[asker]),
                )
        read_everywhere = reader_text.replace(
            "return false;",
            "return !qEnvironmentVariableIsEmpty("
            + AUTOMATED_TEST_BOUNDARY_LITERAL
            + ");",
            1,
        )
        hostile_sources = {
            # The pre-BPR-0802 shape: main reads it and passes it in, so an
            # in-process composition root never hears the answer.
            "second-reader-in-main": {
                **sources,
                "src/app/main.cpp": sources["src/app/main.cpp"]
                + "\nconst auto inside = !qEnvironmentVariableIsEmpty("
                + AUTOMATED_TEST_BOUNDARY_LITERAL
                + ");\n",
            },
            # The pre-BPR-0983 shape: the updater reads it for itself.
            "updater-reads-it-for-itself": {
                **sources,
                "src/app/src/release_update_desktop.cpp": sources[
                    "src/app/src/release_update_desktop.cpp"
                ].replace(
                    "inside_automated_test_boundary()",
                    "qEnvironmentVariableIsSet("
                    + AUTOMATED_TEST_BOUNDARY_LITERAL
                    + ")",
                    1,
                ),
            },
            "reader-removed": {
                **sources,
                AUTOMATED_TEST_BOUNDARY_READER_PATH: composition.replace(
                    reader_text,
                    "auto inside_automated_test_boundary() -> bool { return false; }",
                    1,
                ),
            },
            "reader-left-only-in-a-comment": {
                **sources,
                AUTOMATED_TEST_BOUNDARY_READER_PATH: composition.replace(
                    reader_text,
                    "auto inside_automated_test_boundary() -> bool { return false; } /* "
                    + reader_text
                    + " */",
                    1,
                ),
            },
            # A shipped build would carry the name and answer to it.
            "reader-in-every-graph": {
                **sources,
                AUTOMATED_TEST_BOUNDARY_READER_PATH: composition.replace(
                    reader_text, read_everywhere, 1
                ),
            },
            "profile-ignores-the-reader": {
                **sources,
                profile_answer_path: sources[profile_answer_path].replace(
                    profile_answer_text,
                    "InsideAutomatedTestBoundary = aFixture.has_value();",
                    1,
                ),
            },
        }
        for name, hostile in hostile_sources.items():
            with self.subTest(hostile_reader=name):
                self.assertNotEqual(hostile, sources)
                self.assertNotEqual(
                    automated_test_boundary_reader_findings(hostile), []
                )

    def test_async_mutation_host_inventory_rejects_every_direct_bypass(self) -> None:
        source = read("src/app/src/github_application.cpp")
        insertion_point = "\n\tvoid github_application::implementation::compose_review_mutation("
        self.assertEqual(source.count(insertion_point), 1)
        concrete_helper = (
            "\n#if !defined(BPR_BUILD_TESTING)\n"
            "\t\tvoid hostile_live_provider_use_for_contract()\n"
            "\t\t{\n"
            "\t\t\tstatic_cast<void>(\n"
            "\t\t\t\tLiveReviewMutationProvider->observe_target());\n"
            "\t\t}\n"
            "#endif\n"
        )
        provider_success = (
            "\t\tif (provider.has_value()) {\n"
            "\t\t\tInlineReviewBinding = *selection;\n"
            "\t\t\tauto erased         = "
            "std::unique_ptr<application::review_mutation_port>{"
        )
        self.assertEqual(source.count(provider_success), 1)
        hostile_helpers = {
            "concrete-provider": concrete_helper,
            "generic-port": (
                "\n\t\tvoid hostile_generic_port_for_contract(\n"
                "\t\t\tapplication::review_mutation_port& mutation)\n"
                "\t\t{\n"
                "\t\t\tstatic_cast<void>(mutation.submit({ }));\n"
                "\t\t}\n"
            ),
            "coordinator": (
                "\n\t\tapplication::review_mutation_coordinator*\n"
                "\t\t\tHostileCoordinatorForContract = nullptr;\n"
            ),
            "inferred-provider": (
                "\n\t\ttemplate <typename Mutation>\n"
                "\t\tvoid hostile_inferred_provider_for_contract(Mutation& mutation)\n"
                "\t\t{\n"
                "\t\t\tstatic_cast<void>(mutation.observe_target());\n"
                "\t\t}\n"
            ),
            "second-factory": (
                "\n\t\tvoid hostile_second_factory_for_contract()\n"
                "\t\t{\n"
                "\t\t\tstatic_cast<void>(make_live_review_mutation_provider(\n"
                "\t\t\t\t/* hostile inventory candidate */));\n"
                "\t\t}\n"
            ),
            "pointer-to-member": (
                "\n\t\tauto HostileSubmitMemberForContract\n"
                "\t\t\t= &application::review_mutation_port::submit;\n"
            ),
        }
        hostile_sources = {
            name: source.replace(insertion_point, helper + insertion_point, 1)
            for name, helper in hostile_helpers.items()
        }
        hostile_sources["existing-provider-indirection"] = source.replace(
            provider_success,
            "\t\tif (provider.has_value()) {\n"
            "\t\t\tstatic_cast<void>((*provider)->observe_target());\n"
            "\t\t\tauto erased = "
            "std::unique_ptr<application::review_mutation_port>{",
            1,
        )
        contract = (
            REPOSITORY_ROOT
            / "tests/end_to_end/application_review_round_trip_composition_contract.cmake"
        )

        with contained_temporary_directory() as temporary_directory:
            temporary_root = Path(temporary_directory)
            baseline_path = temporary_root / "baseline-github-application.cpp"
            baseline_path.write_text(source, encoding="utf-8")
            # The inventory reads a root's split composition files beside it.
            shutil.copytree(
                REPOSITORY_ROOT / COMPOSITION_ROOT_DIRECTORY,
                temporary_root / Path(COMPOSITION_ROOT_DIRECTORY).name,
            )

            def verify(
                candidate: Path,
                app_source_root: Path = REPOSITORY_ROOT / "src/app",
            ) -> subprocess.CompletedProcess[str]:
                return subprocess.run(
                    [
                        ARGUMENTS.cmake,
                        f"-DBPR_PROVIDER_INVENTORY_SOURCE_FILE={candidate}",
                        f"-DBPR_APP_SOURCE_ROOT={app_source_root}",
                        "-P",
                        str(contract),
                    ],
                    check=False,
                    capture_output=True,
                    text=True,
                    timeout=SIDE_BY_SIDE_CHILD_TIMEOUT_SECONDS,
                )

            app_tree_attacks = {
                "second-app-generic-port": (
                    "src/foundation_application.cpp",
                    "append",
                    (
                        "\nvoid hostile_second_app_tu_generic_port(\n"
                        "    bpr::application::review_mutation_port& mutation)\n"
                        "{\n"
                        "    static_cast<void>(mutation.submit({}));\n"
                        "}\n"
                    ),
                ),
                "foundation-spaced-member": (
                    "src/foundation_application.cpp",
                    "append",
                    (
                        "\ntemplate <typename Mutation>\n"
                        "constexpr auto HostileSpacedSubmitMember\n"
                        "    = &Mutation:: submit;\n"
                    ),
                ),
                "worker-commented-member": (
                    "src/worker_executor.cpp",
                    "append",
                    (
                        "\ntemplate <typename Mutation>\n"
                        "constexpr auto HostileCommentedSubmitMember\n"
                        "    = &Mutation:: /* literal-evasion */ submit;\n"
                    ),
                ),
                "worker-include-fragment": (
                    "src/worker_executor.cpp",
                    "prepend",
                    (
                        '#include "bpr/application/review_mutation_'
                        "\\\n"
                        'port.hpp"\n'
                    ),
                ),
            }
            self.assertNotIn(
                "::submit",
                app_tree_attacks["foundation-spaced-member"][2],
            )
            self.assertNotIn(
                "::submit",
                app_tree_attacks["worker-commented-member"][2],
            )
            self.assertNotIn(
                "review_mutation_port",
                app_tree_attacks["worker-include-fragment"][2],
            )

            hostile_paths: dict[str, Path] = {}
            for name, hostile_source in hostile_sources.items():
                hostile_path = temporary_root / f"{name}.cpp"
                hostile_path.write_text(hostile_source, encoding="utf-8")
                hostile_paths[name] = hostile_path
            hostile_app_roots: dict[str, Path] = {}
            for name, (
                relative_path,
                placement,
                fragment,
            ) in app_tree_attacks.items():
                hostile_app_root = temporary_root / name
                shutil.copytree(REPOSITORY_ROOT / "src/app", hostile_app_root)
                hostile_app_source = hostile_app_root / relative_path
                original = hostile_app_source.read_text(encoding="utf-8")
                hostile_app_source.write_text(
                    fragment + original
                    if placement == "prepend"
                    else original + fragment,
                    encoding="utf-8",
                )
                hostile_app_roots[name] = hostile_app_root

            # Each verification is its own `cmake -P` over files nothing else
            # writes, so they run side by side like the snippet compiles
            # (BPR-2583). Every result is in before the first assertion, so no
            # run outlives the temporary root.
            with concurrent.futures.ThreadPoolExecutor(
                max_workers=SNIPPET_COMPILE_JOBS
            ) as pool:
                pending_baseline = pool.submit(verify, baseline_path)
                pending_hostile = {
                    name: pool.submit(verify, path)
                    for name, path in hostile_paths.items()
                }
                pending_hostile_app = {
                    name: pool.submit(verify, baseline_path, root)
                    for name, root in hostile_app_roots.items()
                }
                baseline = pending_baseline.result()
                hostile_results = {
                    name: future.result()
                    for name, future in pending_hostile.items()
                }
                hostile_app_results = {
                    name: future.result()
                    for name, future in pending_hostile_app.items()
                }

            self.assertEqual(
                baseline.returncode,
                0,
                baseline.stdout + baseline.stderr,
            )
            self.assertIn(
                "ASYNC_MUTATION_HOST_INVENTORY_OK",
                baseline.stdout + baseline.stderr,
            )

            for name, hostile in hostile_results.items():
                with self.subTest(hostile=name):
                    self.assertNotEqual(
                        hostile.returncode,
                        0,
                        hostile.stdout + hostile.stderr,
                    )
                    self.assertRegex(
                        hostile.stdout + hostile.stderr,
                        r"(full LF-normalized|concrete provider bypasses|literal inventory)",
                    )

            for name, hostile_app in hostile_app_results.items():
                with self.subTest(hostile=name):
                    self.assertNotEqual(
                        hostile_app.returncode,
                        0,
                        hostile_app.stdout + hostile_app.stderr,
                    )
                    self.assertIn(
                        "production application source content digest drifted",
                        hostile_app.stdout + hostile_app.stderr,
                    )

        composition_cmake = read("src/app/CMakeLists.txt")
        target = re.search(
            r"add_library\s*\(\s*better_pull_review_composition"
            r"\s+STATIC(?P<body>.*?)\)",
            composition_cmake,
            re.DOTALL,
        )
        self.assertIsNotNone(target, "production composition target is required")
        target_body = target.group("body") if target is not None else ""
        self.assertIn("src/github_application.cpp", target_body)
        self.assertIn("src/worker_executor.cpp", target_body)
        self.assertNotIn("src/github_public_path_fixture.cpp", target_body)

        # CMake accumulates dependencies across calls (including the fixture's
        # separate private Glaze link); inspecting only the first loses the
        # production dependency declaration.
        links = re.findall(
            r"target_link_libraries\s*\(\s*"
            r"better_pull_review_composition\b(?P<body>.*?)\)",
            composition_cmake,
            re.DOTALL,
        )
        self.assertTrue(links, "composition dependencies are required")
        link_body = "\n".join(links)
        for dependency in (
            "BetterPullReview::Application",
            "BetterPullReview::AdapterGitHub",
            "BetterPullReview::AdapterQt",
            "Threads::Threads",
        ):
            with self.subTest(dependency=dependency):
                self.assertIn(dependency, link_body)

        violations: list[str] = []
        for relative_root in (
            "src/core",
            "src/application",
            "src/adapters/qt",
            "src/adapters/git",
            "src/adapters/sqlite",
            # `agent` replaced `ai`, and `syntax` was never listed. Both are
            # adapters that must not select a concrete provider themselves.
            # `src/adapters/github` and `src/app` stay absent deliberately:
            # the first is where the concrete provider legitimately lives and
            # the second is the composition root.
            "src/adapters/agent",
            "src/adapters/syntax",
        ):
            for path in source_files(relative_root):
                contents = path.read_text(encoding="utf-8")
                for pattern in CONCRETE_SELECTION_PATTERNS:
                    if pattern.search(contents):
                        violations.append(
                            f"{path.relative_to(REPOSITORY_ROOT)}:"
                            f"{pattern.pattern}"
                        )
        self.assertEqual(
            violations,
            [],
            "concrete provider, vault, transport, and worker selection "
            "belongs only to the composition root",
        )

    def test_tests_off_release_graph_omits_public_path_fixture(self) -> None:
        public_header = read("src/app/include/bpr/app/github_application.hpp")
        # [[BPR-0821]]. The header's layout must not depend on the
        # tests-enabled define; prose that names the define is not a use.
        self.assertNotIn("BPR_BUILD_TESTING", strip_cxx_comments(public_header))
        self.assertIn(
            "BPR_BUILD_TESTING",
            strip_cxx_comments(public_header + "\n#if defined(BPR_BUILD_TESTING)\n#endif\n"),
        )
        self.assertIn(
            "BPR_BUILD_TESTING",
            strip_cxx_comments(public_header + '\nconstexpr auto Name = "BPR_BUILD_TESTING";\n'),
        )

        # CTest owns a persistent build below its binary tree. Reconfigure and
        # rebuild it every time: only compiler outputs are reused, never a test
        # verdict or an unchecked prebuilt executable. Standalone callers keep
        # the disposable default.
        root = (nullcontext(ARGUMENTS.release_build_dir)
                if ARGUMENTS.release_build_dir else contained_temporary_directory())
        with root as temporary_directory:
            build_directory = Path(temporary_directory) / "release"
            command = [
                ARGUMENTS.cmake,
                "-S",
                str(REPOSITORY_ROOT),
                "-B",
                str(build_directory),
                "-G",
                "Ninja",
                "-DBPR_BUILD_QT=ON",
                "-DBUILD_TESTING=OFF",
                "-DCMAKE_BUILD_TYPE=Release",
                "-DCMAKE_EXPORT_COMPILE_COMMANDS=ON",
                f"-DCMAKE_CXX_COMPILER={ARGUMENTS.cxx}",
            ]
            if ARGUMENTS.qt_root:
                command.append(f"-DQt6_ROOT={ARGUMENTS.qt_root}")
            if ARGUMENTS.qt_dir:
                command.append(f"-DQt6_DIR={ARGUMENTS.qt_dir}")
            if ARGUMENTS.cpm_source_cache:
                command.append(
                    f"-DCPM_SOURCE_CACHE={ARGUMENTS.cpm_source_cache}"
                )

            configured = subprocess.run(
                command,
                check=False,
                capture_output=True,
                text=True,
            )
            self.assertEqual(
                configured.returncode,
                0,
                configured.stdout + configured.stderr,
            )

            cache = read_from(build_directory / "CMakeCache.txt")
            self.assertRegex(cache, r"(?m)^BUILD_TESTING:BOOL=OFF$")
            self.assertRegex(cache, r"(?m)^CMAKE_BUILD_TYPE:STRING=Release$")
            dependency_audit = read_from(
                build_directory / "_bpr/product-dependency-audit.cmake"
            )
            self.assertNotIn("Python3|", dependency_audit)
            self.assertNotIn("Git|", dependency_audit)
            compilation = json.loads(
                read_from(build_directory / "compile_commands.json")
            )
            compiled_files = {
                Path(entry["file"]).resolve() for entry in compilation
            }
            self.assertIn(
                (REPOSITORY_ROOT / "src/app/src/github_application.cpp")
                .resolve(),
                compiled_files,
            )
            self.assertIn(
                (REPOSITORY_ROOT / "src/app/src/worker_executor.cpp").resolve(),
                compiled_files,
            )
            self.assertNotIn(
                (
                    REPOSITORY_ROOT
                    / "src/app/src/github_public_path_fixture.cpp"
                ).resolve(),
                compiled_files,
            )

            compile_invocations = "\n".join(
                entry.get("command", "")
                or " ".join(entry.get("arguments", []))
                for entry in compilation
            )
            self.assertNotIn("BPR_BUILD_TESTING", compile_invocations)
            self.assertNotIn("BPR_NATIVE_HTTPS_TESTING", compile_invocations)

            build_edges = ninja_build_edges(
                read_from(build_directory / "build.ninja")
            )
            self.assertTrue(
                any("github_application.cpp" in edge for edge in build_edges)
            )
            self.assertFalse(
                [
                    edge
                    for edge in build_edges
                    if "github_public_path_fixture.cpp" in edge
                ]
            )

            build_jobs = composition_build_jobs()
            print(f"COMPOSITION_BUILD_JOBS: {build_jobs}", flush=True)
            built = subprocess.run(
                [
                    ARGUMENTS.cmake,
                    "--build",
                    str(build_directory),
                    "--config",
                    "Release",
                    "--target",
                    "app_better_pull_review",
                    "--parallel",
                    str(build_jobs),
                ],
                check=False,
                capture_output=True,
                text=True,
            )
            self.assertEqual(
                built.returncode,
                0,
                built.stdout + built.stderr,
            )

            executable = find_better_pull_review_executable(build_directory)
            composed_hosts = subprocess.run(
                [
                    sys.executable,
                    str(REPOSITORY_ROOT / "scripts/verify_composed_hosts.py"),
                    "--profile",
                    "production",
                    str(executable),
                ],
                check=False,
                capture_output=True,
                text=True,
            )
            self.assertEqual(
                composed_hosts.returncode,
                0,
                composed_hosts.stdout + composed_hosts.stderr,
            )
            self.assertIn(
                "COMPOSED_HOSTS_OK: profile=production",
                composed_hosts.stdout,
            )
            binary = executable.read_bytes()
            forbidden_bytes = list(RELEASE_BINARY_FORBIDDEN_BYTES)
            forbidden_bytes.extend(
                (
                    str(
                        REPOSITORY_ROOT
                        / "tests/fixtures/github/contracts/v1"
                    ).encode(),
                    str(
                        REPOSITORY_ROOT
                        / "tests/fixtures/github/capabilities/v1"
                    ).encode(),
                )
            )
            for forbidden in forbidden_bytes:
                with self.subTest(forbidden=forbidden.decode(errors="replace")):
                    self.assertNotIn(forbidden, binary)
            # The production composition audit above checks all four exact
            # demangled CLI anchors on supported platforms, and forbids them
            # elsewhere. Raw function-name bytes are not a portable second
            # proof: Windows keeps those symbols in the linked image's map.

            runtime_environment = os.environ.copy()
            runtime_environment["QT_QPA_PLATFORM"] = "offscreen"
            expected_selection = (
                "true"
                if (
                    sys.platform == "darwin"
                    or sys.platform.startswith("linux")
                    or sys.platform == "win32"
                )
                else "false"
            )
            self.assert_release_self_test(
                executable,
                runtime_environment,
                expected_selection,
                1,
            )
            self.assert_release_self_test(
                executable,
                runtime_environment,
                expected_selection,
                2,
                "--ghes-host",
                "ghe.example.invalid",
            )

            failed_render = subprocess.run(
                [
                    str(executable),
                    "--render-evidence",
                    str(build_directory),
                ],
                check=False,
                capture_output=True,
                text=True,
                timeout=30,
                env=runtime_environment,
            )
            self.assertNotEqual(failed_render.returncode, 0)
            self.assertIn("AUTOMATED_PROFILE_PRIVATE_OK", failed_render.stdout)
            self.assertIn("PUBLIC_PATH_STAGE:3", failed_render.stdout)
            self.assertIn("RENDER_FAILED", failed_render.stdout)
            self.assertNotIn(
                "NATIVE_APPEARANCE_",
                failed_render.stdout,
            )


def read_from(path: Path) -> str:
    return path.read_text(encoding="utf-8")


# The names the application can be built under. The macOS Qt bundle carries the
# shipped product name (BPR-0328); every other configuration keeps the target's
# own lowercase name. A finder that knew only the latter reported a successful
# tests-disabled Release build as producing no executable at all.
EXECUTABLE_NAMES = (
    "better_pull_review",
    "better_pull_review.exe",
    "BetterPullReview",
    "BetterPullReview.exe",
)


def find_better_pull_review_executable(build_directory: Path) -> Path:
    application_directory = build_directory / "src/app"
    for name in EXECUTABLE_NAMES:
        candidate = application_directory / name
        if candidate.is_file():
            return candidate

    candidates = sorted(
        path
        for path in build_directory.rglob("*")
        if path.is_file() and path.name in set(EXECUTABLE_NAMES)
    )
    if len(candidates) != 1:
        rendered = ", ".join(str(path) for path in candidates) or "none"
        raise AssertionError(
            "expected exactly one built BetterPullReview executable; "
            f"found {rendered}"
        )
    return candidates[0]


if __name__ == "__main__":
    # A failed source tripwire must not start the later cold production build.
    # Successful candidates still execute every selected method ([[BPR-1670]]).
    program = unittest.main(
        argv=[sys.argv[0], *UNITTEST_ARGUMENTS], failfast=True, exit=False
    )
    not_run = program.test.countTestCases() - program.result.testsRun
    if not_run:
        print(f"COMPOSITION_FAILED_CANDIDATE_NOT_RUN: {not_run}", file=sys.stderr)
    sys.exit(not program.result.wasSuccessful())
