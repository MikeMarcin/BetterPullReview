"""Architecture gate, part 4: the shared process supervision and the
installed-Git runner (the former CMake gate, lines 3320-3804)."""

from __future__ import annotations

from collections.abc import Iterator

from .arch_common import (
    GIT_PROCESS_PORT,
    GIT_PROCESS_RUNNER,
    GITHUB_PROCESS_RUNNER,
    PROCESS_SUPPORT_HEADER,
    PROCESS_SUPPORT_SOURCE,
    Gate,
    compact,
    count,
    expand_list,
    find,
    rule,
    say,
    substring,
)

PROCESS_SUPPORT_CMAKE = "src/adapters/process_support/CMakeLists.txt"


@rule("arch.process-support-present")
def process_support_present(g: Gate) -> Iterator[str]:
    for path in (PROCESS_SUPPORT_CMAKE, PROCESS_SUPPORT_SOURCE, PROCESS_SUPPORT_HEADER):
        if not g.exists(path):
            yield say("Shared process supervision is missing: ", g.absolute(path))


@rule("arch.process-support-target")
def process_support_target(g: Gate) -> Iterator[str]:
    """[[BPR-1436]] Its own Qt Core static target, depending on no first-party layer."""
    contents = g.read(PROCESS_SUPPORT_CMAKE)
    if not g.m(contents, "add_library\\([ \t\r\n]*better_pull_review_process_support[ \t\r\n]+STATIC") or not g.m(
        contents,
        "add_library\\([ \t\r\n]*BetterPullReview::ProcessSupport[ \t\r\n]+ALIAS[ \t\r\n]+better_pull_review_process_support[ \t\r\n]*\\)",
    ):
        yield say("Shared process supervision must be the static ", "better_pull_review_process_support target")
    if g.m(
        contents.replace("BetterPullReview::ProcessSupport", ""),
        "(BetterPullReview::|better_pull_review_(core|application|adapter|platform)|Qt6::(Network|Gui|Widgets)|glaze|quill|sqlite)",
    ):
        yield say(
            "Shared process supervision must depend on Qt Core only, not on a ",
            "first-party layer, an adapter or a provider",
        )


PROCESS_SUPPORT_PATTERNS = (
    "class[ \t]+serialized_process_lane[ \t]+final",
    "~serialized_process_lane[ \t\r\n]*\\(",
    "ShutdownRequested\\.store[ \t\r\n]*\\(",
    "Worker\\.join[ \t\r\n]*\\(",
    "while[ \t\r\n]*\\([ \t\r\n]*Busy[ \t\r\n]*\\)",
    "Busy[ \t\r\n]*=[ \t\r\n]*true",
    "Pending[ \t\r\n]*=[ \t\r\n]*aItem",
    "WorkAvailable\\.notify_one[ \t\r\n]*\\(",
    "const[ \t]+auto[ \t]+processGroup[ \t\r\n]*=[ \t\r\n]*-[ \t]*static_cast<pid_t>[ \t\r\n]*\\([ \t\r\n]*aProcessGroupId[ \t\r\n]*\\)",
    "::kill[ \t\r\n]*\\([ \t\r\n]*processGroup[ \t\r\n]*,[ \t\r\n]*SIGKILL[ \t\r\n]*\\)",
    "resolve_process_group[ \t\r\n]*\\([ \t\r\n]*const[ \t]+QProcess&[ \t\r\n]+aProcess[ \t\r\n]*,[ \t\r\n]*const[ \t]+qint64[ \t\r\n]+aKnownProcessGroupId[ \t\r\n]*\\)",
    "const[ \t]+auto[ \t]+processId[ \t\r\n]*=[ \t\r\n]*aProcess\\.processId[ \t\r\n]*\\([ \t]*\\)",
    "processId[ \t\r\n]*>[ \t\r\n]*1[ \t\r\n]*\\?[ \t\r\n]*processId[ \t\r\n]*:[ \t\r\n]*0",
    "aProcess\\.waitForFinished[ \t\r\n]*\\([ \t\r\n]*wait[ \t\r\n]*\\)",
    "aProcess\\.kill[ \t\r\n]*\\(",
    "aProcess\\.release[ \t\r\n]*\\(",
)


@rule("arch.process-support-supervision")
def process_support_supervision(g: Gate) -> Iterator[str]:
    """What both runners' containment rests on: the process-group kill, the
    bounded kill-and-reap and background reap, abandonment, and the serialized
    lane's quarantine, watchdog and joined worker."""
    source = g.read(PROCESS_SUPPORT_SOURCE)
    header = g.read(PROCESS_SUPPORT_HEADER)
    contents = f"{header}\n{source}"
    flat = compact(g, contents)
    if g.m(
        contents,
        "#[ \t]*include[ \t]*[<\"](bpr/(core|application|app)/|bpr/adapters/(github|git|agent|sqlite|qt|mcp|workspace|update)/|bpr/platform/)",
    ):
        yield say(
            "Shared process supervision must not include a first-party layer, an ",
            "adapter or the platform target",
        )
    if g.m(
        contents,
        "(setProgram|setArguments|setProcessEnvironment|QProcessEnvironment|setCreateProcessArgumentsModifier|setChildProcessModifier|setUnixProcessParameters|startDetached|QProcess::execute|(->|\\.)start[ \t\r\n]*\\(|CreateJobObject|PROC_THREAD_ATTRIBUTE_HANDLE_LIST|InitializeAcl|qgetenv|qEnvironmentVariable|getenv|\\.detach[ \t\r\n]*\\(|Worker\\.release[ \t\r\n]*\\(|new[ \t\r\n]+serialized_process_lane)",
    ):
        yield say(
            "Forbidden launch, environment, Windows containment-construction, or ",
            "detached-worker surface in shared process supervision",
        )
    for pattern in PROCESS_SUPPORT_PATTERNS:
        if not g.m(contents, pattern):
            yield say(
                "Shared process supervision must retain its process-group kill, ",
                "group resolution, bounded reap and joined serialized worker: ",
                pattern,
            )
    if count(g, contents, "std::thread[ \t\r\n]+[A-Za-z_][A-Za-z0-9_]*") != 1:
        yield say("Shared process supervision must own exactly one worker thread per lane")
    if not g.m(
        flat,
        "auto kill_process_tree\\(QProcess& aProcess, const qint64 aProcessGroupId\\) -> void \\{ kill_process_group\\(aProcessGroupId\\); if \\(aProcess\\.state\\(\\) != QProcess::NotRunning\\) \\{ aProcess\\.kill\\(\\); \\} \\}",
    ) or not g.m(
        flat,
        "auto processGroupId = resolve_process_group\\(aProcess, aKnownProcessGroupId\\); aKillTree\\(aProcess, processGroupId\\); while \\(aProcess\\.state\\(\\) != QProcess::NotRunning\\) \\{ const auto wait = wait_milliseconds\\(deadline\\); if \\(wait == 0\\) \\{ return false; \\} static_cast<void>\\(aProcess\\.waitForFinished\\(wait\\)\\); processGroupId = resolve_process_group\\(aProcess, processGroupId\\); aKillTree\\(aProcess, processGroupId\\); \\}",
    ):
        yield say(
            "Shared bounded reap must resolve the initial process group before ",
            "initial and repeated kill attempts",
        )
    if not g.m(
        flat,
        "auto finish_background_reap\\( QProcess& aProcess, const qint64 aKnownProcessGroupId, const std::chrono::milliseconds aTimeout, const process_tree_kill& aKillTree\\) -> bool \\{ const auto deadline = supervision_clock::now\\(\\) \\+ aTimeout; auto processGroupId = resolve_process_group\\(aProcess, aKnownProcessGroupId\\); while \\(aProcess\\.state\\(\\) != QProcess::NotRunning\\) \\{ const auto wait = wait_milliseconds\\(deadline\\); if \\(wait == 0\\) \\{ return false; \\} processGroupId = resolve_process_group\\(aProcess, processGroupId\\); aKillTree\\(aProcess, processGroupId\\);",
    ):
        yield say(
            "Shared background reap must stop at its deadline and retain and ",
            "refresh resolved process-group ownership throughout cleanup",
        )
    if not g.m(
        flat,
        "if \\(execution->AwaitingReap != nullptr\\) \\{ \\{ std::lock_guard lock\\{ Mutex \\}; if \\(!Quarantined\\) \\{ observe\\(\\*item, lane_observation::quarantined\\); \\} Quarantined = true; \\} SlotAvailable\\.notify_all\\(\\); \\} publish\\(item, std::move\\(execution->Result\\)\\);",
    ) or not g.m(
        flat,
        "reaped = reap_in_background\\(\\*execution\\); if \\(reaped\\) \\{ execution->AwaitingReap\\.reset\\(\\); \\} else \\{ abandon_unreaped_process\\(execution->AwaitingReap\\); observe\\(\\*item, lane_observation::abandoned\\); \\} \\} \\{ std::lock_guard lock\\{ Mutex \\}; Quarantined = !reaped; Busy = false; \\}",
    ):
        yield say(
            "Shared process lane must publish reap_failure only after quarantine ",
            "owns the process, then release the slot only after reap, and stay ",
            "quarantined after abandoning a child",
        )
    if not g.m(
        flat,
        "if \\(Quarantined\\) \\{ return TTraits::failure\\(lane_failure::reap_failure\\); \\} Busy = true; Pending = aItem;",
    ):
        yield say(
            "Shared process lane must refuse every submission while an abandoned ",
            "child keeps it quarantined",
        )
    if not g.m(
        flat,
        "if \\( !aItem->Completed\\.wait_until\\( resultLock, completionDeadline, \\[&\\] \\{ return aItem->Result\\.has_value\\(\\); \\}\\)\\) \\{ \\{ std::lock_guard lock\\{ Mutex \\}; if \\(Busy\\) \\{ if \\(!Quarantined\\) \\{ observe\\(\\*aItem, lane_observation::quarantined\\); \\} Quarantined = true; \\} \\} SlotAvailable\\.notify_all\\(\\); return TTraits::failure\\(lane_failure::reap_failure\\); \\}",
    ):
        yield say(
            "Shared process lane completion watchdog must predicate-check ",
            "publication and quarantine the busy worker before returning reap_failure",
        )
    if not g.m(
        flat,
        "catch \\(\\.\\.\\.\\) \\{ publish\\( item, TTraits::failure\\(lane_failure::start_failure\\)\\); \\{ std::lock_guard lock\\{ Mutex \\}; Quarantined = false; Busy = false; \\} SlotAvailable\\.notify_all\\(\\); continue; \\}",
    ):
        yield say(
            "Shared process lane exception recovery must clear any watchdog ",
            "quarantine before reopening the serialized slot",
        )


@rule("arch.process-support-runners")
def process_support_runners(g: Gate) -> Iterator[str]:
    for runner in (GITHUB_PROCESS_RUNNER, GIT_PROCESS_RUNNER):
        if not g.exists(runner):
            continue
        contents = g.read(runner)
        if not g.m(contents, "#[ \t]*include[ \t]*\"bpr/adapters/process_support/process_supervision\\.hpp\"") or not g.m(
            contents, "process_support::serialized_process_lane<process_lane_traits>[ \t\r\n]+Lane;"
        ):
            yield say(f"{runner} must run its launches ", "through the shared serialized process lane")


REQUIRED_GIT_PROCESS_PATTERNS = (
    "QProcess::SeparateChannels",
    "QProcess::ManagedInputChannel",
    "QProcess::UnixProcessFlag::CloseFileDescriptors",
    "QProcess::UnixProcessFlag::DisableCoreDumps",
    "QProcess::UnixProcessFlag::ResetSignalHandlers",
    "QProcess::UnixProcessFlag::CreateNewSession",
    # [[BPR-2603]] The kill-on-close job is the platform target's
    # (arch.platform-kill-on-close-job), named here as the runner's job.
    "using[ \t]+windows_job[ \t]*=[ \t]*bpr::platform::windows_kill_on_close_job;",
    "class[ \t]+process_worker[ \t]+final",
    # [[BPR-1436]] The lane's quarantine and abandonment are the shared supervision's.
    "process_support::serialized_process_lane<process_lane_traits>[ \t\r\n]+Lane",
    "process_support::finish_background_reap",
    "empty_private_directory",
    # Both spellings, as every other cancellation pattern accepts (BPR-0155).
    "(stop|aStop)\\.stop_requested\\(\\)",
    "maximum_pending_input_bytes",
    "bufferedInputOffset",
    "class[ \t]+private_input_file[ \t]+final",
    "O_NOFOLLOW",
    "FILE_FLAG_OPEN_REPARSE_POINT",
    "standard_output_limit",
    "standard_error_limit",
    "\"GIT_CONFIG_NOSYSTEM\"",
    "\"GIT_CONFIG_SYSTEM\"",
    "\"GIT_CONFIG_GLOBAL\"",
    "\"GIT_ATTR_NOSYSTEM\"",
    "\"GIT_EXEC_PATH\"",
    "\"GIT_TEMPLATE_DIR\"",
    "\"GIT_TERMINAL_PROMPT\"",
    "\"GIT_NO_REPLACE_OBJECTS\"",
    "\"GIT_NO_LAZY_FETCH\"",
    "\"GIT_OPTIONAL_LOCKS\"",
    "\"HOME\"",
    "\"XDG_CONFIG_HOME\"",
    "\"PATH\"",
    "\"core\\.fsync=all\"",
    "\"core\\.fsyncMethod=fsync\"",
    "\"core\\.hooksPath=\"",
    "\"protocol\\.allow=never\"",
    "\"--git-dir=\"",
    "\"index-pack\"",
    "\"--stdin\"",
    # [[BPR-0880]] The strict path carries Git's own severity list.
    "\"--strict=\"",
    "\"--fsck-objects\"",
    "BPR_0880_FSCK_MESSAGE_TABLE_BEGIN",
    "\"=ignore\"",
    "\"--check-self-contained-and-connected\"",
    "\"--max-input-size=\"",
    "\"--threads=1\"",
    "\"--no-rev-index\"",
    "\"cat-file\"",
    "\"merge-base\"",
    "\"update-ref\"",
    "\"--no-deref\"",
    "\"for-each-ref\"",
    "transaction_success",
    "probe_pack_sha256",
    "capability_probe[ \t\r\n]*\\(",
    # [[BPR-1115]] [[BPR-1265]] The platform launch restriction and kill-on-close job.
    "#[ \t]*include[ \t]*\"bpr/platform/windows_standard_handles\\.hpp\"",
    "windows_standard_handles::launch_restriction",
    "(aInheritance|inheritance)\\.apply[ \t\r\n]*\\([ \t\r\n]*aArguments->startupInfo[ \t\r\n]*,[ \t\r\n]*aArguments->flags[ \t\r\n]*,[ \t\r\n]*aArguments->inheritHandles[ \t\r\n]*\\)",
    "restrict_to_standard_handles[ \t\r\n]*\\([ \t\r\n]*\\*process",
    "inheritance\\.place_in_job[ \t\r\n]*\\([ \t\r\n]*job\\.native[ \t\r\n]*\\([ \t]*\\)[ \t\r\n]*\\)",
    "!inheritance\\.placed_in_job[ \t\r\n]*\\([ \t]*\\)",
    # [[BPR-2603]] The job is the platform target's, shared with the author's Git.
    "#[ \t]*include[ \t]*\"bpr/platform/windows_kill_on_close_job\\.hpp\"",
    "job\\.holds[ \t\r\n]*\\(",
)

FORBIDDEN_GIT_PROCESS_PATTERNS = (
    # [[BPR-1265]] The job is named at creation, never assigned by process id.
    "AssignProcessToJobObject",
    "QNetwork[A-Za-z0-9_]*",
    "QProcessEnvironment::systemEnvironment",
    "QProcessEnvironment::InheritFromParent",
    "(^|[^A-Za-z0-9_])(qgetenv|qEnvironmentVariable|getenv|secure_getenv|environ)([^A-Za-z0-9_]|$)",
    "(startCommand|splitCommand|setNativeArguments|startDetached|QProcess::execute)",
    "\"(fetch-pack|upload-pack|unpack-objects|clone|remote|submodule|checkout|merge|diff)\"",
    "\"--(fix-thin|keep)\"",
    "https?://",
    "BPR_[A-Z0-9_]*TEST",
)


def git_runner_sources(g: Gate) -> tuple[str, str, str]:
    """The three files the script read here without a guard."""
    return (
        g.read(GIT_PROCESS_RUNNER),
        g.read(GIT_PROCESS_PORT),
        g.read("src/adapters/git/include/bpr/adapters/git/installed_git_process.hpp"),
    )


@rule("arch.git-runner-contract")
def git_runner_contract(g: Gate) -> Iterator[str]:
    runner, _, _ = git_runner_sources(g)
    for pattern in REQUIRED_GIT_PROCESS_PATTERNS:
        if not g.m(runner, pattern):
            yield say("Installed-Git runner contract is incomplete: ", pattern)


def _scanned(g: Gate, runner: str) -> str:
    """RFC-BPR-0096: the workspace move's `checkout` and `diff`, run only
    through `workspace_git`, are removed before the forbidden-surface scan."""
    return g.replace(
        runner,
        "workspace_git\\([ \t\r\n]*[A-Za-z_][A-Za-z0-9_]*[ \t\r\n]*,[ \t\r\n]*\\{[ \t\r\n]*\"(checkout|diff)\"",
        "workspace_git(MOVE_WORKSPACE_VERB",
    )


@rule("arch.git-runner-workspace-move")
def git_runner_workspace_move(g: Gate) -> Iterator[str]:
    runner, _, _ = git_runner_sources(g)
    if _scanned(g, runner) != runner and not g.m(
        runner,
        "auto[ \t\r\n]+workspace_git\\([^)]*\\)[^{;]*\\{[ \t\r\n]*auto[ \t\r\n]+arguments[ \t\r\n]*=[ \t\r\n]*workspace_git_arguments\\([ \t\r\n]*aWorkspace[ \t\r\n]*,[ \t\r\n]*HooksRoot[ \t\r\n]*\\);",
    ):
        yield say(
            "Forbidden installed-Git process surface: the workspace move's ",
            "checkout and diff run only through workspace_git built on ",
            "workspace_git_arguments(aWorkspace, HooksRoot)",
        )


@rule("arch.git-runner-workspace-isolation")
def git_runner_workspace_isolation(g: Gate) -> Iterator[str]:
    """RFC-BPR-0096: BetterPullReview's own Git in an agent's workspace names
    its repository and work tree and runs under the core's isolation plan."""
    runner, _, _ = git_runner_sources(g)
    failures: list[str] = []
    if not g.m(
        runner,
        "auto[ \t\r\n]+workspace_git_arguments\\([^{]*\\{[^}]*\"--git-dir=\"[ \t\r\n]*\\+[ \t\r\n]*path_text\\(aWorkspace / \"\\.git\"\\),[^}]*\"--work-tree=\"[ \t\r\n]*\\+[ \t\r\n]*path_text\\(aWorkspace\\),",
    ):
        failures.append("workspace_git_arguments names --git-dir and --work-tree")
    environment_start = find(runner, "auto workspace_git_environment(")
    workspace_start = find(runner, "auto workspace_git(const std::filesystem::path& aWorkspace")
    if environment_start == -1 or workspace_start == -1:
        failures.append("workspace_git_environment and workspace_git exist")
    else:
        environment_body = substring(runner, environment_start, workspace_start - environment_start)
        workspace_body = substring(runner, workspace_start, 2400)
        end = find(workspace_body, "aStop);\n\t\t\t}")
        if end != -1:
            workspace_body = substring(workspace_body, 0, end)
        for required in (
            "append_arguments\\(listing, \"config\", \"--list\", \"--name-only\", \"--includes\", \"-z\"\\);",
            "\\.Environment[ \t\r\n]*=[ \t\r\n]*command_scope_environment\\(core::fixed_workspace_git_overrides\\(\\)\\)",
            "core::plan_workspace_git_isolation\\(listed->StandardOutput\\)",
            "isolation\\.Refusal[ \t\r\n]*!=[ \t\r\n]*core::workspace_git_refusal::none",
            "return[ \t\r\n]+command_scope_environment\\(isolation\\.Overrides\\);",
        ):
            if not g.m(environment_body, required):
                failures.append(f"workspace_git_environment: {required}")
        for required in (
            "\\{[ \t\r\n]*auto[ \t\r\n]+arguments[ \t\r\n]*=[ \t\r\n]*workspace_git_arguments\\(aWorkspace, HooksRoot\\);[ \t\r\n]*auto[ \t\r\n]+environment[ \t\r\n]*=[ \t\r\n]*workspace_git_environment\\(aWorkspace, aStop\\);[ \t\r\n]*if[ \t\r\n]*\\(!environment\\)[ \t\r\n]*\\{[ \t\r\n]*return[ \t\r\n]+std::unexpected\\(environment\\.error\\(\\)\\);",
            "\\.Environment[ \t\r\n]*=[ \t\r\n]*std::move\\(\\*environment\\)",
        ):
            if not g.m(workspace_body, required):
                failures.append(f"workspace_git: {required}")
    operations_start = find(runner, "auto repair_borrowed_workspace(")
    operations_end = find(runner, "auto cleanup_agent_workspace(")
    if operations_start == -1 or operations_end == -1 or operations_end < operations_start:
        failures.append("repair_borrowed_workspace precedes cleanup_agent_workspace")
    else:
        operations = substring(runner, operations_start, operations_end - operations_start)
        arguments = count(g, operations, "workspace_git_arguments\\(")
        if arguments != 2:
            failures.append(
                "from repair to move, only workspace_git_environment and workspace_git build "
                f"workspace_git_arguments (found {arguments})"
            )
    if failures:
        # list(APPEND) stores each failure, splitting any at a ';' outside
        # brackets; list(JOIN ... "; ") then keeps the empty pieces.
        text = "; ".join(expand_list(";".join(failures), keep_empty=True))
        yield say("Installed-Git workspace isolation is incomplete: ", text)


@rule("arch.git-runner-forbidden-surface")
def git_runner_forbidden_surface(g: Gate) -> Iterator[str]:
    runner, _, _ = git_runner_sources(g)
    scanned = _scanned(g, runner)
    for pattern in FORBIDDEN_GIT_PROCESS_PATTERNS:
        if g.m(scanned, pattern):
            yield say("Forbidden installed-Git process surface: ", pattern)


@rule("arch.git-port-surface")
def git_port_surface(g: Gate) -> Iterator[str]:
    """The Git application port may carry bounded, redacted diagnostic text
    (product-owner ruling on BPR-0348, 2026-08-19), and nothing else."""
    _, port, _ = git_runner_sources(g)
    for pattern in (
        "#[ \t]*include[ \t]*[<\"]Q",
        "(^|[^A-Za-z0-9_])Q[A-Z][A-Za-z0-9_]*",
        "(Arguments|Environment|WorkingDirectory|Timeout|OutputLimit)",
        "(URL|Url|URI|Credential|Authorization|Proxy|Certificate)",
        "std::vector",
    ):
        if g.m(port, pattern):
            yield say("Git application port exposes forbidden process/provider ", f"authority: {pattern}")


@rule("arch.git-port-detail")
def git_port_detail(g: Gate) -> Iterator[str]:
    _, port, _ = git_runner_sources(g)
    text = count(g, port, "std::string")
    permitted = count(g, port, "std::string[ \t]+Detail")
    if text != permitted:
        yield say("Git application port carries text outside its one permitted ", "diagnostic member 'Detail'")
    if permitted > 1:
        yield say("Git application port declares more than one diagnostic member 'Detail'")


@rule("arch.git-factory-header")
def git_factory_header(g: Gate) -> Iterator[str]:
    _, _, factory = git_runner_sources(g)
    if g.m(factory, "#[ \t]*include[ \t]*[<\"]Q") or g.m(factory, "BPR_[A-Z0-9_]*TEST"):
        yield say("Installed-Git factory header must remain standard C++ and ", "production-only")
