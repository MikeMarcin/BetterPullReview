"""Architecture gate, part 3: the designated live observer, supervisor,
capsule and entry point (``VerifyArchitectureBoundaries.cmake`` lines
2242-3277)."""

from __future__ import annotations

from collections.abc import Iterator

from .arch_common import (
    APP_DESIGNATED_LIVE_PROVENANCE,
    APP_DESIGNATED_LIVE_SUPERVISOR,
    APP_DESIGNATED_LIVE_SUPERVISOR_IDENTITY,
    APP_DESIGNATED_LIVE_SUPERVISOR_LAUNCH,
    APP_ENTRY_POINT,
    DESIGNATED_LIVE_MACOS_CAPSULE_SCRIPT,
    DESIGNATED_LIVE_STAGE_ZERO_PRELOADER,
    DESIGNATED_LIVE_TEST_ISOLATION,
    GITHUB_DESIGNATED_LIVE_OBSERVER,
    GITHUB_DESIGNATED_LIVE_OBSERVER_INTERFACE,
    LINUX_SECRET_SERVICE,
    Gate,
    app_cmake,
    compact,
    count,
    github_cmake_compact,
    missing_fragments,
    present_fragments,
    rule,
    say,
)
from .arch_sources import effect_owner

OBSERVER_FRAGMENTS = (
    '"/usr/bin/curl"',
    '"https://api.github.com"',
    '"/repos/MikeMarcin/BPR-Test/pulls/2"',
    'CFSTR("anchor apple and identifier \\"com.apple.curl\\"")',
    "kSecCSCheckAllArchitectures",
    "POSIX_SPAWN_START_SUSPENDED",
    "std::array<char*, 1>{ nullptr }",
    '"--disable"',
    '"--request"',
    '"GET"',
    '"--proto"',
    '"=https"',
    '"--tlsv1.2"',
    '"--tls-max"',
    '"1.3"',
    '"--http1.1"',
    '"--noproxy"',
    '"--proxy"',
    '"--max-redirs"',
    '"--connect-timeout"',
    '"--max-time"',
    '"--max-filesize"',
    '"Accept: application/vnd.github+json"',
    '"User-Agent: BetterPullReview/0.1"',
    '"X-GitHub-Api-Version: 2022-11-28"',
    '"Accept-Encoding: identity"',
    '"Accept-Language: *"',
    "designated_live_public_observation_failure::cancelled",
    "designated_live_public_observation_failure::timeout",
    "response_header_limit",
    "response_body_limit",
)


@rule("arch.designated-live-observer")
def designated_live_observer(g: Gate) -> Iterator[str]:
    if not g.exists(GITHUB_DESIGNATED_LIVE_OBSERVER):
        return
    if not g.exists(GITHUB_DESIGNATED_LIVE_OBSERVER_INTERFACE):
        yield say("Designated live public observer interface is missing")
    observer = g.read(GITHUB_DESIGNATED_LIVE_OBSERVER)
    interface = g.read(GITHUB_DESIGNATED_LIVE_OBSERVER_INTERFACE)
    for fragment in missing_fragments(observer, OBSERVER_FRAGMENTS):
        yield say("Designated live public observer policy is incomplete: ", fragment)
    for pattern in (
        "(^|[^A-Za-z0-9_])(getenv|setenv|putenv)[ \\t\\r\\n]*\\(",
        "(^|[^A-Za-z0-9_])(system|popen|fork|exec[a-zA-Z0-9_]*|posix_spawnp)[ \\t\\r\\n]*\\(",
        "(QProcess|QNetwork|QTcp|QUdp|NSURLSession|CFNetwork|curl_easy_|libcurl)",
        "\"--(location|netrc|cookie|user|oauth2-bearer)\"",
    ):
        if g.m(observer, pattern):
            yield say(
                "Designated live public observer acquired forbidden ambient, ",
                "redirect, credential, shell, or second-network authority: ",
                pattern,
            )
    for fragment in missing_fragments(
        interface,
        (
            "observe_designated_live_public_target(",
            "std::stop_token aStop = { })",
            "#if defined(BPR_DESIGNATED_LIVE_PUBLIC_OBSERVER_TESTING)",
        ),
    ):
        yield say("Designated live public observer interface is not a fixed ", f"production operation: {fragment}")
    for fragment in missing_fragments(
        github_cmake_compact(g),
        (
            "add_library( better_pull_review_designated_live_public_observer STATIC src/designated_live_public_observer.cpp )",
            "if(APPLE AND (BUILD_TESTING OR BPR_BUILD_DESIGNATED_LIVE_MACOS_CAPSULE))",
            "target_compile_definitions( better_pull_review_designated_live_public_observer PRIVATE BPR_DESIGNATED_LIVE_PUBLIC_OBSERVER_TESTING=1 )",
        ),
    ):
        yield say(
            "Designated live public observer build ownership or test-seam ",
            f"isolation is incomplete: {fragment}",
        )


SUPERVISOR_FRAGMENTS = (
    "session::open(",
    "run_static_verifier(*retainedSession)",
    "observe_designated_live_public_target()",
    "attended->Approval, attended->Profile, *retainedSession",
    "designated_live_supervisor_launch::verify_static(",
    "verifier_operations::production()",
    "designated_live_supervisor_launch::launch(",
    "restored = channel->restore()",
    "if (!restored || !channel.has_value()",
    "POSIX_SPAWN_START_SUSPENDED",
    "guest_signing_digest(aProcess)",
    '"--attended-designated-live-approval"',
)
SUPERVISOR_BUILD_FRAGMENTS = (
    'file( SHA256 "${PROJECT_SOURCE_DIR}/scripts/designated_live_macos_capsule.py" BPR_DESIGNATED_LIVE_VERIFIER_SHA256 )',
    "target_compile_definitions( tool_better_pull_review_designated_live_supervisor PRIVATE",
    '"BPR_DESIGNATED_LIVE_VERIFIER_SHA256',
    "src/designated_live_macos_supervisor_launch.cpp",
    "bpr_designated_live_stage_zero_command(",
    "bpr_designated_live_probe_command",
    "bpr_designated_live_capsule_image",
    "bpr_designated_live_source_manifest",
)


@rule("arch.designated-live-supervisor")
def designated_live_supervisor(g: Gate) -> Iterator[str]:
    if not g.exists(APP_DESIGNATED_LIVE_SUPERVISOR):
        return
    contents = g.read(APP_DESIGNATED_LIVE_SUPERVISOR)
    for fragment in missing_fragments(contents, SUPERVISOR_FRAGMENTS):
        yield say("Designated live supervisor prelaunch policy is incomplete: ", fragment)
    if g.m(contents, "SIGCONT"):
        yield say("Designated live supervisor must delegate application resume to ", "the shared launch controller")
    for fragment in missing_fragments(compact(g, app_cmake(g)), SUPERVISOR_BUILD_FRAGMENTS):
        yield say(
            "Designated live supervisor trusted verifier or real probe ",
            f"build binding is incomplete: {fragment}",
        )
    if count(g, contents, "observe_designated_live_public_target[ \t\r\n]*[(][ \t\r\n]*[)]") != 1:
        yield say("Designated live supervisor must perform exactly one fixed public observation")
    if count(g, contents, "designated_live_supervisor_launch::launch[ \t\r\n]*[(]") != 2:
        yield say(
            "Designated live supervisor prelaunch policy is incomplete: ",
            "probe and attended launches must use the shared controller",
        )
    retention = contents.find("session::open(")
    verifier = contents.find("run_static_verifier(*retainedSession)")
    observation = contents.find("observe_designated_live_public_target()")
    launch = contents.find("attended->Approval, attended->Profile, *retainedSession")
    if retention >= verifier or verifier >= observation or observation >= launch:
        yield say(
            "Designated live supervisor must retain identity before verification, ",
            "then observe the fixed public target before application launch",
        )


@rule("arch.designated-live-supervisor-launch")
def designated_live_supervisor_launch(g: Gate) -> Iterator[str]:
    if not g.exists(APP_DESIGNATED_LIVE_SUPERVISOR_LAUNCH):
        return
    contents = g.read(APP_DESIGNATED_LIVE_SUPERVISOR_LAUNCH)
    for fragment in missing_fragments(
        contents,
        (
            "aApplication != fixedApplication",
            "aApplication.is_absolute()",
            "fixedApplication.c_str()",
            "aOperations.Barrier(phase::BeforeSpawn)",
            "aOperations.Spawn(",
            "aOperations.PostSpawnCheck(",
            "aOperations.Barrier(phase::BeforeResume)",
            "aOperations.Resume(",
            "aOperations.Refuse(",
            "aSession.configure_verifier_spawn(actions)",
            "python.c_str()",
            'std::string{ "." }',
            'std::string{ "--inventory-fd" }',
            "aSession.transmit_verifier_and_inventory(*transport)",
            "result.Revalidated = aSession.revalidate()",
            "terminate_and_wait",
        ),
    ):
        yield say("Designated live supervisor launch controller is incomplete: ", fragment)
    for fragment in present_fragments(
        contents,
        (
            "aSession.root_path()",
            "std::filesystem::absolute(",
            "std::filesystem::canonical(",
            "std::filesystem::weakly_canonical(",
            '"--inventory"',
        ),
    ):
        yield say("Designated live supervisor verifier can regain mutable pathname ", f"authority: {fragment}")
    if count(g, contents, "aSession[.]revalidate[(][)]") != 4:
        yield say(
            "Designated live supervisor launch controller is incomplete: ",
            "verifier and application must each revalidate twice",
        )
    if count(g, contents, "aOperations[.]Spawn[(]") != 2 or count(g, contents, "aOperations[.]Refuse[(]") != 2:
        yield say(
            "Designated live supervisor launch controller is incomplete: ",
            "verifier/application spawn and application refusal topology changed",
        )


@rule("arch.designated-live-supervisor-identity")
def designated_live_supervisor_identity(g: Gate) -> Iterator[str]:
    if not g.exists(APP_DESIGNATED_LIVE_SUPERVISOR_IDENTITY):
        return
    contents = g.read(APP_DESIGNATED_LIVE_SUPERVISOR_IDENTITY)
    for fragment in missing_fragments(
        contents,
        (
            "designated_live_capsule_identity::capture(",
            "open_verifier(result.RootDescriptor)",
            "sha256_hex(*verifierBytes)",
            "result.VerifierSha256 != aTrustedVerifierSha256",
            "sha256_hex(result.InventoryBytes)",
            "RootParentDescriptor, RootName, RootIdentity",
            "InventoryParentDescriptor,",
            "InventoryName,",
            "InventoryIdentity",
            "add_retained_directory_action(aActions, RootDescriptor)",
            "posix_spawn_file_actions_addfchdir(&aActions, aDescriptor)",
            "posix_spawn_file_actions_addfchdir_np(&aActions, aDescriptor)",
            "::socketpair(",
            "SO_NOSIGPIPE",
            "posix_spawn_file_actions_adddup2(",
            "verifier_child_descriptor()",
            "inventory_child_descriptor()",
            "transmit_stream(",
        ),
    ):
        yield say("Designated live supervisor retained identity is incomplete: ", fragment)
    if count(g, contents, "add_retained_directory_action[(]aActions, RootDescriptor[)]") != 2:
        yield say(
            "Designated live supervisor retained identity is incomplete: ",
            "the verifier and application must both inherit the retained root",
        )


STAGE_ZERO_FRAGMENTS = (
    "retained_image = retain_image(arguments.image)",
    "with signals.defer_interrupts():\n                attach_read_only(retained_image.path, root, arguments.hdiutil)\n                attached = True",
    "attach_read_only(retained_image.path, root, arguments.hdiutil)",
    "retained_image = rebaseline_attached_image(retained_image)",
    '"-readonly"',
    '"-nobrowse"',
    '"-noautoopen"',
    "mounted = capture_runtime_identity(root)",
    "mount_descriptor = os.open(",
    "capsule_descriptor = os.open(",
    "filesystem_identity(os.fstat(expected.mount_descriptor))",
    "filesystem_identity(os.fstat(expected.capsule_descriptor))",
    "if filesystem_identity(os.fstat(image.descriptor)) != image.identity:",
    "if filesystem_identity(os.fstat(path_descriptor)) != image.identity:",
    "approval = approval_path(arguments, root)",
    "inventory = root / IMAGE_INVENTORY_RELATIVE",
    "helper = root / IMAGE_CAPSULE_RELATIVE / HELPER_RELATIVE",
    "launched = run_stage_one(helper, inventory, approval, signals, **profile_arguments)",
    "if launched.returncode != 0:",
    "STAGE_ONE_TIMEOUT_SECONDS = 1500.0",
    "STAGE_ONE_TERM_GRACE_SECONDS = 10.0",
    "STAGE_ONE_KILL_GRACE_SECONDS = 10.0",
    "STAGE_ZERO_SIGNALS = (signal.SIGTERM, signal.SIGINT, signal.SIGHUP)",
    "signal.signal(signum, self.handle)",
    "signal.signal(signum, signal.SIG_IGN)",
    "subprocess.Popen(arguments, start_new_session=True)",
    "process.wait(timeout=STAGE_ONE_TIMEOUT_SECONDS)",
    "signals.defer_interrupts()\n        if signals is not None\n        else contextlib.nullcontext()",
    "signal_process_group(process_group, signal.SIGTERM)",
    "process.wait(timeout=max(0.0, term_deadline - time.monotonic()))",
    "wait_for_process_group_exit(process_group, term_deadline)",
    "signal_process_group(process_group, signal.SIGKILL)",
    "process.wait(timeout=max(0.0, kill_deadline - time.monotonic()))",
    "wait_for_process_group_exit(process_group, kill_deadline)",
    "except BaseException:\n        if process is not None and process_group_exists(process.pid):",
    "with scoped_stage_zero_signals() as signals:",
    "scope.install()",
    "scope.restore()",
    "finally:\n            signals.begin_cleanup()\n            if mounted is not None:",
    "close_runtime_identity(mounted)",
    "detach_without_force(root, arguments.hdiutil)",
    "require_underlying_mount_root(root, underlying)",
)


@rule("arch.designated-live-capsule-script")
def designated_live_capsule_script(g: Gate) -> Iterator[str]:
    if not g.exists(DESIGNATED_LIVE_MACOS_CAPSULE_SCRIPT):
        return
    contents = g.read(DESIGNATED_LIVE_MACOS_CAPSULE_SCRIPT)
    for fragment in missing_fragments(
        contents,
        (
            "retained_root = arguments.inventory_fd is not None",
            'arguments.capsule != pathlib.Path(".")',
            "retained_relative_path(path.parent / target)",
            "inventory_entries(root, retained_root=retained_root)",
            "verify_dependencies(root, arguments.otool, retained_root=retained_root)",
        ),
    ):
        yield say("Designated live verifier can regain mutable pathname authority: ", fragment)
    for fragment in missing_fragments(contents, STAGE_ZERO_FRAGMENTS):
        yield say("Designated live image stage zero is incomplete: ", fragment)
    flat = compact(g, contents)
    if (
        count(g, flat, "revalidate_image[(]retained_image[)]") != 2
        or count(g, flat, "revalidate_runtime_identity[(][ ]*root, mounted, arguments[.]source_sha256,?[ ]*[)]") != 2
        or count(g, flat, "detach_without_force[(]root, arguments[.]hdiutil[)]") != 1
    ):
        yield say(
            "Designated live image stage zero must revalidate before and after ",
            "the child, then detach exactly once",
        )
    if (
        count(g, flat, "filesystem_identity[(]os[.]fstat[(]image[.]descriptor[)][)] != image[.]identity") != 2
        or count(g, flat, "filesystem_identity[(]os[.]fstat[(]path_descriptor[)][)] != image[.]identity") != 2
    ):
        yield say(
            "Designated live image hashes must be bracketed by full retained ",
            "descriptor and path identity checks",
        )
    child = flat.find("launched = run_stage_one(helper, inventory, approval, signals, **profile_arguments)")
    post_image = flat.rfind("revalidate_image(retained_image)")
    post_runtime = flat.rfind("revalidate_runtime_identity(")
    child_status = flat.find("if launched.returncode != 0:")
    close_runtime = flat.find("close_runtime_identity(mounted)")
    detach = flat.find("detach_without_force(root, arguments.hdiutil)")
    if (
        child >= post_image
        or post_image >= post_runtime
        or post_runtime >= child_status
        or child_status >= close_runtime
        or close_runtime >= detach
    ):
        yield say(
            "Designated live image stage zero must wait, post-child revalidate, ",
            "close retained mount descriptors, and only then detach",
        )
    if '"-force"' in contents:
        yield say("Designated live image stage zero must never force detach")
    # BPR-0836: the image build detaches its own created image before hashing it.
    created_detaches = count(g, flat, "detach_created_image[(]arguments[.]output, arguments[.]hdiutil[)]")
    build_image = flat.find("def build_image(")
    created_detach = flat.find("detach_created_image(arguments.output, arguments.hdiutil)")
    digest = flat.find("digest = image_sha256(arguments.output)")
    if (
        created_detaches != 1
        or build_image == -1
        or digest == -1
        or build_image >= created_detach
        or created_detach >= digest
    ):
        yield say(
            "Designated live image build must detach its own created image ",
            "exactly once before hashing it",
        )
    for _ in present_fragments(contents, ("subprocess.run(arguments", "signal.pthread_sigmask")):
        yield say("Designated live stage one must own a bounded, signal-safe process group")


@rule("arch.designated-live-stage-zero-loader")
def designated_live_stage_zero_loader(g: Gate) -> Iterator[str]:
    if not g.exists(DESIGNATED_LIVE_STAGE_ZERO_PRELOADER):
        return
    for fragment in missing_fragments(
        g.read(DESIGNATED_LIVE_STAGE_ZERO_PRELOADER),
        (
            '"/usr/bin/python3"',
            "os.O_RDONLY | os.O_CLOEXEC | os.O_NOFOLLOW",
            "before = os.fstat(descriptor)",
            "after = os.fstat(descriptor)",
            "before.st_size > 1048576",
            "identity(before) != identity(after)",
            "hashlib.sha256(captured).hexdigest() != expected",
            'exec(compile(captured, path, "exec"), scope, scope)',
        ),
    ):
        yield say("Designated live stage-zero protected loader is incomplete: ", fragment)


@rule("arch.designated-live-test-isolation")
def designated_live_test_isolation(g: Gate) -> Iterator[str]:
    if not g.exists(DESIGNATED_LIVE_TEST_ISOLATION):
        return
    contents = g.read(DESIGNATED_LIVE_TEST_ISOLATION)
    for fragment in missing_fragments(
        contents,
        (
            "BPR_DESIGNATED_LIVE_MUTATION_IMAGE",
            "BPR_DESIGNATED_LIVE_MUTATION_IMAGE_SHA256",
            "BPR_DESIGNATED_LIVE_MUTATION_MOUNT_PARENT",
            "BPR_DESIGNATED_LIVE_MUTATION_BUILD_DIR",
            "source-manifest.txt",
            "bpr_designated_live_stage_zero_sha256",
            "bpr_designated_live_stage_zero_command(",
            'EXPECTED_IMAGE_SHA256 "${BPR_DESIGNATED_LIVE_MUTATION_IMAGE_SHA256}"',
            "COMMAND ${bpr_designated_live_attended_command}",
        ),
    ):
        yield say("Designated live CTest image registration is incomplete: ", fragment)
    flat = compact(g, contents)
    for fragment in missing_fragments(
        flat,
        (
            'file( READ "${bpr_designated_live_source_manifest}" bpr_designated_live_source_manifest_bytes LIMIT 1048577 )',
            'string( SHA256 bpr_designated_live_source_manifest_sha256 "${bpr_designated_live_source_manifest_bytes}" )',
            'string( SUBSTRING "${bpr_designated_live_source_manifest_bytes}" "${bpr_designated_live_source_manifest_last}" 1 bpr_designated_live_source_manifest_terminator )',
            'string( SUBSTRING "${bpr_designated_live_source_manifest_bytes}" 0 "${bpr_designated_live_source_manifest_last}" bpr_designated_live_source_manifest_body )',
            'string( REPLACE "\\n" ";" bpr_designated_live_source_entries "${bpr_designated_live_source_manifest_body}" )',
        ),
    ):
        yield say("Designated live source manifest must hash and parse one bounded capture: ", fragment)
    for _ in present_fragments(
        flat,
        (
            'file( SHA256 "${bpr_designated_live_source_manifest}"',
            'file( STRINGS "${bpr_designated_live_source_manifest}"',
            'file( TIMESTAMP "${bpr_designated_live_source_manifest}"',
        ),
    ):
        yield say("Designated live source manifest must not be reopened after capture")
    for _ in present_fragments(
        flat,
        (
            "COMMAND ${BPR_DESIGNATED_LIVE_MUTATION_SUPERVISOR}",
            "COMMAND ${BPR_DESIGNATED_LIVE_MUTATION_INVENTORY}",
        ),
    ):
        yield say("Designated live CTest must not register a plain supervisor or inventory")


@rule("arch.app-entry-provenance")
def app_entry_provenance(g: Gate) -> Iterator[str]:
    """BPR-0262 fact_4, BPR-0351: the bound supervisor is authenticated before
    QApplication exists."""
    if not g.exists(APP_ENTRY_POINT):
        return
    contents = g.read(APP_ENTRY_POINT)
    provenance = contents.find("designated_live_provenance::authenticate_supervisor(")
    application = contents.find("QApplication qtApplication{ argc, argv };")
    if provenance == -1:
        yield say(
            "The application must authenticate its bound supervisor before ",
            "accepting attended authority",
        )
    if application == -1:
        yield say(
            "The application entry point no longer constructs QApplication ",
            "where this check can see it",
        )
    if provenance >= application:
        yield say(
            "Supervisor provenance must be established before QApplication ",
            "and before any public observation",
        )


@rule("arch.designated-live-provenance")
def designated_live_provenance(g: Gate) -> Iterator[str]:
    """fact_3: the provenance component consults the inherited port right only."""
    if not g.exists(APP_DESIGNATED_LIVE_PROVENANCE):
        return
    contents = g.read(APP_DESIGNATED_LIVE_PROVENANCE)
    for pattern in (
        "(^|[^A-Za-z0-9_])(getenv|secure_getenv|qgetenv|environ)([^A-Za-z0-9_]|$)",
        "(^|[^A-Za-z0-9_])getppid([^A-Za-z0-9_]|$)",
        "#[ \t]*include[ \t]*[<\"]Q",
    ):
        if g.m(contents, pattern):
            yield say(
                "Supervisor provenance must not fall back to the environment, ",
                f"a parent pid, or Qt: {pattern}",
            )
    for fragment in missing_fragments(
        contents,
        ("kSecGuestAttributeAudit", "SecCodeCheckValidity", "MACH_RCV_TRAILER_AUDIT", "mach_ports_register"),
    ):
        yield say("Supervisor provenance policy is incomplete: ", fragment)


effect_owner(
    "linux-secret-service",
    "(libsecret/secret\\.h|org\\.freedesktop\\.(Secret|secrets)|(^|[^A-Za-z0-9_])secret_(collection|item|password|schema|service|value)_[A-Za-z0-9_]*|(^|[^A-Za-z0-9_])Secret(Collection|Item|Schema|Service|Value)[A-Za-z0-9_]*|(^|[^A-Za-z0-9_])SECRET_(COLLECTION|ITEM|SCHEMA|SERVICE|VALUE)_[A-Z0-9_]*)",
    "Linux Secret Service API",
    LINUX_SECRET_SERVICE,
)
