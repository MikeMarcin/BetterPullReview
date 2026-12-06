#!/usr/bin/env python3
"""Run BetterPullReview's architecture boundary gates (RFC-BPR-0135).

    python3 scripts/verify_architecture_boundaries.py --root . --gate architecture|core

The engine is the AgentSkills skill ``cpp-architecture-rules``, deployed by
MASK under ``.agents/skills``; BetterPullReview's rules live in
``scripts/architecture_boundaries``. Exit 0 pass, 1 violations, 2 usage, a
missing engine or an incomplete check.

Until RFC-BPR-0135 switches the CTest rows, ``cmake/VerifyArchitectureBoundaries.cmake``
and ``cmake/VerifyCoreBoundary.cmake`` remain the gates. A gate whose port is
unfinished refuses to run (exit 2) unless ``--allow-partial-port`` is given,
so a partial table can never stand in for the gate.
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

REPOSITORY_ROOT = Path(__file__).resolve().parents[1]
ENGINE_SKILL = "cpp-architecture-rules"
ENGINE_SCRIPTS = REPOSITORY_ROOT / ".agents" / "skills" / ENGINE_SKILL / "scripts"
PARTIAL_PORT_FLAG = "--allow-partial-port"


def main(argv: list[str]) -> int:
    if not (ENGINE_SCRIPTS / "cpp_architecture_rules" / "__init__.py").is_file():
        sys.stderr.write(
            f"verify_architecture_boundaries.py: the {ENGINE_SKILL} skill is not deployed at "
            f".agents/skills/{ENGINE_SKILL} in {REPOSITORY_ROOT}; run `mask repair` there. "
            "The gate cannot run without it.\n"
        )
        return 2
    sys.path.insert(0, str(ENGINE_SCRIPTS))
    sys.path.insert(0, str(REPOSITORY_ROOT / "scripts"))
    from architecture_boundaries import GATES, UNPORTED
    from cpp_architecture_rules import cli

    allow_partial = PARTIAL_PORT_FLAG in argv
    arguments = [argument for argument in argv if argument != PARTIAL_PORT_FLAG]
    gate = _gate_argument(arguments)
    if gate in UNPORTED and not allow_partial and "--list-rules" not in arguments:
        sys.stderr.write(
            f"verify_architecture_boundaries.py: the {gate} gate is not fully ported "
            f"({UNPORTED[gate]}); its CMake script remains the gate. "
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
