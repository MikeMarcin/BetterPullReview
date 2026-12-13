"""Architecture gate, part 1: adapter targets, credential branches and the
first source regions (the former CMake gate, lines 217-1106)."""

from __future__ import annotations

from collections.abc import Iterator

from .arch_common import (
    ADAPTERS_CMAKE,
    AGENT_PROCESS_RUNNER,
    AGENT_PROTOCOL_LOOP,
    AGENT_UNIX_SUPERVISOR,
    AGENT_WINDOWS_PROCESS,
    AGENT_WINDOWS_SUPERVISOR,
    DEPENDENCIES_CMAKE,
    GIT_ADAPTER_CMAKE,
    GIT_PROCESS_FACTORY,
    GIT_PROCESS_PORT,
    GIT_PROCESS_RUNNER,
    GITHUB_ADAPTER_CMAKE,
    GITHUB_CLI_TRANSPORT,
    GITHUB_NATIVE_HTTPS,
    GITHUB_NATIVE_HTTPS_INTERFACE,
    GITHUB_PROCESS_INTERFACE,
    GITHUB_PROCESS_RUNNER,
    GITHUB_PROCESS_RUNNER_INTERFACE,
    GITHUB_WIRE_VALIDATION,
    GITHUB_WIRE_VALIDATION_INTERFACE,
    LINUX_SECRET_SERVICE,
    MACOS_KEYCHAIN,
    WINDOWS_CREDENTIAL_MANAGER,
    Gate,
    agent_cmake,
    git_cmake,
    github_cmake,
    github_cmake_compact,
    rule,
    say,
)


@rule("arch.adapter-cmake-present")
def adapter_cmake_present(g: Gate) -> Iterator[str]:
    if not g.exists(GITHUB_ADAPTER_CMAKE):
        yield say("GitHub adapter must own a dedicated CMake target")
    if not g.exists(GIT_ADAPTER_CMAKE):
        yield say("Git adapter must own a dedicated CMake target")
    if not g.exists(DEPENDENCIES_CMAKE):
        yield say("The root dependency resolver is required")


@rule("arch.root-dependency-ownership")
def root_dependency_ownership(g: Gate) -> Iterator[str]:
    contents = g.read(DEPENDENCIES_CMAKE)
    for pattern in (
        "function(bpr_configure_dependencies)",
        "bpr_include_builtin_find_module(Threads)",
        "Qt6::",
        "LibSecret::LibSecret",
        "Python3::Interpreter",
        "Git::Git",
        "bpr_acquire_quill()",
        "bpr_require_dependency_target(quill::quill Quill)",
    ):
        if pattern not in contents:
            yield say("Root dependency ownership is incomplete: " + pattern)


@rule("arch.adapter-root-delegation")
def adapter_root_delegation(g: Gate) -> Iterator[str]:
    contents = g.read(ADAPTERS_CMAKE)
    if not g.m(contents, "add_subdirectory\\([ \t\r\n]*github[ \t\r\n]*\\)"):
        yield say("Adapter root must delegate to the GitHub subdirectory")
    if not g.m(contents, "add_subdirectory\\([ \t\r\n]*git[ \t\r\n]*\\)"):
        yield say("Adapter root must delegate to the Git subdirectory")


# The agent adapter is read only where it exists: an unconditional
# requirement masked every other check on the contract's synthetic trees.

AGENT_TARGET_PATTERNS = (
    "add_library\\([ \t\r\n]*better_pull_review_adapter_agent([ \t\r\n]|\\))",
    "src/agent_process_launcher\\.cpp",
    "src/agent_protocol_loop\\.cpp",
    "bpr_add_executable\\([ \t\r\n]*tool_better_pull_review_agent_supervisor[ \t\r\n]+src/unix_agent_supervisor\\.cpp[ \t\r\n]*\\)",
    "if\\(WIN32\\)",
    "src/windows_agent_process\\.cpp",
    # [[BPR-0842]] A link names its target: the Windows supervisor links
    # Kernel32 too, and a bare token cannot tell the two apart.
    "target_link_libraries\\([ \t\r\n]*better_pull_review_adapter_agent[ \t\r\n]([^)]*[ \t\r\n])?Kernel32([ \t\r\n]|\\))",
    "if\\(BUILD_TESTING\\)",
    "BPR_BUILD_TESTING=1",
)


@rule("arch.agent-adapter-target")
def agent_adapter_target(g: Gate) -> Iterator[str]:
    contents = agent_cmake(g)
    if contents == "":
        return
    for pattern in AGENT_TARGET_PATTERNS:
        if not g.m(contents, pattern):
            yield say("Agent process adapter target contract is incomplete: " + pattern)


@rule("arch.windows-agent-supervisor-target")
def windows_agent_supervisor_target(g: Gate) -> Iterator[str]:
    """The Windows supervisor's process and job permission presumes this
    executable, built from that source, with its own Kernel32 link."""
    contents = agent_cmake(g)
    if contents == "":
        return
    for pattern in (
        "bpr_add_executable\\([ \t\r\n]*tool_better_pull_review_agent_supervisor[ \t\r\n]+src/windows_agent_supervisor\\.cpp[ \t\r\n]*\\)",
        "target_link_libraries\\([ \t\r\n]*tool_better_pull_review_agent_supervisor[ \t\r\n]([^)]*[ \t\r\n])?Kernel32([ \t\r\n]|\\))",
    ):
        if not g.m(contents, pattern):
            yield say("Windows agent supervisor target contract is incomplete: " + pattern)


@rule("arch.agent-sources-present")
def agent_sources_present(g: Gate) -> Iterator[str]:
    if agent_cmake(g) == "":
        return
    for required in (
        AGENT_PROCESS_RUNNER,
        AGENT_PROTOCOL_LOOP,
        AGENT_WINDOWS_PROCESS,
        AGENT_UNIX_SUPERVISOR,
        AGENT_WINDOWS_SUPERVISOR,
    ):
        if not g.exists(required):
            yield say("The selected agent process source is required: ", required)


@rule("arch.agent-windows-process-present")
def agent_windows_process_present(g: Gate) -> Iterator[str]:
    if agent_cmake(g) == "":
        return
    # The script read the runner and the loop first; a missing one stopped it.
    g.read(AGENT_PROCESS_RUNNER)
    g.read(AGENT_PROTOCOL_LOOP)
    if not g.exists(AGENT_WINDOWS_PROCESS):
        yield say("The designated native Windows agent process source is required: ", AGENT_WINDOWS_PROCESS)


@rule("arch.agent-shared-protocol-loop")
def agent_shared_protocol_loop(g: Gate) -> Iterator[str]:
    if agent_cmake(g) == "":
        return
    runner = g.read(AGENT_PROCESS_RUNNER)
    loop = g.read(AGENT_PROTOCOL_LOOP)
    windows = g.read(AGENT_WINDOWS_PROCESS)
    for pattern in (
        "agent_protocol_decoder",
        "build_agent_protocol_followup",
        "maximum_agent_stderr_bytes",
        "AppServerPhase",
    ):
        if not g.m(loop, pattern):
            yield say("Shared agent protocol loop contract is incomplete: ", pattern)
    for backend in (runner, windows):
        if not g.m(backend, "agent_protocol_loop\\.hpp") or not g.m(backend, "run_agent_protocol_loop"):
            yield say("Agent process backend must select the shared protocol loop")
        for pattern in (
            "agent_protocol_decoder",
            "build_agent_protocol_followup",
            "maximum_agent_stderr_bytes",
            "[Aa]ppServerPhase",
        ):
            if g.m(backend, pattern):
                yield say("Agent process backend duplicates shared protocol logic: ", pattern)


@rule("arch.agent-native-windows-process")
def agent_native_windows_process(g: Gate) -> Iterator[str]:
    if agent_cmake(g) == "":
        return
    g.read(AGENT_PROCESS_RUNNER)
    g.read(AGENT_PROTOCOL_LOOP)
    windows = g.read(AGENT_WINDOWS_PROCESS)
    for pattern in (
        "CreateProcessW",
        "CREATE_SUSPENDED",
        "CREATE_UNICODE_ENVIRONMENT",
        "EXTENDED_STARTUPINFO_PRESENT",
        "PROC_THREAD_ATTRIBUTE_HANDLE_LIST",
        "STARTF_USESTDHANDLES",
        "JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE",
        "AssignProcessToJobObject",
        "ResumeThread",
        "TerminateJobObject",
        "CancelIoEx",
        "CancelSynchronousIo",
        "QueryInformationJobObject",
        "BPR_BUILD_TESTING",
        "ForceJobAssignmentFailure",
    ):
        if not g.m(windows, pattern):
            yield say("Native Windows agent process contract is incomplete: ", pattern)
    for pattern in (
        "QProcess",
        "CreateProcessA",
        "CreateProcess(AsUser|WithLogon|WithToken)[AW]?",
        "ShellExecute(Ex)?[AW]?",
        "WinExec",
        "CREATE_BREAKAWAY_FROM_JOB",
        "JOB_OBJECT_LIMIT_(BREAKAWAY_OK|SILENT_BREAKAWAY_OK)",
        "CREATE_(NEW_PROCESS_GROUP|NEW_CONSOLE)",
        "DETACHED_PROCESS",
        "GetEnvironment(Strings|Variable)[AW]?",
        "QProcessEnvironment",
        "(/bin/(ba|z|k|c)?sh|cmd(\\.exe)?|powershell(\\.exe)?|pwsh(\\.exe)?)",
        "std::(cout|cerr|clog)",
    ):
        if g.m(windows, pattern):
            yield say("Forbidden native Windows agent process surface: ", pattern)


@rule("arch.git-adapter-target")
def git_adapter_target(g: Gate) -> Iterator[str]:
    contents = git_cmake(g)
    for pattern in (
        "add_library\\([ \t\r\n]*better_pull_review_adapter_git([ \t\r\n]|\\))",
        "add_library\\([ \t\r\n]*BetterPullReview::AdapterGit[ \t\r\n]+ALIAS[ \t\r\n]+better_pull_review_adapter_git[ \t\r\n]*\\)",
        "src/installed_git_process\\.cpp",
        "BetterPullReview::Application",
        "Qt6::Core",
        "Threads::Threads",
    ):
        if not g.m(contents, pattern):
            yield say("Installed-Git adapter target contract is incomplete: " + pattern)
    if g.m(contents, "Qt6::Network"):
        yield say("Installed-Git adapter must not link Qt Network")
    if g.m(contents, "BPR_[A-Z0-9_]*TEST") or g.m(contents, "BPR_BUILD_TESTING"):
        yield say("Installed-Git adapter must not compile a test-only production seam")


@rule("arch.git-boundary-files")
def git_boundary_files(g: Gate) -> Iterator[str]:
    # The script read the Git adapter's CMake before this check.
    git_cmake(g)
    for required in (GIT_PROCESS_RUNNER, GIT_PROCESS_PORT, GIT_PROCESS_FACTORY):
        if not g.exists(required):
            yield say("Required installed-Git boundary file is missing: ", required)


@rule("arch.github-adapter-target")
def github_adapter_target(g: Gate) -> Iterator[str]:
    contents = github_cmake(g)
    for pattern in (
        "add_library\\([ \t\r\n]*better_pull_review_adapter_github([ \t\r\n]|\\))",
        "add_library\\([ \t\r\n]*BetterPullReview::AdapterGitHub[ \t\r\n]+ALIAS[ \t\r\n]+better_pull_review_adapter_github[ \t\r\n]*\\)",
        "target_link_libraries\\([ \t\r\n]*better_pull_review_adapter_github",
        "BetterPullReview::Application",
    ):
        if not g.m(contents, pattern):
            yield say("GitHub adapter target contract is incomplete: " + pattern)
    if not g.m(
        contents,
        "target_link_libraries[ \t\r\n]*\\([ \t\r\n]*better_pull_review_adapter_github[^\\)]*PRIVATE[^\\)]*Threads::Threads[^\\)]*\\)",
    ):
        yield say("GitHub adapter must link Threads::Threads explicitly and privately")


@rule("arch.github-host-files-present")
def github_host_files_present(g: Gate) -> Iterator[str]:
    github_cmake(g)
    for required in (
        GITHUB_PROCESS_INTERFACE,
        GITHUB_PROCESS_RUNNER_INTERFACE,
        GITHUB_PROCESS_RUNNER,
        GITHUB_CLI_TRANSPORT,
        GITHUB_NATIVE_HTTPS_INTERFACE,
        GITHUB_NATIVE_HTTPS,
        GITHUB_WIRE_VALIDATION_INTERFACE,
        GITHUB_WIRE_VALIDATION,
    ):
        if not g.exists(required):
            yield say("The designated GitHub host adapter file is required: ", required)


@rule("arch.github-host-sources-owned")
def github_host_sources_owned(g: Gate) -> Iterator[str]:
    contents = github_cmake(g)
    for required_source in (
        "src/github_cli_process_runner\\.cpp",
        "src/gh_cli_transport\\.cpp",
        "src/github_wire_request_validation\\.cpp",
        "src/native_https_transport\\.cpp",
    ):
        if not g.m(
            contents,
            "(add_library|target_sources)[ \t\r\n]*\\([ \t\r\n]*better_pull_review_adapter_github[^\\)]*" + required_source,
        ):
            yield say(
                "GitHub host adapter source must be explicitly owned by ",
                "better_pull_review_adapter_github: " + required_source,
            )


@rule("arch.github-native-https-target")
def github_native_https_target(g: Gate) -> Iterator[str]:
    contents = github_cmake(g)
    if not g.m(
        contents,
        "target_link_libraries[ \t\r\n]*\\([ \t\r\n]*better_pull_review_adapter_github[^\\)]*PRIVATE[^\\)]*Qt6::Network[^\\)]*\\)",
    ):
        yield say("GitHub native HTTPS must link Qt6::Network privately")
    if not g.m(
        github_cmake_compact(g),
        "if\\(BUILD_TESTING\\) target_compile_definitions\\( better_pull_review_adapter_github PRIVATE BPR_NATIVE_HTTPS_TESTING=1 \\) endif\\(\\)",
    ):
        yield say("Native HTTPS fixture seams must compile privately and only in ", "test-enabled builds")


@rule("arch.github-credential-sources-present")
def github_credential_sources_present(g: Gate) -> Iterator[str]:
    github_cmake(g)
    if not g.exists(MACOS_KEYCHAIN):
        yield say("The designated macOS Keychain source is required: ", MACOS_KEYCHAIN)
    if not g.exists(WINDOWS_CREDENTIAL_MANAGER):
        yield say("The designated Windows Credential Manager source is required: ", WINDOWS_CREDENTIAL_MANAGER)
    if not g.exists(LINUX_SECRET_SERVICE):
        yield say("The designated Linux Secret Service source is required: ", LINUX_SECRET_SERVICE)


def github_cmake_lines(g: Gate) -> list[str]:
    return g.cached("github_cmake_lines", lambda: g.strings(GITHUB_ADAPTER_CMAKE))


def branch_contents(g: Gate, start_pattern: str) -> tuple[str, str]:
    """The lines of each ``if(...)`` block whose opening line matches
    ``start_pattern``, to its matching ``endif``, each followed by a newline;
    and every other line likewise."""
    inside: list[str] = []
    outside: list[str] = []
    in_branch = False
    depth = 0
    for line in github_cmake_lines(g):
        started = False
        if not in_branch and g.m(line, start_pattern):
            in_branch = True
            started = True
            depth = 1
        if not in_branch:
            outside.append(line + "\n")
            continue
        inside.append(line + "\n")
        if not started and g.m(line, "^[ \t]*if[ \t]*\\("):
            depth += 1
        if g.m(line, "^[ \t]*endif[ \t]*\\("):
            depth -= 1
            if depth == 0:
                in_branch = False
    return "".join(inside), "".join(outside)


def apple_branch(g: Gate) -> str:
    return g.cached(
        "github_apple_branch",
        lambda: branch_contents(g, "^[ \t]*if[ \t]*\\([ \t]*APPLE[ \t]*\\)")[0],
    )


def win32_branch(g: Gate) -> str:
    return g.cached(
        "github_win32_branch",
        lambda: branch_contents(g, "^[ \t]*if[ \t]*\\([ \t]*WIN32[ \t]*\\)")[0],
    )


def linux_branches(g: Gate) -> tuple[str, str]:
    return g.cached(
        "github_linux_branch",
        lambda: branch_contents(
            g, "^[ \t]*if[ \t]*\\([ \t]*CMAKE_SYSTEM_NAME[ \t]+STREQUAL[ \t]+\"Linux\"[ \t]*\\)"
        ),
    )


GITHUB_BRANCH_LINKS = "target_link_libraries[ \t\r\n]*\\([^\\)]*better_pull_review_adapter_github[^\\)]*\\)"


@rule("arch.github-apple-branch")
def github_apple_branch(g: Gate) -> Iterator[str]:
    contents = apple_branch(g)
    if contents == "":
        yield say("GitHub adapter CMake must define an APPLE branch for Keychain")
    if not g.m(
        contents,
        "target_sources[ \t\r\n]*\\([^\\)]*better_pull_review_adapter_github[^\\)]*macos_keychain\\.cpp",
    ):
        yield say("Apple GitHub adapter must compile src/macos_keychain.cpp")
    security = g.m(
        contents,
        "find_library[ \t\r\n]*\\([ \t\r\n]*([A-Za-z_][A-Za-z0-9_]*)[ \t\r\n]+Security[ \t\r\n]+REQUIRED[ \t\r\n]*\\)",
    )
    security_variable = "" if security is None else security.group(1)
    if security is None:
        yield say("Apple GitHub adapter must find Security with REQUIRED")
    core_foundation = g.m(
        contents,
        "find_library[ \t\r\n]*\\([ \t\r\n]*([A-Za-z_][A-Za-z0-9_]*)[ \t\r\n]+CoreFoundation[ \t\r\n]+REQUIRED[ \t\r\n]*\\)",
    )
    core_foundation_variable = "" if core_foundation is None else core_foundation.group(1)
    if core_foundation is None:
        yield say("Apple GitHub adapter must find CoreFoundation with REQUIRED")
    links = g.match(contents, GITHUB_BRANCH_LINKS)
    if links == "" or not g.m(links, security_variable):
        yield say("Apple GitHub adapter must link the required Security framework")
    if links == "" or not g.m(links, core_foundation_variable):
        yield say("Apple GitHub adapter must link the required CoreFoundation framework")


@rule("arch.github-win32-branch")
def github_win32_branch(g: Gate) -> Iterator[str]:
    contents = win32_branch(g)
    if contents == "":
        yield say("GitHub adapter CMake must define a WIN32 branch for ", "Windows Credential Manager")
    if not g.m(
        contents,
        "target_sources[ \t\r\n]*\\([^\\)]*better_pull_review_adapter_github[^\\)]*windows_credential_manager\\.cpp",
    ):
        yield say("Windows GitHub adapter must compile ", "src/windows_credential_manager.cpp")
    links = g.match(contents, GITHUB_BRANCH_LINKS)
    if links == "" or not g.m(links, "(^|[ \t\r\n])Advapi32([ \t\r\n]|\\))"):
        yield say("Windows GitHub adapter must link Advapi32")


@rule("arch.github-linux-branch")
def github_linux_branch(g: Gate) -> Iterator[str]:
    contents, non_linux = linux_branches(g)
    if contents == "":
        yield say("GitHub adapter CMake must define an exact Linux branch for ", "Secret Service")
    if not g.m(
        contents,
        "target_sources[ \t\r\n]*\\([^\\)]*better_pull_review_adapter_github[^\\)]*linux_secret_service\\.cpp",
    ):
        yield say("Linux GitHub adapter must compile src/linux_secret_service.cpp")
    links = g.match(contents, GITHUB_BRANCH_LINKS)
    if links == "" or not g.m(links, "LibSecret::LibSecret"):
        yield say("Linux GitHub adapter must link the imported libsecret target")
    if g.m(non_linux, "(linux_secret_service\\.cpp|LibSecret::LibSecret)"):
        yield say("Linux Secret Service source and dependency must remain Linux-only")


@rule("arch.libcrypto-link-ownership")
def libcrypto_link_ownership(g: Gate) -> Iterator[str]:
    for path in (*g.glob("src/CMakeLists.txt"), "CMakeLists.txt"):
        if not g.exists(path):
            continue
        contents = linux_branches(g)[1] if path == GITHUB_ADAPTER_CMAKE else g.read(path)
        if g.m(contents, "OpenSSL::(Crypto|SSL)"):
            yield say(f"libcrypto link ownership violation in {path}; only the Linux GitHub adapter may link Crypto")
    if g.exists("src/adapters/github/src/platform_body_digest.cpp"):
        linux, _ = linux_branches(g)
        links = g.match(linux, GITHUB_BRANCH_LINKS)
        if linux.count("OpenSSL::") != 1 or not g.m(links, "PRIVATE[ \t\r\n]+[^)]*OpenSSL::Crypto"):
            yield say("libcrypto link ownership violation: the Linux GitHub adapter must link Crypto privately")


def project_cmake_files(g: Gate) -> list[str]:
    """``src/*/CMakeLists.txt`` below the product sources, then the root's."""
    return [*g.glob("src/*/CMakeLists.txt"), "CMakeLists.txt"]


@rule("arch.github-target-declared-once")
def github_target_declared_once(g: Gate) -> Iterator[str]:
    for project_cmake_file in project_cmake_files(g):
        if project_cmake_file == GITHUB_ADAPTER_CMAKE:
            continue
        contents = g.read(project_cmake_file)
        if g.m(
            contents,
            "add_library\\([ \t\r\n]*(better_pull_review_adapter_github|BetterPullReview::AdapterGitHub)([ \t\r\n]|\\))",
        ):
            yield say(
                "GitHub adapter target must be declared only in ",
                "src/adapters/github/CMakeLists.txt, not " + project_cmake_file,
            )
        if g.m(contents, "linux_secret_service\\.cpp"):
            yield say(
                "Linux Secret Service build ownership must remain in ",
                "src/adapters/github/CMakeLists.txt, not " + project_cmake_file,
            )


CORE_APPLICATION_SUFFIXES = ("c", "cc", "cpp", "cxx", "h", "hh", "hpp", "hxx", "m", "mm")
QT_SUFFIXES = ("cc", "cpp", "cxx", "h", "hh", "hpp", "hxx", "mm")


def effect_free_region_files(g: Gate) -> list[str]:
    return g.cached(
        "effect_free_region_files",
        lambda: g.glob(
            *(f"src/core/*.{suffix}" for suffix in CORE_APPLICATION_SUFFIXES),
            *(f"src/application/*.{suffix}" for suffix in CORE_APPLICATION_SUFFIXES),
            *(f"src/adapters/qt/*.{suffix}" for suffix in QT_SUFFIXES),
        ),
    )


@rule("arch.effect-free-regions")
def effect_free_regions(g: Gate) -> Iterator[str]:
    """These also preserve approved serialization and dependency ownership;
    QJson and unapproved JSON libraries are not inherently nondeterministic."""
    for path in effect_free_region_files(g):
        contents = g.read(path)
        for pattern in (
            "QProcess",
            "QNetwork[A-Za-z0-9_]*",
            "QJson[A-Za-z0-9_]*",
            "#[ \t]*include[ \t]*[<\"](curl|nlohmann|rapidjson|boost/json)",
        ):
            if g.m(contents, pattern):
                yield say("Core/application/Qt effect-boundary violation in ", path + ": " + pattern)


STANDARD_CPP_SUFFIXES = ("c", "cc", "cpp", "cxx", "h", "hh", "hpp", "hxx")
STANDARD_CPP_PATTERNS = (
    "#[ \t]*include[ \t]*[<\"]Q",
    "#[ \t]*include[ \t]*[<\"]Qt",
    "QString",
    "QByteArray",
    "QVariant",
    "QUrl",
    "(adapters/github|github_read_contract)",
    "api\\.github\\.com",
    "/api/v3",
    "Authorization[ \t]*:",
    "Bearer[ \t]+",
    "node_id[^\r\n]*:",
)
# [[BPR-1845]] [[BPR-1846]] The one GHES avatars API address the core writes,
# once, in identity_avatar_api_prefix.
STANDARD_CPP_AVATAR_API_OWNER = "src/core/src/identity_avatar_picture.cpp"
STANDARD_CPP_AVATAR_API_LITERAL = '"/api/v3/enterprise/avatars/";'


def standard_cpp_region_files(g: Gate) -> list[str]:
    return g.glob(
        *(f"src/core/*.{suffix}" for suffix in STANDARD_CPP_SUFFIXES),
        *(f"src/application/*.{suffix}" for suffix in STANDARD_CPP_SUFFIXES),
    )


@rule("arch.ghes-avatar-api-once")
def ghes_avatar_api_once(g: Gate) -> Iterator[str]:
    for path in standard_cpp_region_files(g):
        contents = g.read(path)
        if path == STANDARD_CPP_AVATAR_API_OWNER:
            first = contents.find(STANDARD_CPP_AVATAR_API_LITERAL)
            last = contents.rfind(STANDARD_CPP_AVATAR_API_LITERAL)
            if first == -1 or first != last:
                yield say(
                    "The core writes the GHES avatars API address exactly once, in identity_avatar_api_prefix"
                )


@rule("arch.standard-cpp-regions")
def standard_cpp_regions(g: Gate) -> Iterator[str]:
    for path in standard_cpp_region_files(g):
        contents = g.read(path)
        if path == STANDARD_CPP_AVATAR_API_OWNER:
            contents = contents.replace(STANDARD_CPP_AVATAR_API_LITERAL, "")
        for pattern in STANDARD_CPP_PATTERNS:
            if g.m(contents, pattern):
                yield say("Core/application standard-C++ boundary violation in ", path + ": " + pattern)


@rule("arch.worker-executor")
def worker_executor(g: Gate) -> Iterator[str]:
    for path in ("src/app/include/bpr/app/worker_executor.hpp", "src/app/src/worker_executor.cpp"):
        if not g.exists(path):
            continue
        contents = g.read(path)
        for pattern in (
            "#[ \t]*include[ \t]*[<\"]Q",
            "(^|[^A-Za-z0-9_])Q[A-Z][A-Za-z0-9_]*([^A-Za-z0-9_]|$)",
            "#[ \t]*include[ \t]*[<\"][^>\"]*adapters/(github|git|sqlite|ai)",
            "(^|[^A-Za-z0-9_])[A-Za-z0-9_]+_(provider|transport|profile|vault|credential_manager|secret_service|keychain)([^A-Za-z0-9_]|$)",
            "(^|[^A-Za-z0-9_])(github_credential_[A-Za-z0-9_]*|git_process_[A-Za-z0-9_]*|sqlite3)([^A-Za-z0-9_]|$)",
        ):
            if g.m(contents, pattern):
                yield say("Worker executor Qt/provider boundary violation in ", path + ": " + pattern)
