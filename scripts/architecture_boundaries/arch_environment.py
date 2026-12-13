"""Architecture gate, part 7: alternate processes, environment construction
and runtime surfaces (the former CMake gate, lines 6008-6455)."""

from __future__ import annotations

from collections.abc import Iterator

from .arch_common import (
    AGENT_PROFILE_POLICY,
    AGENT_UNIX_SUPERVISOR,
    GIT_PROCESS_RUNNER,
    GITHUB_CLI_TRANSPORT,
    GITHUB_GH_AVATAR_HELPER,
    GITHUB_PROCESS_RUNNER,
    Gate,
    compact,
    rule,
    say,
    source_files,
    strip,
)
from .arch_github_process import runner
from .arch_sources import effect_owner

ALTERNATE_PROCESS_ALTERNATIVES = (
    (
        "NSTask",
        "GSubprocess",
        "g_subprocess_",
        "ShellExecute(Ex)?[AW]?",
        "WinExec",
        "posix_spawnp",
        "(^|[^A-Za-z0-9_])(_?w?system|_?w?popen|fork|vfork|clone3?|exec(l|le|lp|v|ve|vp|vpe)|_?w?spawn(l|le|lp|lpe|v|ve|vp|vpe))[ \t\r\n]*\\(",
    ),
    (
        "#[ \t]*include[ \t]*[<\"]boost/process",
        "boost::process",
        "Poco::Process",
        "wx(Process|Execute)",
        "uv_spawn",
        "g_spawn[A-Za-z0-9_]*",
    ),
    (
        "/bin/(ba|z|k|c)?sh",
        "\"(/usr/bin/)?(sh|bash|zsh|ksh|csh|fish|cmd(\\.exe)?|powershell(\\.exe)?|pwsh(\\.exe)?)\"",
        "(^|[^A-Za-z0-9_])(sh|bash|zsh|cmd)[ \t]+(-c|/c)([^A-Za-z0-9_]|$)",
    ),
)

# Keep the reported patterns and the unfiltered check as before. The
# filtered check only needs a boolean result, so each alternative can use
# its own literal prefilter and search only when that literal is present.
ALTERNATE_PROCESS_CHECKS = tuple(
    ("(" + "|".join(alternatives) + ")", alternatives)
    for alternatives in ALTERNATE_PROCESS_ALTERNATIVES
)

MARKDOWN_LANGUAGE_ROWS = (
    '{ "bash",',
    '{ "cmd",',
    '{ "fish", "fish",',
    '{ "powershell",',
    '{ "pwsh",',
    '{ "sh",',
    '{ "zsh",',
)


@rule("arch.alternate-process")
def alternate_process(g: Gate) -> Iterator[str]:
    for source in source_files(g):
        contents = g.read(source)
        if source == AGENT_UNIX_SUPERVISOR:
            contents = contents.replace("::fork()", "").replace("::execv(argv[1], argv + 1)", "")
        if source == "src/core/src/markdown_code.cpp":
            for row in MARKDOWN_LANGUAGE_ROWS:
                contents = contents.replace(row, "")
        if source == "src/adapters/qt/src/painted_glyph_icon.cpp":
            contents = contents.replace("auto clone() const -> QIconEngine* override", "")
        for pattern, alternatives in ALTERNATE_PROCESS_CHECKS:
            patterns = alternatives if g.prefilter else (pattern,)
            if any(g.m(contents, part) for part in patterns):
                yield say("Alternate process or shell API is forbidden in ", f"{source}: {pattern}")


PLATFORM_DIRECTORY_VARIABLES = ("XDG_RUNTIME_DIR", "USERPROFILE", "APPDATA", "LOCALAPPDATA")


def environment_construction_owner(slug: str, variable: str, name: str, *allowed: str) -> None:
    """``verify_environment_construction_owner(variable name allowed...)``."""
    owners = ";".join(allowed)

    @rule(f"environment.{slug}")
    def owner(g: Gate) -> Iterator[str]:
        for source in source_files(g):
            if source in allowed:
                continue
            contents = g.read(source)
            before = contents
            contents = g.replace(
                contents,
                f"(^|[^A-Za-z0-9_.>:])environment_directory[ \t\r\n]*\\([ \t\r\n]*\"{variable}\"[ \t\r\n]*\\)",
                "\\1",
            )
            if contents != before and g.m(
                contents,
                "(append_environment[ \t\r\n]*\\(|(^|[^A-Za-z0-9_])(set|put)env[ \t\r\n]*\\(|QProcessEnvironment|\\.Environment|(^|[^A-Za-z0-9_])environ([^A-Za-z0-9_]|$))",
            ):
                yield say(
                    f"{name} ownership violation in {source}; ",
                    f"it reads {variable} for directory discovery and ",
                    "also constructs a child process environment. Only ",
                    f"{owners} may do both",
                )
            if g.m(contents, f"\"{variable}\""):
                yield say(
                    f"{name} ownership violation in {source}; ",
                    f"only {owners} may use it. Reading ",
                    f"{variable} as a directory through ",
                    f"environment_directory(\"{variable}\") is discovery ",
                    "rather than construction and is allowed anywhere",
                )


CLI_CONSTRUCTION_PATTERNS = (
    ("api", "\"api\""),
    ("hostname", "\"--hostname\""),
    ("method", "\"--method\""),
    ("input", "\"--input\""),
    ("gh-prompt-disabled", "GH_PROMPT_DISABLED=1"),
    ("gh-no-update-notifier", "GH_NO_UPDATE_NOTIFIER=1"),
    ("gh-no-extension-update-notifier", "GH_NO_EXTENSION_UPDATE_NOTIFIER=1"),
    ("gh-spinner-disabled", "GH_SPINNER_DISABLED=1"),
    ("no-color", "NO_COLOR=1"),
    ("clicolor", "CLICOLOR=0"),
    ("home", "\"HOME\""),
    ("xdg-runtime-dir", "\"XDG_RUNTIME_DIR\""),
    ("dbus-session-bus-address", "\"DBUS_SESSION_BUS_ADDRESS\""),
    ("userprofile", "\"USERPROFILE\""),
    ("appdata", "\"APPDATA\""),
    ("localappdata", "\"LOCALAPPDATA\""),
    ("https-proxy", "\"HTTPS_PROXY\""),
    ("no-proxy", "\"NO_PROXY\""),
    ("ssl-cert-file", "\"SSL_CERT_FILE\""),
    ("ssl-cert-dir", "\"SSL_CERT_DIR\""),
)

for _slug, _pattern in CLI_CONSTRUCTION_PATTERNS:
    _directory = next((v for v in PLATFORM_DIRECTORY_VARIABLES if _pattern == f"\"{v}\""), "")
    if _pattern in ("\"HOME\"", "\"PATH\""):
        effect_owner(
            f"cli-{_slug}",
            _pattern,
            "process environment construction",
            GITHUB_CLI_TRANSPORT,
            GIT_PROCESS_RUNNER,
            AGENT_PROFILE_POLICY,
        )
    elif _pattern == "\"SystemRoot\"":
        effect_owner(
            f"cli-{_slug}", _pattern, "process environment construction", GITHUB_CLI_TRANSPORT, GIT_PROCESS_RUNNER
        )
    elif _pattern == "\"--hostname\"":
        effect_owner(
            f"cli-{_slug}",
            _pattern,
            "GitHub CLI invocation/environment construction",
            GITHUB_CLI_TRANSPORT,
            GITHUB_GH_AVATAR_HELPER,
        )
    elif _directory:
        environment_construction_owner(
            f"cli-{_slug}", _directory, "GitHub CLI invocation/environment construction", GITHUB_CLI_TRANSPORT
        )
    else:
        effect_owner(f"cli-{_slug}", _pattern, "GitHub CLI invocation/environment construction", GITHUB_CLI_TRANSPORT)


GIT_DIRECTORY_HELPER = """[[nodiscard]] auto local_git_directory(const std::filesystem::path& aExecutable) -> std::string
{
    if (aExecutable.empty()) {
        return { };
    }
    const auto bytes = aExecutable.parent_path().generic_u8string();
    return { reinterpret_cast<const char*>(bytes.data()), bytes.size() };
}
"""

BOUND_GIT_FACTORY = """[[nodiscard]] auto make_qprocess_github_cli_process_runner(
    std::shared_ptr<github_cli_process_runner_test_seam> aTestSeam,
    github_cli_process_file_limits aFileLimits = { }) -> std::unique_ptr<github_cli_process_port>
{
    if (!aFileLimits.LocalGitExecutable.empty()) {
        const auto directory = aFileLimits.LocalGitExecutable.parent_path().generic_u8string();
#if defined(_WIN32)
        if (directory.find(u8';') != std::u8string::npos) {
#else
        if (directory.find(u8':') != std::u8string::npos) {
#endif
            return nullptr;
        }
        const auto bytes = aFileLimits.LocalGitExecutable.generic_u8string();
        QString canonical;
        if (!aFileLimits.LocalGitExecutable.is_absolute()
            || !exact_canonical_file(std::string_view{ reinterpret_cast<const char*>(bytes.data()), bytes.size() }, canonical)) {
            return nullptr;
        }
    }
    return std::make_unique<qprocess_github_cli_process_runner>(
        std::move(aTestSeam), std::move(aFileLimits));
}
"""


@rule("arch.github-process-runner-environment")
def github_process_runner_environment(g: Gate) -> Iterator[str]:
    r = runner(g)
    without = r.contents
    for pattern in (
        "equal_environment_names[ \t\r\n]*\\([ \t\r\n]*entry\\.Name[ \t\r\n]*,[ \t\r\n]*\"PATH\"[ \t\r\n]*\\)",
        "equal_environment_names[ \t\r\n]*\\([ \t\r\n]*entry\\.Name[ \t\r\n]*,[ \t\r\n]*\"SystemRoot\"[ \t\r\n]*\\)",
    ):
        without = g.replace(without, pattern, "")
    if g.m(without, "\"(PATH|SystemRoot)\""):
        yield say(
            "GitHub CLI runner may name PATH and SystemRoot only while validating ",
            "the transport-constructed Windows environment",
        )
    if g.m(r.code_compact, "LocalGitDirectory"):
        for binding in (
            "const std::string LocalGitDirectory",
            "LocalGitDirectory{ local_git_directory(aFileLimits.LocalGitExecutable) }",
            "hasAdmittedPath = entry.Value.empty() || (!aLocalGitDirectory.empty() && entry.Value == aLocalGitDirectory)",
            "valid_request_shape(aRequest, LocalGitDirectory)",
            "validate_request(aRequest, validated, local_git_directory(aFileLimits.LocalGitExecutable))",
        ):
            if binding not in r.code_compact:
                yield say(f"GitHub CLI bounded Git search authority must remain tied to its factory: {binding}")
        for name, scope in (
            ("github_cli_git_directory_helper", GIT_DIRECTORY_HELPER),
            ("github_cli_bound_git_factory", BOUND_GIT_FACTORY),
        ):
            if strip(compact(g, scope)) not in r.code_compact:
                yield say(
                    "GitHub CLI bounded Git search authority must retain canonical single-directory factory validation: ",
                    name,
                )


@rule("arch.process-environment-names")
def process_environment_names(g: Gate) -> Iterator[str]:
    for source in source_files(g):
        contents = g.read(source)
        # BPR-2432. Only the core profile's single policy declaration
        # owns this spelling. A second literal still fails, including in
        # that file. The materializer asks core about the name.
        if source == AGENT_PROFILE_POLICY:
            contents = contents.replace('constexpr auto antigravity_system_root = "SystemRoot";', "", 1)
        if (
            g.m(contents, "\"(HOME|PATH|SystemRoot)\"")
            and source != GITHUB_CLI_TRANSPORT
            and source != GITHUB_PROCESS_RUNNER
            and source != GIT_PROCESS_RUNNER
            and not (
                source == AGENT_PROFILE_POLICY
                and g.m(contents, "\"(HOME|PATH)\"")
                and not g.m(contents, "\"SystemRoot\"")
            )
        ):
            yield say(
                "GitHub CLI invocation/environment construction ownership ",
                f"violation in {source}; HOME, PATH, and SystemRoot are owned by ",
                f"{GITHUB_CLI_TRANSPORT}, with validation only in ",
                f"{GITHUB_PROCESS_RUNNER}, or by the isolated installed-",
                f"Git runner {GIT_PROCESS_RUNNER}",
            )
        if (
            g.m(source, "^src/adapters/github/")
            and g.m(contents, "\"\\.git\"")
            and source != GITHUB_CLI_TRANSPORT
            and source != GITHUB_PROCESS_RUNNER
        ):
            yield say(
                "GitHub CLI neutral working-directory validation ownership ",
                f"violation in {source}; only ",
                f"{GITHUB_CLI_TRANSPORT} and ",
                f"{GITHUB_PROCESS_RUNNER} may validate it",
            )


RUNTIME_GLOBS = (
    "CMakeLists.txt",
    "cmake/*.cmake",
    "src/*/CMakeLists.txt",
    "src/*.c",
    "src/*.cc",
    "src/*.cpp",
    "src/*.cxx",
    "src/*.h",
    "src/*.hh",
    "src/*.hpp",
    "src/*.hxx",
    "src/*.m",
    "src/*.mm",
)

RUNTIME_FORBIDDEN_PATTERNS = (
    "WebEngine",
    "Chromium",
    "Electron",
    "Tauri",
    "QTcpServer",
    "QUdpSocket",
    "QLocalServer",
    "QPluginLoader",
    "QWeb",
    "listen[ \t]*\\(",
    "auto[_-]?update",
)


def runtime_files(g: Gate) -> list[str]:
    """``file(GLOB_RECURSE runtime_files ...)``: every glob's matches, sorted
    and without duplicates, as CMake returns them."""
    return g.cached("runtime_files", lambda: g.glob(*RUNTIME_GLOBS))


@rule("arch.runtime-surface")
def runtime_surface(g: Gate) -> Iterator[str]:
    for path in runtime_files(g):
        contents = g.read(path)
        if path == "src/adapters/sqlite/src/profile_activation.cpp":
            # RFC-0024 admits one lease-bound local activation listener.
            if not g.m(contents, "AF_UNIX") or g.m(contents, "AF_INET|sockaddr_in"):
                yield say("Profile activation must use only local Unix sockets")
            contents = contents.replace("::listen(listener.Value, 8)", "")
        for pattern in RUNTIME_FORBIDDEN_PATTERNS:
            if g.m(contents, pattern):
                yield say(f"Forbidden runtime surface in {path}: {pattern}")


TELEMETRY = "[Tt][Ee][Ll][Ee][Mm][Ee][Tt][Rr][Yy]"


@rule("arch.telemetry")
def telemetry(g: Gate) -> Iterator[str]:
    for path in runtime_files(g):
        contents = g.read(path)
        if not g.m(contents, TELEMETRY):
            continue
        # [[BPR-1375]] Claude Code's built-in reporting plugin turned off by name.
        if path == "src/application/include/bpr/application/agent_launch.hpp":
            if not g.m(contents.replace("\"cc-plugin-telemetry@builtin\":false", ""), TELEMETRY):
                continue
        if path == GITHUB_CLI_TRANSPORT:
            if not g.m(contents.replace("GH_TELEMETRY=0", ""), TELEMETRY):
                continue
        yield say(
            f"Forbidden telemetry surface in {path}; only the exact ",
            "GH_TELEMETRY=0 broker hardening setting is allowed",
        )
    if g.exists(GITHUB_CLI_TRANSPORT) and not g.m(g.read(GITHUB_CLI_TRANSPORT), "GH_TELEMETRY=0"):
        yield say("The designated GitHub CLI transport must set GH_TELEMETRY=0")
