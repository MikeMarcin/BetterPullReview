"""BetterPullReview's architecture boundary rules for the cpp-architecture-rules engine.

``GATES`` maps each gate name to its rule-set factory. ``UNPORTED`` names
every gate whose port from its CMake script is unfinished, with what is left;
the entry point refuses to run such a gate as the gate (RFC-BPR-0135).
"""

from .architecture import build as build_architecture
from .core import build as build_core

GATES = {
    "architecture": build_architecture,
    "core": build_core,
}

UNPORTED = {
    "architecture": "no rule of cmake/VerifyArchitectureBoundaries.cmake is ported yet",
    "core": "only core.link-targets of cmake/VerifyCoreBoundary.cmake is ported",
}
