"""The architecture gate (``architecture_boundaries``).

Ported rule by rule from ``cmake/VerifyArchitectureBoundaries.cmake`` under
RFC-BPR-0135's faithful-port milestone; until then it holds no rules and the
entry point refuses to run it as the gate.
"""

from cpp_architecture_rules.engine import RuleSet

SCAN_ROOTS = ("src", "cmake", "packaging", "tests/network_isolation")


def build() -> RuleSet:
    return RuleSet("architecture_boundaries", SCAN_ROOTS)
