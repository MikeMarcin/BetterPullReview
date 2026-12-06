"""The architecture gate (``architecture_boundaries``).

Ported rule by rule from the architecture gate's former CMake script under
RFC-BPR-0135's faithful-port milestone (Git history keeps it; line numbers in
the ``arch_*`` modules are that script's at ``79aa8a652``). Each ``arch_*`` module holds one
stretch of the script, in its order, and registers its rules as it is
imported; the rule set runs them in that order.
"""

from cpp_architecture_rules.engine import RuleSet

from . import (  # noqa: F401 - imported for their registrations, in script order
    arch_targets,
    arch_sources,
    arch_designated_live,
    arch_git_process,
    arch_github_process,
    arch_credentials,
    arch_environment,
    arch_final,
)
from .arch_common import REGISTRY

SCAN_ROOTS = ("src", "cmake", "packaging", "tests/network_isolation")


def build() -> RuleSet:
    rules = RuleSet("architecture_boundaries", SCAN_ROOTS)
    rules.extend(REGISTRY.rules)
    return rules
