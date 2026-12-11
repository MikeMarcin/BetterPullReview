"""Architecture gate, part 5: the GitHub CLI process runner and its callers
(the former CMake gate, lines 3842-4955)."""

from __future__ import annotations

from collections.abc import Iterator

from .arch_common import (
    GITHUB_CLI_TRANSPORT,
    GITHUB_PROCESS_INTERFACE,
    GITHUB_PROCESS_RUNNER,
    GITHUB_PROCESS_RUNNER_INTERFACE,
    Gate,
    cmake_list,
    compact,
    count,
    find,
    rule,
    say,
    substring,
)

RUNNER = GITHUB_PROCESS_RUNNER


@rule("arch.github-process-standard-headers")
def github_process_standard_headers(g: Gate) -> Iterator[str]:
    for header in (GITHUB_PROCESS_INTERFACE, GITHUB_PROCESS_RUNNER_INTERFACE):
        contents = g.read(header)
        for pattern in (
            "#[ \t]*include[ \t]*[<\"]Q",
            "#[ \t]*include[ \t]*[<\"]Qt",
            "(^|[^A-Za-z0-9_])Q[A-Z][A-Za-z0-9_]*",
            "#[ \t]*include[ \t]*[<\"](windows\\.h|process\\.h|spawn\\.h|sys/wait\\.h)",
            "(^|[^A-Za-z0-9_])(pid_t|HANDLE|PROCESS_INFORMATION|STARTUPINFO[A-Z]?|FILE)([^A-Za-z0-9_]|$)",
            "std::string[ \t\r\n]+StandardError([^A-Za-z0-9_]|$)",
            "(^|[^A-Za-z0-9_])(Authorization|GH_TOKEN|GITHUB_TOKEN|GH_ENTERPRISE_TOKEN|GITHUB_ENTERPRISE_TOKEN)([^A-Za-z0-9_]|$)",
        ):
            if g.m(contents, pattern):
                yield say(
                    "GitHub CLI process interface must remain standard C++ and ",
                    f"effect-free in {header}: ",
                    pattern,
                )


class Runner:
    """The runner's texts as the script derived them, read once per run."""

    def __init__(self, g: Gate):
        self.interface = g.read(GITHUB_PROCESS_RUNNER_INTERFACE)
        self.contents = g.read(RUNNER)
        self.compact = compact(g, self.contents)
        # The script's comment stripping took a `/*` or `//` inside a literal
        # for a comment; the engine's lexer view does not.
        self.code_compact = g.view(RUNNER, "code_compact")


def runner(g: Gate) -> Runner:
    # The script read the interface headers first; a missing one stopped it.
    g.read(GITHUB_PROCESS_INTERFACE)
    return g.cached("github_process_runner", lambda: Runner(g))


REQUEST_SHAPE_PATTERNS = (
    "valid_request_shape\\( const github_cli_process_request& (request|aRequest)(, const std::string_view aLocalGitDirectory)?\\) noexcept -> bool",
    "(request|aRequest)\\.Executable\\.empty\\(\\)",
    "(request|aRequest)\\.Executable\\.size\\(\\) > github_cli_process_max_path_bytes",
    "contains_nul\\((request|aRequest)\\.Executable\\)",
    "(request|aRequest)\\.WorkingDirectory\\.empty\\(\\)",
    "(request|aRequest)\\.WorkingDirectory\\.size\\(\\) > github_cli_process_max_path_bytes",
    "contains_nul\\((request|aRequest)\\.WorkingDirectory\\)",
    "(request|aRequest)\\.Arguments\\.empty\\(\\)",
    "(request|aRequest)\\.Arguments\\.size\\(\\) > github_cli_process_max_argument_count",
    "(request|aRequest)\\.Environment\\.size\\(\\) > github_cli_process_max_environment_count",
    "(request|aRequest)\\.StandardInputLimit == 0",
    "(request|aRequest)\\.StandardInputLimit > github_cli_process_max_standard_input_bytes",
    "(request|aRequest)\\.StandardInput\\.size\\(\\) > (request|aRequest)\\.StandardInputLimit",
    "(request|aRequest)\\.StandardOutputLimit == 0",
    "(request|aRequest)\\.StandardOutputLimit > github_cli_process_max_standard_output_bytes",
    "(request|aRequest)\\.StandardErrorLimit == 0",
    "(request|aRequest)\\.StandardErrorLimit > github_cli_process_max_standard_error_bytes",
    "(request|aRequest)\\.Timeout <= std::chrono::milliseconds::zero\\(\\)",
    "(request|aRequest)\\.Timeout > std::chrono::duration_cast<std::chrono::milliseconds>\\( github_cli_process_max_timeout\\)",
    "(request|aRequest)\\.ReapTimeout <= std::chrono::milliseconds::zero\\(\\)",
    "(request|aRequest)\\.ReapTimeout > std::chrono::duration_cast<std::chrono::milliseconds>\\( github_cli_process_max_reap_timeout\\)",
    "argument\\.empty\\(\\)",
    "argument\\.size\\(\\) > github_cli_process_max_argument_bytes",
    "contains_nul\\(argument\\)",
    "add_bounded\\( (argument_bytes|argumentBytes), argument\\.size\\(\\), github_cli_process_max_arguments_bytes\\)",
    "entry\\.Name\\.size\\(\\) > github_cli_process_max_environment_name_bytes",
    "valid_environment_name\\(entry\\.Name\\)",
    "entry\\.Value\\.size\\(\\) > github_cli_process_max_environment_value_bytes",
    "contains_nul\\(entry\\.Value\\)",
    "add_bounded\\( (environment_bytes|environmentBytes), entry\\.Name\\.size\\(\\), github_cli_process_max_environment_bytes\\)",
    "add_bounded\\( (environment_bytes|environmentBytes), entry\\.Value\\.size\\(\\), github_cli_process_max_environment_bytes\\)",
    "equal_environment_names\\( entry\\.Name, (request|aRequest)\\.Environment\\[prior\\]\\.Name\\)",
    "!(has_empty_path|hasEmptyPath|hasAdmittedPath) \\|\\| !(has_system_root|hasSystemRoot)",
)

FORBIDDEN_REQUEST_SHAPE_PATTERNS = (
    "(QString|QByteArray|QFileInfo|QDir|decode_utf8)",
    "std::(string|vector|deque|list|map|unordered_[a-z_]+|set)([^A-Za-z0-9_]|$)",
    "std::(make_unique|make_shared|allocate_shared)[ \t]*[<(]",
    "(^|[^A-Za-z0-9_])(new|malloc|calloc|realloc|aligned_alloc)[ \t\r\n]*(\\(|[A-Za-z_])",
    "\\.(reserve|resize|assign|append|push_back|emplace|emplace_back)[ \t\r\n]*\\(",
    "(^|[^A-Za-z0-9_])(try|throw)([^A-Za-z0-9_]|$)",
)


@rule("arch.github-process-request-shape")
def github_process_request_shape(g: Gate) -> Iterator[str]:
    r = runner(g)
    start = find(r.compact, "auto contains_nul(")
    end = find(r.compact, "[[nodiscard]] auto decode_utf8(")
    if start == -1 or end == -1 or not start < end:
        yield say(
            "GitHub CLI process runner must define bounded allocation-free ",
            "pre-copy helper and request-shape validation",
        )
    shape = substring(r.compact, start, end - start)
    for pattern in REQUEST_SHAPE_PATTERNS:
        if not g.m(shape, pattern):
            yield say(
                "GitHub CLI pre-copy request-shape validation must retain all ",
                "path, argument, environment, stream, and deadline bounds: ",
                pattern,
            )
    for pattern in FORBIDDEN_REQUEST_SHAPE_PATTERNS:
        if g.m(shape, pattern):
            yield say(
                "GitHub CLI pre-copy request-shape validation must remain ",
                "allocation-free and non-throwing: ",
                pattern,
            )
    if not g.m(r.compact, "if[ ]*\\(total > limit \\|\\| amount > limit - total\\) \\{ return false; \\}") and not g.m(
        r.compact, "if[ ]*\\(aTotal > aLimit \\|\\| aAmount > aLimit - aTotal\\) \\{ return false; \\}"
    ):
        yield say("GitHub CLI aggregate pre-copy bounds must reject overflow before ", "subtraction")
    if not g.m(
        r.compact,
        "if[ ]*\\(!valid_request_shape\\((request|aRequest)(, LocalGitDirectory)?\\)\\).*github_cli_process_failure::invalid_request.*if[ ]*\\((stop|aStop)\\.stop_requested\\(\\)\\).*github_cli_process_failure::cancelled.*std::shared_ptr<process_work_item> item; try \\{ item = std::make_shared<process_work_item>\\(\\); item->Request = (request|aRequest);",
    ):
        yield say(
            "GitHub CLI worker must validate request shape and cancellation ",
            "before allocating or copying the work item",
        )
    if count(g, r.compact, "item->Request = (request|aRequest)") != 1:
        yield say("GitHub CLI worker must have exactly one guarded request-copy site")


RUNNER_PATTERNS = (
    "#[ \t]*include[ \t]*[<\"]QProcess[>\"]",
    "#[ \t]*include[ \t]*[<\"]QProcessEnvironment[>\"]",
    "setProgram[ \t\r\n]*\\(",
    "setArguments[ \t\r\n]*\\(",
    "setProcessEnvironment[ \t\r\n]*\\(",
    "setWorkingDirectory[ \t\r\n]*\\(",
    "\"\\.git\"",
    "equal_environment_names[ \t\r\n]*\\([ \t\r\n]*entry\\.Name[ \t\r\n]*,[ \t\r\n]*\"PATH\"[ \t\r\n]*\\)",
    "equal_environment_names[ \t\r\n]*\\([ \t\r\n]*entry\\.Name[ \t\r\n]*,[ \t\r\n]*\"SystemRoot\"[ \t\r\n]*\\)",
    "QProcess::SeparateChannels",
    "QProcess::ManagedInputChannel",
    "write[ \t\r\n]*\\(",
    "closeWriteChannel[ \t\r\n]*\\(",
    "setReadChannel[ \t\r\n]*\\(",
    "read[ \t\r\n]*\\(",
    "waitForStarted[ \t\r\n]*\\(",
    "waitForReadyRead[ \t\r\n]*\\(",
    "std::make_unique<QProcess>[ \t\r\n]*\\(",
    "(^|[^A-Za-z0-9_])StandardInputLimit([^A-Za-z0-9_]|$)",
    "(^|[^A-Za-z0-9_])StandardOutputLimit([^A-Za-z0-9_]|$)",
    "(^|[^A-Za-z0-9_])StandardErrorLimit([^A-Za-z0-9_]|$)",
    "(^|[^A-Za-z0-9_])Timeout([^A-Za-z0-9_]|$)",
    "(^|[^A-Za-z0-9_])ReapTimeout([^A-Za-z0-9_]|$)",
)

WINDOWS_ENVIRONMENT_PATTERNS = (
    "#if[ \t]+defined[ \t]*\\([ \t]*_WIN32[ \t]*\\)",
    "bool[ \t]+(has_empty_path|hasEmptyPath|hasAdmittedPath)[ \t]*=[ \t]*false",
    "bool[ \t]+(has_system_root|hasSystemRoot)[ \t]*=[ \t]*false",
    "(has_empty_path|hasEmptyPath|hasAdmittedPath)[ \t]*=[ \t]*entry\\.Value\\.empty[ \t\r\n]*\\([ \t]*\\)",
    "(has_system_root|hasSystemRoot)[ \t]*=[ \t]*![ \t]*entry\\.Value\\.empty[ \t\r\n]*\\([ \t]*\\)",
    "![ \t]*(has_empty_path|hasEmptyPath|hasAdmittedPath)[ \t]*\\|\\|[ \t]*![ \t]*(has_system_root|hasSystemRoot)",
)

UNIX_CONTAINMENT_PATTERNS = (
    "setUnixProcessParameters[ \t\r\n]*\\(",
    "QProcess::UnixProcessFlag::CloseFileDescriptors",
    "QProcess::UnixProcessFlag::DisableCoreDumps",
    "QProcess::UnixProcessFlag::ResetSignalHandlers",
    "QProcess::UnixProcessFlag::CreateNewSession",
    "QProcess::started",
    "(process_pointer|processPointer)->processId[ \t\r\n]*\\(",
    "kill_process_group_and_reap[ \t\r\n]*\\(",
    "finish_background_reap[ \t\r\n]*\\(",
)


@rule("arch.github-process-runner-launch")
def github_process_runner_launch(g: Gate) -> Iterator[str]:
    r = runner(g)
    for pattern in RUNNER_PATTERNS:
        if not g.m(r.contents, pattern):
            yield say(
                "GitHub CLI process runner must retain explicit program, ",
                "argument, empty-environment, neutral-directory, separate-stream, ",
                "bounded-I/O, timeout, kill, and reap handling: ",
                pattern,
            )
    for pattern in WINDOWS_ENVIRONMENT_PATTERNS:
        if not g.m(r.contents, pattern):
            yield say(
                "GitHub CLI process runner must retain explicit Windows empty ",
                "PATH and non-empty SystemRoot validation: ",
                pattern,
            )
    for pattern in UNIX_CONTAINMENT_PATTERNS:
        if not g.m(r.contents, pattern):
            yield say(
                "GitHub CLI process runner must retain Unix child hardening and ",
                "initial process-group kill/reap containment: ",
                pattern,
            )


@rule("arch.github-process-runner-group")
def github_process_runner_group(g: Gate) -> Iterator[str]:
    r = runner(g)
    if not g.m(
        r.compact,
        "process->start\\(\\); \\*(process_group_id|processGroupId) = resolve_process_group\\( \\*process, \\*(process_group_id|processGroupId)\\); for[ ]*\\(;;\\) \\{ \\*(process_group_id|processGroupId) = resolve_process_group\\( \\*process, \\*(process_group_id|processGroupId)\\); if[ ]*\\(const auto failure = (terminal_failure|terminalFailure)\\(\\); failure\\.has_value\\(\\)\\)",
    ):
        yield say(
            "GitHub CLI process runner must resolve the initial process group ",
            "immediately after start and before every startup-loop terminal check",
        )
    if not g.m(
        r.compact,
        "process_support::finish_background_reap\\( \\*aExecution\\.AwaitingReap, aExecution\\.ProcessGroupId, github_cli_process_max_reap_timeout, tree_kill_for\\(TestSeam\\)\\);",
    ):
        yield say(
            "GitHub CLI background reap must be the shared bounded reap, given ",
            "the longest reap a request may ask for",
        )
    if not g.m(
        r.compact,
        "const auto (process_group_id|processGroupId) = resolve_process_group\\(\\*(process|aProcess), (known_process_group_id|aKnownProcessGroupId)\\); if[ ]*\\( (process_support::)?kill_process_group_and_reap\\( \\*(process|aProcess), (process_group_id|processGroupId), (reap_timeout|aReapTimeout)(, (kill_tree|aKillTree))?\\)\\)",
    ):
        yield say(
            "GitHub CLI failed execution must resolve initial process-group ",
            "ownership before bounded reap or quarantine handoff",
        )
    if (
        not g.m(r.compact, "const auto (process_group_id|processGroupId) = std::make_shared<qint64>\\(0\\);")
        or not g.m(
            r.compact,
            "QObject::connect\\( process\\.get\\(\\), &QProcess::started, process\\.get\\(\\), \\[[ ]*(process_pointer|processPointer) = process\\.get\\(\\), (process_group_id|processGroupId)[ ]*\\]\\(\\) noexcept \\{ \\*(process_group_id|processGroupId) = (process_pointer|processPointer)->processId\\(\\); \\}, Qt::DirectConnection\\);",
        )
        or not g.m(
            r.compact,
            "QObject::connect\\( process\\.get\\(\\), &QProcess::finished, process\\.get\\(\\), \\[[ ]*(process_group_id|processGroupId)[ ]*\\]\\( const int, const QProcess::ExitStatus\\) noexcept \\{ kill_process_group\\(\\*(process_group_id|processGroupId)\\); \\}, Qt::DirectConnection\\);",
        )
    ):
        yield say(
            "GitHub CLI process signals must capture stable process-group state ",
            "by value and synchronously kill that group on finish",
        )
    finished = find(r.compact, "&QProcess::finished")
    start = find(r.compact, "process->start();")
    if finished == -1 or start == -1 or not finished < start:
        yield say(
            "GitHub CLI finished process-group cleanup must be connected before ",
            "process start",
        )
    if not g.m(
        r.compact,
        "kill_process_group\\(\\*(process_group_id|processGroupId)\\); return \\{ \\.Result = github_cli_process_success",
    ):
        yield say(
            "GitHub CLI process runner must repeat initial process-group cleanup ",
            "immediately before publishing success",
        )


WORKER_PATTERNS = cmake_list(
    "class[ \t]+process_worker[ \t]+final",
    "process_support::serialized_process_lane<process_lane_traits>[ \t\r\n]+Lane;",
    "Lane\\.submit[ \t\r\n]*\\([ \t\r\n]*item[ \t\r\n]*,[ \t\r\n]*(request|aRequest)\\.ReapTimeout[ \t\r\n]*\\)",
    "item->Deadline[ \t\r\n]*=[ \t\r\n]*clock::now[ \t\r\n]*\\([ \t]*\\)[ \t\r\n]*\\+[ \t\r\n]*(request|aRequest)\\.Timeout",
    "std::unique_ptr<process_worker>[ \t\r\n]+Worker",
    "Worker[ \t\r\n]*=[ \t\r\n]*std::make_unique<process_worker>[ \t\r\n]*\\(",
    "std::mutex[ \t\r\n]+WorkerMutex",
)


@rule("arch.github-process-runner-worker")
def github_process_runner_worker(g: Gate) -> Iterator[str]:
    r = runner(g)
    for pattern in WORKER_PATTERNS:
        if not g.m(r.contents, pattern):
            yield say(
                "GitHub CLI process runner must retain its runner-owned, ",
                "serialized, joined worker lifecycle: ",
                pattern,
            )
    owners = count(g, r.contents, "std::unique_ptr<process_worker>")
    constructions = count(g, r.contents, "std::make_unique<process_worker>[ \t\r\n]*\\(")
    threads = count(g, r.contents, "std::thread[ \t\r\n]+[A-Za-z_][A-Za-z0-9_]*")
    runner_constructions = count(g, r.code_compact, "make_qprocess_github_cli_process_runner ?\\(")
    if (
        g.m(r.contents, "github_cli_process_runner_test_seam[ \t\r\n]*\\*")
        or g.m(r.interface, "github_cli_process_runner_test_seam[ \t\r\n]*\\*")
        or not g.m(
            r.interface,
            "make_github_cli_process_runner[ \t\r\n]*\\([ \t\r\n]*\\)[ \t\r\n]*->[ \t\r\n]*std::unique_ptr<github_cli_process_port>",
        )
        or not g.m(
            r.interface,
            "make_github_cli_process_runner_for_test[ \t\r\n]*\\([ \t\r\n]*std::shared_ptr<github_cli_process_runner_test_seam>[ \t\r\n]+(test_seam|aTestSeam)[ \t\r\n]*\\)",
        )
        or not g.m(
            r.compact,
            "auto make_github_cli_process_runner\\(\\) -> std::unique_ptr<github_cli_process_port> \\{ return make_qprocess_github_cli_process_runner\\(nullptr\\); \\}",
        )
        or not g.m(
            r.compact,
            "auto make_github_cli_process_runner_for_test\\( std::shared_ptr<github_cli_process_runner_test_seam> (test_seam|aTestSeam)\\) -> std::unique_ptr<github_cli_process_port> \\{ return make_qprocess_github_cli_process_runner\\( std::move\\((test_seam|aTestSeam)\\)\\); \\}",
        )
        or not g.m(
            r.interface,
            "make_github_cli_git_acquisition_process_runner[ \t\r\n]*\\([ \t\r\n]*github_cli_process_file_limits[ \t\r\n]+aFileLimits[ \t\r\n]*\\)[ \t\r\n]*->[ \t\r\n]*std::unique_ptr<github_cli_process_port>",
        )
        or not g.m(
            r.compact,
            "auto make_github_cli_git_acquisition_process_runner\\( ?github_cli_process_file_limits aFileLimits\\) -> std::unique_ptr<github_cli_process_port> \\{",
        )
        or not g.m(r.compact, "return make_qprocess_github_cli_process_runner\\( ?nullptr, std::move\\(aFileLimits\\)\\); \\}")
        or runner_constructions != 5
    ):
        yield say(
            "GitHub CLI production factory must remain nullary while the explicit ",
            "test factory and asynchronous worker retain shared seam ownership, ",
            "and the Git-acquisition factory must take only file limits and no seam",
        )
    if (
        owners != 1
        or constructions != 1
        or threads != 0
        or not g.m(
            r.compact,
            "private: std::shared_ptr<github_cli_process_runner_test_seam> TestSeam; github_cli_process_file_limits FileLimits; std::mutex WorkerMutex; std::unique_ptr<process_worker> Worker; \\};",
        )
    ):
        yield say(
            "GitHub CLI process worker must have exactly one owner, the concrete ",
            "runner instance",
        )
    if not g.m(
        r.compact,
        "if[ ]*\\( (shutdown_requested|aShutdownRequested)\\.load\\([^;]*\\) \\|\\| (stop|aStop)\\.stop_requested\\(\\)\\) \\{ return failed\\( github_cli_process_failure::cancelled\\); \\} if[ ]*\\(clock::now\\(\\) >= (deadline|aDeadline)\\) \\{ return failed\\(github_cli_process_failure::timeout\\); \\} process->start\\(\\);",
    ):
        yield say(
            "GitHub CLI process runner must check shutdown, cancellation, and ",
            "the absolute deadline immediately before process start",
        )
    if count(g, r.contents, "process->start[ \t\r\n]*\\(") != 1:
        yield say("GitHub CLI process runner must have exactly one guarded process ", "start site")
    for pattern in (
        "std::unique_ptr<QProcess>[ \t\r\n]+AwaitingReap",
        "\\.AwaitingReap[ \t\r\n]*=[ \t\r\n]*std::move[ \t\r\n]*\\([ \t\r\n]*(process|aProcess)[ \t\r\n]*\\)",
        "process_support::finish_background_reap[ \t\r\n]*\\([ \t\r\n]*\\*aExecution\\.AwaitingReap",
    ):
        if not g.m(r.contents, pattern):
            yield say(
                "GitHub CLI process runner must retain quarantine ownership until ",
                "a failed bounded reap completes: ",
                pattern,
            )
    if count(g, r.contents, "github_cli_process_failure::reap_failure") != 2:
        yield say(
            "GitHub CLI process runner must retain exactly the bounded-reap and ",
            "shared-lane reap_failure sites",
        )
    for pattern in (
        "std::array<char,[ \t\r\n]*16U[ \t]*\\*[ \t]*1024U>[ \t\r\n]+buffer",
        "const[ \t]+auto[ \t]+remaining[ \t\r\n]*=[ \t\r\n]*(limit|aLimit)[ \t\r\n]*-[ \t\r\n]*(consumed|aConsumed)",
        "std::min<std::size_t>[ \t\r\n]*\\([ \t\r\n]*buffer\\.size[ \t\r\n]*\\([ \t]*\\)[ \t\r\n]*,[ \t\r\n]*remaining[ \t\r\n]*\\+[ \t\r\n]*1U[ \t\r\n]*\\)",
        "(process|aProcess)\\.read[ \t\r\n]*\\([ \t\r\n]*buffer\\.data[ \t\r\n]*\\([ \t]*\\)[ \t\r\n]*,[ \t\r\n]*static_cast<qint64>[ \t\r\n]*\\([ \t\r\n]*requested[ \t\r\n]*\\)[ \t\r\n]*\\)",
        "(byte_count|byteCount)[ \t\r\n]*>[ \t\r\n]*remaining",
        "(consumed|aConsumed)[ \t\r\n]*\\+=[ \t\r\n]*(byte_count|byteCount)",
    ):
        if not g.m(r.contents, pattern):
            yield say(
                "GitHub CLI process runner must retain bounded fixed-buffer ",
                "remaining-plus-one channel reads: ",
                pattern,
            )


def reject(g: Gate, contents: str, pattern: str, surface: str) -> Iterator[str]:
    """``reject_github_process_runner_surface``."""
    if g.m(contents, pattern):
        yield say(f"Forbidden {surface} surface in ", f"{RUNNER}: {pattern}")


LAUNCH_RESTRICTION = "process->setCreateProcessArgumentsModifier([&inheritance, aFailStandardHandleList](QProcess::CreateProcessArguments* const aArguments) { if (aFailStandardHandleList) { aArguments->startupInfo->hStdError = nullptr; } inheritance.apply(aArguments->startupInfo, aArguments->flags, aArguments->inheritHandles); });"

SPOOL_PATTERN = "if[ \t\r\n]*\\([ \t\r\n]*!aFileLimits\\.StandardOutputFile\\.empty\\(\\)[ \t\r\n]*\\)[ \t\r\n]*\\{[ \t\r\n]*process->setStandardOutputFile\\([ \t\r\n]*QString::fromStdString\\(aFileLimits\\.StandardOutputFile\\.string\\(\\)\\),[ \t\r\n]*QIODevice::Truncate\\);[ \t\r\n]*\\}"
SPOOL_CODE = "if \\(!aFileLimits\\.StandardOutputFile\\.empty\\(\\)\\) \\{ process->setStandardOutputFile\\(QString::fromStdString\\(aFileLimits\\.StandardOutputFile\\.string\\(\\)\\), QIODevice::Truncate\\); \\}"


@rule("arch.github-process-runner-surface")
def github_process_runner_surface(g: Gate) -> Iterator[str]:
    r = runner(g)
    contents = r.contents
    code = r.code_compact
    yield from reject(
        g,
        contents,
        "(startCommand|splitCommand|setNativeArguments|startDetached|QProcess::execute)",
        "shell/raw-command",
    )
    without_restriction = code.replace(LAUNCH_RESTRICTION, "")
    removed = len(code.encode("utf-8", errors="surrogateescape")) - len(
        without_restriction.encode("utf-8", errors="surrogateescape")
    )
    if (
        removed != len(LAUNCH_RESTRICTION.encode())
        or not g.m(code, "#[ ]?include \"bpr/platform/windows_standard_handles\\.hpp\"")
        or not g.m(code, "bpr::platform::windows_standard_handles::launch_restriction inheritance;")
        or not g.m(
            code,
            "if \\(!inheritance\\.restricted\\(\\)\\) \\{ return failed\\(github_cli_process_failure::start_failure\\); \\}",
        )
    ):
        yield say(
            "GitHub CLI process runner must restrict every Windows launch to its ",
            "standard handles with exactly one platform launch restriction, and ",
            "refuse a child started without it",
        )
    if g.m(without_restriction, "setCreateProcessArgumentsModifier"):
        yield say(
            "Forbidden shell/raw-command surface in ",
            f"{RUNNER}: a process-creation modifier other ",
            "than the platform launch restriction",
        )
    if count(g, code, "make_github_cli_git_acquisition_process_runner") != 1 or not g.m(
        code,
        "auto make_github_cli_git_acquisition_process_runner\\( ?github_cli_process_file_limits aFileLimits\\) -> std::unique_ptr<github_cli_process_port> \\{ if \\(!aFileLimits\\.StandardOutputFile\\.empty\\(\\) && \\(aFileLimits\\.StandardOutputFile\\.parent_path\\(\\) != aFileLimits\\.Directory \\|\\| std::filesystem::exists\\(aFileLimits\\.StandardOutputFile\\)\\)\\) \\{ return nullptr; \\} if \\(aFileLimits\\.MaximumFileBytes == 0U \\|\\| aFileLimits\\.MaximumFileBytes > 32U \\* 1024U \\* 1024U \\|\\| !aFileLimits\\.Directory\\.is_absolute\\(\\) \\|\\| aFileLimits\\.MaximumDirectoryBytes == 0U \\|\\| aFileLimits\\.MaximumDirectoryEntries == 0U \\|\\| aFileLimits\\.MaximumDirectoryEntries > 256U\\) \\{ return nullptr; \\} return make_qprocess_github_cli_process_runner\\( ?nullptr, std::move\\(aFileLimits\\)\\); \\}",
    ):
        yield say(
            "GitHub CLI Git-acquisition factory must refuse, in its own body, a ",
            "spool outside its store or over an existing file, a zero or oversized ",
            "per-file limit, a relative store, and missing store thresholds",
        )
    if (
        count(g, code, "ManagedClone = true") != 1
        or not g.m(
            code,
            "auto make_github_cli_managed_clone_process_runner\\(const std::filesystem::path& aGit\\) -> std::unique_ptr<github_cli_process_port> \\{ return make_qprocess_github_cli_process_runner\\(nullptr, \\{ \\.MaximumFileBytes = 0U, \\.Directory = \\{ \\}, \\.MaximumDirectoryBytes = 0U, \\.MaximumDirectoryEntries = 0U, \\.StandardOutputFile = \\{ \\}, \\.DiscardStandardOutput = true, \\.LocalGitExecutable = aGit, \\.ManagedClone = true \\}\\); \\}",
        )
        or not g.m(
            code,
            "item->Deadline = clock::now\\(\\) \\+ aRequest\\.Timeout; if \\(ManagedClone\\) \\{ item->Deadline = clock::now\\(\\) \\+ std::chrono::duration_cast<clock::duration>\\(github_cli_managed_clone_no_deadline\\); \\}",
        )
    ):
        yield say(
            "GitHub CLI kept-clone factory must take no limit, spool or seam and ",
            "be the only code that marks a runner as a kept clone's, and only that ",
            "mark may lift a launch's deadline",
        )
    # The kept-runner sweep (CMake lines 4637-4727) is its own rule; the
    # remaining checks follow it in the script and read nothing it changes.
    channel_view = contents
    if g.m(code, SPOOL_CODE):
        if count(g, code, "setStandardOutputFile") != 1 or not g.m(
            code,
            SPOOL_CODE
            + " #if defined\\(Q_OS_UNIX\\) process->setChildProcessModifier\\(\\[limit = aFileLimits\\.MaximumFileBytes, child = process\\.get\\(\\)\\] \\{ if \\(limit != 0U\\) \\{ const rlimit fileLimit\\{ static_cast<rlim_t>\\(limit\\), static_cast<rlim_t>\\(limit\\) \\}; if \\(::setrlimit\\(RLIMIT_FSIZE, &fileLimit\\) != 0\\) \\{ child->failChildProcessModifier\\(\"file size limit\", errno\\); \\} \\} bpr::platform::unix_descriptor_sweep::bound\\(\\); \\}\\);",
        ):
            yield say(
                "GitHub CLI process runner may spool standard output only once, ",
                "into a new file inside its admitted store, and only where the same ",
                "child sets RLIMIT_FSIZE",
            )
        channel_view = g.replace(contents, SPOOL_PATTERN, "")
    yield from reject(
        g,
        channel_view,
        "(QProcess::(ForwardedChannels|ForwardedOutputChannel|ForwardedErrorChannel|MergedChannels)|setProcessChannelMode[ \t\r\n]*\\([ \t\r\n]*QProcess::(Forwarded|Merged)|setStandardOutputProcess|setStandard(Input|Output|Error)File)",
        "forwarded, merged, or file-redirected process channel",
    )
    selected = g.replace(
        contents,
        "(process|aProcess)(\\.|->)[ \t\r\n]*setReadChannel[ \t\r\n]*\\([ \t\r\n]*channel[ \t\r\n]*\\)",
        "",
    )
    selected = g.replace(
        selected,
        "process(\\.|->)[ \t\r\n]*setReadChannel[ \t\r\n]*\\([ \t\r\n]*QProcess::StandardOutput[ \t\r\n]*\\)",
        "",
    )
    if g.m(selected, "setReadChannel[ \t\r\n]*\\("):
        yield say("Forbidden unselected process channel selection surface in ", RUNNER)
    bounded = g.replace(
        contents,
        "(process|aProcess)\\.read[ \t\r\n]*\\([ \t\r\n]*buffer\\.data[ \t\r\n]*\\([ \t]*\\)[ \t\r\n]*,[ \t\r\n]*static_cast<qint64>[ \t\r\n]*\\([ \t\r\n]*requested[ \t\r\n]*\\)[ \t\r\n]*\\)",
        "",
    )
    if g.m(bounded, "\\.[ \t\r\n]*read(All|Line)?[ \t\r\n]*\\("):
        yield say("Forbidden unselected raw process channel read surface in ", RUNNER)
    yield from reject(
        g,
        contents,
        "(\\.detach[ \t\r\n]*\\(|Worker\\.release[ \t\r\n]*\\(|new[ \t\r\n]+process_worker|static[ \t\r\n]+([^;\r\n]*[ \t\r\n]+)?process_worker|(^|[\r\n])[ \t]*process_worker[ \t]+[A-Za-z_][A-Za-z0-9_]*[ \t]*[;={])",
        "global, detached, or leaked process worker",
    )
    yield from reject(
        g,
        contents,
        "(process\\.reset[ \t\r\n]*\\(|delete[ \t\r\n]+process|AwaitingReap\\.release[ \t\r\n]*\\(|new[ \t\r\n]+QProcess|(^|[;{}\r\n])[ \t]*QProcess[ \t]+[A-Za-z_][A-Za-z0-9_]*[ \t]*[;={])",
        "premature process ownership release",
    )
    local_view = g.replace(contents, "process_worker[ \t]*\\*[ \t]*worker[ \t]*=[ \t]*nullptr", "")
    if g.m(local_view, "(std::shared_ptr<process_worker>|process_worker[ \t]*\\*)"):
        yield say("Forbidden unowned or shared process worker lifetime in ", RUNNER)
    yield from reject(
        g,
        contents,
        "(QProcessEnvironment::systemEnvironment|QProcessEnvironment::InheritFromParent|processEnvironment[ \t\r\n]*\\(|qgetenv[ \t\r\n]*\\(|qEnvironmentVariable[A-Za-z0-9_]*[ \t\r\n]*\\(|(^|[^A-Za-z0-9_])(getenv|secure_getenv|_wgetenv|environ)([^A-Za-z0-9_]|$))",
        "inherited or ambient environment",
    )
    yield from reject(g, contents, "errorString[ \t\r\n]*\\(", "raw process error-string exposure")
    credential_view = r.compact.replace(
        'constexpr std::array<std::string_view, 4U> credential_environment_names{ "GH_TOKEN", "GITHUB_TOKEN", "GH_ENTERPRISE_TOKEN", "GITHUB_ENTERPRISE_TOKEN" };',
        "",
    )
    if g.m(
        credential_view,
        "(\"--(auth-token|with-token|token|include|cache|verbose|debug|jq|template|paginate|slurp|preview|field|raw-field|silent)\"|(^|[^A-Za-z0-9_])(Authorization|GH_TOKEN|GITHUB_TOKEN|GH_ENTERPRISE_TOKEN|GITHUB_ENTERPRISE_TOKEN|GH_DEBUG)([^A-Za-z0-9_]|$))",
    ):
        yield say(f"Forbidden credential, status-output, cache, or debug surface in {RUNNER}")
    if g.m(r.compact, "credential_environment_names"):
        for fragment in (
            "std::ranges::any_of(credential_environment_names,",
            "equal_environment_names(entry.Name, aName)",
            "item->Capture = std::move(aCapture)",
            "item->Credential = std::move(aCredential)",
            "aCapture.get()",
            "aCredential->view()",
            "outputFilter->finish",
            "capture->finish_credential()",
        ):
            if fragment not in r.compact:
                yield say(f"GitHub CLI sensitive ownership contract missing: {fragment}")
    yield from reject(
        g,
        contents,
        "(std::(cout|cerr|clog)|(^|[^A-Za-z0-9_])(printf|fprintf|puts|fputs|perror|syslog|os_log|NSLog|qDebug|qInfo|qWarning|qCritical|qFatal)[ \t\r\n]*\\(|spdlog)",
        "logging/printing",
    )


KEPT_RUNNER_MARKERS = (
    "WithoutFileLimit",
    "fetch_into_linked_clone",
    "make_github_cli_managed_clone_process_runner",
    '"update-ref"',
)


@rule("arch.github-kept-runner")
def github_kept_runner(g: Gate) -> Iterator[str]:
    """[[BPR-2499]] Only the kept clone and the reviewer's Fetch the full head
    reach the kept clone's runner and the linked clone."""
    runner(g)
    for source in g.glob("src/*.cpp", "src/*.hpp", "src/*.mm"):
        where = g.absolute(source)
        if g.m(where, "/src/adapters/github/src/github_cli_process_runner\\.(cpp|hpp)$"):
            continue
        if g.prefilter:
            # The lexer and compaction leave a space where they remove text.
            # Every finding needs one of these intact tokens in the raw source.
            raw = g.read(source)
            if not any(marker in raw for marker in KEPT_RUNNER_MARKERS):
                continue
        code = g.view(source, "code_compact")
        if g.m(code, "WithoutFileLimit"):
            yield say(
                "A workspace delta always keeps the per-file limit: the reviewer's ",
                "Fetch the full head fetches into the linked clone instead ([[BPR-2499]])",
            )
        linked = count(g, code, "fetch_into_linked_clone ?\\(")
        if (
            linked > 0
            and not g.m(where, "/src/application/include/bpr/application/git_smart_transport_port\\.hpp$")
            and not g.m(where, "/src/adapters/github/src/(github_provider|gh_cli_git_smart_transport)\\.cpp$")
            and not (g.m(where, "/src/application/src/epoch_host_review_reads\\.cpp$") and linked == 1)
        ):
            yield say(
                "Only the reviewer's Fetch the full head (the host's fetch_full_head) ",
                "may write to a reviewer's linked clone ([[BPR-2499]])",
            )
        if g.m(where, "/src/adapters/github/src/gh_cli_git_smart_transport\\.cpp$"):
            for update in g.matchall_items(code, "\"update-ref\"[^}]*}"):
                if not g.m(update, "\"refs/bpr/pull/\"") and not g.m(update, "\"--no-deref\", linked_clone_ref\\(\\)"):
                    yield say(
                        "The GitHub CLI Git transport names a fetched head only by a ",
                        "refs/bpr/pull/ ref ([[BPR-2499]])",
                    )
            if g.m(code, "fetch_into_linked_clone ?\\(") and (
                not g.m(code, "auto linked_clone_ref\\(\\) const -> std::string \\{ return \"refs/bpr/pull/\" \\+")
                or not g.m(code, "\"core\\.hooksPath=\"")
                or not g.m(code, "\"core\\.logAllRefUpdates=false\"")
                or not g.m(code, "\"gc\\.auto=0\"")
                or not g.m(code, "\"maintenance\\.auto=false\"")
            ):
                yield say(
                    "The fetch into a linked clone names the head under refs/bpr/pull/ ",
                    "with hooks, reflogs and automatic maintenance off ([[BPR-2499]])",
                )
        calls = count(g, code, "make_github_cli_managed_clone_process_runner ?\\(")
        if calls == 0:
            continue
        if (
            not g.m(where, "/src/adapters/github/src/gh_cli_git_smart_transport\\.cpp$")
            or calls > 3
            or not g.m(
                code,
                "auto cloneProcess = make_github_cli_git_acquisition_process_runner\\(\\{ pack_limit, root, 96U \\* 1024U \\* 1024U, 128U, \\{ \\}, true, Git \\}\\);",
            )
        ):
            yield say(
                "Only the kept clone and the reviewer's Fetch the full head may ",
                "launch on the kept clone's runner, which has no per-file limit",
            )


CLI_TRANSPORT_PATTERNS = (
    "\"api\"",
    "\"--hostname\"",
    "\"--include\"",
    "\"--method\"",
    "\"--input\"",
    "\"\\.git\"",
    "GH_PROMPT_DISABLED=1",
    "GH_NO_UPDATE_NOTIFIER=1",
    "GH_NO_EXTENSION_UPDATE_NOTIFIER=1",
    "GH_SPINNER_DISABLED=1",
    "NO_COLOR=1",
    "CLICOLOR=0",
    "\"HOME\"",
    "\"PATH\"",
    "\"XDG_RUNTIME_DIR\"",
    "\"DBUS_SESSION_BUS_ADDRESS\"",
    "\"USERPROFILE\"",
    "\"APPDATA\"",
    "\"LOCALAPPDATA\"",
    "\"SystemRoot\"",
    "\"PATH\"",
    "\"HTTPS_PROXY\"",
    "\"NO_PROXY\"",
    "\"SSL_CERT_FILE\"",
    "\"SSL_CERT_DIR\"",
)


def cli_transport(g: Gate) -> str:
    runner(g)
    return g.read(GITHUB_CLI_TRANSPORT)


@rule("arch.github-cli-transport-invocation")
def github_cli_transport_invocation(g: Gate) -> Iterator[str]:
    contents = cli_transport(g)
    for pattern in CLI_TRANSPORT_PATTERNS:
        if not g.m(contents, pattern):
            yield say(
                "GitHub CLI transport must retain explicit allowlisted ",
                "invocation and minimal noninteractive environment construction: ",
                pattern,
            )


@rule("arch.github-cli-transport-surface")
def github_cli_transport_surface(g: Gate) -> Iterator[str]:
    contents = cli_transport(g)
    for pattern, surface in (
        (
            "(#[ \t]*include[ \t]*[<\"]Q|(^|[^A-Za-z0-9_])Q(Process|ProcessEnvironment|String|ByteArray|Variant|Url)([^A-Za-z0-9_]|$))",
            "Qt/process implementation",
        ),
        (
            "\"--(auth-token|with-token|token|cache|verbose|debug|jq|template|paginate|slurp|preview|field|raw-field|silent)\"",
            "credential, cache, debug, or response-transform flag",
        ),
        (
            "(^|[^A-Za-z0-9_])(Authorization|GH_TOKEN|GITHUB_TOKEN|GH_ENTERPRISE_TOKEN|GITHUB_ENTERPRISE_TOKEN|GH_DEBUG)([^A-Za-z0-9_]|$)",
            "credential or debug literal",
        ),
        (
            "(std::(cout|cerr|clog)|(^|[^A-Za-z0-9_])(printf|fprintf|puts|fputs|perror|syslog|os_log|NSLog|qDebug|qInfo|qWarning|qCritical|qFatal)[ \t\r\n]*\\(|spdlog)",
            "logging/printing",
        ),
    ):
        if g.m(contents, pattern):
            yield say(f"Forbidden {surface} surface in ", f"{GITHUB_CLI_TRANSPORT}: {pattern}")
