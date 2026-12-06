"""The functional-core dependency gate (``core_dependency_boundary``).

Ported from ``cmake/VerifyCoreBoundary.cmake``; each rule's message is that
script's message, byte for byte.
"""

from cpp_architecture_rules import cmake_text
from cpp_architecture_rules.engine import RuleSet
from cpp_architecture_rules.rules import Procedure

SCAN_ROOTS = ("src/core",)
CORE_CMAKE = "src/core/CMakeLists.txt"
CORE_TARGET = "better_pull_review_core"

# Owner-approved core link targets; VerifyCoreBoundary.cmake records each
# approval beside its ``core_allowed_link_targets``.
CORE_ALLOWED_LINK_TARGETS = frozenset(
    {
        "glaze::glaze",
        "BetterPullReview::ZLib",
        "BetterPullReview::UTF8Proc",
        "BetterPullReview::Fmt",
        "BetterPullReview::Sha1dc",
        "BetterPullReview::HaclSha2",
        "BetterPullReview::RapidFuzz",
        "BetterPullReview::Dtl",
        "BetterPullReview::Xdiff",
        "BetterPullReview::RE2",
        "bcrypt",
    }
)
LINK_SCOPES = frozenset({"PUBLIC", "PRIVATE", "INTERFACE"})


def core_link_targets(context, rule):
    text = context.read_view(CORE_CMAKE, "raw") or ""
    for invocation in cmake_text.invocations(text, "target_link_libraries", CORE_TARGET):
        for item in invocation.arguments[1:]:
            if item in LINK_SCOPES or item in CORE_ALLOWED_LINK_TARGETS:
                continue
            yield (
                "Functional-core boundary violation in src/core/CMakeLists.txt: "
                f"{item} is not an owner-approved core library"
            )


def build() -> RuleSet:
    rules = RuleSet("core_dependency_boundary", SCAN_ROOTS)
    rules.add(Procedure(id="core.link-targets", function=core_link_targets, needs=(CORE_CMAKE,)))
    return rules
