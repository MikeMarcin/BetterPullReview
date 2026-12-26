"""Architecture gate, part 2: projections, the Qt adapter, the network
isolation sources and the effect owners (the former CMake gate,
lines 1108-2240)."""

from __future__ import annotations

from collections.abc import Iterator
from dataclasses import dataclass

from cpp_architecture_rules.rules import EffectOwner

from . import cmake_dialect
from .arch_common import (
    AGENT_PROCESS_RUNNER,
    AGENT_WINDOWS_PROCESS,
    AGENT_WINDOWS_SUPERVISOR,
    APP_DESIGNATED_LIVE_PROVENANCE,
    APP_DESIGNATED_LIVE_SUPERVISOR,
    APP_DESIGNATED_LIVE_SUPERVISOR_IDENTITY,
    APP_DESIGNATED_LIVE_SUPERVISOR_LAUNCH,
    AUTHOR_GIT_RUNNER,
    GIT_PROCESS_RUNNER,
    GITHUB_CLI_TRANSPORT,
    GITHUB_DESIGNATED_LIVE_OBSERVER,
    GITHUB_GH_AVATAR_HELPER,
    GITHUB_NATIVE_HTTPS,
    GITHUB_PROCESS_RUNNER,
    MACOS_KEYCHAIN,
    PROCESS_SUPPORT_HEADER,
    PROCESS_SUPPORT_SOURCE,
    REGISTRY,
    SOURCE_SUFFIXES,
    WINDOWS_CREDENTIAL_MANAGER,
    Gate,
    agent_cmake,
    app_cmake,
    core_cmake,
    count,
    git_cmake,
    github_cmake,
    missing_fragments,
    platform_cmake,
    rule,
    say,
)
from .arch_targets import CORE_APPLICATION_SUFFIXES, QT_SUFFIXES

QT_GITHUB_PROJECTION_FORBIDDEN_PATTERNS = (
    "QNetwork[A-Za-z0-9_]*",
    "QProcess[A-Za-z0-9_]*",
    "QJson[A-Za-z0-9_]*",
    "QUrl",
    "(^|[^A-Za-z0-9_:])((bpr::)?adapters::github)([^A-Za-z0-9_]|$)",
    "#[ \t]*include[ \t]*[<\"][^>\"]*adapters/github",
    "#[ \t]*include[ \t]*[<\"][^>\"]*(gh_cli_transport|github_(capability_probe|cli_process|host_profile|paged_read|provider|read_contract|wire_request_validation)|native_https_transport|macos_keychain|windows_credential_manager|linux_secret_service)\\.hpp[>\"]",
    "(^|[^A-Za-z0-9_])(validated_github_host_profile|github_host_profile_candidate|native_https_transport|gh_cli_transport|github_cli_process[A-Za-z0-9_]*|github_wire_[A-Za-z0-9_]*)([^A-Za-z0-9_]|$)",
    "(^|[^A-Za-z0-9_])github_(capability_probe|host_profile|paged_read|provider|read_contract)[A-Za-z0-9_]*([^A-Za-z0-9_]|$)",
    "(^|[^A-Za-z0-9_])github_(credential_[A-Za-z0-9_]*|provider_[A-Za-z0-9_]*|account_transport[A-Za-z0-9_]*|authentication_transport|capability_(cache|port|request|success|error|cancelled|completion|fact|probe)[A-Za-z0-9_]*)([^A-Za-z0-9_]|$)",
    "(^|[^A-Za-z0-9_])github_(profile|viewer|pull_request)_(request|success|error|cancelled|completion|port|submission|authentication)([^A-Za-z0-9_]|$)",
    "(^|[^A-Za-z0-9_])github_([A-Za-z0-9_]+_record|pull_request_snapshot|session_read_model|read_limits|profile_authority|read_shape|bootstrap_credential)([^A-Za-z0-9_]|$)",
    "(^|[^A-Za-z0-9_])(provider_(request|response|record|completion|transport|snapshot)|(credential|Credential)(Material|Bytes|Payload|Value|Vault|Token|Secret|Input|Store|Retrieve|Delete))([^A-Za-z0-9_]|$)",
    "https?://",
    "(api\\.github\\.com|/api/v3|/api/graphql)",
    "(^|[^A-Za-z0-9_])(URL|Url|URI|Uri|Endpoint|RestRoot|GraphqlRoot|RestRoute|GraphqlRoute)([^A-Za-z0-9_]|$)",
    "(^|[^A-Za-z0-9_])(Authorization|BearerToken|AccessToken|AuthToken|TokenBytes)([^A-Za-z0-9_]|$)",
    "Authorization[ \t]*:",
    "Bearer[ \t]+",
    "(^|[^A-Za-z0-9_])(GH_TOKEN|GITHUB_TOKEN|GH_ENTERPRISE_TOKEN|GITHUB_ENTERPRISE_TOKEN)([^A-Za-z0-9_]|$)",
)


def qt_files(g: Gate) -> list[str]:
    """``src/adapters/qt/*.{cc,cpp,cxx,h,hh,hpp,hxx,mm}``, recursively."""
    return g.cached("qt_files", lambda: g.glob(*(f"src/adapters/qt/*.{suffix}" for suffix in QT_SUFFIXES)))


def provider_free_projection_files(g: Gate) -> list[str]:
    return g.cached(
        "provider_free_projection_files",
        lambda: g.glob(
            *(f"src/core/*.{suffix}" for suffix in CORE_APPLICATION_SUFFIXES if suffix not in ("m", "mm")),
            *(f"src/adapters/qt/*.{suffix}" for suffix in QT_SUFFIXES),
        ),
    )


# Markdown's private document overrides the mandatory Qt signature to deny all
# resources. Only this exact inert implementation is stripped; every other
# URL-bearing use and effect pattern remains subject to the ordinary checks.
MARKDOWN_DOCUMENT = "src/adapters/qt/src/markdown_document.hpp"
MARKDOWN_DENIAL = (
    "auto loadResource\\(int, const QUrl&\\) -> QVariant override[ \t\r\n]*\\{[ \t\r\n]*"
    "return QByteArray\\{ \\};[ \t\r\n]*\\}"
)


def without_markdown_denial(g: Gate, path: str, contents: str) -> tuple[str, list[str]]:
    """``strip_markdown_resource_denial``: the text the projection rules read,
    and what the script said there. Each of its three loops called it, so a
    Markdown document without the denial is reported once by each of them."""
    if path != MARKDOWN_DOCUMENT:
        return contents, []
    said = [] if g.m(contents, MARKDOWN_DENIAL) else [say("Markdown document resource denial must remain unconditional")]
    return g.replace(contents, MARKDOWN_DENIAL, ""), said


@rule("arch.provider-free-projection")
def provider_free_projection(g: Gate) -> Iterator[str]:
    """A URL string is data, not network access: core may compute on it.
    Qt's URL-free projection contract is narrower."""
    qt = set(qt_files(g))
    for path in provider_free_projection_files(g):
        contents, said = without_markdown_denial(g, path, g.read(path))
        yield from said
        patterns = [
            "QUrl",
            "Authorization[ \t]*:",
            "Bearer[ \t]+",
            "bpr/application/github_(read_model|provider_port)",
            "(adapters/github|github_read_contract)",
            "node_id[^\r\n]*:",
        ]
        if path in qt:
            patterns.append("https?://")
        for pattern in patterns:
            if g.m(contents, pattern):
                yield say("Provider data crossed the core/Qt boundary in ", path + ": " + pattern)


@rule("arch.credential-free-projection")
def credential_free_projection(g: Gate) -> Iterator[str]:
    for path in provider_free_projection_files(g):
        if g.m(g.read(path), "github_credential_"):
            yield say("Credential-vault capability crossed the core/Qt boundary in ", path + ": github_credential_")


@rule("arch.qt-effect-boundary")
def qt_effect_boundary(g: Gate) -> Iterator[str]:
    for path in qt_files(g):
        contents, said = without_markdown_denial(g, path, g.read(path))
        yield from said
        for pattern in (
            "QNetwork",
            "QProcess",
            "QTcp",
            "QUdp",
            "QLocalServer",
            "QPluginLoader",
            "QLibrary",
            "QDesktopServices",
            "QUrl",
            "sqlite3",
            "bpr/adapters/(github|git|sqlite|ai)",
            "bpr/application/github_(read_model|provider_port)",
            "(REST|GraphQL|HTTP)[A-Za-z_]*(Response|Request)",
        ):
            if g.m(contents, pattern):
                yield say(f"Qt adapter effect-boundary violation in {path}: {pattern}")


@rule("arch.tooltip-placement")
def tooltip_placement(g: Gate) -> Iterator[str]:
    """[[BPR-1354]] Every tooltip sits next to its control, through the one
    anchored placement; QToolTip::showText puts it at the pointer."""
    for path in g.glob(
        "src/adapters/qt/*.cpp", "src/adapters/qt/*.hpp", "src/adapters/qt/*.mm",
        "src/app/*.cpp", "src/app/*.hpp", "src/app/*.mm",
    ):
        if g.m(g.read(path), "QToolTip::showText"):
            yield say(
                f"Tooltip placement violation in {path}: QToolTip::showText ",
                "places a tooltip at the pointer, away from its control; use ",
                "show_anchored_tooltip or anchor_tooltips (BPR-1354)",
            )


DESIGNATED_LIVE_TEST_NETWORK_RUNNER = "tests/network_isolation/designated_live_mutation_runner.cpp"
DESIGNATED_LIVE_TEST_ENDPOINT = "https://api.github.com/repos/MikeMarcin/BPR-Test/pulls/2"


@rule("arch.test-network-isolation")
def test_network_isolation(g: Gate) -> Iterator[str]:
    """The single test-only public identity reader is outside the product
    adapter graph; no other network isolation source acquires network
    authority, and it issues only its one unauthenticated hard-coded GET."""
    effect_files: list[str] = []
    for path in g.glob(*(f"tests/network_isolation/*.{suffix}" for suffix in ("cc", "cpp", "cxx", "h", "hpp", "hxx"))):
        if g.m(g.read(path), "(QNetwork[A-Za-z0-9_]*|#[ \t]*include[ \t]*[<\"]QtNetwork|https?://)"):
            effect_files.append(path)
    if not effect_files:
        return
    effect_list = sorted(dict.fromkeys(cmake_dialect.expand_list(";".join(effect_files), keep_empty=True)))
    joined = ";".join(effect_list)
    if joined != DESIGNATED_LIVE_TEST_NETWORK_RUNNER:
        yield say(
            "Test-only network effect ownership violation: ",
            joined + "; expected only ",
            DESIGNATED_LIVE_TEST_NETWORK_RUNNER,
        )
    contents = g.read(DESIGNATED_LIVE_TEST_NETWORK_RUNNER)
    for fragment in missing_fragments(
        contents,
        (
            DESIGNATED_LIVE_TEST_ENDPOINT,
            "QNetworkAccessManager",
            "QNetworkProxy::NoProxy",
            "QNetworkRequest::ManualRedirectPolicy",
            "manager.get(request)",
        ),
    ):
        yield say("Designated live test reader lacks required fixed surface: ", fragment)
    if count(g, contents, "[.]get[ \t\r\n]*[(]") != 1:
        yield say("Designated live test reader must contain exactly one GET call")
    if g.m(
        contents.replace(DESIGNATED_LIVE_TEST_ENDPOINT, ""),
        "(https?://|Authorization|QNetworkProxyFactory|systemProxyForQuery|QNetworkRequest::setUrl|QUrl::fromUserInput|[.](post|put|deleteResource|sendCustomRequest|head|connectToHost)[ \t\r\n]*[(]|QTcpSocket|QUdpSocket|QWebSocket|#[ \t]*include[ \t]*[<\"]curl/|CURL[A-Za-z0-9_]*|qEnvironmentVariable|QProcessEnvironment::systemEnvironment|(^|[^A-Za-z0-9_])(getenv|setenv|putenv)[ \t\r\n]*[(])",
    ):
        yield say(
            "Designated live test reader contains forbidden alternate network, credential, proxy, or environment authority"
        )


# The forked canary is not a general host: every first-party byte that can
# contribute to its translation units is locked, and approval is bound to one
# digest over those four hashes.
DESIGNATED_LIVE_CANARY_SURFACE = (
    ("designated_live_mutation_canary.cpp", "e0de0ae16578b46f208f95c4315b2f0ed9f9301100d4cd6404e6f5a5da720879"),
    ("designated_live_mutation_canary.hpp", "9eebcf65515bccd48204f1c8feefe7bb62cb15c5613d7c250dbbc2a1e0118eb6"),
    ("designated_live_mutation_child.cpp", "2cab794cd751b7ad775942073dfc1ea21cfaf604a213c8965aa1f4be2dfdbf76"),
    ("designated_live_mutation_child.hpp", "e7247b22e279b783da025537a642e0bea4dd42cc516e0cef138f758f6bbf2292"),
)
DESIGNATED_LIVE_CANARY_COMBINED = "fb77b7ca2a80bea0c584c23dee5c466de0c8bc26c12dee515cf2dc167a05294c"
DESIGNATED_LIVE_CANARY = "tests/network_isolation/designated_live_mutation_canary.cpp"


def _canary_present(g: Gate) -> bool:
    return g.exists(DESIGNATED_LIVE_CANARY)


@rule("arch.designated-live-canary-surface")
def designated_live_canary_surface(g: Gate) -> Iterator[str]:
    import hashlib

    if not _canary_present(g):
        return
    material = []
    for name, expected in DESIGNATED_LIVE_CANARY_SURFACE:
        path = f"tests/network_isolation/{name}"
        if not g.exists(path):
            yield say(f"Designated live canary surface is incomplete: {name}")
        actual = g.sha256(path)
        if actual != expected:
            yield say(f"Designated live canary surface file is not exact: {name}")
        material.append(f"{name}={actual}\n")
    if hashlib.sha256("".join(material).encode("utf-8")).hexdigest() != DESIGNATED_LIVE_CANARY_COMBINED:
        yield say("Designated live combined canary surface digest drifted")


def _canary_sources(g: Gate) -> tuple[str, str, str, str]:
    # The script hashed the four surface files before reading them.
    for name, _ in DESIGNATED_LIVE_CANARY_SURFACE:
        g.sha256(f"tests/network_isolation/{name}")
    return (
        g.read(DESIGNATED_LIVE_CANARY),
        g.read("tests/network_isolation/designated_live_mutation_canary.hpp"),
        g.read("tests/network_isolation/designated_live_mutation_child.cpp"),
        g.read("tests/network_isolation/designated_live_mutation_child.hpp"),
    )


@rule("arch.designated-live-canary-authority")
def designated_live_canary_authority(g: Gate) -> Iterator[str]:
    if not _canary_present(g):
        return
    canary, canary_header, child, child_header = _canary_sources(g)
    if g.m(
        canary,
        "(std::system|(^|[^A-Za-z0-9_])(system|popen|fork|exec[a-zA-Z0-9_]*|posix_spawn[a-zA-Z0-9_]*|spawn[a-zA-Z0-9_]*|socket|curl|fopen|open|unlink|remove|rename|link|mkdir)[ \\t\\r\\n]*[(]|QProcess|QNetwork|QTcp|QUdp|QUrl|std::ofstream|https?://)",
    ):
        yield say("Designated live canary contains forbidden process, network, or file-write authority")
    for header in (canary_header, child_header):
        if g.m(
            header,
            "(QProcess|QNetwork|QTcp|QUdp|QUrl|std::(string[ \\t<*&]|vector|map|function|thread)|(^|[^A-Za-z0-9_])(system|popen|fork|exec[a-zA-Z0-9_]*|posix_spawn[a-zA-Z0-9_]*|spawn[a-zA-Z0-9_]*|socket|curl|fopen|open|malloc|calloc|realloc|free|new)[ \\t\\r\\n]*[(]|https?://|(^|[\\r\\n])[ \\t]*(inline[ \\t]+)?static[^;\\r\\n]*=)",
        ):
            yield say(
                "Designated live canary header contains forbidden static initialization, process, network, or allocation authority"
            )
    includes = sorted(
        cmake_dialect.expand_list(
            g.matchall(child, "#[ \\t]*include[ \\t]*\"designated_live_mutation_[A-Za-z0-9_]+[.]hpp\""),
            keep_empty=True,
        )
    )
    expected = sorted(
        ['#include "designated_live_mutation_canary.hpp"', '#include "designated_live_mutation_child.hpp"']
    )
    if ";".join(includes) != ";".join(expected):
        yield say("Designated live fork child must include only its two locked first-party headers")
    for fragment in missing_fragments(
        child,
        (
            "PROC_PIDTASKINFO",
            "PROC_PIDLISTFDS",
            "/proc/self/task",
            "/proc/self/fd",
            "pipe(capabilityPipe)",
            "stable_descriptor_inventory(capabilityPipe[0], capabilityPipe[1])",
            "fork()",
            "dup2(capabilityPipe[0], STDIN_FILENO)",
            "descriptorData[index]",
            "fcntl(forbiddenDescriptor, F_GETFD)",
            "clear_parent_environment()",
            "run_designated_live_mutation_canary(STDIN_FILENO, STDOUT_FILENO, true)",
            "waitpid(child, &status, WNOHANG)",
            "kill(aChild, SIGKILL)",
        ),
    ):
        yield say("Designated live fork child lacks required fixed surface: ", fragment)
    if count(g, child, "(^|[^A-Za-z0-9_])fork[ \\t\\r\\n]*[(]") != 1:
        yield say("Designated live child must contain exactly one fork")
    if g.m(
        child,
        "(QProcess|QNetwork|QTcp|QUdp|QUrl|std::iostream|std::fstream|std::filesystem|std::system|(^|[^A-Za-z0-9_])(system|popen|exec[a-zA-Z0-9_]*|posix_spawn[a-zA-Z0-9_]*|spawn[a-zA-Z0-9_]*|socket|curl|fopen|open|unlink|remove|rename|link|mkdir|malloc|calloc|realloc|free)[ \\t\\r\\n]*[(]|https?://)",
    ):
        yield say(
            "Designated live fork child contains forbidden alternate process, network, allocation, or pathname authority"
        )


DESIGNATED_LIVE_TEST_CMAKE = "tests/CMakeLists.txt"
DESIGNATED_LIVE_RUNNER_FRAGMENTS = (
    'bpr_add_executable( tool_better_pull_review_designated_live_mutation_runner "${PROJECT_SOURCE_DIR}/tests/network_isolation/designated_live_mutation_canary.cpp" "${PROJECT_SOURCE_DIR}/tests/network_isolation/designated_live_mutation_child.cpp" "${PROJECT_SOURCE_DIR}/tests/network_isolation/designated_live_mutation_gate.cpp" "${PROJECT_SOURCE_DIR}/tests/network_isolation/designated_live_mutation_runner.cpp" )',
    "target_compile_features( tool_better_pull_review_designated_live_mutation_runner PRIVATE cxx_std_23 )",
    "target_link_libraries( tool_better_pull_review_designated_live_mutation_runner PRIVATE glaze::glaze Qt6::Core Qt6::Network )",
    'target_compile_definitions( tool_better_pull_review_designated_live_mutation_runner PRIVATE BPR_DESIGNATED_LIVE_CANARY_NO_MAIN=1 BPR_DESIGNATED_LIVE_CANARY_SURFACE_SHA256="${BPR_DESIGNATED_LIVE_CANARY_SURFACE_SHA256}" )',
    "bpr_enable_hardening(tool_better_pull_review_designated_live_mutation_runner)",
    "bpr_enable_warnings(tool_better_pull_review_designated_live_mutation_runner)",
    'set_property( DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${bpr_designated_live_canary_surface_path}" )',
    'string( SHA256 BPR_DESIGNATED_LIVE_CANARY_SURFACE_SHA256 "${bpr_designated_live_canary_surface_material}" )',
)


@rule("arch.designated-live-runner-target")
def designated_live_runner_target(g: Gate) -> Iterator[str]:
    if not _canary_present(g):
        return
    _canary_sources(g)
    if not g.exists(DESIGNATED_LIVE_TEST_CMAKE):
        yield say("Designated live runner target composition is missing")
    contents = g.read(DESIGNATED_LIVE_TEST_CMAKE)
    normalized = contents.replace("\n", " ").replace("\r", " ").replace("\t", " ")
    normalized = g.replace(normalized, " +", " ")
    for fragment in missing_fragments(normalized, DESIGNATED_LIVE_RUNNER_FRAGMENTS):
        yield say(f"Designated live runner target composition is not exact: {fragment}")
    if count(g, contents, "tool_better_pull_review_designated_live_mutation_runner") != 6:
        yield say("Designated live regression runner target must have exactly its six fixed composition uses")


@rule("arch.qt-github-projection")
def qt_github_projection(g: Gate) -> Iterator[str]:
    for path in qt_files(g):
        contents, said = without_markdown_denial(g, path, g.read(path))
        yield from said
        for include in g.matchall_items(
            contents, "#[ \t]*include[ \t]*[<\"]bpr/application/github_[A-Za-z0-9_]+\\.hpp[>\"]"
        ):
            if not g.m(include, "bpr/application/github_projection\\.hpp[>\"]$"):
                yield say(
                    "Qt adapter GitHub projection boundary violation in ",
                    path + ": only ",
                    "bpr/application/github_projection.hpp may cross from the ",
                    "application GitHub surface",
                )
        for pattern in QT_GITHUB_PROJECTION_FORBIDDEN_PATTERNS:
            if g.m(contents, pattern):
                yield say("Qt adapter GitHub projection boundary violation in ", path + ": " + pattern)


@rule("arch.application-target-inward")
def application_target_inward(g: Gate) -> Iterator[str]:
    if g.m(
        g.read("src/application/CMakeLists.txt"),
        "BetterPullReview::(AdapterGitHub|AdapterQt)|Qt6::|Q[A-Za-z]+::",
    ):
        yield say("Application target must depend inward on Core only")


@rule("arch.qt-target-no-github")
def qt_target_no_github(g: Gate) -> Iterator[str]:
    if g.m(g.read("src/adapters/qt/CMakeLists.txt"), "BetterPullReview::AdapterGitHub"):
        yield say("Qt presentation adapter must not link the GitHub provider adapter")


SOURCE_GLOBS = tuple(f"src/**/*.{suffix}" for suffix in SOURCE_SUFFIXES)
PLATFORM_WINDOWS_PRIVATE_OBJECT = "src/platform/include/bpr/platform/windows_private_object.hpp"
PLATFORM_WINDOWS_STANDARD_HANDLES = "src/platform/include/bpr/platform/windows_standard_handles.hpp"
PLATFORM_WINDOWS_KILL_ON_CLOSE_JOB = "src/platform/include/bpr/platform/windows_kill_on_close_job.hpp"
# [[BPR-2673]] The one launch of the platform's file manager.
APP_FILE_MANAGER_LAUNCHER = "src/app/src/file_manager_launcher.cpp"


def _owner_cmake(g: Gate, allowed: str, allowed_name: str) -> tuple[str, str]:
    """The CMake text that must name a designated effect source, and its target."""
    if allowed == GITHUB_DESIGNATED_LIVE_OBSERVER:
        return github_cmake(g), "better_pull_review_designated_live_public_observer"
    if allowed in (APP_DESIGNATED_LIVE_SUPERVISOR, APP_DESIGNATED_LIVE_SUPERVISOR_LAUNCH):
        return app_cmake(g), "tool_better_pull_review_designated_live_supervisor"
    if allowed == APP_DESIGNATED_LIVE_PROVENANCE:
        # Compiled into the application and the supervisor both.
        return app_cmake(g), "app_better_pull_review"
    if g.m(allowed, "^src/adapters/process_support/"):
        return g.read_if_exists("src/adapters/process_support/CMakeLists.txt"), "better_pull_review_process_support"
    if g.m(allowed, "^src/adapters/git/"):
        return git_cmake(g), "better_pull_review_adapter_git"
    if g.m(allowed, "^src/adapters/agent/"):
        return agent_cmake(g), "better_pull_review_adapter_agent"
    if allowed in ("src/adapters/update/src/macos_release_update.cpp", "src/adapters/update/src/macos_update_helper.cpp"):
        return g.read("src/adapters/update/CMakeLists.txt"), "better_pull_review_adapter_update"
    if allowed == "src/adapters/mcp/src/mcp_terminal_diagnostic.hpp":
        return g.read("src/adapters/mcp/CMakeLists.txt"), "tool_better_pull_review_mcp_context_helper"
    if allowed == "src/app/src/tour_editor.cpp":
        return app_cmake(g), "better_pull_review_tour_runtime"
    if allowed == "src/app/src/terminal_diagnostics.cpp":
        return app_cmake(g), "better_pull_review_composition"
    if allowed == APP_FILE_MANAGER_LAUNCHER:
        return app_cmake(g), "better_pull_review_composition"
    if g.m(allowed, "^src/app/src/designated_live_macos_(capsule|supervisor)_identity\\.cpp$"):
        # [[BPR-1447]] Pre-existing CommonCrypto users whose target ownership
        # the designated live supervisor rules check.
        return allowed_name, "the designated live macOS tools"
    if g.m(allowed, "^src/core/"):
        return core_cmake(g), "better_pull_review_core"
    if g.m(allowed, "^src/platform/"):
        return platform_cmake(g), "better_pull_review_platform"
    return github_cmake(g), "better_pull_review_adapter_github"


class _Prefiltered:
    """A CMake pattern's native form behind its literal prefilter, for an
    engine rule: the engine's own ``requires`` holds every literal a match
    must contain, this also skips a file holding none of the literals one of
    which every match contains."""

    def __init__(self, regex: cmake_dialect.Regex):
        self.regex = regex
        self.pattern = regex.native.pattern
        self.enabled = True

    def search(self, text: str):
        if self.enabled and self.regex.absent(text, True):
            return None
        return self.regex.native.search(text)


@dataclass(kw_only=True)
class _EffectOwner(EffectOwner):
    """``EffectOwner`` over a CMake pattern, prefiltered as above when the
    run's prefilter is on."""

    def __post_init__(self) -> None:
        regex = self.pattern
        self.pattern = regex.native
        super().__post_init__()
        self.pattern = _Prefiltered(regex)

    def evaluate(self, context):
        self.pattern.enabled = context.prefilter
        return super().evaluate(context)


def effect_owner(slug: str, pattern: str, name: str, *allowed: str) -> None:
    """``verify_effect_owner(pattern name allowed...)``: two rules, the
    ownership scan over every source and the owners' build ownership."""
    regex = cmake_dialect.compile(pattern)

    def message(*, path: str, effect: str, owners: str, **_: str) -> str:
        return say(f"{effect} ownership violation in {path}; ", f"only {owners} may use it")

    REGISTRY.add(
        _EffectOwner(
            id=f"effect.{slug}",
            effect=name,
            owners=allowed,
            owner_separator=";",
            pattern=regex,
            requires=(regex.literal,) if regex.literal else (),
            scope=SOURCE_GLOBS,
            require_files=False,
            message=message,
        )
    )

    @rule(f"effect.{slug}.owner-target")
    def owner_target(g: Gate) -> Iterator[str]:
        for current in allowed:
            if not g.exists(current):
                continue
            allowed_name = current.rpartition("/")[2]
            owner, target = _owner_cmake(g, current, allowed_name)
            if not g.m(owner, allowed_name):
                yield say(f"Designated effect source {allowed_name} is not owned by ", target)


effect_owner(
    "qprocess",
    "QProcess",
    "QProcess",
    "src/app/src/tour_editor.cpp",
    GITHUB_PROCESS_RUNNER,
    GITHUB_GH_AVATAR_HELPER,
    GIT_PROCESS_RUNNER,
    AUTHOR_GIT_RUNNER,
    PROCESS_SUPPORT_SOURCE,
    PROCESS_SUPPORT_HEADER,
    AGENT_PROCESS_RUNNER,
    "src/adapters/update/src/macos_release_update.cpp",
    # [[BPR-2673]] Reveal in Finder, Show in Explorer, Show in File Manager.
    APP_FILE_MANAGER_LAUNCHER,
)


@rule("arch.file-manager-launcher")
def file_manager_launcher(g: Gate) -> Iterator[str]:
    """[[BPR-2673]] The file manager launch runs the core's one command with
    no shell, its standard handles alone inherited, under a bound, and kills
    and reaps through the shared supervision."""
    if not g.exists(APP_FILE_MANAGER_LAUNCHER):
        return
    contents = g.read(APP_FILE_MANAGER_LAUNCHER)
    for fragment in missing_fragments(
        contents,
        (
            "windows_standard_handles::launch_restriction",
            "inheritance.apply",
            "!inheritance.restricted()",
            "unix_descriptor_sweep::bound()",
            "CloseFileDescriptors",
            "CreateNewSession",
            "kill_process_group_and_reap",
            "QProcess::nullDevice()",
            "process.waitForFinished",
        ),
    ):
        yield say(f"The file manager launcher lost its {fragment} boundary")
    if g.m(contents, "(startCommand|splitCommand|startDetached|QProcess::execute|QProcessEnvironment|qEnvironmentVariable|getenv)"):
        yield say("The file manager launcher runs only the core's command, with no shell and no environment of its own")


@rule("arch.author-git-catalogue")
def author_git_catalogue(g: Gate) -> Iterator[str]:
    """RFC-BPR-0114 as amended 2026-11-12, [[BPR-2182]], [[BPR-2460]],
    [[BPR-2510]]: the author-Git runner runs only the core's commands."""
    if not g.exists(AUTHOR_GIT_RUNNER):
        return
    contents = g.read(AUTHOR_GIT_RUNNER)
    if g.m(
        contents,
        "\"(--force|--force-with-lease|--force-if-includes|stash|checkout|switch|reset|rebase|merge|tag|branch|clean|gc|prune)\"",
    ):
        yield say(
            "The author-Git runner may not name a force, stash, checkout, reset, rebase, merge, tag, branch or clean operation"
        )
    for fragment in missing_fragments(
        contents,
        (
            "GIT_TERMINAL_PROMPT",
            "CreateNewSession",
            "unix_descriptor_sweep::bound()",
            "kill_process_group_and_reap",
            "core::make_push_command(aCommand.Directory, aCommand.Url, aCommand.Branch, aCommand.Destination, aCommand.Source)",
            "*rebuilt != aCommand",
            "core::make_worktree_fetch_command(aCommand.Directory, aCommand.Remote, aCommand.Branches, aCommand.PullRequest)",
            "core::make_worktree_add_command(aCommand.Directory, aCommand.Path, aCommand.Branch, aCommand.Remote, aCommand.Create, aCommand.Start)",
            "read_flags(core::worktree_list_arguments())",
            # [[BPR-2603]] The Windows launch: the platform target's handle
            # list and kill-on-close job, as the review runner's.
            "bpr::platform::windows_standard_handles::launch_restriction inheritance",
            "bpr::platform::windows_kill_on_close_job",
            "inheritance.place_in_job(job.native())",
            "inheritance.apply(aArguments->startupInfo, aArguments->flags, aArguments->inheritHandles)",
            "!inheritance.placed_in_job()",
            "!job.holds(process.processId())",
            "job.terminate()",
            "FILE_FLAG_OPEN_REPARSE_POINT",
        ),
    ):
        yield say(f"The author-Git runner lost its {fragment} boundary")
    if g.m(contents, "\"(fetch|worktree|clone|pull|-b|-B|--detach)\""):
        yield say(
            "The author-Git runner may not name a fetch, worktree, clone or pull itself; it runs the core's commands"
        )


@rule("arch.platform-kill-on-close-job")
def platform_kill_on_close_job(g: Gate) -> Iterator[str]:
    """[[BPR-1265]], [[BPR-2603]] The kill-on-close job both Git runners create
    their Windows Git in: killed on close, and a child found outside it is
    terminated, never assigned by process id."""
    if not g.exists(PLATFORM_WINDOWS_KILL_ON_CLOSE_JOB):
        return
    contents = g.read(PLATFORM_WINDOWS_KILL_ON_CLOSE_JOB)
    for fragment in missing_fragments(
        contents,
        (
            "JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE",
            "::IsProcessInJob(process, Handle, &inside)",
            "::TerminateProcess(process, 1U)",
            "::TerminateJobObject(Handle, 1U)",
        ),
    ):
        yield say(f"The platform kill-on-close job lost its {fragment} boundary")
    if g.m(contents, "AssignProcessToJobObject|#[ \t]*include[ \t]*<Q"):
        yield say("The platform kill-on-close job assigns no process by id and uses no Qt")


@rule("arch.author-worktree-commands")
def author_worktree_commands(g: Gate) -> Iterator[str]:
    path = "src/core/src/author_worktree.cpp"
    if not g.exists(path):
        return
    contents = g.read(path)
    if g.m(
        contents,
        "\"(--force|-f|-B|--detach|--no-checkout|--prune|--tags|--mirror|--all|--orphan|--lock|clone|pull|--upload-pack|--recurse-submodules|--no-ff|--autostash|--squash|reset|stash)\"",
    ):
        yield say(
            "The author's worktree commands may not force, reset a branch, detach, prune, mirror, clone, pull, stash or merge other than by fast-forward"
        )
    for fragment in missing_fragments(
        contents,
        (
            "core.hooksPath=/dev/null",
            '"--no-tags"',
            '"--no-recurse-submodules"',
            "plain_remote(aRemote)",
            "plain_absolute_path(aPath)",
            "std::ranges::all_of(aBranches, plain_branch)",
            # [[BPR-2633]]. Fetch and Update moves a branch by fast-forward only.
            '"--ff-only"',
            '"merge.autoStash=false"',
        ),
    ):
        yield say(f"The author's worktree commands lost their {fragment} boundary")


@rule("arch.tour-editor")
def tour_editor(g: Gate) -> Iterator[str]:
    """The manual tour editor is an explicit trusted-argv terminal capability."""
    path = "src/app/src/tour_editor.cpp"
    if not g.exists(path):
        return
    contents = g.read(path)
    for fragment in missing_fragments(
        contents,
        (
            "BPR_TOUR_EDITOR_ARGV", "QDir::isAbsolutePath", "QTemporaryDir",
            "QIODevice::NewOnly", "read_projection", "CloseFileDescriptors",
            "windows_standard_handles::launch_restriction", "inheritance.apply",
            "O_NOFOLLOW", "FILE_FLAG_OPEN_REPARSE_POINT", "process.waitForFinished",
        ),
    ):
        yield say(f"Tour editor lost its {fragment} boundary")
    if g.m(contents, "(startCommand|splitCommand|setNativeArguments|startDetached|QProcess::execute|QSettings)"):
        yield say("Tour editor must retain explicit trusted argv and attended process ownership")


effect_owner(
    "qprocess-environment",
    "QProcessEnvironment",
    "QProcessEnvironment",
    GITHUB_PROCESS_RUNNER,
    GIT_PROCESS_RUNNER,
    AUTHOR_GIT_RUNNER,
    AGENT_PROCESS_RUNNER,
    "src/adapters/update/src/macos_release_update.cpp",
)
effect_owner(
    "windows-process-creation",
    "CreateProcess(AsUser|WithLogon|WithToken)?[AW]?[ \t\r\n]*\\(",
    "native Windows process creation API",
    AGENT_WINDOWS_PROCESS,
    AGENT_WINDOWS_SUPERVISOR,
)
effect_owner(
    "windows-agent-containment",
    "(CreateJobObjectW|SetInformationJobObject|AssignProcessToJobObject|ResumeThread|TerminateJobObject|QueryInformationJobObject|InitializeProcThreadAttributeList|UpdateProcThreadAttribute|DeleteProcThreadAttributeList|PROC_THREAD_ATTRIBUTE_HANDLE_LIST)",
    "native Windows agent containment API",
    GIT_PROCESS_RUNNER,
    AGENT_WINDOWS_PROCESS,
    AGENT_WINDOWS_SUPERVISOR,
    # [[BPR-1115]] The handle list a QProcess launcher applies is built here.
    PLATFORM_WINDOWS_STANDARD_HANDLES,
    # [[BPR-2603]] The kill-on-close job both Git runners create their Git in.
    PLATFORM_WINDOWS_KILL_ON_CLOSE_JOB,
)
# BPR-0972: cancelling one owned blocking write is not process containment.
effect_owner(
    "windows-synchronous-io-cancellation",
    "CancelSynchronousIo",
    "native Windows synchronous I/O cancellation API",
    GIT_PROCESS_RUNNER,
    AGENT_WINDOWS_PROCESS,
    AGENT_WINDOWS_SUPERVISOR,
    "src/adapters/mcp/src/mcp_terminal_diagnostic.hpp",
    "src/app/src/terminal_diagnostics.cpp",
)
# [[BPR-1450]] Every SHA-1 Git object identity is computed by
# sha1collisiondetection behind the core's SHA-1 (RFC-BPR-0080 AC03).
effect_owner(
    "qt-sha1",
    "QCryptographicHash::Sha1",
    "plain Qt SHA-1 (object identities use the core's collision-detecting SHA-1)",
    "src/adapters/git/src/installed_git_cache.cpp",
)
effect_owner(
    "sha1-implementation",
    "(SHA1DC[A-Za-z]*[ \t\r\n]*\\(|SHA1_CTX|CC_SHA1_|EVP_sha1|BCRYPT_SHA1_ALGORITHM|0x67452301|#[ \t]*include[ \t]*[<\"]sha1\\.h[>\"])",
    "SHA-1 implementation",
    "src/core/src/sha1_collision_detecting.cpp",
)
# [[BPR-1451]] The core's SHA-256 is HACL*'s generated SHA-2.
effect_owner(
    "sha256-implementation",
    "(Hacl_|0x6a09e667|0x6A09E667|0x428a2f98|0x428A2F98)",
    "SHA-256 implementation",
    "src/core/src/sha256_hacl.cpp",
)
# RFC-BPR-0080 r6. AWS-LC's SHA-256 block functions, under the provider's prefix.
effect_owner(
    "awslc-sha256",
    "(bpr_awslc_|sha256_block_data_order)",
    "AWS-LC SHA-256 assembly",
    "src/core/src/sha256_awslc.cpp",
)
# [[BPR-1480]] rapidfuzz-cpp's Indel distance, only where the engine scores line pairs.
effect_owner(
    "rapidfuzz",
    "(rapidfuzz::|rapidfuzz/|RAPIDFUZZ_)",
    "rapidfuzz-cpp line-pair similarity",
    "src/core/src/diff_compute.cpp",
)
# [[BPR-1481]] [[BPR-1498]] dtl's two approved uses.
effect_owner(
    "dtl",
    "(^|[^A-Za-z0-9_])(dtl::|dtl/)|DTL_",
    "dtl comparison",
    "src/core/src/diff_intraline.cpp",
    "src/core/src/review_cycle_suggestion.cpp",
)
# [[BPR-1485]] Git's xdiff, called only by the private core matcher.
effect_owner(
    "xdiff",
    "(xdl_[a-z_]+[ \t\r\n]*\\(|xpparam_t|xdemitconf_t|xdemitcb_t|mmfile_t|XDF_[A-Z_]+|#[ \t]*include[ \t]*[<\"]xdiff\\.h[>\"])",
    "linked xdiff",
    "src/core/src/xdiff_line_matcher.cpp",
)

XDIFF_PROVIDER = "cmake/BprXdiffProvider.cmake"


@rule("arch.xdiff-shared-library")
def xdiff_shared_library(g: Gate) -> Iterator[str]:
    """The owner accepted LGPL xdiff only as its own dynamically linked shared
    library (RFC-BPR-0082 Q1, 2026-10-13)."""
    if not g.exists(XDIFF_PROVIDER):
        return
    libraries = g.matchall(
        g.read(XDIFF_PROVIDER), "add_library\\([ \t\r\n]*better_pull_review_xdiff[ \t\r\n]+[A-Z]+"
    )
    if libraries != "add_library(better_pull_review_xdiff SHARED":
        yield say(f"xdiff must be built only as its own shared library: {libraries}")


@rule("arch.xdiff-build-ownership")
def xdiff_build_ownership(g: Gate) -> Iterator[str]:
    scanned = [
        path
        for path in g.glob_flat("cmake/*.cmake", "packaging/*.cmake")
        if not g.m(g.absolute(path), "/cmake/Verify[A-Za-z]+\\.cmake$")
    ]
    scanned += g.glob("src/CMakeLists.txt", "src/*/CMakeLists.txt")
    scanned.append("CMakeLists.txt")
    for path in scanned:
        contents = g.read(path)
        if path != XDIFF_PROVIDER and g.m(
            contents, "(xdiff/x[a-z]+\\.c|add_library\\([ \t\r\n]*better_pull_review_xdiff[ \t\r\n])"
        ):
            yield say(f"xdiff ownership violation in {path}: only {XDIFF_PROVIDER} builds xdiff")
        if path != "src/core/CMakeLists.txt" and g.m(
            contents, "target_link_libraries\\([^)]*(BetterPullReview::Xdiff|better_pull_review_xdiff)[ \t\r\n)]"
        ):
            yield say(f"xdiff ownership violation in {path}: only core links the xdiff shared library")


# RFC-BPR-0080 r4 admits CNG SHA-256 in the core's Windows wrapper. r6 took
# CommonCrypto out of the core and the feedback port: only the designated test
# tooling keeps it.
effect_owner(
    "commoncrypto-sha2",
    "(CommonCrypto/|CC_SHA(224|256|384|512)[A-Za-z0-9_]*)",
    "platform crypto (CommonCrypto SHA-2)",
    "src/app/src/designated_live_macos_capsule_identity.cpp",
    APP_DESIGNATED_LIVE_SUPERVISOR_IDENTITY,
)
effect_owner(
    "cng-sha256",
    "(BCrypt(CreateHash|DuplicateHash|HashData|FinishHash|DestroyHash)|BCRYPT_SHA256_ALG_HANDLE)",
    "platform crypto (CNG SHA-256)",
    "src/core/src/sha256_cng.cpp",
)


@rule("effect.libcrypto")
def libcrypto_ownership(g: Gate) -> Iterator[str]:
    owner = "src/adapters/github/src/platform_body_digest.cpp"
    for path in g.glob(*SOURCE_GLOBS):
        if path == owner:
            continue
        code = g.view(path, "code")
        if g.m(code, "#[ \t]*include[ \t]*[<\"]openssl/") or (
            "EVP_" in code and g.m(g.view(path, "bare"), "(^|[^A-Za-z0-9_])EVP_[A-Za-z0-9_]+")
        ):
            yield say(f"libcrypto ownership violation in {path}; only {owner} may use it")


effect_owner(
    "qnetwork-access-manager",
    "QNetworkAccessManager",
    "QNetworkAccessManager",
    GITHUB_NATIVE_HTTPS,
    GITHUB_GH_AVATAR_HELPER,
)
effect_owner(
    "qt-network-tls",
    "(QNetwork[A-Za-z0-9_]*|QSsl[A-Za-z0-9_]*)",
    "Qt network/TLS type",
    GITHUB_NATIVE_HTTPS,
    GITHUB_GH_AVATAR_HELPER,
)


@rule("arch.gh-avatar-helper")
def gh_avatar_helper(g: Gate) -> Iterator[str]:
    """[[BPR-1846]] The avatar helper's launch, standard error and admission."""
    if not g.exists(GITHUB_GH_AVATAR_HELPER):
        return
    contents = g.read(GITHUB_GH_AVATAR_HELPER)
    for fragment in missing_fragments(
        contents,
        (
            "windows_standard_handles::launch_restriction", "inheritance.apply", "unix_descriptor_sweep::bound()",
            "qInstallMessageHandler(silent)", "core::admit_gh_cli_avatar_address", "core::admit_markdown_image_redirect",
            "QNetworkRequest::ManualRedirectPolicy", "#if defined(BPR_GH_AVATAR_HELPER_TESTING)",
        ),
    ):
        yield say(f"GitHub CLI avatar helper lost its {fragment} boundary")
    if g.m(contents, "(startDetached|QProcess::execute|QProcessEnvironment|qEnvironmentVariable|getenv|std::cerr|stderr)"):
        yield say(
            "GitHub CLI avatar helper must launch only its one gh, read no environment and write nothing to standard error"
        )


effect_owner(
    "gh-telemetry",
    "GH_TELEMETRY=0",
    "GitHub CLI telemetry hardening",
    GITHUB_CLI_TRANSPORT,
)
effect_owner(
    "macos-keychain",
    "(Security/(SecItem|SecKeychain)\\.h|Sec(Item|Keychain)[A-Za-z0-9_]*|kSec(Class|Attr|Use|Match|Return)[A-Za-z0-9_]*)",
    "macOS Keychain API",
    MACOS_KEYCHAIN,
)
effect_owner(
    "macos-code-signing",
    "(Sec(Static)?Code[A-Za-z0-9_]*|SecRequirement[A-Za-z0-9_]*|kSec(Code|CS|Guest)[A-Za-z0-9_]*)",
    "macOS code-signing API",
    GITHUB_DESIGNATED_LIVE_OBSERVER,
    APP_DESIGNATED_LIVE_SUPERVISOR,
    # BPR-0351: the launch channel identifies its peer from the audit trailer.
    APP_DESIGNATED_LIVE_PROVENANCE,
    # BPR-0947: installed and staged application identities.
    "src/adapters/update/src/macos_release_update.cpp",
)
effect_owner(
    "designated-live-curl",
    "(/usr/bin/curl|com\\.apple\\.curl)",
    "designated live public curl/network",
    GITHUB_DESIGNATED_LIVE_OBSERVER,
)
effect_owner(
    "posix-spawn",
    "(^|[^A-Za-z0-9_])posix_spawn[ \\t\\r\\n]*\\(",
    "posix_spawn",
    GITHUB_DESIGNATED_LIVE_OBSERVER,
    APP_DESIGNATED_LIVE_SUPERVISOR_LAUNCH,
    "src/adapters/update/src/macos_update_helper.cpp",
)
effect_owner(
    "windows-credential-manager",
    "(wincred\\.h|Cred(Read|Write|Delete|Free|Enumerate|Rename|Protect|Unprotect|Pack|UnPack|IsProtected|FindBest|GetSessionTypes|Marshal|Unmarshal)[A-Za-z0-9_]*|P?CREDENTIAL(A|W)?([^A-Z0-9_]|$)|CRED_[A-Z0-9_]+)",
    "Windows Credential Manager API",
    WINDOWS_CREDENTIAL_MANAGER,
)
# [[BPR-0825]] One definition of the Windows owner-private descriptor.
effect_owner(
    "windows-private-descriptor",
    "(InitializeAcl|AddAccessAllowed(Object)?Ace(Ex)?|SetSecurityDescriptor(Owner|Dacl|Control))[ \t\r\n]*\\(",
    "Windows owner-private descriptor construction",
    PLATFORM_WINDOWS_PRIVATE_OBJECT,
)


@rule("arch.platform-target")
def platform_target(g: Gate) -> Iterator[str]:
    """The platform target is neutral: no first-party, Qt or provider dependency."""
    contents = platform_cmake(g)
    if contents == "":
        return
    if not g.m(contents, "add_library\\([ \t\r\n]*better_pull_review_platform[ \t\r\n]+INTERFACE[ \t\r\n]*\\)"):
        yield say("Platform target must be the header-only better_pull_review_platform")
    dependencies = contents.replace("add_library(BetterPullReview::Platform ALIAS better_pull_review_platform)", "")
    if g.m(dependencies, "(BetterPullReview::|better_pull_review_(core|application|adapter)|Qt6::|quill|glaze)"):
        yield say("Platform target must not depend on a first-party layer, Qt or a provider")


@rule("arch.platform-sources")
def platform_sources(g: Gate) -> Iterator[str]:
    for path in g.glob("src/platform/*.h", "src/platform/*.hpp", "src/platform/*.cpp"):
        if g.m(g.read(path), "#[ \t]*include[ \t]*[<\"](Q[A-Za-z]|qt|bpr/(core|application|adapters|app)/|quill/|sqlite|glaze/)"):
            yield say("Platform target must stay free of Qt, providers and first-party ", f"layers: {path}")
