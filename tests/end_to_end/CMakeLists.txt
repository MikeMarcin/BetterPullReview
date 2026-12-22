include("${PROJECT_SOURCE_DIR}/cmake/BprTestRuntime.cmake")
bpr_test_runtime_directory(bpr_end_to_end_runtime_directory "${CMAKE_CURRENT_BINARY_DIR}")

if(APPLE OR WIN32 OR CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set(bpr_native_platform_vault_self_test_result "true")
else()
    set(bpr_native_platform_vault_self_test_result "false")
endif()

# RFC-BPR-0016, as BPR-0515 left it. What the shipped device-authorization
# selection answers in the dev-tree matrix, on one mechanism for every platform
# and every row that uses it. `DEVICE_FLOW_REQUESTS` counts submissions that
# reached the refusing transport, never HTTP requests, so zero means the
# capability gate held and is the one value every platform shares.
#
# macOS is registered under the recorded distributable identity since BPR-0318,
# Linux since BPR-0310, and Windows since BPR-0311, so on all three the real
# flow starts and the refusing transport is never touched. What it starts
# against is the difference this expression exists to remove. macOS used to get
# its terminal from sandbox-exec and Linux from a network namespace whose only
# interface is loopback, while Windows carries WINDOWS_UNCONTAINED - BPR-0362
# exempts these rows from the AppContainer because a lowbox token cannot give
# them the drive-letter link, the mount-point manager, or the pipe namespace -
# so on Windows nothing stood in front of the network at all, the flow reached
# `awaiting_authorization` against github.com, and a device code was minted once
# per run per row.
#
# `--network-denied` replaces all three with the application denying its own
# egress: the device-authorization wire is composed against a closed loopback
# port rather than the discovered system proxy, so the connect is refused inside
# the process before anything is dialled, whatever the harness or the station
# can reach. It denies at the socket, which is what these rows actually needed
# and the one thing containment could never have given them, so
# WINDOWS_UNCONTAINED stays and is now beside the point.
#
# One mechanism, so one value: `failed`, which macOS and Linux already recorded
# and which no longer depends on anything being reachable. An unregistered
# platform composes no wire for the override to apply to, so it keeps answering
# the typed refusal.
if(APPLE OR WIN32 OR CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set(bpr_device_selection_denied_self_test_expression
        "DEVICE_FLOW_STAGE:failed[\r\n]+DEVICE_FLOW_REQUESTS:0[\r\n]+DEVICE_FLOW_REGISTERED_SELECTION_OK")
else()
    set(bpr_device_selection_denied_self_test_expression
        "DEVICE_FLOW_STAGE:unavailable[\r\n]+DEVICE_FLOW_REQUESTS:0[\r\n]+DEVICE_FLOW_UNAVAILABLE_OK")
endif()

# An automated application run bounds itself in wall clock so that it always
# reports its stage, verdict, and evidence before CTest kills the process. A
# run killed by the harness reports nothing at all: that is what made a stalled
# stage unattributable, and it is the whole reason these two numbers exist.
#
# They only mean anything together, so this states the relationship once and
# refuses a pair that does not hold. `RUNS` is how many times the test starts
# the application under a budget. `RESERVE_MS` is everything the budget does
# not cover: process start, shutdown, writing evidence, and any invocation that
# exits during argument parsing before a run is ever scheduled.
#
# The rule is that the worst case the application permits itself must fit
# inside three quarters of the harness allowance. The remaining quarter belongs
# to CTest and is never meant to be spent.
#
# Setting `TIMEOUT` only through this function is deliberate. A timeout raised
# or a budget lowered on its own is exactly the drift that produced the
# original failure, and here it cannot be done without restating both.
function(bpr_bound_automated_run bpr_test_name)
    cmake_parse_arguments(
        PARSE_ARGV
        1
        arg
        ""
        "TIMEOUT;DEBUG_TIMEOUT;BUDGET_MS;RUNS;RESERVE_MS"
        ""
    )
    foreach(required IN ITEMS TIMEOUT BUDGET_MS RUNS RESERVE_MS)
        if(NOT DEFINED arg_${required})
            message(
                FATAL_ERROR
                "${bpr_test_name}: ${required} is required to bound the run"
            )
        endif()
    endforeach()

    math(
        EXPR
        bpr_worst_case_ms
        "${arg_RUNS} * ${arg_BUDGET_MS} + ${arg_RESERVE_MS}"
    )
    math(EXPR bpr_harness_ms "${arg_TIMEOUT} * 1000")
    math(EXPR bpr_permitted_ms "${bpr_harness_ms} * 3 / 4")
    if(bpr_worst_case_ms GREATER bpr_permitted_ms)
        message(
            FATAL_ERROR
            "${bpr_test_name}: the application would permit itself "
            "${bpr_worst_case_ms} ms (${arg_RUNS} run(s) of ${arg_BUDGET_MS} ms "
            "plus ${arg_RESERVE_MS} ms outside the budget), which exceeds the "
            "${bpr_permitted_ms} ms three-quarter share of its ${arg_TIMEOUT} s "
            "CTest timeout. A stalled stage would be killed by the harness with "
            "no stage, verdict, or evidence reported."
        )
    endif()

    math(EXPR bpr_headroom_ms "${bpr_harness_ms} - ${bpr_worst_case_ms}")
    message(
        STATUS
        "bpr: ${bpr_test_name} bounds itself at ${bpr_worst_case_ms} ms inside "
        "a ${bpr_harness_ms} ms timeout (${bpr_headroom_ms} ms headroom)"
    )
    # [[BPR-1973]]. A bounded Debug functional watchdog changes no
    # application run budget or optimized timing requirement.
    set(bpr_test_timeout "${arg_TIMEOUT}")
    if(DEFINED arg_DEBUG_TIMEOUT)
        if(NOT arg_DEBUG_TIMEOUT MATCHES "^[1-9][0-9]*$")
            message(FATAL_ERROR "${bpr_test_name}: DEBUG_TIMEOUT must be a positive integer")
        endif()
        if(arg_DEBUG_TIMEOUT LESS arg_TIMEOUT)
            message(FATAL_ERROR "${bpr_test_name}: DEBUG_TIMEOUT must not shorten TIMEOUT")
        endif()
        set(bpr_test_timeout "$<IF:$<CONFIG:Debug>,${arg_DEBUG_TIMEOUT},${arg_TIMEOUT}>")
    endif()
    set_tests_properties("${bpr_test_name}" PROPERTIES TIMEOUT "${bpr_test_timeout}")
endfunction()

# Sizing and failure-reporting rule: docs/development/build-and-test-reference.md,
# "Run budgets and row timeouts" (BPR-0905).
# Budgets, each read together with the timeout it sits inside. See
# `bpr_bound_automated_run` above and `default_automated_run_budget` in
# `src/app/main.cpp`.
#
# Each is set against what the run actually takes on an idle host, with room
# for a loaded one. Measured on macOS 15.7.7 arm64, Qt 6.11.1:
#
#   self test                       0.5 s   budget 8 s     16x
#   fixture render and workbench   12-13 s  budget 40 s     3x
#   native appearance probe        ~11 s    budget 30 s   2.7x
#   epoch phase                     25 s    budget 120 s  4.8x
#
# A budget is not a target. It is the point past which waiting has stopped
# being useful and the run should say what it was waiting for.
#
# The epoch phase is the one whose headroom was measured against a host doing
# something else, because that is where it kept running out (BPR-0555). Four
# rows failed the RFC-BPR-0016 closeout matrix on 2026-09-03 at 60 s, and were
# reproduced failing at the head that session started from, so the seed was not
# slow by construction; the host was reindexing. Re-measured on 2026-09-03 on
# macOS 15.7.7 arm64, Qt 6.11.1, three consecutive seed phases driven directly:
#
#   quiet host, previously recorded            25.0 s
#   load average 5.1 (browser, an Android      34.7 s, 33.3 s, 33.4 s
#     emulator, WindowServer)
#   the hosts that failed, from their own      60.0 s to 68.6 s
#     PUBLIC_PATH_BUDGET lines
#
# 120 s is 4.8x the quiet measurement, 3.5x the loaded one, and 1.75x the worst
# a real host has actually taken. The seed itself was left alone: its cost is
# writing a Git object cache and a SQLite catalog for real, which is the point
# of the fixture, and making it cheaper means changing what these rows drive.
set(bpr_self_test_budget_ms 8000)
set(bpr_fixture_run_budget_ms 40000)
set(bpr_native_appearance_budget_ms 30000)
set(bpr_epoch_phase_budget_ms 120000)
set(bpr_stall_budget_ms 5000)

set(bpr_test_qt_root "")
if(DEFINED Qt6_ROOT)
    set(bpr_test_qt_root "${Qt6_ROOT}")
endif()
set(bpr_test_qt_dir "")
if(DEFINED BPR_PRODUCER_QT6_DIR)
    set(bpr_test_qt_dir "${BPR_PRODUCER_QT6_DIR}")
endif()

bpr_add_network_isolated_test(
    NAME application_public_path
    WINDOWS_UNCONTAINED
    COMMAND
        $<TARGET_FILE:app_better_pull_review>
        --self-test
        --automated-run-budget-ms
        ${bpr_self_test_budget_ms}
)
set_tests_properties(
    application_public_path
    PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
        PASS_REGULAR_EXPRESSION
            "PUBLIC_PATH_OK[\r\n]+NATIVE_PLATFORM_VAULT_SELECTED:${bpr_native_platform_vault_self_test_result}[\r\n]+CLI_ENTRY_ABSENT_OK[\r\n]+CLI_ENTRY_CARDS:1"
)
bpr_bound_automated_run(
    application_public_path
    TIMEOUT 15
    DEBUG_TIMEOUT 120
    BUDGET_MS ${bpr_self_test_budget_ms}
    RUNS 1
    RESERVE_MS 2000
)

bpr_add_network_isolated_test(
    NAME application_public_path_ghes_cli_unavailable
    WINDOWS_UNCONTAINED
    COMMAND
        $<TARGET_FILE:app_better_pull_review>
        --self-test
        --ghes-host
        ghe.example.invalid
        --automated-run-budget-ms
        ${bpr_self_test_budget_ms}
)
set_tests_properties(
    application_public_path_ghes_cli_unavailable
    PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
        PASS_REGULAR_EXPRESSION
            "PUBLIC_PATH_OK[\r\n]+NATIVE_PLATFORM_VAULT_SELECTED:${bpr_native_platform_vault_self_test_result}[\r\n]+CLI_ENTRY_ABSENT_OK[\r\n]+CLI_ENTRY_CARDS:2"
)
bpr_bound_automated_run(
    application_public_path_ghes_cli_unavailable
    TIMEOUT 15
    BUDGET_MS ${bpr_self_test_budget_ms}
    RUNS 1
    RESERVE_MS 2000
)

# RFC-BPR-0016. Three selectors, because "the choice exists", "GitHub.com
# refuses it", and "GHES refuses it too" fail for different reasons and one
# combined row would hide which. Each drives the shipped binary, so the
# evidence is the composed application rather than a helper that links the same
# symbols. The tests-disabled Release absence scan is a separate closeout
# command in docs/development/build-and-test-reference.md, exactly as the CLI one is: a
# tests-enabled graph cannot prove what a tests-disabled binary omits.
# [[BPR-2215]], owner decision 2026-11-20. A registered platform's real flow
# waits for GitHub's device-code answer, which is the network's time, not the
# application's: on the Windows qualification PC the request took 8,558 ms to
# `awaiting_authorization`, and curl to the same endpoint 3.3 to 6.0 s (TCP
# connect 1.4 to 3.5 s) against 0.16 to 0.20 s from a Mac. So this row's run
# has 20 s on every platform instead of the shared self-test budget.
set(bpr_device_authorization_budget_ms 20000)
bpr_add_network_isolated_test(
    NAME application_device_authorization_public_path
    WINDOWS_UNCONTAINED
    COMMAND
        $<TARGET_FILE:app_better_pull_review>
        --self-test
        --device-authorization-probe
        --automated-run-budget-ms
        ${bpr_device_authorization_budget_ms}
)
set_tests_properties(
    application_device_authorization_public_path
    PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
        PASS_REGULAR_EXPRESSION
            "PUBLIC_PATH_OK[\r\n]+NATIVE_PLATFORM_VAULT_SELECTED:${bpr_native_platform_vault_self_test_result}[\r\n]+CLI_ENTRY_ABSENT_OK[\r\n]+CLI_ENTRY_CARDS:1[\r\n]+DEVICE_FLOW_HOST_COMPOSED:true[\r\n]+DEVICE_FLOW_PRESENTED:true"
)
bpr_bound_automated_run(
    application_device_authorization_public_path
    TIMEOUT 30
    DEBUG_TIMEOUT 120
    BUDGET_MS ${bpr_device_authorization_budget_ms}
    RUNS 1
    RESERVE_MS 2000
)

# BPR-0515. `WINDOWS_UNCONTAINED` stays: BPR-0362's reasoning is unchanged, and
# this test still needs the drive-letter link, the mount-point manager, and the
# pipe namespace that a lowbox token cannot reach. `--network-denied` does not
# contain the process; it denies at the socket, which is what this row actually
# needed and the one thing the container could never have given it.
# The selector's name predates the registered selection: on an unregistered
# platform its stage is `unavailable`, and on every shipped platform it is now
# the dev-tree device-authorization gate under local denial (BPR-0515), landing
# on `failed`. The name stays because six gates bind it by string and the closed
# cards record it (BPR-0285); read it as "the dev-tree device gate".
bpr_add_network_isolated_test(
    NAME application_device_authorization_unavailable
    WINDOWS_UNCONTAINED
    COMMAND
        $<TARGET_FILE:app_better_pull_review>
        --self-test
        --ghes-host
        ghe.example.invalid
        --device-authorization-probe
        --network-denied
        --automated-run-budget-ms
        ${bpr_self_test_budget_ms}
)
set_tests_properties(
    application_device_authorization_unavailable
    PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
        PASS_REGULAR_EXPRESSION
            "${bpr_device_selection_denied_self_test_expression}"
)
bpr_bound_automated_run(
    application_device_authorization_unavailable
    TIMEOUT 15
    DEBUG_TIMEOUT 120
    BUDGET_MS ${bpr_self_test_budget_ms}
    RUNS 1
    RESERVE_MS 2000
)

# The registered course, and the only place RFC-BPR-0016's headline claim can
# be observed rather than argued: the recorded BPR-0276 grant runs through the
# real host, the real enrollment boundary, and the real vault, and the token is
# then looked for in every file the application wrote. A registered capability
# exists nowhere else - BPR-0276's identity is private and owner-only and a
# distributable one is BPR-0318's - so this course needs the fixture, and it
# ends at the grant's terminal rather than continuing into the fixture's own
# pull-request stages.
#
# BPR-0539. The count alone did not make that claim. The course connected the
# fixture account before it began, `github_connect_action` enrolled the
# fixture's own 32 random bytes, and the one store this row counted was that
# credential rather than the grant - whose own enrollment then arrived as a
# second establishment the fixture vault refused. The course now runs the
# grant as its first session, and the row reads the identity of what was
# stored rather than only how often: `DEVICE_FLOW_VAULT_STORED_TOKEN` is the
# leading 16 hex digits of the SHA-256 of the bytes the vault accepted, and
# the value pinned here is that digest for the recorded grant's own access
# token - `printf '%s' fixture-access-token-0276 | shasum -a 256` - so the row
# is anchored to a value outside the process rather than to the fixture's own
# say-so. `DEVICE_FLOW_STORED_IS_GRANT` is the comparison the fixture makes
# between the two, and the connect credential is random per run, so it can
# match neither.
bpr_add_network_isolated_test(
    NAME application_device_authorization_registered_course
    WINDOWS_UNCONTAINED
    COMMAND
        $<TARGET_FILE:app_better_pull_review>
        --self-test
        --github-fixture
        github-com
        --device-authorization-probe
        --device-authorization-registered-course
        --automated-run-budget-ms
        ${bpr_self_test_budget_ms}
)
set_tests_properties(
    application_device_authorization_registered_course
    PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
        PASS_REGULAR_EXPRESSION
            "DEVICE_FLOW_STAGE:authorized[\r\n]+DEVICE_FLOW_REQUESTS:0[\r\n]+DEVICE_FLOW_VAULT_STORED_TOKEN:f5505a4b89c07e21[\r\n]+DEVICE_FLOW_STORED_IS_GRANT:true[\r\n]+DEVICE_FLOW_REFRESH_RETAINED:false[\r\n]+DEVICE_FLOW_CLEANUP_FAILED:false[\r\n]+DEVICE_FLOW_ENROLLMENTS:1[\r\n]+DEVICE_FLOW_VAULT_STORES:1[\r\n]+DEVICE_FLOW_DURABLE_COPIES:0[\r\n]+DEVICE_FLOW_TRANSPORT_SUBMISSIONS:2[\r\n]+DEVICE_FLOW_ENROLLED_OK"
)
bpr_bound_automated_run(
    application_device_authorization_registered_course
    TIMEOUT 15
    DEBUG_TIMEOUT 120
    BUDGET_MS ${bpr_self_test_budget_ms}
    RUNS 1
    RESERVE_MS 2000
)

# BPR-0536. The registered course carried one step past its terminal, and the
# only place RFC-BPR-0016's claim-matrix row 9 can be observed through the
# composed graph rather than at the host: the recorded grant enrolls, the
# composition binds the refresh authority from the accepted session, and the
# renewal rotates the access and refresh material under that same vault
# authority before the access token expires. Two vault stores, because the
# rotation enrolls the rotated access token under the authority the grant
# established - that is the rotation being durable rather than a second
# enrollment - and `DEVICE_FLOW_DURABLE_COPIES` stays zero because nothing the
# renewal writes goes anywhere but the vault. `WINDOWS_UNCONTAINED` and the
# isolation keyword are the registered course's, unchanged: this row runs the
# same graph with one more flag.
#
# BPR-0547. `DEVICE_FLOW_REFRESH_DELETES:1` is which erasure the retained flag
# beside it reports. The rotation ends by enrolling the rotated access token,
# which supersedes the session the grant established; a build that carries the
# refresh slot's erasure along with that supersession destroys the material the
# rotation stored a moment earlier, and the orderly shutdown's own erasure
# afterwards leaves `RETAINED:false` looking exactly the same. One erasure is
# the shutdown's. Two is the renewal chain destroying itself, and the next
# renewal answering `refresh_absent`.
#
# BPR-0547. And `DEVICE_FLOW_ROTATIONS:2`, because one rotation is satisfied by
# a chain that has already destroyed itself: nothing has had to spend the
# material the first rotation wrote. The second renewal is the one that reads
# the slot the first filled, so the row now drives it -- the composed clock
# steps once per renewal the host arms rather than once, which is the only
# input a course cannot otherwise supply. Every count moves with it: a third
# vault store for the second rotation's access token, a third refresh store for
# its renewable material, and `DEVICE_FLOW_REFRESH_STORED_TOKEN` naming which
# rotation last wrote the slot, since the fixture's renewal answers carry the
# renewal's number. Read beside the single erasure, that digest is the second
# rotation's material being durable until the orderly shutdown took it. The
# erasure count does not move: retention is what makes the second rotation
# possible, so the shutdown is still the only occasion that erases.
#
# The bounds are raised, and for a measured reason. Each of the two renewals is
# made due one second from the moment it is armed rather than at once: a
# rotation arms the next renewal in the same turn that enrolls its new access
# token, while that enrollment is still travelling through the profile
# activation and the vault operations that decide what the refresh slot holds.
# A renewal due in that same instant outruns them and reads a slot nothing has
# touched yet, which is a race the shipped product never runs -- there the next
# renewal is eight hours after the supersession settled. So the row costs two
# seconds of deliberate waiting it did not cost before, and it is measured
# rather than assumed: 8.5 s beside one other test and 10.1 s alone on a
# JaegAW macOS station with another build running, against 5.6 s when both
# renewals were due the instant they were armed. The two seconds are a fixed
# cost rather than variance, which is why the budget moves with them.
set(bpr_refresh_course_budget_ms 12000)
bpr_add_network_isolated_test(
    NAME application_device_authorization_refresh_course
    WINDOWS_UNCONTAINED
    COMMAND
        $<TARGET_FILE:app_better_pull_review>
        --self-test
        --github-fixture
        github-com
        --device-authorization-probe
        --device-authorization-refresh-course
        --automated-run-budget-ms
        ${bpr_refresh_course_budget_ms}
)
set_tests_properties(
    application_device_authorization_refresh_course
    PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
        PASS_REGULAR_EXPRESSION
            "DEVICE_FLOW_STAGE:authorized[\r\n]+DEVICE_FLOW_REQUESTS:0[\r\n]+DEVICE_FLOW_ROTATIONS:2[\r\n]+DEVICE_FLOW_REFRESH_STATE:scheduled[\r\n]+DEVICE_FLOW_VAULT_STORES:3[\r\n]+DEVICE_FLOW_DURABLE_COPIES:0[\r\n]+DEVICE_FLOW_REFRESH_BOUND:true[\r\n]+DEVICE_FLOW_REFRESH_RESUMES:0[\r\n]+DEVICE_FLOW_REFRESH_RETAINED:false[\r\n]+DEVICE_FLOW_REFRESH_STORES:3[\r\n]+DEVICE_FLOW_REFRESH_DELETES:1[\r\n]+DEVICE_FLOW_REFRESH_STORED_TOKEN:e2e8c030e3a107e9[\r\n]+DEVICE_FLOW_CLEANUP_FAILED:false[\r\n]+DEVICE_FLOW_REFRESH_OK"
)
bpr_bound_automated_run(
    application_device_authorization_refresh_course
    TIMEOUT 25
    BUDGET_MS ${bpr_refresh_course_budget_ms}
    RUNS 1
    RESERVE_MS 2000
)

# BPR-0540. The renewal course's composition driven the other way round, and
# the only place the review's finding can be observed rather than argued: the
# refresh slot already holds a past grant's material when the run starts - the
# state an orderly shutdown used to leave behind, keyed by authority and
# outliving the process that earned it - and the session this run establishes
# is the credential the reviewer pasted. Presence of that material is not
# permission to spend it. A build that answers renewability from the slot
# alone resumes here, rotates, and supersedes the pasted session with a device
# one nobody asked for; the pinned counters are each half of that sequence
# refusing to start, and `DEVICE_FLOW_STORED_IS_PASTED` is the load-bearing
# one, because only the digest can tell the two candidate sessions apart. The
# digests are random per run - the connect credential is 32 fresh bytes - so
# the row pins their equality rather than their value. `REFRESH_RETAINED:false`
# is the other half of the same slice: the orphan is erased at shutdown rather
# than merely left unspent. `WINDOWS_UNCONTAINED` and the isolation keyword are
# the renewal course's, unchanged: this row runs the same graph, seeded, with
# one flag more.
bpr_add_network_isolated_test(
    NAME application_device_authorization_orphan_course
    WINDOWS_UNCONTAINED
    COMMAND
        $<TARGET_FILE:app_better_pull_review>
        --self-test
        --github-fixture
        github-com
        --device-authorization-probe
        --device-authorization-orphan-course
        --automated-run-budget-ms
        ${bpr_self_test_budget_ms}
)
set_tests_properties(
    application_device_authorization_orphan_course
    PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
        PASS_REGULAR_EXPRESSION
            "DEVICE_FLOW_REFRESH_RESUMES:0[\r\n]+DEVICE_FLOW_ROTATIONS:0[\r\n]+DEVICE_FLOW_VAULT_STORES:1[\r\n]+DEVICE_FLOW_REFRESH_STORES:0[\r\n]+DEVICE_FLOW_REFRESH_RETAINED:false[\r\n]+DEVICE_FLOW_VAULT_STORED_TOKEN:[0-9a-f]+[\r\n]+DEVICE_FLOW_PASTED_TOKEN:[0-9a-f]+[\r\n]+DEVICE_FLOW_STORED_IS_PASTED:true[\r\n]+DEVICE_FLOW_ORPHAN_OK"
)
bpr_bound_automated_run(
    application_device_authorization_orphan_course
    TIMEOUT 15
    BUDGET_MS ${bpr_self_test_budget_ms}
    RUNS 1
    RESERVE_MS 2000
)

# RFC-BPR-0016's browser handoff, and its construction cut. Both drive the
# registered course, because `awaiting_authorization` is the only stage that
# has an address to open and the recorded grant is the only composition that
# reaches it without a human. Neither starts a browser: a tests-enabled graph
# binds the recording opener rather than `system_browser_opener`, so what these
# prove is that the action reaches a bound capability and what the host makes
# of the answer. That the shipped opener is the one bound in a shipped graph is
# proven by linkage (`composed_application_hosts`) and by construction; that it
# reaches a real browser is a target-native observation the stations record.
bpr_add_network_isolated_test(
    NAME application_device_authorization_browser_handoff
    WINDOWS_UNCONTAINED
    COMMAND
        $<TARGET_FILE:app_better_pull_review>
        --self-test
        --github-fixture
        github-com
        --device-authorization-probe
        --device-authorization-registered-course
        --device-authorization-browser-probe
        --automated-run-budget-ms
        ${bpr_self_test_budget_ms}
)
set_tests_properties(
    application_device_authorization_browser_handoff
    PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
        PASS_REGULAR_EXPRESSION
            "DEVICE_FLOW_BROWSER_COMPOSED:true[\r\n]+DEVICE_FLOW_BROWSER_OPENS:1[\r\n]+DEVICE_FLOW_HANDOFF:opened[\r\n]+DEVICE_FLOW_ENROLLMENTS:1"
)
bpr_bound_automated_run(
    application_device_authorization_browser_handoff
    TIMEOUT 15
    DEBUG_TIMEOUT 120
    BUDGET_MS ${bpr_self_test_budget_ms}
    RUNS 1
    RESERVE_MS 2000
)

# The construction cut. One construction removed and nothing else: the same
# course, the same flow, the same grant reaching the same vault once, with no
# browser capability bound. The action still answers - `unavailable`, which is
# what every build did before the opener was composed - and the positive marker
# is false, so a run that quietly stopped composing the opener could not pass
# the handoff contract above by accident.
bpr_add_network_isolated_test(
    NAME application_device_authorization_browser_absent
    WINDOWS_UNCONTAINED
    COMMAND
        $<TARGET_FILE:app_better_pull_review>
        --self-test
        --github-fixture
        github-com
        --device-authorization-probe
        --device-authorization-registered-course
        --device-authorization-browser-probe
        --device-authorization-browser-absent
        --automated-run-budget-ms
        ${bpr_self_test_budget_ms}
)
set_tests_properties(
    application_device_authorization_browser_absent
    PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
        PASS_REGULAR_EXPRESSION
            "DEVICE_FLOW_PRESENTED:true[\r\n]+DEVICE_FLOW_STAGE:authorized[\r\n]+DEVICE_FLOW_REQUESTS:0[\r\n]+DEVICE_FLOW_BROWSER_COMPOSED:false[\r\n]+DEVICE_FLOW_BROWSER_OPENS:0[\r\n]+DEVICE_FLOW_HANDOFF:unavailable[\r\n]+DEVICE_FLOW_ENROLLMENTS:1"
)
bpr_bound_automated_run(
    application_device_authorization_browser_absent
    TIMEOUT 15
    DEBUG_TIMEOUT 120
    BUDGET_MS ${bpr_self_test_budget_ms}
    RUNS 1
    RESERVE_MS 2000
)

# BPR-0797. Which capabilities the runnable application composes, asserted by
# identity, in the two configurations it is run in.
#
# Every other row here either injects its own opener or asserts widgets and
# sentences, so every one of them passed while the button a person presses
# reached `recording_device_authorization_browser` -- whose `open()` is
# `++Opens; return true;` -- and the account row said "Opened in your browser."
# about a browser nothing had asked to open. The owner reported exactly that.
# `device_browser_opens()` had no reader in tests/ at all.
#
# The pair differs in one thing: whether the automated test boundary marker
# that `bpr_add_network_isolated_test` injects is present. The first row is an
# ordinary run and must compose the recorder, which is the guarantee that no
# suite can start a browser. The second takes the marker away, which is the
# configuration a person's own build runs in, and must compose
# `system_browser_opener` and offer the real GitHub CLI read.
#
# Neither opens anything. The probe composes, reports and shuts down at the
# start stage: it selects no device path, so no verification address exists to
# hand anywhere, and it runs no CLI course, so it needs no platform vault and
# passes on a station whose keychain is locked (the limitation BPR-0775
# recorded for every fixture-less self-test row). `--network-denied` composes
# the device wire against a closed loopback port besides, and on macOS the
# sandbox denies egress. Independent reasons, because the row that gets this
# wrong opens a browser on whoever is running the suite.
# [[BPR-0982]]. Since [[BPR-0909]] the CLI way in is the Use GitHub CLI entry,
# wired only where the composed run offers the read; no card carries a
# precomposed GitHub CLI label any more.
# RFC-BPR-0015 enabled the CLI read on macOS, and [[BPR-1791]] on Windows and
# Linux, so every registered platform's product run offers it; an unregistered
# platform composes the same answer as a suite does, for a different reason.
if(APPLE OR WIN32 OR CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set(bpr_product_run_cli_read "available")
    set(bpr_product_run_cli_entry "offered")
else()
    set(bpr_product_run_cli_read "unavailable")
    set(bpr_product_run_cli_entry "absent")
endif()
bpr_add_network_isolated_test(
    NAME application_composition_capabilities_inside_boundary
    WINDOWS_UNCONTAINED
    COMMAND
        $<TARGET_FILE:app_better_pull_review>
        --self-test
        --composition-capability-probe
        --network-denied
        --automated-run-budget-ms
        ${bpr_self_test_budget_ms}
)
set_tests_properties(
    application_composition_capabilities_inside_boundary
    PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
        PASS_REGULAR_EXPRESSION
            "COMPOSITION_TEST_BOUNDARY:inside[\r\n]+COMPOSITION_BROWSER:recording[\r\n]+COMPOSITION_CLI_READ:unavailable[\r\n]+COMPOSITION_CLI_ENTRY:absent"
)
bpr_bound_automated_run(
    application_composition_capabilities_inside_boundary
    TIMEOUT 15
    DEBUG_TIMEOUT 120
    BUDGET_MS ${bpr_self_test_budget_ms}
    RUNS 1
    RESERVE_MS 2000
)

bpr_add_network_isolated_test(
    NAME application_composition_capabilities_product_run
    WINDOWS_UNCONTAINED
    COMMAND
        $<TARGET_FILE:app_better_pull_review>
        --self-test
        --composition-capability-probe
        --network-denied
        --automated-run-budget-ms
        ${bpr_self_test_budget_ms}
)
set_tests_properties(
    application_composition_capabilities_product_run
    PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
        PASS_REGULAR_EXPRESSION
            "COMPOSITION_TEST_BOUNDARY:outside[\r\n]+COMPOSITION_BROWSER:system[\r\n]+COMPOSITION_CLI_READ:${bpr_product_run_cli_read}[\r\n]+COMPOSITION_CLI_ENTRY:${bpr_product_run_cli_entry}"
)
# The one row in the tree that stands outside the boundary on purpose. Appended
# after the seam's own `set:1`, and `ENVIRONMENT_MODIFICATION` is applied in
# list order, so this erases it for this row and no other.
set_property(
    TEST application_composition_capabilities_product_run
    APPEND
    PROPERTY ENVIRONMENT_MODIFICATION "BPR_AUTOMATED_TEST_BOUNDARY=unset:"
)
bpr_bound_automated_run(
    application_composition_capabilities_product_run
    TIMEOUT 15
    DEBUG_TIMEOUT 120
    BUDGET_MS ${bpr_self_test_budget_ms}
    RUNS 1
    RESERVE_MS 2000
)

# [[BPR-0526]]'s mount, and its construction cut, on the same terms as the
# browser pair above: one course, one difference. The first starts the flow by
# pressing the begin control on the panel the shipped window mounts, found by
# the accessible name it announces rather than through any accessor the
# composition holds, and then makes the identical registered-course claim -
# same terminal, same single enrollment, same single vault store, same two
# recorded submissions. A window that stopped mounting the panel, or a
# composition that stopped wiring it, reports `DEVICE_FLOW_PANEL_BEGAN:false`
# and never reaches that claim.
#
# The second removes exactly one thing: composition adopts neither edge of the
# panel. The window still draws it, `select_device_authorization` still starts
# the same flow to the same terminal, and the positive marker is false - so a
# graph that quietly stopped composing the panel cannot pass the course above
# by accident.
bpr_add_network_isolated_test(
    NAME application_device_authorization_panel_course
    WINDOWS_UNCONTAINED
    COMMAND
        $<TARGET_FILE:app_better_pull_review>
        --self-test
        --github-fixture
        github-com
        --device-authorization-probe
        --device-authorization-registered-course
        --device-authorization-panel-course
        --automated-run-budget-ms
        ${bpr_self_test_budget_ms}
)
set_tests_properties(
    application_device_authorization_panel_course
    PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
        PASS_REGULAR_EXPRESSION
            "DEVICE_FLOW_ENROLLMENTS:1[\r\n]+DEVICE_FLOW_VAULT_STORES:1[\r\n]+DEVICE_FLOW_DURABLE_COPIES:0[\r\n]+DEVICE_FLOW_TRANSPORT_SUBMISSIONS:2[\r\n]+DEVICE_FLOW_ENROLLED_OK[\r\n]+DEVICE_FLOW_PANEL_BEGAN:true[\r\n]+DEVICE_FLOW_PANEL_COMPOSED:true"
)
bpr_bound_automated_run(
    application_device_authorization_panel_course
    TIMEOUT 15
    DEBUG_TIMEOUT 120
    BUDGET_MS ${bpr_self_test_budget_ms}
    RUNS 1
    RESERVE_MS 2000
)

bpr_add_network_isolated_test(
    NAME application_device_authorization_panel_absent
    WINDOWS_UNCONTAINED
    COMMAND
        $<TARGET_FILE:app_better_pull_review>
        --self-test
        --github-fixture
        github-com
        --device-authorization-probe
        --device-authorization-registered-course
        --device-authorization-panel-absent
        --automated-run-budget-ms
        ${bpr_self_test_budget_ms}
)
set_tests_properties(
    application_device_authorization_panel_absent
    PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
        PASS_REGULAR_EXPRESSION
            "DEVICE_FLOW_ENROLLMENTS:1[\r\n]+DEVICE_FLOW_VAULT_STORES:1[\r\n]+DEVICE_FLOW_DURABLE_COPIES:0[\r\n]+DEVICE_FLOW_TRANSPORT_SUBMISSIONS:2[\r\n]+DEVICE_FLOW_ENROLLED_OK[\r\n]+DEVICE_FLOW_PANEL_COMPOSED:false"
)
bpr_bound_automated_run(
    application_device_authorization_panel_absent
    TIMEOUT 15
    DEBUG_TIMEOUT 120
    BUDGET_MS ${bpr_self_test_budget_ms}
    RUNS 1
    RESERVE_MS 2000
)

# BPR-0535. The enterprise negative the row above could never make: every
# course beside it begins for the front profile, and the picker is the only
# thing that can bind the mounted panel to another one. The capability is
# composed for GitHub.com, so a begin pressed while a GHES profile is selected
# has to end in the typed refusal with nothing built - on every platform,
# registered or not, which is why the expression names no platform. The wire is
# composed under local denial like the gate above, so a run that stopped
# refusing reaches a closed loopback port rather than github.com.
bpr_add_network_isolated_test(
    NAME application_device_authorization_ghes_refusal
    WINDOWS_UNCONTAINED
    COMMAND
        $<TARGET_FILE:app_better_pull_review>
        --self-test
        --ghes-host
        ghe.example.invalid
        --device-authorization-probe
        --device-authorization-ghes-course
        --network-denied
        --automated-run-budget-ms
        ${bpr_self_test_budget_ms}
)
set_tests_properties(
    application_device_authorization_ghes_refusal
    PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
        PASS_REGULAR_EXPRESSION
            "DEVICE_FLOW_STAGE:unavailable[\r\n]+DEVICE_FLOW_REQUESTS:0[\r\n]+DEVICE_FLOW_GHES_BEGIN_REFUSED:true[\r\n]+DEVICE_FLOW_GHES_REFUSAL_OK"
)
bpr_bound_automated_run(
    application_device_authorization_ghes_refusal
    TIMEOUT 15
    DEBUG_TIMEOUT 120
    BUDGET_MS ${bpr_self_test_budget_ms}
    RUNS 1
    RESERVE_MS 2000
)

bpr_add_network_isolated_test(
    NAME application_device_authorization_release_contract
    WINDOWS_UNCONTAINED
    COMMAND
        $<TARGET_FILE:app_better_pull_review>
        --self-test
        --device-authorization-probe
        --network-denied
        --automated-run-budget-ms
        ${bpr_self_test_budget_ms}
)
set_tests_properties(
    application_device_authorization_release_contract
    PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
        # The whole shipped chain in one expression, in order: the real
        # platform vault rather than a fixture, the existing CLI refusal
        # unchanged beside it, and then the device path composed, presented,
        # and answering the platform's shipped selection — the typed refusal
        # where unregistered, the started-then-locally-refused real flow where
        # registered. This row runs the same tests-enabled binary against the
        # same registered selection as the gate above, so BPR-0515 gives it the
        # same `--network-denied` and the same terminal: the dev-tree matrix
        # makes no real GitHub connection on any platform. What the override
        # does not change is what this row is for — the shipped composition,
        # the real vault, and the shipped capability are exactly what a
        # tests-disabled Release inherits. What it cannot check here is symbol
        # absence, which is the separate closeout scan.
        PASS_REGULAR_EXPRESSION
            "NATIVE_PLATFORM_VAULT_SELECTED:${bpr_native_platform_vault_self_test_result}[\r\n]+CLI_ENTRY_ABSENT_OK[\r\n]+CLI_ENTRY_CARDS:1[\r\n]+DEVICE_FLOW_HOST_COMPOSED:true[\r\n]+DEVICE_FLOW_PRESENTED:true[\r\n]+${bpr_device_selection_denied_self_test_expression}"
)
bpr_bound_automated_run(
    application_device_authorization_release_contract
    TIMEOUT 15
    DEBUG_TIMEOUT 120
    BUDGET_MS ${bpr_self_test_budget_ms}
    RUNS 1
    RESERVE_MS 2000
)

# RFC-BPR-0017's independent expected platform selection. Activating a mode
# sends nothing. The historical unavailable row explicitly names GHES, which
# remains refused on every supported platform.
set(bpr_public_preview_selection_self_test_expression
    "PUBLIC_PREVIEW_COMPOSED:false[\r\n]+PUBLIC_PREVIEW_STAGE:unavailable[\r\n]+PUBLIC_PREVIEW_REQUESTS:0[\r\n]+PUBLIC_PREVIEW_HEADER_EFFECTS:0[\r\n]+PUBLIC_PREVIEW_VAULT_EFFECTS:0[\r\n]+PUBLIC_PREVIEW_SIGN_IN_REQUESTS:0[\r\n]+PUBLIC_PREVIEW_UNAVAILABLE_OK"
)
set(bpr_public_preview_enterprise_self_test_expression
    "${bpr_public_preview_selection_self_test_expression}"
)
if(APPLE OR WIN32 OR CMAKE_SYSTEM_NAME STREQUAL "Linux")
    set(bpr_public_preview_selection_self_test_expression
        "PUBLIC_PREVIEW_COMPOSED:true[\r\n]+PUBLIC_PREVIEW_STAGE:enabled[\r\n]+PUBLIC_PREVIEW_REQUESTS:0[\r\n]+PUBLIC_PREVIEW_HEADER_EFFECTS:0[\r\n]+PUBLIC_PREVIEW_VAULT_EFFECTS:0[\r\n]+PUBLIC_PREVIEW_SIGN_IN_REQUESTS:0[\r\n]+PUBLIC_PREVIEW_ENABLED_OK"
    )
    set(bpr_public_preview_enterprise_self_test_expression
        "PUBLIC_PREVIEW_COMPOSED:true[\r\n]+PUBLIC_PREVIEW_STAGE:refused[\r\n]+PUBLIC_PREVIEW_REQUESTS:0[\r\n]+PUBLIC_PREVIEW_HEADER_EFFECTS:0[\r\n]+PUBLIC_PREVIEW_VAULT_EFFECTS:0[\r\n]+PUBLIC_PREVIEW_SIGN_IN_REQUESTS:0[\r\n]+PUBLIC_PREVIEW_REFUSED_OK"
    )
endif()

bpr_add_network_isolated_test(
    NAME application_anonymous_public_preview_unavailable
    WINDOWS_UNCONTAINED
    COMMAND
        $<TARGET_FILE:app_better_pull_review>
        --self-test
        --ghes-host
        ghe.example.invalid
        --public-preview-probe
        --automated-run-budget-ms
        ${bpr_self_test_budget_ms}
)
set_tests_properties(
    application_anonymous_public_preview_unavailable
    PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
        PASS_REGULAR_EXPRESSION
            "PUBLIC_PATH_OK[\r\n]+NATIVE_PLATFORM_VAULT_SELECTED:${bpr_native_platform_vault_self_test_result}[\r\n]+CLI_ENTRY_ABSENT_OK[\r\n]+CLI_ENTRY_CARDS:2[\r\n]+${bpr_public_preview_enterprise_self_test_expression}"
)
bpr_bound_automated_run(
    application_anonymous_public_preview_unavailable
    TIMEOUT 15
    DEBUG_TIMEOUT 120
    BUDGET_MS ${bpr_self_test_budget_ms}
    RUNS 1
    RESERVE_MS 2000
)

# The tests-disabled-equivalent probe. `--public-preview-probe` is
# unconditional for exactly this reason: the claim a released binary has to be
# able to make is its selected mode and zero-request activation, and a flag
# that existed only in a tests-enabled build could not make it. What this row
# cannot check is symbol absence, which is the separate closeout scan.
bpr_add_network_isolated_test(
    NAME application_anonymous_public_preview_release_contract
    WINDOWS_UNCONTAINED
    COMMAND
        $<TARGET_FILE:app_better_pull_review>
        --self-test
        --public-preview-probe
        --automated-run-budget-ms
        ${bpr_self_test_budget_ms}
)
set_tests_properties(
    application_anonymous_public_preview_release_contract
    PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
        PASS_REGULAR_EXPRESSION
            "NATIVE_PLATFORM_VAULT_SELECTED:${bpr_native_platform_vault_self_test_result}[\r\n]+CLI_ENTRY_ABSENT_OK[\r\n]+CLI_ENTRY_CARDS:1[\r\n]+${bpr_public_preview_selection_self_test_expression}"
)
bpr_bound_automated_run(
    application_anonymous_public_preview_release_contract
    TIMEOUT 15
    DEBUG_TIMEOUT 120
    BUDGET_MS ${bpr_self_test_budget_ms}
    RUNS 1
    RESERVE_MS 2000
)

# [[BPR-0316]]. The verdict a shipped build whose selection is enabled has to
# be able to print. An enabled selection activates the mode from the composed
# authority and reads nothing until a reviewer asks for something, so the
# passing shape here is the opposite of the fixture course's: the mode entered
# with zero requests, no authorization header, and no vault operation. The
# selection is forced from a tests-enabled flag because no platform ships it
# enabled yet; the markers this asserts are the shipped ones.
bpr_add_network_isolated_test(
    NAME application_anonymous_public_preview_enabled_probe
    WINDOWS_UNCONTAINED
    COMMAND
        $<TARGET_FILE:app_better_pull_review>
        --self-test
        --public-preview-selection-enabled-probe
        --automated-run-budget-ms
        ${bpr_self_test_budget_ms}
)
set_tests_properties(
    application_anonymous_public_preview_enabled_probe
    PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
        PASS_REGULAR_EXPRESSION
            "NATIVE_PLATFORM_VAULT_SELECTED:${bpr_native_platform_vault_self_test_result}[\r\n]+CLI_ENTRY_ABSENT_OK[\r\n]+CLI_ENTRY_CARDS:1[\r\n]+PUBLIC_PREVIEW_COMPOSED:true[\r\n]+PUBLIC_PREVIEW_STAGE:enabled[\r\n]+PUBLIC_PREVIEW_REQUESTS:0[\r\n]+PUBLIC_PREVIEW_HEADER_EFFECTS:0[\r\n]+PUBLIC_PREVIEW_VAULT_EFFECTS:0[\r\n]+PUBLIC_PREVIEW_SIGN_IN_REQUESTS:0[\r\n]+PUBLIC_PREVIEW_ENABLED_OK"
)
bpr_bound_automated_run(
    application_anonymous_public_preview_enabled_probe
    TIMEOUT 15
    DEBUG_TIMEOUT 120
    BUDGET_MS ${bpr_self_test_budget_ms}
    RUNS 1
    RESERVE_MS 2000
)

# [[BPR-0316]]. The live candidate's wiring, proven without reaching the
# network. The dry run composes exactly what the live read would compose --
# the shipped anonymous REST factory, the shipped anonymous smart factory, no
# fixture -- enters the mode, and stops before opening anything. The
# production-factories marker is a pointer identity between what the anonymous
# provider was constructed with and the shipped factory this composition
# built, so a graph that routed the signed-out read through any other factory
# turns it false. The row is network-isolated, which is what makes "issued
# nothing" a fact rather than a promise; the read itself is an authorized
# operator step and has no selector.
#
# [[BPR-0316]] part two. The regex is contiguous, so `WIRE_REQUESTS:0`
# following `PRODUCTION_FACTORIES:true` asserts that no per-request
# `PUBLIC_PREVIEW_WIRE_OPERATION` line was printed between them, which is what
# a run that issued nothing must report. `WIRE_SINGLE_ATTEMPT:true` is the
# in-process check that the counting transport refuses a second request for a
# read that already failed -- the mechanism that bounds an authorized read to
# one provider attempt, proven here rather than against the live service --
# and `LIVE_ELAPSED_MS` is the whole course's wall time.
bpr_add_network_isolated_test(
    NAME application_anonymous_public_preview_live_candidate_wiring
    WINDOWS_UNCONTAINED
    COMMAND
        $<TARGET_FILE:app_better_pull_review>
        --self-test
        --public-preview-live-candidate
        octocat/Hello-World/1
        --public-preview-live-candidate-dry-run
        --automated-run-budget-ms
        ${bpr_self_test_budget_ms}
)
set_tests_properties(
    application_anonymous_public_preview_live_candidate_wiring
    PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
        PASS_REGULAR_EXPRESSION
            "PUBLIC_PREVIEW_COMPOSED:true[\r\n]+PUBLIC_PREVIEW_STAGE:enabled[\r\n]+PUBLIC_PREVIEW_REQUESTS:0[\r\n]+PUBLIC_PREVIEW_HEADER_EFFECTS:0[\r\n]+PUBLIC_PREVIEW_VAULT_EFFECTS:0[\r\n]+PUBLIC_PREVIEW_SIGN_IN_REQUESTS:0[\r\n]+PUBLIC_PREVIEW_REVIEW_COMMENT_GROUPS:0[\r\n]+PUBLIC_PREVIEW_WRITE_REFUSALS:0[\r\n]+PUBLIC_PREVIEW_LIVE_CANDIDATE_PRODUCTION_FACTORIES:true[\r\n]+PUBLIC_PREVIEW_WIRE_REQUESTS:0[\r\n]+PUBLIC_PREVIEW_WIRE_CAPABILITY_PROBES:0[\r\n]+PUBLIC_PREVIEW_WIRE_CREDENTIALED_REFUSALS:0[\r\n]+PUBLIC_PREVIEW_WIRE_SINGLE_ATTEMPT:true[\r\n]+PUBLIC_PREVIEW_BUDGET:0/0/0[\r\n]+PUBLIC_PREVIEW_SNAPSHOT_MODE:authenticated[\r\n]+PUBLIC_PREVIEW_CANDIDATE:octocat/Hello-World#1 [\r\n]+PUBLIC_PREVIEW_LIVE_ELAPSED_MS:[0-9]+[\r\n]+PUBLIC_PREVIEW_LIVE_CANDIDATE_OK"
)
bpr_bound_automated_run(
    application_anonymous_public_preview_live_candidate_wiring
    TIMEOUT 15
    DEBUG_TIMEOUT 120
    BUDGET_MS ${bpr_self_test_budget_ms}
    RUNS 1
    RESERVE_MS 2000
)

bpr_add_executable(
    test_better_pull_review_worker_executor_tests
    worker_executor_tests.cpp
)

bpr_add_executable(
    test_better_pull_review_queue_composition_public_path
    queue_composition_public_path.cpp
)
target_link_libraries(
    test_better_pull_review_queue_composition_public_path
    PRIVATE
        BetterPullReview::Composition
)
target_compile_definitions(
    test_better_pull_review_queue_composition_public_path
    PRIVATE
        BPR_BUILD_TESTING=1
)
target_compile_features(
    test_better_pull_review_queue_composition_public_path
    PRIVATE
        cxx_std_23
)
bpr_enable_hardening(test_better_pull_review_queue_composition_public_path)
bpr_enable_warnings(test_better_pull_review_queue_composition_public_path)

bpr_add_executable(test_better_pull_review_thread_resolution_refresh thread_resolution_refresh_public_path.cpp)
target_link_libraries(test_better_pull_review_thread_resolution_refresh PRIVATE BetterPullReview::Composition BetterPullReview::Platform)
target_compile_definitions(test_better_pull_review_thread_resolution_refresh PRIVATE BPR_BUILD_TESTING=1)
target_compile_features(test_better_pull_review_thread_resolution_refresh PRIVATE cxx_std_23)
bpr_enable_hardening(test_better_pull_review_thread_resolution_refresh)
bpr_enable_warnings(test_better_pull_review_thread_resolution_refresh)
# [[BPR-1800]]. Both native Windows configurations pass this exact image
# directly and refuse fixture startup in the container; no lower-level cause
# was sampled. Keep the measured registration beside its verifier pin.
bpr_add_network_isolated_test(NAME application_thread_resolution_refresh WINDOWS_UNCONTAINED COMMAND test_better_pull_review_thread_resolution_refresh)
set_tests_properties(application_thread_resolution_refresh PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
    PASS_REGULAR_EXPRESSION "thread-resolution-refresh-public-path:pass"
    TIMEOUT 120)

# [[BPR-1826]]. A closed or merged pull request's threads resolve and
# unresolve through the composed application; its write connection offers
# nothing else.
bpr_add_executable(test_better_pull_review_closed_thread_resolution closed_pull_request_thread_resolution_public_path.cpp)
target_link_libraries(test_better_pull_review_closed_thread_resolution PRIVATE BetterPullReview::Composition BetterPullReview::Platform)
target_compile_definitions(test_better_pull_review_closed_thread_resolution PRIVATE BPR_BUILD_TESTING=1)
target_compile_features(test_better_pull_review_closed_thread_resolution PRIVATE cxx_std_23)
bpr_enable_hardening(test_better_pull_review_closed_thread_resolution)
bpr_enable_warnings(test_better_pull_review_closed_thread_resolution)
bpr_add_network_isolated_test(NAME application_closed_thread_resolution WINDOWS_UNCONTAINED COMMAND test_better_pull_review_closed_thread_resolution)
set_tests_properties(application_closed_thread_resolution PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
    PASS_REGULAR_EXPRESSION "closed-thread-resolution-public-path:pass"
    TIMEOUT 180)

# [[BPR-1720]]. Help › About as composed: this build's facts, the
# installed legal folder and its regular-file rule, and the links reaching the
# tests-only browser launch with exactly their admitted addresses.
# Configure owns the link setup: Windows AppContainers may read links but
# cannot create them. Refuse missing setup rather than vacuously testing an
# absent file as a rejected symlink.
set(bpr_about_legal_fixture "${CMAKE_CURRENT_BINARY_DIR}/about-legal-fixture")
file(MAKE_DIRECTORY "${bpr_about_legal_fixture}/source" "${bpr_about_legal_fixture}/linked/SOURCE-OFFERS.txt")
file(WRITE "${bpr_about_legal_fixture}/source/THIRD-PARTY-NOTICES.txt" "notice\n")
set(bpr_about_notices_link "${bpr_about_legal_fixture}/linked/THIRD-PARTY-NOTICES.txt")
if(IS_SYMLINK "${bpr_about_notices_link}")
    file(READ_SYMLINK "${bpr_about_notices_link}" bpr_about_existing_link)
    if(NOT bpr_about_existing_link STREQUAL "../source/THIRD-PARTY-NOTICES.txt")
        message(FATAL_ERROR "Unexpected About notices fixture link")
    endif()
elseif(EXISTS "${bpr_about_notices_link}")
    message(FATAL_ERROR "About notices fixture path is occupied by a non-link")
else()
    file(CREATE_LINK "../source/THIRD-PARTY-NOTICES.txt" "${bpr_about_notices_link}" SYMBOLIC RESULT bpr_about_link_result)
    if(NOT bpr_about_link_result STREQUAL "0")
        message(FATAL_ERROR "About notices fixture symlink creation failed: ${bpr_about_link_result}")
    endif()
endif()
bpr_add_executable(test_better_pull_review_about_composition about_composition_tests.cpp)
target_link_libraries(test_better_pull_review_about_composition PRIVATE BetterPullReview::Composition)
target_include_directories(test_better_pull_review_about_composition PRIVATE "${PROJECT_SOURCE_DIR}/src/app/src")
target_compile_definitions(
    test_better_pull_review_about_composition
    PRIVATE
        BPR_BUILD_TESTING=1
        "BPR_TEST_LEGAL_NONREGULAR_ROOT=\"${bpr_about_legal_fixture}/linked\""
        "BPR_TEST_PROJECT_VERSION=\"${PROJECT_VERSION}\""
        "BPR_TEST_RELEASE_BUILD_NUMBER=${BPR_RELEASE_BUILD_NUMBER}"
        "BPR_TEST_RELEASE_CONFIGURATION_DIGEST=\"${BPR_RELEASE_CONFIGURATION_DIGEST}\""
        "BPR_TEST_CONFIGURATION=\"$<CONFIG>\""
)
target_compile_features(test_better_pull_review_about_composition PRIVATE cxx_std_23)
bpr_enable_hardening(test_better_pull_review_about_composition)
bpr_enable_warnings(test_better_pull_review_about_composition)
bpr_add_network_isolated_test(NAME application_about_composition COMMAND test_better_pull_review_about_composition)
set_tests_properties(application_about_composition PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
    PASS_REGULAR_EXPRESSION "about-composition-tests:pass"
    TIMEOUT 120)

target_link_libraries(
    test_better_pull_review_worker_executor_tests
    PRIVATE
        BetterPullReview::Composition
)
target_compile_features(
    test_better_pull_review_worker_executor_tests
    PRIVATE
        cxx_std_23
)
bpr_enable_hardening(test_better_pull_review_worker_executor_tests)
bpr_enable_warnings(test_better_pull_review_worker_executor_tests)

bpr_add_network_isolated_test(
    NAME application_worker_executor
    COMMAND test_better_pull_review_worker_executor_tests
)
set_tests_properties(
    application_worker_executor
    PROPERTIES
        PASS_REGULAR_EXPRESSION "worker-executor-tests:pass"
        TIMEOUT 15
)

# BPR-0381. What a timed-out public-path wait says, asserted directly rather than
# only when something else is already broken. No Qt: the report formatting is
# standard C++ precisely so this can compile it without an application or an event
# loop, and the polling half that needs Qt is not under test here.
bpr_add_executable(
    test_better_pull_review_public_path_wait_tests
    public_path_wait_tests.cpp
)
target_compile_features(
    test_better_pull_review_public_path_wait_tests
    PRIVATE
        cxx_std_23
)
bpr_enable_hardening(test_better_pull_review_public_path_wait_tests)
bpr_enable_warnings(test_better_pull_review_public_path_wait_tests)

bpr_add_network_isolated_test(
    NAME application_public_path_wait
    COMMAND test_better_pull_review_public_path_wait_tests
)
set_tests_properties(
    application_public_path_wait
    PROPERTIES
        PASS_REGULAR_EXPRESSION "public-path-wait-tests:pass"
        TIMEOUT 15
)

# BPR-0537. The composed system-browser opener's address validation, asked
# directly. The three device-authorization courses observe a browser that
# opened; this asks what the opener refuses, which is the claim, and drives
# `open` with the platform launch substituted for a counting stand-in so no
# test ever hands an address to the desktop. Links the composition for the
# opener itself and needs no window, no event loop, and no network.
bpr_add_executable(
    test_better_pull_review_system_browser_opener_tests
    system_browser_opener_tests.cpp
)
target_link_libraries(
    test_better_pull_review_system_browser_opener_tests
    PRIVATE
        BetterPullReview::Composition
)
target_compile_definitions(
    test_better_pull_review_system_browser_opener_tests
    PRIVATE
        BPR_BUILD_TESTING=1
)
target_compile_features(
    test_better_pull_review_system_browser_opener_tests
    PRIVATE
        cxx_std_23
)
bpr_enable_hardening(test_better_pull_review_system_browser_opener_tests)
bpr_enable_warnings(test_better_pull_review_system_browser_opener_tests)

bpr_add_network_isolated_test(
    NAME application_device_authorization_browser_address
    COMMAND test_better_pull_review_system_browser_opener_tests
)
set_tests_properties(
    application_device_authorization_browser_address
    PROPERTIES
        PASS_REGULAR_EXPRESSION "system-browser-opener-tests:pass"
        TIMEOUT 15
)

set(bpr_application_composition_contract_build_dir
    "${CMAKE_CURRENT_BINARY_DIR}/composition-contract-build"
)
if(WIN32)
    # The nested Qt-generated KSyntaxHighlighting object paths exceed MSVC's
    # path limit below tests/end_to_end/composition-contract-build. Keep the
    # course-owned tree below this build root, with room for those suffixes.
    set(bpr_application_composition_contract_build_dir "${PROJECT_BINARY_DIR}/cc")
endif()
set(bpr_application_composition_contract_command
    Python3::Interpreter
    "${CMAKE_CURRENT_SOURCE_DIR}/composition_contract_tests.py"
    --cmake
    "${CMAKE_COMMAND}"
    --cxx
    "${CMAKE_CXX_COMPILER}"
    --release-build-dir
    "${bpr_application_composition_contract_build_dir}"
)
if(bpr_test_qt_root)
    list(
        APPEND
        bpr_application_composition_contract_command
        --qt-root
        "${bpr_test_qt_root}"
    )
endif()
if(bpr_test_qt_dir)
    list(
        APPEND
        bpr_application_composition_contract_command
        --qt-dir
        "${bpr_test_qt_dir}"
    )
endif()
list(
    APPEND
    bpr_application_composition_contract_command
    --cpm-source-cache
    "${CPM_SOURCE_CACHE}"
)
bpr_add_network_isolated_test(
    NAME application_composition_contract
    WINDOWS_UNCONTAINED
    COMMAND ${bpr_application_composition_contract_command}
        CompositionContractTests.test_tests_off_release_graph_omits_public_path_fixture
)
# The seven source/compiler claims run on the normal route. The independent
# tests-off image stays in the heavy composition course; together these two
# rows execute all eight methods once, without substituting a package image.
bpr_add_network_isolated_test(
    NAME application_composition_source_contract
    COMMAND ${bpr_application_composition_contract_command}
        CompositionContractTests.test_production_mutation_authority_issuers_are_language_sealed
        CompositionContractTests.test_whole_review_authority_is_distinct_and_test_factory_is_private
        CompositionContractTests.test_build_edges_keep_compiles_and_drop_only_regeneration
        CompositionContractTests.test_language_seal_assertion_rejects_what_does_not_prove_a_seal
        CompositionContractTests.test_concrete_github_selection_is_owned_by_composition
        CompositionContractTests.test_the_automated_test_boundary_has_one_reader
        CompositionContractTests.test_async_mutation_host_inventory_rejects_every_direct_bypass
)
set_tests_properties(application_composition_source_contract PROPERTIES TIMEOUT 180)
# No PASS_REGULAR_EXPRESSION. This is a `unittest` suite and its exit code is
# already the verdict; setting the property makes CTest ignore that exit code
# and pass on a substring match instead. "OK" is satisfied by any incidental
# `..._OK` marker in captured output, which is how a failing suite reported
# Passed.
set_tests_properties(
    application_composition_contract
    PROPERTIES
        TIMEOUT 600
)
if(WIN32)
    # Its nested MSVC configures and builds took 823 s on the Windows station
    # (2026-09-30), and every case passed; 600 s cut it off.
    set_tests_properties(application_composition_contract PROPERTIES TIMEOUT 1800)
elseif(APPLE)
    # [[BPR-1499]]. macOS arm64, Qt 6.11.2, main d0fea466d, 2026-10-13: with a
    # cold nested tree (a new --release-build-dir) the eight cases passed in
    # 502.4 s at load averages 14.8 to 30.9 (other agents building), almost all
    # of it the nested tests-disabled Release configure and `--parallel 2`
    # build. A warm tree passed alone in 43.1 s. 600 s cut it off twice under
    # heavier load, in the 0.2.0 baseline gate and beside other builds. Three
    # times the contended completion, rounded up to a minute, per the run-budget
    # rule in docs/development/build-and-test-reference.md.
    #
    # 0.6.0 build 155's Debug lane (de318e4db, 2026-12-09) ran it alone with
    # a cold nested tree at `--parallel 8` beside other agents' builds: 1150
    # of the 1695 nested edges were built, steadily, when 1560 s cut it off.
    # The nested image is Release whatever the outer configuration, so this
    # is load, not Debug code; under the standing Debug timing policy a
    # bounded Debug-only watchdog lets the semantic checks finish. The same
    # cold row, eight jobs wide at load 42-56, then passed in 694 s (main
    # c6928abdd). Every other configuration keeps 1560 s.
    set_tests_properties(application_composition_contract PROPERTIES TIMEOUT "$<IF:$<CONFIG:Debug>,3600,1560>")
elseif(UNIX AND NOT APPLE)
    # [[BPR-1258]]. Alone on Linux (bpr-main-linux: WSL2, 20 cores, GCC 15.2,
    # load about 2, its own build, 2026-10-01) the eight cases passed in 700.4 s,
    # about 658 s of it the nested tests-disabled Release configure and
    # `--parallel 2` build; 600 s cut it off. Three times that, rounded up to a
    # minute, per the run-budget rule in docs/development/build-and-test-reference.md.
    set_tests_properties(application_composition_contract PROPERTIES TIMEOUT 2160)
endif()

set(bpr_public_path_fixture_environment "QT_QPA_PLATFORM=offscreen")
# [[BPR-2215]]. A course that makes its worktree with a tests/fixtures .sh
# script runs it with Git for Windows' own sh.exe on Windows, which has no
# /bin/sh (tests/support/fixture_shell.hpp).
set(bpr_fixture_shell_environment "")
if(WIN32 AND GIT_EXECUTABLE)
    get_filename_component(bpr_fixture_git_directory "${GIT_EXECUTABLE}" DIRECTORY)
    find_program(
        BPR_TEST_POSIX_SH
        NAMES sh.exe
        HINTS "${bpr_fixture_git_directory}/../../bin" "${bpr_fixture_git_directory}/../bin" "${bpr_fixture_git_directory}"
        NO_DEFAULT_PATH
    )
    if(BPR_TEST_POSIX_SH)
        set(bpr_fixture_shell_environment "BPR_TEST_POSIX_SH=${BPR_TEST_POSIX_SH}")
    endif()
endif()
if(UNIX AND NOT APPLE)
    list(APPEND
        bpr_public_path_fixture_environment
        "QT_STYLE_OVERRIDE=Windows"
    )
endif()

# [[BPR-1768]]. A short calibration independent of any UI, PR cache
# or counted comparison owner, using the benchmark's native observers.
if(APPLE OR WIN32 OR CMAKE_SYSTEM_NAME STREQUAL "Linux")
    bpr_add_executable(test_large_review_counter_controls large_review_counter_controls.cpp large_review_native_memory.cpp)
    target_compile_features(test_large_review_counter_controls PRIVATE cxx_std_23)
    target_link_libraries(test_large_review_counter_controls PRIVATE Threads::Threads)
    bpr_attach_selected_allocator(test_large_review_counter_controls)
    if(BPR_MIMALLOC_ACTIVE)
        target_compile_definitions(test_large_review_counter_controls PRIVATE BPR_BENCH_MIMALLOC=1)
    endif()
    if(WIN32)
        target_link_libraries(test_large_review_counter_controls PRIVATE psapi)
    endif()
    bpr_enable_hardening(test_large_review_counter_controls)
    bpr_enable_warnings(test_large_review_counter_controls)
    bpr_add_network_isolated_test(NAME large_review_counter_controls COMMAND test_large_review_counter_controls)
    set_tests_properties(large_review_counter_controls PROPERTIES TIMEOUT 60 PASS_REGULAR_EXPRESSION "MEMORY_COUNTER_CONTROLS_COMPLETE")
endif()

bpr_add_executable(bench_better_pull_review_large_review large_review_benchmark.cpp large_review_native_memory.cpp)
target_link_libraries(bench_better_pull_review_large_review PRIVATE BetterPullReview::Composition BetterPullReview::Fmt glaze::glaze)
bpr_attach_selected_allocator(bench_better_pull_review_large_review)
if(BPR_MIMALLOC_ACTIVE)
    target_compile_definitions(bench_better_pull_review_large_review PRIVATE BPR_BENCH_MIMALLOC=1)
endif()
if(WIN32)
    # [[BPR-0967]]: GetProcessMemoryInfo for the native memory courses.
    target_link_libraries(bench_better_pull_review_large_review PRIVATE psapi)
endif()
if(APPLE)
    # [[BPR-1495]]. application_large_review_launch holds this fixture's start-up
    # to the 100 ms main-marker limit, which stands for the shipped app's launch.
    # A Debug executable exports every weak definition it holds, and dyld must
    # coalesce each one before main is reached: 30,190 binds at a8fd17aea, most
    # of them added by RE2/Abseil and fmt, against 118 in the Release app.
    # Before main took 112 to 130 ms and missed the limit. With nothing
    # exported it takes 19 to 25 ms, measured under the same load. No
    # executable or plugin looks up symbols in this one, so it exports none.
    # The limit is unchanged, and the row still measures process start to the
    # main marker.
    file(CONFIGURE OUTPUT "${CMAKE_CURRENT_BINARY_DIR}/large_review_no_exports.txt" CONTENT "")
    target_link_options(bench_better_pull_review_large_review PRIVATE
        "LINKER:-exported_symbols_list,${CMAKE_CURRENT_BINARY_DIR}/large_review_no_exports.txt")
endif()
target_include_directories(bench_better_pull_review_large_review PRIVATE "${PROJECT_SOURCE_DIR}/src/adapters/github/src")
target_compile_definitions(bench_better_pull_review_large_review PRIVATE
    BPR_BUILD_TESTING=1
    # [[BPR-2651]]. The SQLite adapter's test-only connection observer.
    BPR_SQLITE_TESTING=1
    "BPR_LARGE_REVIEW_FIXTURE_ROOT=\"${PROJECT_SOURCE_DIR}/tests/fixtures/github/pull-requests/large-review-v1\""
    "BPR_BENCH_BUILD_CONFIGURATION=\"$<CONFIG>\"")
bpr_enable_hardening(bench_better_pull_review_large_review)
bpr_enable_warnings(bench_better_pull_review_large_review)
# [[BPR-1598]]. The course rows below (all but the timing control) run through
# large_review_course.py, which runs a course once more when it missed a timing
# limit while a loaded machine kept its GUI thread waiting
# (LARGE_REVIEW_TIMING_RETRYABLE), keeping the first attempt's report beside the
# second's. Any other failure is final.
# [[BPR-0874]]. The three composed courses below run uncontained on Windows:
# contained, narrowing the private data root parent needs WRITE_DAC the
# container lacks (dos-volume-name, as BPR-0833).
bpr_add_network_isolated_test(
    NAME application_large_review_benchmark
    WINDOWS_UNCONTAINED
    COMMAND Python3::Interpreter -I -S "${CMAKE_CURRENT_SOURCE_DIR}/large_review_course.py"
        "${CMAKE_CURRENT_BINARY_DIR}/large-review-measurement.json" --
        $<TARGET_FILE:bench_better_pull_review_large_review>
        $<TARGET_FILE:Git::Git>
        "${CMAKE_CURRENT_BINARY_DIR}/large-review-measurement.json"
        "${CMAKE_CURRENT_BINARY_DIR}/large-review-window.png")
set_tests_properties(application_large_review_benchmark PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" RUN_SERIAL TRUE TIMEOUT 120
    PASS_REGULAR_EXPRESSION "LARGE_REVIEW_COMPOSED_BENCHMARK_OK")

# BPR-0967: control the timing probe with known synchronous and terminal stalls.
bpr_add_network_isolated_test(
    NAME application_large_review_timing_control
    WINDOWS_UNCONTAINED
    COMMAND $<TARGET_FILE:bench_better_pull_review_large_review>
        $<TARGET_FILE:Git::Git>
        "${CMAKE_CURRENT_BINARY_DIR}/large-review-timing-control.json"
        "${CMAKE_CURRENT_BINARY_DIR}/large-review-timing-control.png"
        --timing-control)
set_tests_properties(application_large_review_timing_control PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" RUN_SERIAL TRUE TIMEOUT 90
    PASS_REGULAR_EXPRESSION "LARGE_REVIEW_TIMING_CONTROL_OK")

bpr_add_network_isolated_test(
    NAME application_unavailable_diff_public_path
    WINDOWS_UNCONTAINED
    COMMAND Python3::Interpreter -I -S "${CMAKE_CURRENT_SOURCE_DIR}/large_review_course.py"
        "${CMAKE_CURRENT_BINARY_DIR}/unavailable-diff-measurement.json" --
        $<TARGET_FILE:bench_better_pull_review_large_review>
        $<TARGET_FILE:Git::Git>
        "${CMAKE_CURRENT_BINARY_DIR}/unavailable-diff-measurement.json"
        "${CMAKE_CURRENT_BINARY_DIR}/unavailable-diff-window.png"
        --unavailable)
set_tests_properties(application_unavailable_diff_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" RUN_SERIAL TRUE TIMEOUT 120
    PASS_REGULAR_EXPRESSION "UNAVAILABLE_DIFF_COMPOSED_OK")

# [[BPR-0858]]: BPR-0719's approximate alignment through the same public path.
bpr_add_network_isolated_test(
    NAME application_approximate_diff_public_path
    WINDOWS_UNCONTAINED
    COMMAND Python3::Interpreter -I -S "${CMAKE_CURRENT_SOURCE_DIR}/large_review_course.py"
        "${CMAKE_CURRENT_BINARY_DIR}/approximate-diff-measurement.json" --
        $<TARGET_FILE:bench_better_pull_review_large_review>
        $<TARGET_FILE:Git::Git>
        "${CMAKE_CURRENT_BINARY_DIR}/approximate-diff-measurement.json"
        "${CMAKE_CURRENT_BINARY_DIR}/approximate-diff-window.png"
        --approximate)
set_tests_properties(application_approximate_diff_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" RUN_SERIAL TRUE TIMEOUT 120
    PASS_REGULAR_EXPRESSION "APPROXIMATE_DIFF_COMPOSED_OK")

# [[BPR-0891]]'s sweep: a measurement gate, not a security one. The cache-bytes,
# cache-entries, loaded-close and resources rows sample the process through
# `large_review_native_memory.cpp`, which has macOS, Windows and Linux counters
# since [[BPR-0967]].
# [[BPR-1196]]. A short public-path control before the complete byte-pressure run.
bpr_add_network_isolated_test(
    NAME application_first_tab_comparison
    WINDOWS_UNCONTAINED
    COMMAND Python3::Interpreter -I -S "${CMAKE_CURRENT_SOURCE_DIR}/large_review_course.py"
        "${CMAKE_CURRENT_BINARY_DIR}/first-tab-comparison.json" --
        $<TARGET_FILE:bench_better_pull_review_large_review>
        $<TARGET_FILE:Git::Git>
        "${CMAKE_CURRENT_BINARY_DIR}/first-tab-comparison.json"
        "${CMAKE_CURRENT_BINARY_DIR}/first-tab-comparison.png"
        --first-tab)
set_tests_properties(application_first_tab_comparison PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" RUN_SERIAL TRUE TIMEOUT 120
    PASS_REGULAR_EXPRESSION "FIRST_TAB_COMPARISON_OK")

# RFC-BPR-0093 owner useful-test amendment: resource rows retain cache,
# ownership, source and lifecycle contracts. Baseline-calibrated process
# footprint/peak envelopes remain explicit measurements; native allocated-heap
# gates apply only where the counter covers the selected allocator. Plain
# benchmark flags retain the legacy physical-envelope qualification path.
# Launch/response limits and Windows containment stay unchanged.
if(APPLE OR WIN32 OR CMAKE_SYSTEM_NAME STREQUAL "Linux")
    bpr_add_network_isolated_test(
        NAME application_large_review_responsiveness
        WINDOWS_UNCONTAINED
        COMMAND Python3::Interpreter -I -S "${CMAKE_CURRENT_SOURCE_DIR}/large_review_course.py"
            "${CMAKE_CURRENT_BINARY_DIR}/large-review-responsiveness.json" --
            $<TARGET_FILE:bench_better_pull_review_large_review>
            $<TARGET_FILE:Git::Git>
            "${CMAKE_CURRENT_BINARY_DIR}/large-review-responsiveness.json"
            "${CMAKE_CURRENT_BINARY_DIR}/large-review-responsiveness.png"
            --responsiveness)
    set_tests_properties(application_large_review_responsiveness PROPERTIES
        ENVIRONMENT "${bpr_public_path_fixture_environment}" RUN_SERIAL TRUE TIMEOUT 120
        PASS_REGULAR_EXPRESSION "LARGE_REVIEW_RESPONSIVENESS_MEASURED")
    bpr_add_network_isolated_test(
        NAME application_large_review_launch
        WINDOWS_UNCONTAINED
        COMMAND Python3::Interpreter -I -S "${CMAKE_CURRENT_SOURCE_DIR}/large_review_launch.py"
            "--enforce=$<IF:$<OR:$<PLATFORM_ID:Darwin>,$<NOT:$<CONFIG:Debug>>>,1,0>"
            "${CMAKE_CURRENT_BINARY_DIR}/large-review-launch.json"
            $<TARGET_FILE:bench_better_pull_review_large_review>
            $<TARGET_FILE:Git::Git>
            "${CMAKE_CURRENT_BINARY_DIR}/large-review-launch-course.json"
            "${CMAKE_CURRENT_BINARY_DIR}/large-review-launch.png"
            --responsiveness)
    set_tests_properties(application_large_review_launch PROPERTIES
        ENVIRONMENT "${bpr_public_path_fixture_environment}" RUN_SERIAL TRUE TIMEOUT 120
        PASS_REGULAR_EXPRESSION "LARGE_REVIEW_LAUNCH_OBSERVED")
    bpr_add_network_isolated_test(
        NAME application_large_review_active_work
        WINDOWS_UNCONTAINED
        COMMAND Python3::Interpreter -I -S "${CMAKE_CURRENT_SOURCE_DIR}/large_review_course.py"
            "${CMAKE_CURRENT_BINARY_DIR}/large-review-active-work.json" --
            $<TARGET_FILE:bench_better_pull_review_large_review>
            $<TARGET_FILE:Git::Git>
            "${CMAKE_CURRENT_BINARY_DIR}/large-review-active-work.json"
            "${CMAKE_CURRENT_BINARY_DIR}/large-review-active-work.png"
            --active-work)
    set_tests_properties(application_large_review_active_work PROPERTIES
        ENVIRONMENT "${bpr_public_path_fixture_environment}" RUN_SERIAL TRUE TIMEOUT 120
        PASS_REGULAR_EXPRESSION "LARGE_REVIEW_ACTIVE_WORK_MEASURED")
    foreach(course IN ITEMS pathological provider-cancel)
        string(REPLACE "-" "_" course_name "${course}")
        bpr_add_network_isolated_test(
            NAME application_large_review_${course_name}
            WINDOWS_UNCONTAINED
            COMMAND Python3::Interpreter -I -S "${CMAKE_CURRENT_SOURCE_DIR}/large_review_course.py"
                "${CMAKE_CURRENT_BINARY_DIR}/large-review-${course}.json" --
                $<TARGET_FILE:bench_better_pull_review_large_review>
                $<TARGET_FILE:Git::Git>
                "${CMAKE_CURRENT_BINARY_DIR}/large-review-${course}.json"
                "${CMAKE_CURRENT_BINARY_DIR}/large-review-${course}.png"
                --${course})
        set_tests_properties(application_large_review_${course_name} PROPERTIES
            ENVIRONMENT "${bpr_public_path_fixture_environment}" RUN_SERIAL TRUE TIMEOUT 120)
    endforeach()
    set_tests_properties(application_large_review_pathological PROPERTIES
        PASS_REGULAR_EXPRESSION "UNAVAILABLE_DIFF_COMPOSED_OK")
    set_tests_properties(application_large_review_provider_cancel PROPERTIES
        PASS_REGULAR_EXPRESSION "LARGE_REVIEW_PROVIDER_CANCEL_OK")
    bpr_add_network_isolated_test(
        NAME application_large_review_cache_bytes
        WINDOWS_UNCONTAINED
        COMMAND Python3::Interpreter -I -S "${CMAKE_CURRENT_SOURCE_DIR}/large_review_course.py"
            "${CMAKE_CURRENT_BINARY_DIR}/large-review-cache-bytes.json" --
            $<TARGET_FILE:bench_better_pull_review_large_review>
            $<TARGET_FILE:Git::Git>
            "${CMAKE_CURRENT_BINARY_DIR}/large-review-cache-bytes.json"
            "${CMAKE_CURRENT_BINARY_DIR}/large-review-cache-bytes.png"
            --cache-bytes --resource-contracts)
    # [[BPR-1265]]. The byte-pressure course runs only in an optimized build; a
    # Debug build exits 77 with LARGE_REVIEW_CACHE_BYTES_SKIPPED and its reason,
    # and the row reports Skipped rather than a pass.
    set_tests_properties(application_large_review_cache_bytes PROPERTIES
        ENVIRONMENT "${bpr_public_path_fixture_environment}" RUN_SERIAL TRUE TIMEOUT 900
        PASS_REGULAR_EXPRESSION "LARGE_REVIEW_RESOURCE_CONTRACTS_OK"
        SKIP_RETURN_CODE 77)
    # [[BPR-0967]]. Contained on Windows: measured 2026-10-02, it passes inside
    # the container (LARGE_REVIEW_HISTORY_SESSION_RACE_OK); it opens no data root.
    bpr_add_network_isolated_test(
        NAME application_large_review_history_session_race
        COMMAND $<TARGET_FILE:bench_better_pull_review_large_review>
            $<TARGET_FILE:Git::Git>
            "${CMAKE_CURRENT_BINARY_DIR}/large-review-history-session-race.json"
            "${CMAKE_CURRENT_BINARY_DIR}/large-review-history-session-race.png"
            --history-session-race)
    set_tests_properties(application_large_review_history_session_race PROPERTIES
        ENVIRONMENT "${bpr_public_path_fixture_environment}" RUN_SERIAL TRUE TIMEOUT 90
        PASS_REGULAR_EXPRESSION "LARGE_REVIEW_HISTORY_SESSION_RACE_OK")
    bpr_add_network_isolated_test(
        NAME application_large_review_cache_entries
        WINDOWS_UNCONTAINED
        COMMAND Python3::Interpreter -I -S "${CMAKE_CURRENT_SOURCE_DIR}/large_review_course.py"
            "${CMAKE_CURRENT_BINARY_DIR}/large-review-cache-entries.json" --
            $<TARGET_FILE:bench_better_pull_review_large_review>
            $<TARGET_FILE:Git::Git>
            "${CMAKE_CURRENT_BINARY_DIR}/large-review-cache-entries.json"
            "${CMAKE_CURRENT_BINARY_DIR}/large-review-cache-entries.png"
            --cache-entries --resource-contracts)
    set_tests_properties(application_large_review_cache_entries PROPERTIES
        ENVIRONMENT "${bpr_public_path_fixture_environment}" RUN_SERIAL TRUE TIMEOUT 240
        PASS_REGULAR_EXPRESSION "LARGE_REVIEW_RESOURCE_CONTRACTS_OK")
    # [[BPR-1327]]. Opening files with preparation off, then on, in one window:
    # every prepared open must be answered by its prepared comparison. [[BPR-1369]]
    # Judged by work: each unprepared open reads its comparison's blobs and no
    # prepared open does; wall time only bounds a prepared open by the median
    # unprepared one plus a tolerance.
    bpr_add_network_isolated_test(
        NAME application_large_review_prepared_open
        WINDOWS_UNCONTAINED
        COMMAND Python3::Interpreter -I -S "${CMAKE_CURRENT_SOURCE_DIR}/large_review_course.py"
            "${CMAKE_CURRENT_BINARY_DIR}/large-review-prepared-open.json" --
            $<TARGET_FILE:bench_better_pull_review_large_review>
            $<TARGET_FILE:Git::Git>
            "${CMAKE_CURRENT_BINARY_DIR}/large-review-prepared-open.json"
            "${CMAKE_CURRENT_BINARY_DIR}/large-review-prepared-open.png"
            --prepared-open)
    set_tests_properties(application_large_review_prepared_open PROPERTIES
        ENVIRONMENT "${bpr_public_path_fixture_environment}" RUN_SERIAL TRUE TIMEOUT 120
        PASS_REGULAR_EXPRESSION "LARGE_REVIEW_PREPARED_OPEN_OK")
    bpr_add_network_isolated_test(
        NAME application_large_review_loaded_close
        WINDOWS_UNCONTAINED
        COMMAND Python3::Interpreter -I -S "${CMAKE_CURRENT_SOURCE_DIR}/large_review_course.py"
            "${CMAKE_CURRENT_BINARY_DIR}/large-review-loaded-close.json" --
            $<TARGET_FILE:bench_better_pull_review_large_review>
            $<TARGET_FILE:Git::Git>
            "${CMAKE_CURRENT_BINARY_DIR}/large-review-loaded-close.json"
            "${CMAKE_CURRENT_BINARY_DIR}/large-review-loaded-close.png"
            --loaded-close --resource-contracts)
    set_tests_properties(application_large_review_loaded_close PROPERTIES
        ENVIRONMENT "${bpr_public_path_fixture_environment}" RUN_SERIAL TRUE TIMEOUT 120
        PASS_REGULAR_EXPRESSION "LARGE_REVIEW_RESOURCE_CONTRACTS_OK")
    bpr_add_network_isolated_test(
        NAME application_large_review_history
        WINDOWS_UNCONTAINED
        COMMAND Python3::Interpreter -I -S "${CMAKE_CURRENT_SOURCE_DIR}/large_review_course.py"
            "${CMAKE_CURRENT_BINARY_DIR}/large-review-history.json" --
            $<TARGET_FILE:bench_better_pull_review_large_review>
            $<TARGET_FILE:Git::Git>
            "${CMAKE_CURRENT_BINARY_DIR}/large-review-history.json"
            "${CMAKE_CURRENT_BINARY_DIR}/large-review-history.png"
            --history)
    # [[BPR-1598]]. Two of its 540 s course clocks and a reserve: room for the
    # one retry large_review_course.py may give it. Its limits are unchanged.
    set_tests_properties(application_large_review_history PROPERTIES
        ENVIRONMENT "${bpr_public_path_fixture_environment}" RUN_SERIAL TRUE TIMEOUT 1200
        PASS_REGULAR_EXPRESSION "LARGE_REVIEW_HISTORY_OK")
    bpr_add_network_isolated_test(
        NAME application_large_review_resources
        WINDOWS_UNCONTAINED
        COMMAND Python3::Interpreter -I -S "${CMAKE_CURRENT_SOURCE_DIR}/large_review_course.py"
            "${CMAKE_CURRENT_BINARY_DIR}/large-review-resources.json" --
            $<TARGET_FILE:bench_better_pull_review_large_review>
            $<TARGET_FILE:Git::Git>
            "${CMAKE_CURRENT_BINARY_DIR}/large-review-resources.json"
            "${CMAKE_CURRENT_BINARY_DIR}/large-review-resources.png"
            --resources --resource-contracts)
    set_tests_properties(application_large_review_resources PROPERTIES
        ENVIRONMENT "${bpr_public_path_fixture_environment}" RUN_SERIAL TRUE TIMEOUT 120
        PASS_REGULAR_EXPRESSION "LARGE_REVIEW_RESOURCE_CONTRACTS_OK")
endif()

# [[BPR-0967]]. Windows row timeouts for the large-review courses. A Windows
# Debug build triples each course clock (the benchmark's run budget: 90 s, or
# 180 s for cache entries, 540 s for history, 840 s for byte pressure). On
# bpr-main-win (i9-10900KF, MSVC 19.51, Qt 6.11.2, load 3-10%) the Debug
# resources course outran 90 s at 682ea1392, and at f61340e17 the byte course
# took 1,626.01 s of the doubled 1,680 s clock. Each timeout keeps
# clock + 30 s reserve <= 0.75 * TIMEOUT, rounded up to a minute. Measured
# Debug completions at f61340e17 against them: resources 110.80 s and loaded
# close 89.39 (420 s, 3.8x and more), cache entries 61.07 (780 s), history
# 187.44 (2,220 s), byte pressure 1,626.01 (3,420 s, 2.1x: three times would
# be 81 minutes, and the clock itself is 1.55x the completion). macOS and Linux
# keep the timeouts above: every Linux Debug row finishes in under a third of
# them (byte pressure 62.64 s of 900, history 45.35 of 600, the rest under 9 s).
if(WIN32)
    set_tests_properties(
        application_large_review_benchmark
        application_large_review_timing_control
        application_unavailable_diff_public_path
        application_approximate_diff_public_path
        application_first_tab_comparison
        application_large_review_responsiveness
        application_large_review_launch
        application_large_review_active_work
        application_large_review_pathological
        application_large_review_provider_cancel
        application_large_review_loaded_close
        application_large_review_resources
        PROPERTIES TIMEOUT 420)
    set_tests_properties(application_large_review_cache_entries PROPERTIES TIMEOUT 780)
    set_tests_properties(application_large_review_history PROPERTIES TIMEOUT 2220)
    set_tests_properties(application_large_review_cache_bytes PROPERTIES TIMEOUT 3420)
endif()

bpr_add_executable(test_better_pull_review_large_review_replay large_review_replay_tests.cpp)
target_link_libraries(test_better_pull_review_large_review_replay PRIVATE BetterPullReview::AdapterGitHub glaze::glaze)
target_include_directories(test_better_pull_review_large_review_replay PRIVATE "${PROJECT_SOURCE_DIR}/src/adapters/github/src")
target_compile_definitions(test_better_pull_review_large_review_replay PRIVATE
    BPR_BUILD_TESTING=1
    "BPR_LARGE_REVIEW_FIXTURE_ROOT=\"${PROJECT_SOURCE_DIR}/tests/fixtures/github/pull-requests/large-review-v1\"")
bpr_enable_hardening(test_better_pull_review_large_review_replay)
bpr_enable_warnings(test_better_pull_review_large_review_replay)
# [[BPR-1598]]. The contract is one thread of processor-bound work: 16.6 s of
# processor time on a Mac Debug tree, and 67 s of wall time at a load average
# of 111, when its 30 s timeout cut it off. So on macOS and Linux its run
# budget is processor time, which load does not inflate: the test limits
# itself with RLIMIT_CPU to the seconds the row held as wall time, and fails
# with LARGE_REVIEW_REPLAY_CPU_LIMIT when a change makes it work longer. The
# CTest timeout stays only as the backstop for a hang that uses no processor,
# at ten times that.
set(bpr_large_review_replay_processor_seconds 30)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    # [[BPR-0967]]. bpr-main-linux Debug at f61340e17: 16.32 s; 60 s is 3.7
    # times that (Release 1.68 s).
    set(bpr_large_review_replay_processor_seconds 60)
endif()
if(WIN32)
    bpr_add_network_isolated_test(NAME large_review_replay_contract COMMAND $<TARGET_FILE:test_better_pull_review_large_review_replay>)
    # [[BPR-0967]]. bpr-main-win Debug at f61340e17: 33.23 s (30 s timed out
    # at 682ea1392); 120 s is 3.6 times that. Windows has no RLIMIT_CPU, so
    # the row's budget stays wall time.
    set_tests_properties(large_review_replay_contract PROPERTIES TIMEOUT 120)
else()
    bpr_add_network_isolated_test(NAME large_review_replay_contract COMMAND $<TARGET_FILE:test_better_pull_review_large_review_replay>
        "--processor-seconds=${bpr_large_review_replay_processor_seconds}")
    math(EXPR bpr_large_review_replay_backstop "${bpr_large_review_replay_processor_seconds} * 10")
    set_tests_properties(large_review_replay_contract PROPERTIES TIMEOUT ${bpr_large_review_replay_backstop})
endif()

bpr_add_executable(
    test_better_pull_review_git_diagnostic_wrapper
    "${PROJECT_SOURCE_DIR}/tests/fixtures/git/git_diagnostic_wrapper_main.cpp"
)
target_compile_features(
    test_better_pull_review_git_diagnostic_wrapper
    PRIVATE
        cxx_std_23
)
target_compile_definitions(
    test_better_pull_review_git_diagnostic_wrapper
    PRIVATE
        BPR_REAL_GIT_EXECUTABLE="$<TARGET_FILE:Git::Git>"
)
set_target_properties(
    test_better_pull_review_git_diagnostic_wrapper
    PROPERTIES
        OUTPUT_NAME git
        RUNTIME_OUTPUT_DIRECTORY
            "${CMAKE_CURRENT_BINARY_DIR}/git-diagnostic-wrapper"
)
bpr_enable_hardening(test_better_pull_review_git_diagnostic_wrapper)
bpr_enable_warnings(test_better_pull_review_git_diagnostic_wrapper)

if(BPR_BUILD_AGENT_INTEGRATIONS) # [[BPR-1179]]
bpr_add_executable(
    test_better_pull_review_agent_invocation_composition_public_path
    agent_invocation_composition_public_path.cpp
)
if(APPLE)
    # Renders for the owner's looks are native with BPR_NATIVE_LOOK=1: the
    # native-pinned course saves the application's own window with the card of
    # a session that read an earlier head.
    target_sources(test_better_pull_review_agent_invocation_composition_public_path PRIVATE "${PROJECT_SOURCE_DIR}/tests/adapters_qt/native_look_startup.cpp")
endif()
target_link_libraries(
    test_better_pull_review_agent_invocation_composition_public_path
    PRIVATE
        BetterPullReview::Composition
)
target_compile_definitions(
    test_better_pull_review_agent_invocation_composition_public_path
    PRIVATE
        BPR_BUILD_TESTING=1
)
add_dependencies(
    test_better_pull_review_agent_invocation_composition_public_path
    test_better_pull_review_agent_canary
    test_better_pull_review_git_diagnostic_wrapper
)
bpr_enable_hardening(
    test_better_pull_review_agent_invocation_composition_public_path
)
bpr_enable_warnings(
    test_better_pull_review_agent_invocation_composition_public_path
)

bpr_add_network_isolated_test(
    NAME application_native_agent_sessions
    # BPR-1964: the Windows AppContainer cannot open the first retained
    # storage ancestor with attributes/control access. The measured pin
    # records this refusal; the same six-course wrapper passes uncontained.
    WINDOWS_UNCONTAINED
    COMMAND Python3::Interpreter "${PROJECT_SOURCE_DIR}/tests/scripts/native_agent_sessions_course.py"
        --executable "$<TARGET_FILE:test_better_pull_review_agent_invocation_composition_public_path>"
        --canary "$<TARGET_FILE:test_better_pull_review_agent_canary>"
)
set_tests_properties(application_native_agent_sessions PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}"
    PASS_REGULAR_EXPRESSION "native-agent-sessions-course:pass"
    TIMEOUT 400)

# [[BPR-0622]]. Windows runs both courses with handle-based liveness and
# NtSuspendProcess in place of SIGSTOP; see the scripts.
if(UNIX OR WIN32)
    bpr_add_network_isolated_test(
        NAME application_agent_crash_recovery
        WINDOWS_UNCONTAINED
        COMMAND Python3::Interpreter
            "${PROJECT_SOURCE_DIR}/tests/scripts/agent_composition_kill_recovery_tests.py"
            --executable "$<TARGET_FILE:test_better_pull_review_agent_invocation_composition_public_path>"
            --canary "$<TARGET_FILE:test_better_pull_review_agent_canary>"
            --git "$<TARGET_FILE:Git::Git>"
    )
    set_tests_properties(application_agent_crash_recovery PROPERTIES
        ENVIRONMENT "${bpr_public_path_fixture_environment}"
        TIMEOUT 360)
    bpr_add_network_isolated_test(
        NAME application_agent_materialization_crash_recovery
        WINDOWS_UNCONTAINED
        COMMAND Python3::Interpreter
            "${PROJECT_SOURCE_DIR}/tests/scripts/agent_materialization_kill_recovery_tests.py"
            --executable "$<TARGET_FILE:test_better_pull_review_agent_invocation_composition_public_path>"
            --canary "$<TARGET_FILE:test_better_pull_review_agent_canary>"
            --git "$<TARGET_FILE:Git::Git>"
            --wrapper "$<TARGET_FILE:test_better_pull_review_git_diagnostic_wrapper>"
    )
    set_tests_properties(application_agent_materialization_crash_recovery PROPERTIES
        ENVIRONMENT "${bpr_public_path_fixture_environment}"
        TIMEOUT 360)
endif()

# RFC-BPR-0012. A fixture agent that anchors its finding at the identity the
# composed context disclosed, rather than at a fixed repeated hex digit. The
# existing canary proves an unanchored answer still reaches the reviewer; this
# one proves a correctly placed answer validates against the frozen snapshot.
bpr_add_executable(
    test_better_pull_review_agent_finding_canary
    agent_finding_canary_main.cpp
)
target_compile_features(
    test_better_pull_review_agent_finding_canary
    PRIVATE
        cxx_std_23
)
bpr_enable_hardening(test_better_pull_review_agent_finding_canary)
bpr_enable_warnings(test_better_pull_review_agent_finding_canary)

# [[BPR-2061]], [[BPR-2059]]. A fixture agent whose review carries several
# suggested comments, for the owner's look at Draft all and the finding card
# (`--attended-agent-look`).
bpr_add_executable(
    test_better_pull_review_agent_suggestions_fixture
    agent_suggestions_fixture_main.cpp
)
target_compile_features(
    test_better_pull_review_agent_suggestions_fixture
    PRIVATE
        cxx_std_23
)
bpr_enable_hardening(test_better_pull_review_agent_suggestions_fixture)
bpr_enable_warnings(test_better_pull_review_agent_suggestions_fixture)
# Named `codex`, alone in its folder, so the look's agent search finds it
# and nothing of the person's own.
set_target_properties(
    test_better_pull_review_agent_suggestions_fixture
    PROPERTIES
        OUTPUT_NAME codex
        RUNTIME_OUTPUT_DIRECTORY "${CMAKE_CURRENT_BINARY_DIR}/suggestions-agent"
)

bpr_add_executable(
    test_better_pull_review_agent_finding_composition_public_path
    agent_finding_composition_public_path.cpp
)
target_link_libraries(
    test_better_pull_review_agent_finding_composition_public_path
    PRIVATE
        BetterPullReview::Composition
)
target_compile_definitions(
    test_better_pull_review_agent_finding_composition_public_path
    PRIVATE
        BPR_BUILD_TESTING=1
        "BPR_COMPOSITION_SOURCE=\"${PROJECT_SOURCE_DIR}/src/app/src/github_application.cpp\""
)
add_dependencies(
    test_better_pull_review_agent_finding_composition_public_path
    test_better_pull_review_agent_finding_canary
)
bpr_enable_hardening(
    test_better_pull_review_agent_finding_composition_public_path
)
bpr_enable_warnings(
    test_better_pull_review_agent_finding_composition_public_path
)

# RFC-BPR-0012 (BPR-0514, BPR-0517). The side-chat session, driven through the
# shipped panel: one send reaches one turn on the launch path that already
# existed and the typed message reaches the agent's frame exactly once, a stale
# send is refused by the core's verdict and named on screen, `start_new_session`
# starts exactly one session, and `continue_against_old_revision` starts none
# and takes one further turn under the session the reviewer kept.
bpr_add_executable(
    test_better_pull_review_agent_chat_composition_public_path
    agent_chat_composition_public_path.cpp
)
target_link_libraries(
    test_better_pull_review_agent_chat_composition_public_path
    PRIVATE
        BetterPullReview::Composition
)
target_compile_definitions(
    test_better_pull_review_agent_chat_composition_public_path
    PRIVATE
        BPR_BUILD_TESTING=1
        "BPR_COMPOSITION_SOURCE=\"${PROJECT_SOURCE_DIR}/src/app/src/github_application.cpp\""
)
add_dependencies(
    test_better_pull_review_agent_chat_composition_public_path
    test_better_pull_review_agent_finding_canary
)
bpr_enable_hardening(
    test_better_pull_review_agent_chat_composition_public_path
)
bpr_enable_warnings(
    test_better_pull_review_agent_chat_composition_public_path
)

# [[BPR-2004]], [[BPR-2005]], RFC-BPR-0103. A scripted Claude replaying the
# installed runtime's own frames for a turn with three background helpers; the
# second copy ends after its message's first result with two still out.
foreach(script_mode IN ITEMS complete unfinished attended held)
    set(script_target "test_better_pull_review_scripted_claude_helpers_${script_mode}")
    bpr_add_executable("${script_target}" scripted_claude_helpers_main.cpp)
    target_compile_definitions(
        "${script_target}"
        PRIVATE
            "BPR_AGENT_TRACE_DIR=\"${PROJECT_SOURCE_DIR}/tests/fixtures/agent/traces\""
            $<$<STREQUAL:${script_mode},unfinished>:BPR_SCRIPT_UNFINISHED=1>
            $<$<STREQUAL:${script_mode},attended>:BPR_SCRIPT_ATTENDED=1>
            $<$<STREQUAL:${script_mode},held>:BPR_SCRIPT_HELD=1>
    )
    bpr_enable_hardening("${script_target}")
    bpr_enable_warnings("${script_target}")
    add_dependencies(test_better_pull_review_agent_chat_composition_public_path "${script_target}")
endforeach()
bpr_add_network_isolated_test(
    NAME application_agent_chat_helpers_public_path
    WINDOWS_UNCONTAINED
    COMMAND
        test_better_pull_review_agent_chat_composition_public_path
        helpers
        $<TARGET_FILE:test_better_pull_review_scripted_claude_helpers_complete>
)
bpr_add_network_isolated_test(
    NAME application_agent_chat_helpers_unfinished_public_path
    WINDOWS_UNCONTAINED
    COMMAND
        test_better_pull_review_agent_chat_composition_public_path
        helpers-unfinished
        $<TARGET_FILE:test_better_pull_review_scripted_claude_helpers_unfinished>
)
# [[BPR-2261]]. A turn held after its answer, quit and reopened: it is
# restored answered, with its report card.
bpr_add_network_isolated_test(
    NAME application_agent_chat_held_turn_public_path
    WINDOWS_UNCONTAINED
    COMMAND
        test_better_pull_review_agent_chat_composition_public_path
        held-turn
        $<TARGET_FILE:test_better_pull_review_scripted_claude_helpers_held>
)
set_tests_properties(
    application_agent_chat_held_turn_public_path
    PROPERTIES
        ENVIRONMENT "${bpr_public_path_fixture_environment};GITHUB_TOKEN=must-not-cross-agent-boundary"
        PASS_REGULAR_EXPRESSION "agent-chat-held-turn:pass"
        TIMEOUT 240
)
set_tests_properties(
    application_agent_chat_helpers_public_path
    PROPERTIES
        ENVIRONMENT "${bpr_public_path_fixture_environment};GITHUB_TOKEN=must-not-cross-agent-boundary"
        PASS_REGULAR_EXPRESSION "agent-chat-helpers:pass"
        TIMEOUT 180
)
set_tests_properties(
    application_agent_chat_helpers_unfinished_public_path
    PROPERTIES
        ENVIRONMENT "${bpr_public_path_fixture_environment};GITHUB_TOKEN=must-not-cross-agent-boundary"
        PASS_REGULAR_EXPRESSION "agent-chat-helpers-unfinished:pass"
        TIMEOUT 180
)

foreach(
    course
    IN ITEMS
        positive
        stale
        continued
        anchored-continuation
        construction-cut
        conversation
        custom-agent
        custom-agent-refused
        subject
        setup-list
        head-move-send
)
    if(course STREQUAL "positive")
        set(chat_test_name application_agent_chat_composition_contract)
        set(chat_pass_marker "agent-chat-composition:pass")
    else()
        string(REPLACE "-" "_" chat_course_name "${course}")
        set(chat_test_name "application_agent_chat_${chat_course_name}_contract")
        set(chat_pass_marker "agent-chat-${course}:pass")
    endif()
    bpr_add_network_isolated_test(
        NAME "${chat_test_name}"
        WINDOWS_UNCONTAINED
        COMMAND
            test_better_pull_review_agent_chat_composition_public_path
            "${course}"
            $<TARGET_FILE:test_better_pull_review_agent_finding_canary>
    )
    set_tests_properties(
        "${chat_test_name}"
        PROPERTIES
            ENVIRONMENT "${bpr_public_path_fixture_environment};GITHUB_TOKEN=must-not-cross-agent-boundary"
            PASS_REGULAR_EXPRESSION "${chat_pass_marker}"
            TIMEOUT 120
    )
endforeach()

foreach(
    course
    IN ITEMS
        positive
        full-agent
        finding-host-construction-cut
        workshop-press
        workshop-guidance-default
        workshop-guidance-custom
        workshop-guidance-no-agent
        workshop-injection
        workshop-construction-cut
        mcp-construction-cut
        chat-panel-construction-cut
        queue-construction-cut
        dif-context
        codex-found
)
    if(course STREQUAL "positive")
        set(finding_test_name application_agent_finding_composition_contract)
        set(finding_pass_marker "agent-finding-composition:pass")
    else()
        string(REPLACE "-" "_" finding_course_name "${course}")
        set(finding_test_name "application_agent_finding_${finding_course_name}_contract")
        set(finding_pass_marker "agent-finding-${course}:pass")
    endif()
    bpr_add_network_isolated_test(
        NAME "${finding_test_name}"
        WINDOWS_UNCONTAINED
        COMMAND
            test_better_pull_review_agent_finding_composition_public_path
            "${course}"
            $<TARGET_FILE:test_better_pull_review_agent_finding_canary>
    )
    set_tests_properties(
        "${finding_test_name}"
        PROPERTIES
            ENVIRONMENT "${bpr_public_path_fixture_environment};GITHUB_TOKEN=must-not-cross-agent-boundary"
            PASS_REGULAR_EXPRESSION "${finding_pass_marker}"
            TIMEOUT 120
    )
endforeach()

foreach(
    course
    IN ITEMS
        positive
        construction-cut
        launcher-construction-cut
        gesture-cut
        cancellation
        staleness
        cleanup-retry
        workspace-diagnostic
        native-pinned
)
	if(course STREQUAL "positive")
		set(test_name application_agent_invocation_composition_contract)
	else()
        string(REPLACE "-" "_" course_name "${course}")
        set(test_name "application_agent_invocation_${course_name}_contract")
        set(pass_marker "agent-invocation-${course}:pass")
    endif()
	if(course STREQUAL "positive")
		bpr_add_network_isolated_test(
			NAME "${test_name}"
			WINDOWS_UNCONTAINED
			COMMAND
				"${CMAKE_COMMAND}"
				"-DBPR_APPLICATION=$<TARGET_FILE:test_better_pull_review_agent_invocation_composition_public_path>"
				"-DBPR_APPLICATION_SOURCE=${CMAKE_CURRENT_SOURCE_DIR}/agent_invocation_composition_public_path.cpp"
				"-DBPR_CANARY=$<TARGET_FILE:test_better_pull_review_agent_canary>"
				"-DBPR_GIT_WRAPPER=$<TARGET_FILE:test_better_pull_review_git_diagnostic_wrapper>"
				"-DBPR_ROOT=${bpr_end_to_end_runtime_directory}/agent-invocation-composition-contract"
				-P
				"${CMAKE_CURRENT_SOURCE_DIR}/application_agent_invocation_composition_contract.cmake"
		)
	else()
		if(course STREQUAL "workspace-diagnostic")
			set(
				course_extra_argument
				$<TARGET_FILE:test_better_pull_review_git_diagnostic_wrapper>
			)
		else()
			set(course_extra_argument "")
		endif()
		bpr_add_network_isolated_test(
			NAME "${test_name}"
			WINDOWS_UNCONTAINED
			COMMAND
				test_better_pull_review_agent_invocation_composition_public_path
				"${course}"
				$<TARGET_FILE:test_better_pull_review_agent_canary>
				${course_extra_argument}
		)
	endif()
    set_tests_properties(
        "${test_name}"
        PROPERTIES
            ENVIRONMENT "${bpr_public_path_fixture_environment};GITHUB_TOKEN=must-not-cross-agent-boundary"
            TIMEOUT 90
    )
	if(NOT course STREQUAL "positive")
		set_tests_properties(
			"${test_name}"
			PROPERTIES PASS_REGULAR_EXPRESSION "${pass_marker}"
		)
	endif()
	if(course STREQUAL "native-pinned")
		# [[BPR-2701]]. 240 s: three times the Windows contended completion,
		# rounded up to a minute. Windows Release (i9-10900KF, MSVC, Qt
		# 6.12.1), alone: 24.1 to 31.0 s in three runs of a422ed86f. In the
		# suite it starts beside three other courses in the failure-first
		# batch and completed in 64.0, 64.5 and 67.6 s (builds 183, 188 and
		# 190's first tree); build 190's release tree cut it at 90 s, the
		# bound the shorter courses of this loop keep (at most 38 s there).
		set_tests_properties("${test_name}" PROPERTIES TIMEOUT 240)
	endif()
endforeach()
endif()

bpr_add_network_isolated_test(
    NAME application_queue_composition_contract
    WINDOWS_UNCONTAINED
    COMMAND
        "${CMAKE_COMMAND}"
        "-DBPR_APPLICATION=$<TARGET_FILE:test_better_pull_review_queue_composition_public_path>"
        "-DBPR_ROOT=${bpr_end_to_end_runtime_directory}/queue-composition-contract"
        -P
        "${CMAKE_CURRENT_SOURCE_DIR}/application_queue_composition_contract.cmake"
)
set_tests_properties(
    application_queue_composition_contract
    PROPERTIES
        ENVIRONMENT "${bpr_public_path_fixture_environment}"
        PASS_REGULAR_EXPRESSION "QUEUE_COMPOSITION_CONTRACT_OK"
)
# Four courses: seed, reopen, request-cut and activation-cut.
bpr_bound_automated_run(
    application_queue_composition_contract
    TIMEOUT 150
    BUDGET_MS 25000
    RUNS 4
    RESERVE_MS 4000
)

bpr_add_network_isolated_test(
    NAME application_native_notification_attended_contract
    WINDOWS_UNCONTAINED
    COMMAND
        "${CMAKE_COMMAND}"
        "-DBPR_APPLICATION=$<TARGET_FILE:app_better_pull_review>"
        "-DBPR_ROOT=${bpr_end_to_end_runtime_directory}/native-notification-attended-contract"
        "-DBPR_SOURCE=${CMAKE_SOURCE_DIR}"
        -P
        "${CMAKE_CURRENT_SOURCE_DIR}/application_native_notification_attended_contract.cmake"
)
if(APPLE)
    set_tests_properties(
        application_native_notification_attended_contract
        PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=cocoa"
    )
else()
    set_tests_properties(
        application_native_notification_attended_contract
        PROPERTIES ENVIRONMENT "${bpr_public_path_fixture_environment}"
    )
endif()
# Three delivery courses plus the signal-observation cut.
bpr_bound_automated_run(
    application_native_notification_attended_contract
    TIMEOUT 150
    BUDGET_MS 25000
    RUNS 4
    RESERVE_MS 4000
)

bpr_add_executable(
    test_better_pull_review_github_application_liveness_tests
    github_application_liveness_tests.cpp
)
target_link_libraries(
    test_better_pull_review_github_application_liveness_tests
    PRIVATE
        BetterPullReview::Composition
)
target_compile_features(
    test_better_pull_review_github_application_liveness_tests
    PRIVATE
        cxx_std_23
)
bpr_enable_hardening(test_better_pull_review_github_application_liveness_tests)
bpr_enable_warnings(test_better_pull_review_github_application_liveness_tests)

# Constructs the real application, so it needs the same offscreen platform the
# fixture runs use. Nothing is shown and no fixture is selected: the subjects are
# the destructor and, since BPR-0802, that an in-process composition root reads
# the automated-test boundary marker itself: the binary sets the marker before
# anything composes, and every composition it starts binds the recorder and
# offers no GitHub CLI read.
bpr_add_network_isolated_test(
    NAME application_poller_liveness
    WINDOWS_UNCONTAINED
    COMMAND test_better_pull_review_github_application_liveness_tests
)
set_tests_properties(
    application_poller_liveness
    PROPERTIES
        ENVIRONMENT "${bpr_public_path_fixture_environment}"
        PASS_REGULAR_EXPRESSION "github-application-liveness-tests:pass"
        TIMEOUT 60
)

bpr_add_network_isolated_test(
    NAME application_icon
    COMMAND
        app_better_pull_review
        --application-icon-probe
)
set_tests_properties(
    application_icon
    PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
        PASS_REGULAR_EXPRESSION "APPLICATION_ICON_OK"
        TIMEOUT 15
)

# [[BPR-1270]]. The real startup registers the bundled code font, and a fresh
# profile's code font is that family, resolved fixed-pitch by this process's
# font database. Exits before composition, like the icon probe.
bpr_add_network_isolated_test(
    NAME application_code_font
    COMMAND
        app_better_pull_review
        --code-font-probe
)
set_tests_properties(
    application_code_font
    PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
        PASS_REGULAR_EXPRESSION "CODE_FONT_OK"
        TIMEOUT 15
)

bpr_add_network_isolated_test(
    NAME application_native_appearance_probe_contract
    WINDOWS_UNCONTAINED
    COMMAND
        "${CMAKE_COMMAND}"
        "-DBPR_APPLICATION=$<TARGET_FILE:app_better_pull_review>"
        "-DBPR_BEFORE_RENDER=${CMAKE_CURRENT_BINARY_DIR}/native-appearance-before.png"
        "-DBPR_AFTER_RENDER=${CMAKE_CURRENT_BINARY_DIR}/native-appearance-after.png"
        "-DBPR_RUN_BUDGET_MS=${bpr_native_appearance_budget_ms}"
        -P
        "${CMAKE_CURRENT_SOURCE_DIR}/native_appearance_probe_contract.cmake"
)
set_tests_properties(
    application_native_appearance_probe_contract
    PROPERTIES
        PASS_REGULAR_EXPRESSION "NATIVE_APPEARANCE_PROBE_CONTRACT_OK"
)
# Two full-budget runs — the offscreen real-selection course and its cut wire.
# The reserve covers the 1 ms startup-budget course plus the eight
# configuration-failure invocations; each starts Qt but does not consume a full
# automated-run budget.
bpr_bound_automated_run(
    application_native_appearance_probe_contract
    TIMEOUT 100
    BUDGET_MS ${bpr_native_appearance_budget_ms}
    RUNS 2
    RESERVE_MS 12000
)

bpr_add_network_isolated_test(
    NAME application_github_public_path_github_com
    WINDOWS_UNCONTAINED
    COMMAND
        $<TARGET_FILE:app_better_pull_review>
        --github-fixture
        github-com
        --render-evidence
        "${CMAKE_CURRENT_BINARY_DIR}/github-public-path-github-com.png"
        --automated-run-budget-ms
        ${bpr_fixture_run_budget_ms}
)
set_tests_properties(
    application_github_public_path_github_com
    PROPERTIES
        ENVIRONMENT "${bpr_public_path_fixture_environment}"
        PASS_REGULAR_EXPRESSION
            "PUBLIC_PATH_OK[\r\n]+GITHUB_FIXTURE_OK:github.com[\r\n]+RENDER_OK"
)
bpr_bound_automated_run(
    application_github_public_path_github_com
    TIMEOUT 60
    BUDGET_MS ${bpr_fixture_run_budget_ms}
    RUNS 1
    RESERVE_MS 2000
)

# The recorded public pull request, served through the same public path as the
# synthetic fixtures. A green run is the conjunction at main.cpp's evidence
# gate: all ten recorded interactions consumed in order, the capability probe
# answered once, one smart acquire/discover/ls-refs/fetch, and the pack
# imported through `git index-pack --strict
# --check-self-contained-and-connected` followed by `fsck --connectivity-only`.
bpr_add_network_isolated_test(
    NAME application_github_public_path_uiforetw_74
    WINDOWS_UNCONTAINED
    COMMAND
        $<TARGET_FILE:app_better_pull_review>
        --github-fixture
        uiforetw-74
        --render-evidence
        "${CMAKE_CURRENT_BINARY_DIR}/github-public-path-uiforetw-74.png"
        --automated-run-budget-ms
        ${bpr_fixture_run_budget_ms}
)
set_tests_properties(
    application_github_public_path_uiforetw_74
    PROPERTIES
        ENVIRONMENT "${bpr_public_path_fixture_environment}"
        PASS_REGULAR_EXPRESSION
            "PUBLIC_PATH_OK[\r\n]+GITHUB_FIXTURE_OK:uiforetw-74[\r\n]+RENDER_OK"
)
bpr_bound_automated_run(
    application_github_public_path_uiforetw_74
    TIMEOUT 60
    BUDGET_MS ${bpr_fixture_run_budget_ms}
    RUNS 1
    RESERVE_MS 2000
)

# [[BPR-1213]]. The constructed nested-folders pull request, served through
# the same public path and the same evidence gate as the recorded one.
bpr_add_network_isolated_test(
    NAME application_github_public_path_nested_folders_v1
    WINDOWS_UNCONTAINED
    COMMAND
        $<TARGET_FILE:app_better_pull_review>
        --github-fixture
        nested-folders-v1
        --render-evidence
        "${CMAKE_CURRENT_BINARY_DIR}/github-public-path-nested-folders-v1.png"
        --automated-run-budget-ms
        ${bpr_fixture_run_budget_ms}
)
set_tests_properties(
    application_github_public_path_nested_folders_v1
    PROPERTIES
        ENVIRONMENT "${bpr_public_path_fixture_environment}"
        PASS_REGULAR_EXPRESSION
            "PUBLIC_PATH_OK[\r\n]+GITHUB_FIXTURE_OK:nested-folders-v1[\r\n]+RENDER_OK"
)
bpr_bound_automated_run(
    application_github_public_path_nested_folders_v1
    TIMEOUT 60
    BUDGET_MS ${bpr_fixture_run_budget_ms}
    RUNS 1
    RESERVE_MS 2000
)

bpr_add_network_isolated_test(
    NAME application_uiforetw_selected_diff_contract
    WINDOWS_UNCONTAINED
    COMMAND
        "${CMAKE_COMMAND}"
        "-DBPR_APPLICATION=$<TARGET_FILE:app_better_pull_review>"
        "-DBPR_ROOT=${bpr_end_to_end_runtime_directory}/uiforetw-selected-diff-contract"
        "-DBPR_RUN_BUDGET_MS=${bpr_fixture_run_budget_ms}"
        "-DBPR_SOURCE=${PROJECT_SOURCE_DIR}/src/app/src/github_application.cpp"
        -P
        "${CMAKE_CURRENT_SOURCE_DIR}/application_uiforetw_selected_diff_contract.cmake"
)
set_tests_properties(
    application_uiforetw_selected_diff_contract
    PROPERTIES
        ENVIRONMENT "${bpr_public_path_fixture_environment}"
        PASS_REGULAR_EXPRESSION "UIFORETW_SELECTED_DIFF_CONTRACT_OK"
)
bpr_bound_automated_run(
    application_uiforetw_selected_diff_contract
    TIMEOUT 300
    BUDGET_MS ${bpr_fixture_run_budget_ms}
    RUNS 5
    RESERVE_MS 10000
)

bpr_add_network_isolated_test(
    NAME application_diff_workbench_public_path
    WINDOWS_UNCONTAINED
    COMMAND
        $<TARGET_FILE:app_better_pull_review>
        --github-fixture
        github-com
        --diff-workbench-probe
        --diff-interaction-evidence
        "${CMAKE_CURRENT_BINARY_DIR}/bpr-0083-diff-interaction"
        --render-evidence
        "${CMAKE_CURRENT_BINARY_DIR}/diff-workbench-public-path.png"
        # BPR-0414's owner asked for the files drawer out of the way so more
        # source is visible in the attended capture. Collapsed through the
        # shipped toggle action after the course's assertions have run.
        --render-evidence-collapse-files
        --automated-run-budget-ms
        ${bpr_fixture_run_budget_ms}
)
set_tests_properties(
    application_diff_workbench_public_path
    PROPERTIES
        ENVIRONMENT "${bpr_public_path_fixture_environment}"
        PASS_REGULAR_EXPRESSION
            # One contiguous block, so every line the status dump prints between
            # the first and last marker has to be named here. An inserted line is
            # a mismatch rather than extra output, which is how BPR-0368's two
            # new markers left this test red from 9d63c4d until BPR-0393.
            #
            # SYNTAX_DISPLAYED is matched by shape on purpose. It reads 0:0 on
            # this course today, which is BPR-0390's defect; binding it to 1:1
            # here would take BPR-0390's own deterministic check away from it.
            "PUBLIC_PATH_OK[\r\n]+GITHUB_FIXTURE_OK:github.com[\r\n]+DIFF_WORKBENCH_OK[\r\n]+DIFF_INTERACTION_EVIDENCE_OK[\r\n]+CONVERSATION_ANCHOR_EVIDENCE_OK[\r\n]+SYNTAX_THEME_REPAINT_OK[\r\n]+RENDER_OK[\r\n]+REVIEW_LEDGER_PRESENT_ON_ENTRY:0[\r\n]+REVIEW_LEDGER_OK[\r\n]+WORKBENCH_HOST_COMPOSED_OK[\r\n]+APPEARANCE_HOST_COMPOSED_OK[\r\n]+SYNTAX_CLASSIFIER_COMPOSED_OK[\r\n]+SYNTAX_CLASSIFICATION:[1-9][0-9]*:[1-9][0-9]*[\r\n]+SYNTAX_DELIVERY:[0-9]+:[0-9]+:[0-9]+:[0-9]+:[0-9]+[\r\n]+SYNTAX_DISPLAYED:[01]:[01][\r\n]+SYNTAX_DISPLAYED_SPANS:[0-9]+:[0-9]+:[0-9]+:[01][\r\n]+APPEARANCE_SETTINGS:[a-z_]+:[0-9]+[\r\n]+DIF_PREFERENCES:[a-z]+:[a-z]+:[a-z]+[\r\n]+NOTIFICATION_DELIVERY_COMPOSED_OK[\r\n]+NOTIFICATION_PERMISSION:[a-z-]+[\r\n]+NOTIFICATION_BUNDLE_IDENTITY:[A-Za-z0-9.-]+[\r\n]+APPEARANCE_DIVERGENCE:0[\r\n]+APPEARANCE_OBSERVED:[a-z]+:[a-z-]+:[0-9]+[\r\n]+APPEARANCE_APPLIED:#[0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f]:#[0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f]:from-profile"
)
bpr_bound_automated_run(
    application_diff_workbench_public_path
    TIMEOUT 60
    BUDGET_MS ${bpr_fixture_run_budget_ms}
    RUNS 1
    RESERVE_MS 2000
)

bpr_add_network_isolated_test(
    NAME application_workbench_composition_contract
    WINDOWS_UNCONTAINED
    COMMAND
        "${CMAKE_COMMAND}"
        "-DBPR_APPLICATION=$<TARGET_FILE:app_better_pull_review>"
		"-DBPR_ROOT=${bpr_end_to_end_runtime_directory}/workbench-composition-contract"
		"-DBPR_RUN_BUDGET_MS=${bpr_fixture_run_budget_ms}"
		"-DBPR_SOURCE=${PROJECT_SOURCE_DIR}/src/app/src/github_application.cpp"
        -P
        "${CMAKE_CURRENT_SOURCE_DIR}/application_workbench_composition_contract.cmake"
)
set_tests_properties(
    application_workbench_composition_contract
    PROPERTIES
        ENVIRONMENT "${bpr_public_path_fixture_environment}"
        PASS_REGULAR_EXPRESSION "WORKBENCH_COMPOSITION_CONTRACT_OK"
)
# The normal selection course and its cut-selection-wire counterexample.
bpr_bound_automated_run(
    application_workbench_composition_contract
    TIMEOUT 120
    BUDGET_MS ${bpr_fixture_run_budget_ms}
    RUNS 2
    RESERVE_MS 2000
)

# BPR-0905: these epoch seed/reuse courses use the measured epoch allowance.
# The card recorded quiet phases of 18.4 s (ledger), 18.0 s (defect), and
# 23.7 s (saved server): 120 s supplies 6.5x, 6.7x, and 5.1x respectively.
# Ledger keeps its unavailable/single phase at 40 s; using the 120 s maximum
# for all RUNS is conservative. Timeouts satisfy (RUNS * 120 s + 4 s) / 0.75, rounded
# upward: three runs -> 500 s, four -> 660 s. No other budget is raised.
bpr_add_network_isolated_test(
    NAME application_review_ledger_composition_contract
    WINDOWS_UNCONTAINED
    COMMAND
        "${CMAKE_COMMAND}"
        "-DBPR_APPLICATION=$<TARGET_FILE:app_better_pull_review>"
        "-DBPR_ROOT=${bpr_end_to_end_runtime_directory}/review-ledger-composition-contract"
        "-DBPR_RUN_BUDGET_MS=${bpr_epoch_phase_budget_ms}"
        "-DBPR_SINGLE_RUN_BUDGET_MS=${bpr_fixture_run_budget_ms}"
        "-DBPR_SOURCE=${PROJECT_SOURCE_DIR}/src/app/src/github_application.cpp"
        -P
        "${CMAKE_CURRENT_SOURCE_DIR}/application_review_ledger_composition_contract.cmake"
)
set_tests_properties(
    application_review_ledger_composition_contract
    PROPERTIES
        ENVIRONMENT "${bpr_public_path_fixture_environment}"
        PASS_REGULAR_EXPRESSION "REVIEW_LEDGER_COMPOSITION_CONTRACT_OK"
)
bpr_bound_automated_run(
    application_review_ledger_composition_contract
    TIMEOUT 500
    BUDGET_MS ${bpr_epoch_phase_budget_ms}
    RUNS 3
    RESERVE_MS 4000
)

bpr_add_network_isolated_test(
    NAME application_review_round_trip_composition_contract
    WINDOWS_UNCONTAINED
    COMMAND
        "${CMAKE_COMMAND}"
        "-DBPR_APPLICATION=$<TARGET_FILE:app_better_pull_review>"
        "-DBPR_APP_SOURCE=${PROJECT_SOURCE_DIR}/src/app/src/github_application.cpp"
        "-DBPR_ROOT=${bpr_end_to_end_runtime_directory}/review-round-trip-composition-contract"
        "-DBPR_RUN_BUDGET_MS=${bpr_fixture_run_budget_ms}"
        "-DBPR_SOURCE_ROOT=${PROJECT_SOURCE_DIR}"
        -P
        "${CMAKE_CURRENT_SOURCE_DIR}/application_review_round_trip_composition_contract.cmake"
)
set_tests_properties(
    application_review_round_trip_composition_contract
    PROPERTIES
        ENVIRONMENT "${bpr_public_path_fixture_environment}"
)
bpr_bound_automated_run(
    application_review_round_trip_composition_contract
    TIMEOUT 75
    BUDGET_MS ${bpr_fixture_run_budget_ms}
    RUNS 1
    RESERVE_MS 10000
)

bpr_add_network_isolated_test(
    NAME application_defect_composition_contract
    WINDOWS_UNCONTAINED
    COMMAND
        "${CMAKE_COMMAND}"
        "-DBPR_APPLICATION=$<TARGET_FILE:app_better_pull_review>"
        "-DBPR_ROOT=${bpr_end_to_end_runtime_directory}/defect-composition-contract"
        "-DBPR_RUN_BUDGET_MS=${bpr_epoch_phase_budget_ms}"
        "-DBPR_SOURCE=${PROJECT_SOURCE_DIR}/src/app/src/github_application.cpp"
        -P
        "${CMAKE_CURRENT_SOURCE_DIR}/application_defect_composition_contract.cmake"
)
set_tests_properties(
    application_defect_composition_contract
    PROPERTIES
        ENVIRONMENT "${bpr_public_path_fixture_environment}"
        PASS_REGULAR_EXPRESSION "DEFECT_COMPOSITION_CONTRACT_OK"
)
# Seed and reopen for each of the GitHub.com and GHES fixtures.
bpr_bound_automated_run(
    application_defect_composition_contract
    TIMEOUT 660
    BUDGET_MS ${bpr_epoch_phase_budget_ms}
    RUNS 4
    RESERVE_MS 4000
)

bpr_add_network_isolated_test(
    NAME application_overview_since_review_contract
    WINDOWS_UNCONTAINED
    COMMAND
        "${CMAKE_COMMAND}"
        "-DBPR_APPLICATION=$<TARGET_FILE:app_better_pull_review>"
        "-DBPR_ROOT=${bpr_end_to_end_runtime_directory}/overview-since-review-contract"
        # [[BPR-0901]]. An epoch fixture phase, not a fixture render: this row
        # drives `--epoch-fixture-phase` four times and pays the seed's Git
        # object cache and SQLite catalog each time. On the render budget it
        # had 40 s for a phase measured at 28 s driven directly on a quiet
        # host, a 1.4x margin, and it has been running out of that clock for
        # dispatches. `build/r2-logs/dsp6-0890-sweep.log:340`, the full macOS
        # sweep, on the ghes-3.18 reuse:
        #   RUN_BUDGET_EXPIRED:elapsed_ms=40035 budget_ms=40000 over_ms=35 stage=12
        # and `build/r2-logs/dsp2-0818-siblings-a445866d.log:17`, on the
        # github.com seed, `elapsed_ms=40049`. The headline the driver printed
        # was `EPOCH_FIXTURE_REUSE_FAILED`, so it read as an epoch defect.
        # [[BPR-0555]] moved the epoch-phase rows it knew about to this budget;
        # this one and `application_review_behaviour_contract` were not in that
        # sweep. 120000 ms is 4.3x the 28 s quiet measurement, which is what
        # makes these two ordinary among the epoch-phase rows rather than a
        # pair with a bound of their own.
        "-DBPR_RUN_BUDGET_MS=${bpr_epoch_phase_budget_ms}"
        -P
        "${CMAKE_CURRENT_SOURCE_DIR}/application_overview_since_review_contract.cmake"
)
set_tests_properties(
    application_overview_since_review_contract
    PROPERTIES
        ENVIRONMENT "${bpr_public_path_fixture_environment}"
        PASS_REGULAR_EXPRESSION "OVERVIEW_SINCE_REVIEW_CONTRACT_OK"
)
# Seed and reuse for each of the GitHub.com and GHES fixtures. Only the
# timeout moves with the budget, and it has to: `bpr_bound_automated_run`
# refuses 4 x 120000 + 4000 ms inside 240 s, and 660 s is the first round
# number whose three-quarter share (495000 ms) covers the 484000 ms worst
# case. The reserve is unchanged; nothing outside the budget changed.
bpr_bound_automated_run(
    application_overview_since_review_contract
    TIMEOUT 660
    BUDGET_MS ${bpr_epoch_phase_budget_ms}
    RUNS 4
    RESERVE_MS 4000
)

bpr_add_network_isolated_test(
    NAME application_review_behaviour_contract
    WINDOWS_UNCONTAINED
    COMMAND
        "${CMAKE_COMMAND}"
        "-DBPR_APPLICATION=$<TARGET_FILE:app_better_pull_review>"
        "-DBPR_ROOT=${bpr_end_to_end_runtime_directory}/review-behaviour-contract"
        # [[BPR-0901]]. The same epoch fixture phase its sibling above drives,
        # on the same render budget, and the clearest evidence that the budget
        # is the fault rather than anything this dispatch changed: it expires
        # on the github.com seed at `4a2be1b1`, four days before the data root
        # moved. `build/r2-logs/dsp2-0818-contract-4a2be1b1.log:17`:
        #   RUN_BUDGET_EXPIRED:elapsed_ms=40048 budget_ms=40000 over_ms=48 stage=4
        # and again at `build/r2-logs/dsp6-merge2-ctest.log:27`,
        # `elapsed_ms=40052`, which is the failure [[BPR-0901]] was raised for.
        # Nine expiries of this row are on disk across four dispatches, every
        # one of them within 53 ms of the bound. See the note above.
        "-DBPR_RUN_BUDGET_MS=${bpr_epoch_phase_budget_ms}"
        -P
        "${CMAKE_CURRENT_SOURCE_DIR}/application_review_behaviour_contract.cmake"
)
set_tests_properties(
    application_review_behaviour_contract
    PROPERTIES
        ENVIRONMENT "${bpr_public_path_fixture_environment}"
        PASS_REGULAR_EXPRESSION "REVIEW_BEHAVIOUR_CONTRACT_OK"
)
# Seed and reuse for each of the GitHub.com and GHES fixtures.
bpr_bound_automated_run(
    application_review_behaviour_contract
    TIMEOUT 660
    BUDGET_MS ${bpr_epoch_phase_budget_ms}
    RUNS 4
    RESERVE_MS 4000
)

bpr_add_network_isolated_test(
    NAME application_saved_server_contract
    WINDOWS_UNCONTAINED
    COMMAND
        "${CMAKE_COMMAND}"
        "-DBPR_APPLICATION=$<TARGET_FILE:app_better_pull_review>"
        "-DBPR_ROOT=${bpr_end_to_end_runtime_directory}/saved-server-contract"
        "-DBPR_RUN_BUDGET_MS=${bpr_epoch_phase_budget_ms}"
        -P
        "${CMAKE_CURRENT_SOURCE_DIR}/application_saved_server_contract.cmake"
)
set_tests_properties(
    application_saved_server_contract
    PROPERTIES
        ENVIRONMENT "${bpr_public_path_fixture_environment}"
        PASS_REGULAR_EXPRESSION "SAVED_SERVER_CONTRACT_OK"
)
bpr_bound_automated_run(
    application_saved_server_contract
    TIMEOUT 660
    BUDGET_MS ${bpr_epoch_phase_budget_ms}
    RUNS 4
    RESERVE_MS 4000
)

bpr_add_network_isolated_test(
    NAME application_threaded_reply_contract
    WINDOWS_UNCONTAINED
    COMMAND
        "${CMAKE_COMMAND}"
        "-DBPR_APPLICATION=$<TARGET_FILE:app_better_pull_review>"
        "-DBPR_RUN_BUDGET_MS=${bpr_fixture_run_budget_ms}"
        -P
        "${CMAKE_CURRENT_SOURCE_DIR}/application_threaded_reply_contract.cmake"
)
set_tests_properties(
    application_threaded_reply_contract
    PROPERTIES
        ENVIRONMENT "${bpr_public_path_fixture_environment}"
        PASS_REGULAR_EXPRESSION "THREADED_REPLY_CONTRACT_OK"
)
bpr_bound_automated_run(
    application_threaded_reply_contract
    TIMEOUT 120
    BUDGET_MS ${bpr_fixture_run_budget_ms}
    RUNS 2
    RESERVE_MS 4000
)

# [[BPR-1774]]. The author edits the description in Overview over the
# public-path fixture: Save performs exactly one write, the next read shows
# GitHub's body, and a concurrent change is refused with nothing written.
bpr_add_network_isolated_test(
    NAME application_description_edit_contract
    WINDOWS_UNCONTAINED
    COMMAND
        "${CMAKE_COMMAND}"
        "-DBPR_APPLICATION=$<TARGET_FILE:app_better_pull_review>"
        "-DBPR_RUN_BUDGET_MS=${bpr_fixture_run_budget_ms}"
        -P
        "${CMAKE_CURRENT_SOURCE_DIR}/application_description_edit_contract.cmake"
)
set_tests_properties(
    application_description_edit_contract
    PROPERTIES
        ENVIRONMENT "${bpr_public_path_fixture_environment}"
        PASS_REGULAR_EXPRESSION "DESCRIPTION_EDIT_CONTRACT_OK"
)
bpr_bound_automated_run(
    application_description_edit_contract
    TIMEOUT 120
    BUDGET_MS ${bpr_fixture_run_budget_ms}
    RUNS 2
    RESERVE_MS 4000
)

# [[BPR-1775]]. The viewer edits a published reply in Discuss over the
# public-path fixture: another's comment offers no Edit, Save performs exactly
# one write, the next read shows GitHub's body, and a concurrent change is
# refused with nothing written.
bpr_add_network_isolated_test(
    NAME application_comment_edit_contract
    WINDOWS_UNCONTAINED
    COMMAND
        "${CMAKE_COMMAND}"
        "-DBPR_APPLICATION=$<TARGET_FILE:app_better_pull_review>"
        "-DBPR_RUN_BUDGET_MS=${bpr_fixture_run_budget_ms}"
        -P
        "${CMAKE_CURRENT_SOURCE_DIR}/application_comment_edit_contract.cmake"
)
set_tests_properties(
    application_comment_edit_contract
    PROPERTIES
        ENVIRONMENT "${bpr_public_path_fixture_environment}"
        PASS_REGULAR_EXPRESSION "COMMENT_EDIT_CONTRACT_OK"
)
bpr_bound_automated_run(
    application_comment_edit_contract
    TIMEOUT 120
    BUDGET_MS ${bpr_fixture_run_budget_ms}
    RUNS 2
    RESERVE_MS 4000
)

# [[BPR-1804]]. A review is requested from Overview's People over the
# public-path fixture: the picker lists and narrows, a choice writes exactly
# once, and choosing the person again sends nothing.
bpr_add_network_isolated_test(
    NAME application_reviewer_request_contract
    WINDOWS_UNCONTAINED
    COMMAND
        "${CMAKE_COMMAND}"
        "-DBPR_APPLICATION=$<TARGET_FILE:app_better_pull_review>"
        "-DBPR_RUN_BUDGET_MS=${bpr_fixture_run_budget_ms}"
        -P
        "${CMAKE_CURRENT_SOURCE_DIR}/application_reviewer_request_contract.cmake"
)
set_tests_properties(
    application_reviewer_request_contract
    PROPERTIES
        ENVIRONMENT "${bpr_public_path_fixture_environment}"
        PASS_REGULAR_EXPRESSION "REVIEWER_REQUEST_CONTRACT_OK"
)
bpr_bound_automated_run(
    application_reviewer_request_contract
    TIMEOUT 120
    BUDGET_MS ${bpr_fixture_run_budget_ms}
    RUNS 2
    RESERVE_MS 4000
)

# [[BPR-1852]]. The author of a draft marks it ready for review over the
# public-path fixture: the draft is said in the title row and Overview, Ready
# for review writes exactly once and reads nothing, and a refused Convert to
# draft is withdrawn.
bpr_add_network_isolated_test(
    NAME application_draft_state_contract
    WINDOWS_UNCONTAINED
    COMMAND
        "${CMAKE_COMMAND}"
        "-DBPR_APPLICATION=$<TARGET_FILE:app_better_pull_review>"
        "-DBPR_RUN_BUDGET_MS=${bpr_fixture_run_budget_ms}"
        -P
        "${CMAKE_CURRENT_SOURCE_DIR}/application_draft_state_contract.cmake"
)
set_tests_properties(
    application_draft_state_contract
    PROPERTIES
        ENVIRONMENT "${bpr_public_path_fixture_environment}"
        PASS_REGULAR_EXPRESSION "DRAFT_STATE_CONTRACT_OK"
)
bpr_bound_automated_run(
    application_draft_state_contract
    TIMEOUT 120
    BUDGET_MS ${bpr_fixture_run_budget_ms}
    RUNS 2
    RESERVE_MS 4000
)

# [[BPR-1083]]. Labels written, chosen and shown in the composed application.
bpr_add_network_isolated_test(
    NAME application_label_authoring_contract
    WINDOWS_UNCONTAINED
    COMMAND
        "${CMAKE_COMMAND}"
        "-DBPR_APPLICATION=$<TARGET_FILE:app_better_pull_review>"
        "-DBPR_RUN_BUDGET_MS=${bpr_fixture_run_budget_ms}"
        -P
        "${CMAKE_CURRENT_SOURCE_DIR}/application_label_authoring_contract.cmake"
)
set_tests_properties(
    application_label_authoring_contract
    PROPERTIES
        ENVIRONMENT "${bpr_public_path_fixture_environment}"
        PASS_REGULAR_EXPRESSION "LABEL_AUTHORING_CONTRACT_OK"
)
bpr_bound_automated_run(
    application_label_authoring_contract
    TIMEOUT 120
    BUDGET_MS ${bpr_fixture_run_budget_ms}
    RUNS 1
    RESERVE_MS 4000
)

# [[BPR-1326]]. A comment written in Review still shows after a file switch.
bpr_add_network_isolated_test(
    NAME application_published_file_switch_contract
    WINDOWS_UNCONTAINED
    COMMAND
        "${CMAKE_COMMAND}"
        "-DBPR_APPLICATION=$<TARGET_FILE:app_better_pull_review>"
        "-DBPR_RUN_BUDGET_MS=${bpr_fixture_run_budget_ms}"
        -P
        "${CMAKE_CURRENT_SOURCE_DIR}/application_published_file_switch_contract.cmake"
)
set_tests_properties(
    application_published_file_switch_contract
    PROPERTIES
        ENVIRONMENT "${bpr_public_path_fixture_environment}"
        PASS_REGULAR_EXPRESSION "PUBLISHED_FILE_SWITCH_CONTRACT_OK"
)
bpr_bound_automated_run(
    application_published_file_switch_contract
    TIMEOUT 180
    BUDGET_MS ${bpr_fixture_run_budget_ms}
    RUNS 3
    RESERVE_MS 4000
)

# [[BPR-1478]]. A reread that lands just after the reviewer picks another file
# keeps that file, from the public Refresh and from the window's own reread.
bpr_add_network_isolated_test(
    NAME application_refresh_pick_contract
    WINDOWS_UNCONTAINED
    COMMAND
        "${CMAKE_COMMAND}"
        "-DBPR_APPLICATION=$<TARGET_FILE:app_better_pull_review>"
        "-DBPR_RUN_BUDGET_MS=${bpr_fixture_run_budget_ms}"
        -P
        "${CMAKE_CURRENT_SOURCE_DIR}/application_refresh_pick_contract.cmake"
)
set_tests_properties(
    application_refresh_pick_contract
    PROPERTIES
        ENVIRONMENT "${bpr_public_path_fixture_environment}"
        PASS_REGULAR_EXPRESSION "REFRESH_PICK_CONTRACT_OK"
)
bpr_bound_automated_run(
    application_refresh_pick_contract
    TIMEOUT 120
    BUDGET_MS ${bpr_fixture_run_budget_ms}
    RUNS 2
    RESERVE_MS 4000
)

# [[BPR-1374]]. An unsent reply survives Refresh and restart; a reply whose
# thread is resolved or deleted elsewhere is kept and flagged; nothing is sent.
bpr_add_executable(test_private_draft_restore private_draft_restore_tests.cpp)
target_link_libraries(test_private_draft_restore PRIVATE BetterPullReview::Composition)
bpr_enable_hardening(test_private_draft_restore)
bpr_enable_warnings(test_private_draft_restore)
# [[BPR-1404]]. Measured contained on Windows at 004a9c8ef: the real
# SQLite store's retained ancestor check refuses its owner-private data root
# (dos-volume-name); the identical executable passes uncontained in 0.341 s.
bpr_add_network_isolated_test(NAME application_private_draft_restore WINDOWS_UNCONTAINED
    COMMAND test_private_draft_restore)
set_tests_properties(application_private_draft_restore PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}"
    TIMEOUT 30 PASS_REGULAR_EXPRESSION "private-draft-restore:pass")

bpr_add_network_isolated_test(
    NAME application_reply_draft_contract
    WINDOWS_UNCONTAINED
    COMMAND
        "${CMAKE_COMMAND}"
        "-DBPR_APPLICATION=$<TARGET_FILE:app_better_pull_review>"
        "-DBPR_ROOT=${bpr_end_to_end_runtime_directory}/reply-draft-contract"
        "-DBPR_RUN_BUDGET_MS=${bpr_fixture_run_budget_ms}"
        -P
        "${CMAKE_CURRENT_SOURCE_DIR}/application_reply_draft_contract.cmake"
)
set_tests_properties(
    application_reply_draft_contract
    PROPERTIES
        ENVIRONMENT "${bpr_public_path_fixture_environment}"
        PASS_REGULAR_EXPRESSION "REPLY_DRAFT_CONTRACT_OK"
)
bpr_bound_automated_run(
    application_reply_draft_contract
    TIMEOUT 560
    BUDGET_MS ${bpr_fixture_run_budget_ms}
    RUNS 10
    RESERVE_MS 5000
)

# RFC-BPR-0124 ([[BPR-2112]]). Push and post replies' GitHub steps through the
# composed application: observe, replies (refused, lost, read before
# resuming, posted), resolve and review request. The course reads the pull
# request again a dozen times (six of them the observation that never sees
# its head), each read a few dozen effects; under the hostile profile's
# jitter (up to 200 ms per effect, completion and commit) that outgrows the
# fixture rows' 40 s, so it has its own budget.
set(bpr_feedback_response_budget_ms 150000)
bpr_add_network_isolated_test(
    NAME application_feedback_response_contract
    WINDOWS_UNCONTAINED
    COMMAND
        "${CMAKE_COMMAND}"
        "-DBPR_APPLICATION=$<TARGET_FILE:app_better_pull_review>"
        "-DBPR_RUN_BUDGET_MS=${bpr_feedback_response_budget_ms}"
        -P
        "${CMAKE_CURRENT_SOURCE_DIR}/application_feedback_response_contract.cmake"
)
set_tests_properties(
    application_feedback_response_contract
    PROPERTIES
        ENVIRONMENT "${bpr_public_path_fixture_environment}"
        PASS_REGULAR_EXPRESSION "FEEDBACK_RESPONSE_CONTRACT_OK"
)
bpr_bound_automated_run(
    application_feedback_response_contract
    TIMEOUT 210
    BUDGET_MS ${bpr_feedback_response_budget_ms}
    RUNS 1
    RESERVE_MS 5000
)

# [[BPR-1345]]. Start a review: pending drafts sent with the review as its
# line comments, kept across a restart, refused, lost and reconciled; v002
# adds the owner's discard flow (`again`).
bpr_add_network_isolated_test(
    NAME application_start_review_contract
    WINDOWS_UNCONTAINED
    COMMAND
        "${CMAKE_COMMAND}"
        "-DBPR_APPLICATION=$<TARGET_FILE:app_better_pull_review>"
        "-DBPR_ROOT=${bpr_end_to_end_runtime_directory}/start-review-contract"
        "-DBPR_RUN_BUDGET_MS=${bpr_fixture_run_budget_ms}"
        -P
        "${CMAKE_CURRENT_SOURCE_DIR}/application_start_review_contract.cmake"
)
set_tests_properties(
    application_start_review_contract
    PROPERTIES
        ENVIRONMENT "${bpr_public_path_fixture_environment}"
        PASS_REGULAR_EXPRESSION "START_REVIEW_CONTRACT_OK"
)
bpr_bound_automated_run(
    application_start_review_contract
    TIMEOUT 300
    BUDGET_MS ${bpr_fixture_run_budget_ms}
    RUNS 5
    RESERVE_MS 5000
)

# [[BPR-1862]]. Delete comment deletes a draft, on a line in GitHub's diff,
# outside every hunk, and from an agent answer, and it stays deleted after a
# restart; the agent turn lets the deleted draft go.
bpr_add_network_isolated_test(
    NAME application_draft_delete_contract
    WINDOWS_UNCONTAINED
    COMMAND
        "${CMAKE_COMMAND}"
        "-DBPR_APPLICATION=$<TARGET_FILE:app_better_pull_review>"
        "-DBPR_ROOT=${bpr_end_to_end_runtime_directory}/draft-delete-contract"
        "-DBPR_RUN_BUDGET_MS=${bpr_fixture_run_budget_ms}"
        -P
        "${CMAKE_CURRENT_SOURCE_DIR}/application_draft_delete_contract.cmake"
)
set_tests_properties(
    application_draft_delete_contract
    PROPERTIES
        ENVIRONMENT "${bpr_public_path_fixture_environment}"
        PASS_REGULAR_EXPRESSION "DRAFT_DELETE_CONTRACT_OK"
)
bpr_bound_automated_run(
    application_draft_delete_contract
    TIMEOUT 300
    BUDGET_MS ${bpr_fixture_run_budget_ms}
    RUNS 4
    RESERVE_MS 5000
)

# [[BPR-1331]]. The private progress button across a push: a changed file
# reopens unread, an unchanged one keeps its mark, an excluded one stays out.
bpr_add_network_isolated_test(
    NAME application_review_progress_push_contract
    WINDOWS_UNCONTAINED
    COMMAND
        "${CMAKE_COMMAND}"
        "-DBPR_APPLICATION=$<TARGET_FILE:app_better_pull_review>"
        "-DBPR_ROOT=${bpr_end_to_end_runtime_directory}/review-progress-push-contract"
        "-DBPR_RUN_BUDGET_MS=${bpr_fixture_run_budget_ms}"
        -P
        "${CMAKE_CURRENT_SOURCE_DIR}/application_review_progress_push_contract.cmake"
)
set_tests_properties(
    application_review_progress_push_contract
    PROPERTIES
        ENVIRONMENT "${bpr_public_path_fixture_environment}"
        PASS_REGULAR_EXPRESSION "REVIEW_PROGRESS_PUSH_CONTRACT_OK"
)
bpr_bound_automated_run(
    application_review_progress_push_contract
    TIMEOUT 120
    BUDGET_MS ${bpr_fixture_run_budget_ms}
    RUNS 2
    RESERVE_MS 4000
)

# [[BPR-1212]]. The keyboard line cursor and Return in the composed application.
# [[BPR-1570]]. Three runs: plain, the first answer cancelled, and a kept answer
# about another question after the course's refresh.
bpr_add_network_isolated_test(
    NAME application_line_draft_contract
    WINDOWS_UNCONTAINED
    COMMAND
        "${CMAKE_COMMAND}"
        "-DBPR_APPLICATION=$<TARGET_FILE:app_better_pull_review>"
        "-DBPR_RUN_BUDGET_MS=${bpr_fixture_run_budget_ms}"
        -P
        "${CMAKE_CURRENT_SOURCE_DIR}/application_line_draft_contract.cmake"
)
set_tests_properties(
    application_line_draft_contract
    PROPERTIES
        ENVIRONMENT "${bpr_public_path_fixture_environment}"
        PASS_REGULAR_EXPRESSION "LINE_DRAFT_CONTRACT_OK"
)
bpr_bound_automated_run(
    application_line_draft_contract
    TIMEOUT 180
    BUDGET_MS ${bpr_fixture_run_budget_ms}
    RUNS 3
    RESERVE_MS 4000
)

set(bpr_appearance_theme_budget_ms 50000)
bpr_add_network_isolated_test(
    NAME application_appearance_theme_customization_contract
    WINDOWS_UNCONTAINED
    COMMAND
        "${CMAKE_COMMAND}"
        "-DBPR_APPLICATION=$<TARGET_FILE:app_better_pull_review>"
        "-DBPR_ROOT=${bpr_end_to_end_runtime_directory}/appearance-theme-customization-root"
        "-DBPR_THEME=${CMAKE_SOURCE_DIR}/tests/fixtures/appearance/contrast-safe-theme.bprsettings"
        # RFC-BPR-0128. The theme predates the three tones, so the import
        # fills them from its base's (Dark's) built-ins.
        "-DBPR_THEME_FILLED_ROLES=report_verdict_open #ec7f6eff,report_verdict_partial #e4c27aff,report_verdict_done #8fcaa0ff"
        "-DBPR_RUN_BUDGET_MS=${bpr_appearance_theme_budget_ms}"
        -P
        "${CMAKE_CURRENT_SOURCE_DIR}/application_appearance_theme_customization_contract.cmake"
)
set_tests_properties(
    application_appearance_theme_customization_contract
    PROPERTIES
        PASS_REGULAR_EXPRESSION "APPEARANCE_THEME_CUSTOMIZATION_CONTRACT_OK"
)
bpr_bound_automated_run(
    application_appearance_theme_customization_contract
    TIMEOUT 240
    BUDGET_MS ${bpr_appearance_theme_budget_ms}
    RUNS 3
    RESERVE_MS 10000
)

# [[BPR-1479]]. The same course over a theme exported before RFC-BPR-0072,
# which has no namespace or enum-member colours. Its black code canvas makes
# its base Dark, so the import fills both from Dark's built-ins whichever
# theme is on screen, and Keep changes keeps them.
bpr_add_network_isolated_test(
    NAME application_appearance_older_theme_contract
    WINDOWS_UNCONTAINED
    COMMAND
        "${CMAKE_COMMAND}"
        "-DBPR_APPLICATION=$<TARGET_FILE:app_better_pull_review>"
        "-DBPR_ROOT=${bpr_end_to_end_runtime_directory}/appearance-older-theme-root"
        "-DBPR_THEME=${CMAKE_SOURCE_DIR}/tests/fixtures/appearance/older-theme.bprsettings"
        "-DBPR_THEME_FILLED_ROLES=syntax_namespace #b8d7a3ff,syntax_enum_member #d6a05aff,find_match_background #5c4214ff,find_current_match_background #754d00ff,agent_accent #a3a0ffff,report_verdict_open #ec7f6eff,report_verdict_partial #e4c27aff,report_verdict_done #8fcaa0ff"
        "-DBPR_RUN_BUDGET_MS=${bpr_appearance_theme_budget_ms}"
        -P
        "${CMAKE_CURRENT_SOURCE_DIR}/application_appearance_theme_customization_contract.cmake"
)
set_tests_properties(
    application_appearance_older_theme_contract
    PROPERTIES
        PASS_REGULAR_EXPRESSION "APPEARANCE_THEME_CUSTOMIZATION_CONTRACT_OK"
)
bpr_bound_automated_run(
    application_appearance_older_theme_contract
    TIMEOUT 240
    BUDGET_MS ${bpr_appearance_theme_budget_ms}
    RUNS 3
    RESERVE_MS 10000
)

bpr_add_network_isolated_test(
    NAME application_fixture_verdict_contract
    WINDOWS_UNCONTAINED
    COMMAND
        Python3::Interpreter
        "${CMAKE_CURRENT_SOURCE_DIR}/fixture_verdict_contract.py"
        $<TARGET_FILE:app_better_pull_review>
)
set_tests_properties(
    application_fixture_verdict_contract
    PROPERTIES
        TIMEOUT 300
        ENVIRONMENT "${bpr_public_path_fixture_environment}"
        PASS_REGULAR_EXPRESSION "FIXTURE_VERDICT_OK"
)

bpr_add_network_isolated_test(
    NAME application_attended_launch_contract
    WINDOWS_UNCONTAINED
    COMMAND
        Python3::Interpreter
        "${CMAKE_CURRENT_SOURCE_DIR}/attended_launch_contract.py"
        $<TARGET_FILE:app_better_pull_review>
)
set_tests_properties(
    application_attended_launch_contract
    PROPERTIES
        TIMEOUT 180
        ENVIRONMENT "${bpr_public_path_fixture_environment}"
        PASS_REGULAR_EXPRESSION "ATTENDED_LAUNCH_OK"
)

# [[BPR-2460]]. Author's worktree through the application itself: the viewer's
# draft read from the GHES fixture's host is on GitHub and offers a worktree,
# and on a pack-backed fixture the window's own row and dialog set one up from
# a scratch clone with the author's Git.
if(TARGET Git::Git)
    bpr_add_network_isolated_test(
        NAME application_author_worktree_public_path
        WINDOWS_UNCONTAINED
        COMMAND
            Python3::Interpreter
            "${CMAKE_CURRENT_SOURCE_DIR}/author_worktree_public_path.py"
            $<TARGET_FILE:app_better_pull_review>
            "$<TARGET_FILE:Git::Git>"
    )
    set_tests_properties(
        application_author_worktree_public_path
        PROPERTIES
            TIMEOUT 600
            ENVIRONMENT "${bpr_public_path_fixture_environment}"
            PASS_REGULAR_EXPRESSION "AUTHOR_WORKTREE_PUBLIC_PATH_OK"
    )

    # RFC-BPR-0122 ([[BPR-2105]]). Address feedback in a Returned pull
    # request's header, on real worktrees: matching and ahead open the
    # associated draft on Feedback with the head labelled (and again without a
    # folder); behind and diverged are recovery tasks naming both commits; the
    # wrong branch and repository are refused; no worktree changes.
    bpr_add_network_isolated_test(
        NAME application_address_feedback_public_path
        COMMAND
            Python3::Interpreter
            "${CMAKE_CURRENT_SOURCE_DIR}/address_feedback_public_path.py"
            $<TARGET_FILE:app_better_pull_review>
            "$<TARGET_FILE:Git::Git>"
    )
    set_tests_properties(
        application_address_feedback_public_path
        PROPERTIES
            TIMEOUT 900
            ENVIRONMENT "${bpr_public_path_fixture_environment}"
            PASS_REGULAR_EXPRESSION "ADDRESS_FEEDBACK_PUBLIC_PATH_OK"
    )
endif()

bpr_add_network_isolated_test(
    NAME application_diff_workbench_shutdown_public_path
    WINDOWS_UNCONTAINED
    COMMAND
        $<TARGET_FILE:app_better_pull_review>
        --github-fixture
        github-com
        --diff-workbench-shutdown-probe
        --automated-run-budget-ms
        ${bpr_fixture_run_budget_ms}
)
set_tests_properties(
    application_diff_workbench_shutdown_public_path
    PROPERTIES
        ENVIRONMENT "${bpr_public_path_fixture_environment}"
        PASS_REGULAR_EXPRESSION
            "PUBLIC_PATH_OK[\r\n]+GITHUB_FIXTURE_OK:github.com[\r\n]+DIFF_WORKBENCH_SHUTDOWN_OK"
)
bpr_bound_automated_run(
    application_diff_workbench_shutdown_public_path
    TIMEOUT 60
    BUDGET_MS ${bpr_fixture_run_budget_ms}
    RUNS 1
    RESERVE_MS 2000
)

# The run's own bound, exercised. `--automated-stall-probe` holds the `open`
# stage forever, which is the shape of a hang: nothing crashes, nothing errors,
# a readiness condition simply never becomes true. What has to happen is that
# the application notices and reports the stage it was in, the verdict, and the
# evidence — rather than being killed with nothing to show.
#
# The 5 s budget inside a 30 s timeout is deliberately lopsided. An application
# that failed to bound itself would be killed by the harness at 30 s, print
# nothing, and fail this test; there is no arrangement of the numbers under
# which a missing bound still passes.
# The one row whose subject is a failed run, so the one row `PUBLIC_PATH_FAILED`
# must not fail: it asserts the stall probe's verdict block, which prints only
# after `passed` is false. BPR-0552 makes that marker an error expression for
# every other row registered through `bpr_add_network_isolated_test`.
bpr_add_network_isolated_test(
    NAME application_automated_run_budget
    WINDOWS_UNCONTAINED
    EXPECTS_FAILED_RUN
    COMMAND
        "${CMAKE_COMMAND}"
        "-DBPR_APPLICATION=$<TARGET_FILE:app_better_pull_review>"
        "-DBPR_RUN_BUDGET_MS=${bpr_stall_budget_ms}"
        -P "${CMAKE_CURRENT_SOURCE_DIR}/automated_run_budget_contract.cmake"
)
set_tests_properties(
    application_automated_run_budget
    PROPERTIES
        ENVIRONMENT "${bpr_public_path_fixture_environment}"
        PASS_REGULAR_EXPRESSION "AUTOMATED_RUN_BUDGET_CONTRACT_OK"
)
bpr_bound_automated_run(
    application_automated_run_budget
    TIMEOUT 30
    BUDGET_MS ${bpr_stall_budget_ms}
    RUNS 2
    RESERVE_MS 2000
)

bpr_add_network_isolated_test(
    NAME application_github_public_path_ghes_3_18
    WINDOWS_UNCONTAINED
    COMMAND
        $<TARGET_FILE:app_better_pull_review>
        --github-fixture
        ghes-3.18
        --render-evidence
        "${CMAKE_CURRENT_BINARY_DIR}/github-public-path-ghes-3.18.png"
        --automated-run-budget-ms
        ${bpr_fixture_run_budget_ms}
)
set_tests_properties(
    application_github_public_path_ghes_3_18
    PROPERTIES
        ENVIRONMENT "${bpr_public_path_fixture_environment}"
        PASS_REGULAR_EXPRESSION
            "PUBLIC_PATH_OK[\r\n]+GITHUB_FIXTURE_OK:ghes-3.18[\r\n]+RENDER_OK"
)
bpr_bound_automated_run(
    application_github_public_path_ghes_3_18
    TIMEOUT 60
    BUDGET_MS ${bpr_fixture_run_budget_ms}
    RUNS 1
    RESERVE_MS 2000
)

# The enterprise host is refused by the core policy rather than by the
# composition, so it needs a course where the authority *is* composed: a row
# that withheld it would prove the composition refusal twice and the policy
# refusal never. Tests-enabled only, because forcing the shipped selection is
# the one thing a released binary must not be able to do from a command line.
bpr_add_network_isolated_test(
    NAME application_anonymous_public_preview_ghes_refusal
    WINDOWS_UNCONTAINED
    COMMAND
        $<TARGET_FILE:app_better_pull_review>
        --self-test
        --public-preview-probe
        --public-preview-ghes-course
        --github-fixture
        ghes-3.18
        --automated-run-budget-ms
        ${bpr_fixture_run_budget_ms}
)
set_tests_properties(
    application_anonymous_public_preview_ghes_refusal
    PROPERTIES
        ENVIRONMENT "${bpr_public_path_fixture_environment}"
        PASS_REGULAR_EXPRESSION
            "PUBLIC_PATH_OK[\r\n]+PUBLIC_PREVIEW_COMPOSED:true[\r\n]+PUBLIC_PREVIEW_STAGE:refused[\r\n]+PUBLIC_PREVIEW_REQUESTS:0[\r\n]+PUBLIC_PREVIEW_HEADER_EFFECTS:0[\r\n]+PUBLIC_PREVIEW_VAULT_EFFECTS:0[\r\n]+PUBLIC_PREVIEW_SIGN_IN_REQUESTS:0[\r\n]+PUBLIC_PREVIEW_REFUSED_OK"
)
bpr_bound_automated_run(
    application_anonymous_public_preview_ghes_refusal
    TIMEOUT 60
    BUDGET_MS ${bpr_fixture_run_budget_ms}
    RUNS 1
    RESERVE_MS 2000
)

# The signed-out read, end to end against the recorded public path. The fixture
# replays the baseline credential-free operations (including statuses), then the
# independent update timeline, so what this row proves is not
# that a recording exists but that the composed host reaches it: the mode is
# entered, the pull request opens through the credential-free authority, the
# inline conversation the signed-out REST surface carries is observed, and
# neither an authorization header nor the vault was involved in any of it.
# Tests-enabled only, for the same reason the enterprise row above is.
bpr_add_network_isolated_test(
    NAME application_anonymous_public_preview_public_path
    WINDOWS_UNCONTAINED
    COMMAND
        $<TARGET_FILE:app_better_pull_review>
        --self-test
        --public-preview-probe
        --public-preview-enabled-course
        --github-fixture
        github-com
        --automated-run-budget-ms
        ${bpr_epoch_phase_budget_ms}
)
set_tests_properties(
    application_anonymous_public_preview_public_path
    PROPERTIES
        ENVIRONMENT "${bpr_public_path_fixture_environment}"
        # Every term of the claim, in the order the run prints them. The two
        # zeroes are the ones a passing read could most easily have bought:
        # a header the transport attached, or a vault the read touched. The
        # two refusals are the write and triage intents the mode was offered
        # while the session was live, and they sit beside a request count of
        # one, which is where "refused before a request" is legible.
        # [[BPR-0829]]. Four smart-Git leases: the live epoch's pack, then one
        # background retention import per force-push occurrence on the
        # fixture timeline (events 91701, 91702 and 91703). The run waits for
        # all three to be retained before it offers the writes; shutdown
        # cancels an import in flight, so reporting earlier read 1 to 3.
        PASS_REGULAR_EXPRESSION
            "PUBLIC_PREVIEW_COMPOSED:true[\r\n]+PUBLIC_PREVIEW_STAGE:enabled[\r\n]+PUBLIC_PREVIEW_REQUESTS:1[\r\n]+PUBLIC_PREVIEW_HEADER_EFFECTS:0[\r\n]+PUBLIC_PREVIEW_VAULT_EFFECTS:0[\r\n]+PUBLIC_PREVIEW_SIGN_IN_REQUESTS:0[\r\n]+PUBLIC_PREVIEW_REVIEW_COMMENT_GROUPS:1[\r\n]+PUBLIC_PREVIEW_WRITE_REFUSALS:2[\r\n]+PUBLIC_PREVIEW_EPOCH_STATUS:6[\r\n]+PUBLIC_PREVIEW_OCCURRENCES:[34][\r\n]+PUBLIC_PREVIEW_HISTORY_INCOMPLETE:true[\r\n]+PUBLIC_PREVIEW_EPOCH_LINE_HISTORY:[^\r\n]*[\r\n]+PUBLIC_PREVIEW_SMART_ACQUISITIONS:4[\r\n]+PUBLIC_PREVIEW_ENABLED_OK"
)
bpr_bound_automated_run(
    application_anonymous_public_preview_public_path
    TIMEOUT 170
    BUDGET_MS ${bpr_epoch_phase_budget_ms}
    RUNS 1
    RESERVE_MS 2000
)

# The same A→B→A timeline travels through independent application opens with
# real SQLite catalogues. Additional opens exercise failed, refused, capped,
# and disconnected history without treating Qt row counts as identity proof.
bpr_add_network_isolated_test(
    NAME application_epoch_portable_occurrence_two_catalogues
    WINDOWS_UNCONTAINED
    COMMAND
        Python3::Interpreter
        "${CMAKE_CURRENT_SOURCE_DIR}/epoch_portable_occurrence_public_path.py"
        --application
        $<TARGET_FILE:app_better_pull_review>
        --budget-ms
        ${bpr_fixture_run_budget_ms}
)
set_tests_properties(
    application_epoch_portable_occurrence_two_catalogues
    PROPERTIES
        ENVIRONMENT "${bpr_public_path_fixture_environment}"
        PASS_REGULAR_EXPRESSION "EPOCH_PORTABLE_TWO_CATALOGUES_OK:3"
)
bpr_bound_automated_run(
    application_epoch_portable_occurrence_two_catalogues
    TIMEOUT 700
    BUDGET_MS ${bpr_fixture_run_budget_ms}
    RUNS 12
    RESERVE_MS 10000
)

foreach(
    fixture_case
    IN ITEMS
        "github-com|github.com"
        "ghes-3.18|ghes-3.18"
)
    string(REPLACE "|" ";" fixture_fields "${fixture_case}")
    list(GET fixture_fields 0 fixture_name)
    list(GET fixture_fields 1 fixture_label)
    string(REPLACE "." "_" fixture_test_name "${fixture_name}")
    bpr_add_network_isolated_test(
        NAME application_epoch_persistence_${fixture_test_name}
        WINDOWS_UNCONTAINED
        COMMAND
            "${CMAKE_COMMAND}"
            "-DBPR_APPLICATION=$<TARGET_FILE:app_better_pull_review>"
            "-DBPR_FIXTURE=${fixture_name}"
            "-DBPR_FIXTURE_LABEL=${fixture_label}"
            "-DBPR_ROOT=${bpr_end_to_end_runtime_directory}/epoch-persistence-${fixture_test_name}"
            "-DBPR_RUN_BUDGET_MS=${bpr_epoch_phase_budget_ms}"
            -P
            "${CMAKE_CURRENT_SOURCE_DIR}/epoch_persistence_contract.cmake"
    )
    set_tests_properties(
        application_epoch_persistence_${fixture_test_name}
        PROPERTIES
            ENVIRONMENT "${bpr_public_path_fixture_environment}"
            PASS_REGULAR_EXPRESSION
                "EPOCH_PERSISTENCE_CONTRACT_OK:${fixture_label}"
    )
    # Two budgeted runs: the seed phase and the reuse phase.
    bpr_bound_automated_run(
        application_epoch_persistence_${fixture_test_name}
        TIMEOUT 340
        BUDGET_MS ${bpr_epoch_phase_budget_ms}
        RUNS 2
        RESERVE_MS 4000
    )
endforeach()

# [[BPR-0843]]. The linked spelling needs an unprivileged symbolic link, so this
# is registered on macOS and Linux only. Windows has none. Its contained runs
# also refuse startup with `registry` for a reason of their own ([[BPR-0834]]),
# so the same pin could pass there for the wrong reason.
if(UNIX)
    bpr_add_network_isolated_test(
        NAME application_epoch_fixture_noncanonical_root_cause
        COMMAND
            "${CMAKE_COMMAND}"
            "-DBPR_APPLICATION=$<TARGET_FILE:app_better_pull_review>"
            "-DBPR_ROOT=${bpr_end_to_end_runtime_directory}/epoch-fixture-noncanonical-root"
            "-DBPR_RUN_BUDGET_MS=${bpr_epoch_phase_budget_ms}"
            -P
            "${CMAKE_CURRENT_SOURCE_DIR}/epoch_fixture_noncanonical_root_contract.cmake"
    )
    set_tests_properties(
        application_epoch_fixture_noncanonical_root_cause
        PROPERTIES
            ENVIRONMENT "${bpr_public_path_fixture_environment}"
            PASS_REGULAR_EXPRESSION
                "EPOCH_FIXTURE_NONCANONICAL_ROOT_CAUSE_OK:registry"
    )
    # Two budgeted runs: the refused linked spelling and the canonical seed.
    bpr_bound_automated_run(
        application_epoch_fixture_noncanonical_root_cause
        TIMEOUT 340
        BUDGET_MS ${bpr_epoch_phase_budget_ms}
        RUNS 2
        RESERVE_MS 4000
    )
endif()

bpr_add_executable(test_startup_diagnostic_bounds startup_diagnostic_bounds_tests.cpp)
target_link_libraries(test_startup_diagnostic_bounds PRIVATE BetterPullReview::Composition)
bpr_enable_hardening(test_startup_diagnostic_bounds)
bpr_enable_warnings(test_startup_diagnostic_bounds)
bpr_add_network_isolated_test(NAME application_startup_diagnostic_bounds
    COMMAND test_startup_diagnostic_bounds)
set_tests_properties(application_startup_diagnostic_bounds PROPERTIES
    TIMEOUT 30 PASS_REGULAR_EXPRESSION "startup-diagnostic-bounds:pass")

# [[BPR-2118]]. The agent composition's workspace-refusal sentences: one per
# record check, with the refused-record count and the first record.
bpr_add_executable(test_agent_workspace_refusal_text agent_workspace_refusal_text_tests.cpp)
target_link_libraries(test_agent_workspace_refusal_text PRIVATE BetterPullReview::Composition)
target_include_directories(test_agent_workspace_refusal_text PRIVATE "${PROJECT_SOURCE_DIR}/src/app/src")
bpr_enable_hardening(test_agent_workspace_refusal_text)
bpr_enable_warnings(test_agent_workspace_refusal_text)
bpr_add_network_isolated_test(NAME agent_composition_refusal_text
    COMMAND test_agent_workspace_refusal_text)
set_tests_properties(agent_composition_refusal_text PROPERTIES
    TIMEOUT 30 PASS_REGULAR_EXPRESSION "agent-workspace-refusal-text:pass")

# [[BPR-0882]]. A startup refused as `unavailable` names the arm that refused
# and what it threw. The run removes Git by emptying the search path, so it is
# registered on macOS and Linux only. On Windows the build tree loads Qt through
# that same search path ([[BPR-0430]]), and the process would exit before
# `main` instead of reaching the arm under test.
if(UNIX)
    bpr_add_network_isolated_test(
        NAME application_startup_failure_source
        COMMAND
            "${CMAKE_COMMAND}"
            "-DBPR_APPLICATION=$<TARGET_FILE:app_better_pull_review>"
            "-DBPR_ROOT=${bpr_end_to_end_runtime_directory}/startup-failure-source"
            "-DBPR_RUN_BUDGET_MS=${bpr_self_test_budget_ms}"
            -P
            "${CMAKE_CURRENT_SOURCE_DIR}/startup_failure_source_contract.cmake"
    )
    set_tests_properties(
        application_startup_failure_source
        PROPERTIES
            ENVIRONMENT "${bpr_public_path_fixture_environment}"
            PASS_REGULAR_EXPRESSION
                "STARTUP_FAILURE_SOURCE_OK:profile-runtime-construction"
    )
    bpr_bound_automated_run(
        application_startup_failure_source
        TIMEOUT 60
        BUDGET_MS ${bpr_self_test_budget_ms}
        RUNS 1
        RESERVE_MS 4000
    )
endif()

# [[BPR-1868]]. A data root made beforehand, and one typed in another letter
# case than its folders, each closed the application at startup as
# `registry_unavailable`. The owner-private mode and the case-insensitive
# spelling are POSIX questions; Windows keeps its own root rule.
if(UNIX)
    bpr_add_network_isolated_test(
        NAME application_startup_data_root
        COMMAND
            "${CMAKE_COMMAND}"
            "-DBPR_APPLICATION=$<TARGET_FILE:app_better_pull_review>"
            "-DBPR_ROOT=${bpr_end_to_end_runtime_directory}/startup-data-root"
            "-DBPR_RUN_BUDGET_MS=${bpr_self_test_budget_ms}"
            -P
            "${CMAKE_CURRENT_SOURCE_DIR}/startup_data_root_contract.cmake"
    )
    set_tests_properties(
        application_startup_data_root
        PROPERTIES
            ENVIRONMENT "${bpr_public_path_fixture_environment}"
            PASS_REGULAR_EXPRESSION "STARTUP_DATA_ROOT_OK:"
    )
    bpr_bound_automated_run(
        application_startup_data_root
        TIMEOUT 120
        BUDGET_MS ${bpr_self_test_budget_ms}
        RUNS 4
        RESERVE_MS 4000
    )
endif()

bpr_add_network_isolated_test(
    NAME application_epoch_maintenance_public_path
    WINDOWS_UNCONTAINED
    COMMAND
        "${CMAKE_COMMAND}"
        "-DBPR_APPLICATION=$<TARGET_FILE:app_better_pull_review>"
        "-DBPR_ROOT=${bpr_end_to_end_runtime_directory}/epoch-maintenance-public-path"
        "-DBPR_RUN_BUDGET_MS=${bpr_epoch_phase_budget_ms}"
        -P
        "${CMAKE_CURRENT_SOURCE_DIR}/epoch_maintenance_public_path_contract.cmake"
)
set_tests_properties(
    application_epoch_maintenance_public_path
    PROPERTIES
        ENVIRONMENT "${bpr_public_path_fixture_environment}"
        PASS_REGULAR_EXPRESSION "EPOCH_MAINTENANCE_PUBLIC_PATH_CONTRACT_OK"
)
# Four budgeted runs: seed, prune, verify-pruned-delete, verify-deleted.
bpr_bound_automated_run(
    application_epoch_maintenance_public_path
    TIMEOUT 660
    BUDGET_MS ${bpr_epoch_phase_budget_ms}
    RUNS 4
    RESERVE_MS 8000
)

bpr_add_network_isolated_test(
    NAME application_appearance_gesture_contract
    WINDOWS_UNCONTAINED
    COMMAND
        "${CMAKE_COMMAND}"
        "-DBPR_APPLICATION=$<TARGET_FILE:app_better_pull_review>"
        "-DBPR_ROOT=${bpr_end_to_end_runtime_directory}/appearance-gesture-contract"
        "-DBPR_RUN_BUDGET_MS=${bpr_epoch_phase_budget_ms}"
        -P
        "${CMAKE_CURRENT_SOURCE_DIR}/appearance_gesture_contract.cmake"
)
set_tests_properties(
    application_appearance_gesture_contract
    PROPERTIES
        ENVIRONMENT "${bpr_public_path_fixture_environment}"
        PASS_REGULAR_EXPRESSION "APPEARANCE_GESTURE_CONTRACT_OK"
)
# Three budgeted runs: the fresh composition, the gesture, and the restart.
bpr_bound_automated_run(
    application_appearance_gesture_contract
    TIMEOUT 500
    BUDGET_MS ${bpr_epoch_phase_budget_ms}
    RUNS 3
    RESERVE_MS 6000
)

bpr_add_network_isolated_test(
    NAME application_appearance_store_fallback_contract
    WINDOWS_UNCONTAINED
    COMMAND
        "${CMAKE_COMMAND}"
        "-DBPR_APPLICATION=$<TARGET_FILE:app_better_pull_review>"
        "-DBPR_ROOT=${bpr_end_to_end_runtime_directory}/appearance-store-fallback-contract"
        # An epoch fixture seed, not a fixture render: this row drives
        # `--epoch-fixture-phase` and was one of the four BPR-0555 named. Under
        # the render budget it had 40 s for work measured at 33-35 s on a
        # loaded host, which is the thinnest margin in the file and was read as
        # a seed defect every time it ran out.
        "-DBPR_RUN_BUDGET_MS=${bpr_epoch_phase_budget_ms}"
        -P
        "${CMAKE_CURRENT_SOURCE_DIR}/appearance_store_fallback_contract.cmake"
)
set_tests_properties(
    application_appearance_store_fallback_contract
    PROPERTIES
        ENVIRONMENT "${bpr_public_path_fixture_environment}"
        PASS_REGULAR_EXPRESSION "APPEARANCE_STORE_FALLBACK_CONTRACT_OK"
)
# Two budgeted real-executable runs: the session switch with a classified diff,
# then a restart against the same obstructed appearance-store path.
bpr_bound_automated_run(
    application_appearance_store_fallback_contract
    TIMEOUT 340
    BUDGET_MS ${bpr_epoch_phase_budget_ms}
    RUNS 2
    RESERVE_MS 4000
)

bpr_add_network_isolated_test(
    NAME binary_dependency_surface
    COMMAND
        Python3::Interpreter
        "${PROJECT_SOURCE_DIR}/scripts/verify_binary_dependencies.py"
        $<TARGET_FILE:app_better_pull_review>
)
set_tests_properties(
    binary_dependency_surface
    PROPERTIES
        PASS_REGULAR_EXPRESSION "BINARY_DEPENDENCIES_OK"
        TIMEOUT 15
)

bpr_add_network_isolated_test(
    NAME runtime_process_surface
    WINDOWS_UNCONTAINED
    COMMAND
        Python3::Interpreter
        "${PROJECT_SOURCE_DIR}/scripts/verify_runtime_surface.py"
        # BPR-0820. The inspected launch has no automated-run flag, so without
        # its own root it would compose the default profile and, while a
        # person's application holds that profile, hand it an activation.
        --private-data-root
        $<TARGET_FILE:app_better_pull_review>
)
set_tests_properties(
    runtime_process_surface
    PROPERTIES
        PASS_REGULAR_EXPRESSION "RUNTIME_SURFACE_OK"
        TIMEOUT 15
)

# [[BPR-1179]]. A graph without a removable family must carry none of its anchors.
set(bpr_composed_hosts_agent_option "")
if(NOT BPR_BUILD_AGENT_INTEGRATIONS)
    list(APPEND bpr_composed_hosts_agent_option --without-agent-integrations)
endif()
if(NOT BPR_BUILD_LOCAL_AUTOMATION)
    list(APPEND bpr_composed_hosts_agent_option --without-local-automation)
endif()
bpr_add_network_isolated_test(
    NAME composed_application_hosts
    COMMAND
        Python3::Interpreter
        "${PROJECT_SOURCE_DIR}/scripts/verify_composed_hosts.py"
        --profile
        development-fixture
        ${bpr_composed_hosts_agent_option}
        $<TARGET_FILE:app_better_pull_review>
)
# [[BPR-1932]]. Native Windows Debug symbol inspection passed in 30.34 s.
# Keep the optimized bound; Debug gets a bounded functional watchdog.
set_tests_properties(
    composed_application_hosts
    PROPERTIES
        TIMEOUT "$<IF:$<CONFIG:Debug>,120,30>"
)

bpr_add_network_isolated_test(
    NAME application_render
    WINDOWS_UNCONTAINED
    COMMAND
        $<TARGET_FILE:app_better_pull_review>
        --render-evidence
        "${CMAKE_CURRENT_BINARY_DIR}/foundation-window.png"
        --automated-run-budget-ms
        ${bpr_self_test_budget_ms}
)
set_tests_properties(
    application_render
    PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_SCALE_FACTOR=1.25"
        PASS_REGULAR_EXPRESSION "RENDER_OK"
)
bpr_bound_automated_run(
    application_render
    TIMEOUT 15
    DEBUG_TIMEOUT 120
    BUDGET_MS ${bpr_self_test_budget_ms}
    RUNS 1
    RESERVE_MS 2000
)

bpr_add_executable(test_device_binding_restart device_binding_restart_tests.cpp)
target_link_libraries(test_device_binding_restart PRIVATE BetterPullReview::Composition)
target_compile_definitions(test_device_binding_restart PRIVATE BPR_BUILD_TESTING=1)
bpr_enable_hardening(test_device_binding_restart)
bpr_enable_warnings(test_device_binding_restart)
bpr_add_network_isolated_test(NAME application_device_binding_restart WINDOWS_UNCONTAINED COMMAND test_device_binding_restart)
set_tests_properties(application_device_binding_restart PROPERTIES ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 120 PASS_REGULAR_EXPRESSION "device-binding-restart-tests:pass")

# BPR-0644. A launch after the access token expired renews the stored grant
# with its refresh material instead of forgetting it. A launch that cannot
# renew it (offline, refresh-expired or refused) keeps the grant and offers the
# device sign-in beside Sign out. [[BPR-1116]]: so does a renewal that gives up
# while the application runs.
bpr_add_executable(test_device_binding_launch_renewal device_binding_launch_renewal_tests.cpp)
target_link_libraries(test_device_binding_launch_renewal PRIVATE BetterPullReview::Composition)
target_compile_definitions(test_device_binding_launch_renewal PRIVATE BPR_BUILD_TESTING=1)
bpr_enable_hardening(test_device_binding_launch_renewal)
bpr_enable_warnings(test_device_binding_launch_renewal)
# [[BPR-0876]]. Uncontained on Windows: contained it stops at its first step,
# narrowing its private desktop test root (dos-volume-name, as BPR-0833).
bpr_add_network_isolated_test(NAME application_device_binding_launch_renewal WINDOWS_UNCONTAINED COMMAND test_device_binding_launch_renewal)
# [[BPR-1116]]. The in-process courses add about 30 s on macOS, most of it
# the device host's three offline retries, five seconds apart.
set_tests_properties(application_device_binding_launch_renewal PROPERTIES ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 180 PASS_REGULAR_EXPRESSION "device-binding-launch-renewal-tests:pass")

# BPR-0644. A restored grant with hours of access left survives an orderly
# quit and a termination signal, each followed by a real relaunch; the
# driver reads the metadata row from the store after every process exits.
bpr_add_executable(test_device_binding_relaunch device_binding_relaunch_tests.cpp)
target_link_libraries(test_device_binding_relaunch PRIVATE BetterPullReview::Composition)
target_compile_definitions(test_device_binding_relaunch PRIVATE BPR_BUILD_TESTING=1)
bpr_enable_hardening(test_device_binding_relaunch)
bpr_enable_warnings(test_device_binding_relaunch)
# [[BPR-0876]]. Uncontained on Windows: contained its seed stops at
# SEED_STARTUP_PROFILE_REFUSAL:registry_unavailable, the data root's ancestor
# walk the container cannot make (dos-volume-name).
bpr_add_network_isolated_test(NAME application_device_binding_relaunch WINDOWS_UNCONTAINED
    COMMAND Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/device_binding_relaunch_contract.py"
    --application $<TARGET_FILE:test_device_binding_relaunch>)
set_tests_properties(application_device_binding_relaunch PROPERTIES ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 240 PASS_REGULAR_EXPRESSION "DEVICE_BINDING_RELAUNCH_OK")

# [[BPR-0803]]. Choosing GitHub CLI while a device sign-in waits keeps the code
# beside the GitHub CLI choice; each of the two endings runs to a session and
# leaves no flow behind. [[BPR-1791]] composes the GitHub CLI way in on macOS,
# Windows and Linux (`BPR_GITHUB_CLI_PLATFORM`), so the row is registered on
# all three. Before it, discovery was `__APPLE__` code and on Linux the course
# failed at "one discovered account connects at once and signs in".
bpr_add_executable(test_device_flow_cli_choice device_flow_cli_choice_tests.cpp)
target_link_libraries(test_device_flow_cli_choice PRIVATE BetterPullReview::Composition)
target_compile_definitions(test_device_flow_cli_choice PRIVATE BPR_BUILD_TESTING=1)
bpr_enable_hardening(test_device_flow_cli_choice)
bpr_enable_warnings(test_device_flow_cli_choice)
if(APPLE OR WIN32 OR CMAKE_SYSTEM_NAME STREQUAL "Linux")
    bpr_add_network_isolated_test(NAME application_device_flow_cli_choice WINDOWS_UNCONTAINED COMMAND test_device_flow_cli_choice)
    set_tests_properties(application_device_flow_cli_choice PROPERTIES ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 120 PASS_REGULAR_EXPRESSION "device-flow-cli-choice-tests:pass")
endif()

# RFC-BPR-0032 amendment r1. Home's in-window account setup over the composed
# application: the GitHub CLI and browser ways, with no dialog or modal question.
# Registered wherever the GitHub CLI way in is composed, as the row above is.
bpr_add_executable(test_account_setup_public_path account_setup_public_path_tests.cpp)
target_link_libraries(test_account_setup_public_path PRIVATE BetterPullReview::Composition)
target_compile_definitions(test_account_setup_public_path PRIVATE BPR_BUILD_TESTING=1)
bpr_enable_hardening(test_account_setup_public_path)
bpr_enable_warnings(test_account_setup_public_path)
if(APPLE OR WIN32 OR CMAKE_SYSTEM_NAME STREQUAL "Linux")
    bpr_add_network_isolated_test(NAME application_account_setup_public_path WINDOWS_UNCONTAINED COMMAND test_account_setup_public_path)
    set_tests_properties(application_account_setup_public_path PROPERTIES ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 120 PASS_REGULAR_EXPRESSION "account-setup-public-path-tests:pass")
endif()

# [[BPR-2198]]. Export Profile Settings… with a live sign-in writes no
# credential: signed in through the composed device flow, exported from
# Settings › Profiles with Identity ticked, read back.
bpr_add_executable(test_profile_settings_export_public_path profile_settings_export_public_path_tests.cpp)
target_link_libraries(test_profile_settings_export_public_path PRIVATE BetterPullReview::Composition)
target_compile_definitions(test_profile_settings_export_public_path PRIVATE BPR_BUILD_TESTING=1)
bpr_enable_hardening(test_profile_settings_export_public_path)
bpr_enable_warnings(test_profile_settings_export_public_path)
if(APPLE OR WIN32 OR CMAKE_SYSTEM_NAME STREQUAL "Linux")
    bpr_add_network_isolated_test(NAME application_profile_settings_export_public_path WINDOWS_UNCONTAINED COMMAND test_profile_settings_export_public_path)
    set_tests_properties(application_profile_settings_export_public_path PROPERTIES ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 120 PASS_REGULAR_EXPRESSION "profile-settings-export-public-path-tests:pass")
endif()

# [[BPR-1329]]. An inline draft published from its Comments-drawer card over a
# GitHub CLI session, through the per-publication confirmation answered Yes:
# the drawer says it is publishing, then shows the posted thread, or says why
# not and offers Retry. Registered wherever the GitHub CLI way in is composed,
# as the row above is ([[BPR-1791]]).
bpr_add_executable(test_inline_publish_cli_consent inline_publish_cli_consent_tests.cpp)
target_link_libraries(test_inline_publish_cli_consent PRIVATE BetterPullReview::Composition)
target_compile_definitions(test_inline_publish_cli_consent PRIVATE BPR_BUILD_TESTING=1)
bpr_enable_hardening(test_inline_publish_cli_consent)
bpr_enable_warnings(test_inline_publish_cli_consent)
if(APPLE OR WIN32 OR CMAKE_SYSTEM_NAME STREQUAL "Linux")
    bpr_add_network_isolated_test(NAME application_inline_publish_cli_consent WINDOWS_UNCONTAINED COMMAND test_inline_publish_cli_consent)
    set_tests_properties(application_inline_publish_cli_consent PROPERTIES ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 180 PASS_REGULAR_EXPRESSION "inline-publish-cli-consent-tests:pass")
endif()

# [[BPR-1093]]. A labelled comment's publication through the real composition and
# a native session: a lost answer, a relabel refused while the outcome is unknown,
# and a retry that reconciles the one stored comment; and a relabel that keeps
# Publish unavailable until its owner accepts it, then publishes exactly that body.
# [[BPR-1477]]: the retry survives a Refresh pressed while the outcome is unknown.
bpr_add_executable(test_label_publication_recovery label_publication_recovery_tests.cpp)
target_link_libraries(test_label_publication_recovery PRIVATE BetterPullReview::Composition BetterPullReview::AdapterSQLite)
target_compile_definitions(test_label_publication_recovery PRIVATE BPR_BUILD_TESTING=1)
bpr_enable_hardening(test_label_publication_recovery)
bpr_enable_warnings(test_label_publication_recovery)
bpr_add_network_isolated_test(NAME application_label_publication_recovery
    WINDOWS_UNCONTAINED
    COMMAND test_label_publication_recovery)
set_tests_properties(application_label_publication_recovery PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 180
    PASS_REGULAR_EXPRESSION "label-publication-recovery-tests:pass")

# The same native sink and canary course now run on Windows; no platform privacy waiver.
bpr_add_executable(test_application_logging application_logging_tests.cpp)
target_link_libraries(test_application_logging PRIVATE BetterPullReview::Composition)
target_compile_definitions(test_application_logging PRIVATE BPR_BUILD_TESTING=1)
bpr_enable_hardening(test_application_logging)
bpr_enable_warnings(test_application_logging)
bpr_add_network_isolated_test(NAME application_logging WINDOWS_UNCONTAINED COMMAND test_application_logging)
bpr_add_network_isolated_test(NAME application_logging_cancel_startup WINDOWS_UNCONTAINED COMMAND test_application_logging --cancel-startup)
set_tests_properties(application_logging application_logging_cancel_startup PROPERTIES ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 30)
foreach(scenario full unavailable capability-failure)
    bpr_add_network_isolated_test(NAME application_logging_${scenario} WINDOWS_UNCONTAINED COMMAND test_application_logging --${scenario}-log)
    set_tests_properties(application_logging_${scenario} PROPERTIES ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 30)
endforeach()

# Real normal controls, typed fake server, real SQLite; no live effects.
bpr_add_executable(test_review_tour_composition_public_path review_tour_composition_public_path.cpp)
target_link_libraries(test_review_tour_composition_public_path PRIVATE BetterPullReview::Composition)
target_compile_definitions(test_review_tour_composition_public_path PRIVATE BPR_BUILD_TESTING=1)
bpr_enable_hardening(test_review_tour_composition_public_path)
bpr_enable_warnings(test_review_tour_composition_public_path)
# [[BPR-1894]]. With agent integrations the course finishes the agent setup
# on the scoped writing stub, put on a search PATH of its own as `claude`.
set(bpr_review_tour_composition_environment "${bpr_public_path_fixture_environment}")
if(BPR_BUILD_AGENT_INTEGRATIONS)
    list(APPEND bpr_review_tour_composition_environment "BPR_TOUR_COURSE_CLAUDE=$<TARGET_FILE:test_scoped_writing_agent>")
endif()
bpr_add_network_isolated_test(NAME application_review_tour_composition_public_path
    WINDOWS_UNCONTAINED
    COMMAND test_review_tour_composition_public_path "${CMAKE_CURRENT_BINARY_DIR}/review-tour-composition.png")
set_tests_properties(application_review_tour_composition_public_path PROPERTIES
    ENVIRONMENT "${bpr_review_tour_composition_environment}"
    TIMEOUT 90 PASS_REGULAR_EXPRESSION "review-tour-composition:pass")
# [[BPR-2051]]. Enhance on a draft comment and a note, on the scoped writing stub.
if(BPR_BUILD_AGENT_INTEGRATIONS)
    bpr_add_network_isolated_test(NAME application_enhance_comment_note_public_path
        WINDOWS_UNCONTAINED
        COMMAND test_review_tour_composition_public_path --enhance "$<TARGET_FILE:test_scoped_writing_agent>")
    set_tests_properties(application_enhance_comment_note_public_path PROPERTIES
        ENVIRONMENT "${bpr_public_path_fixture_environment}"
        TIMEOUT 120 PASS_REGULAR_EXPRESSION "review-tour-enhance:pass")
endif()
foreach(scale IN ITEMS 125 200)
    if(scale EQUAL 125)
        set(tour_scale_factor "1.25")
    else()
        set(tour_scale_factor "2")
    endif()
    bpr_add_network_isolated_test(NAME application_review_tour_composition_scale_${scale}
        WINDOWS_UNCONTAINED
        COMMAND test_review_tour_composition_public_path "${CMAKE_CURRENT_BINARY_DIR}/review-tour-${scale}.png")
    set_tests_properties(application_review_tour_composition_scale_${scale} PROPERTIES
        ENVIRONMENT "${bpr_review_tour_composition_environment};QT_SCALE_FACTOR=${tour_scale_factor}"
        TIMEOUT 90 PASS_REGULAR_EXPRESSION "review-tour-composition:pass")
endforeach()

bpr_add_executable(test_better_pull_review_review_submission_composition_public_path review_submission_composition_public_path.cpp)
target_link_libraries(test_better_pull_review_review_submission_composition_public_path PRIVATE BetterPullReview::Composition BetterPullReview::SQLite3)
target_compile_definitions(test_better_pull_review_review_submission_composition_public_path PRIVATE BPR_BUILD_TESTING=1)
bpr_enable_hardening(test_better_pull_review_review_submission_composition_public_path)
bpr_enable_warnings(test_better_pull_review_review_submission_composition_public_path)
bpr_add_network_isolated_test(NAME application_review_submission_composition_public_path
    WINDOWS_UNCONTAINED
    COMMAND test_better_pull_review_review_submission_composition_public_path "${CMAKE_CURRENT_BINARY_DIR}/review-submission-composition.png")
# [[BPR-1932]]. Native Windows Debug functional courses passed in 87–100 s,
# exceeding the former 90 s cutoff. Preserve every assertion and Release's
# bound; this is a watchdog, not Debug timing or performance acceptance.
set_tests_properties(application_review_submission_composition_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}"
    TIMEOUT "$<IF:$<CONFIG:Debug>,600,90>" PASS_REGULAR_EXPRESSION "review-submission-composition:pass")
foreach(scale IN ITEMS 125 200)
    if(scale EQUAL 125)
        set(scale_factor "1.25")
    else()
        set(scale_factor "2")
    endif()
    bpr_add_network_isolated_test(NAME application_review_submission_composition_scale_${scale}
        WINDOWS_UNCONTAINED
        COMMAND test_better_pull_review_review_submission_composition_public_path "${CMAKE_CURRENT_BINARY_DIR}/review-submission-composition-${scale}.png")
    set_tests_properties(application_review_submission_composition_scale_${scale} PROPERTIES
        ENVIRONMENT "${bpr_public_path_fixture_environment};QT_SCALE_FACTOR=${scale_factor}"
        TIMEOUT "$<IF:$<CONFIG:Debug>,600,90>" PASS_REGULAR_EXPRESSION "review-submission-composition:pass")
endforeach()

bpr_add_executable(
    test_setup_destination_public_path
    setup_destination_public_path_tests.cpp
)
target_link_libraries(test_setup_destination_public_path PRIVATE BetterPullReview::Composition)
target_compile_definitions(test_setup_destination_public_path PRIVATE BPR_BUILD_TESTING=1)
target_compile_features(test_setup_destination_public_path PRIVATE cxx_std_23)
bpr_enable_hardening(test_setup_destination_public_path)
bpr_enable_warnings(test_setup_destination_public_path)
bpr_add_network_isolated_test(
    NAME application_setup_destination_public_path
    WINDOWS_UNCONTAINED
    COMMAND test_setup_destination_public_path
)
set_tests_properties(
    application_setup_destination_public_path
    PROPERTIES
        ENVIRONMENT "${bpr_public_path_fixture_environment}"
        # [[BPR-2527]]. Windows Debug (build 151) reached 60 s, solo included,
        # before its semantic checks finished. Under the standing Debug timing
        # policy a bounded Debug-only watchdog lets them finish; every other
        # configuration keeps 60 s.
        TIMEOUT "$<IF:$<CONFIG:Debug>,600,60>"
        PASS_REGULAR_EXPRESSION "setup-destination-public-path:pass"
)
if(APPLE)
    # [[BPR-1200]]. A refused first read, signed out and signed in, stays on
    # Home and says why in a card; the readable pull request is its control.
    bpr_add_network_isolated_test(
        NAME application_refused_first_read_public_path
        COMMAND test_setup_destination_public_path --refused-first-read
    )
    set_tests_properties(application_refused_first_read_public_path PROPERTIES
        ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 60
        PASS_REGULAR_EXPRESSION "refused-first-read-public-path:pass")
endif()
bpr_add_network_isolated_test(
    NAME application_selected_file_safety_public_path
    WINDOWS_UNCONTAINED
    COMMAND test_setup_destination_public_path --selected-file-safety
)
set_tests_properties(application_selected_file_safety_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 60
    PASS_REGULAR_EXPRESSION "selected-file-safety-public-path:pass")
# [[BPR-1213]]. The constructed nested-folders pull request on Overview: flat
# folder rows, and a click or Left/Right hiding only that folder's own files.
bpr_add_network_isolated_test(
    NAME application_nested_overview_folders_public_path
    WINDOWS_UNCONTAINED
    COMMAND test_setup_destination_public_path --nested-overview-folders
)
set_tests_properties(application_nested_overview_folders_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 60
    PASS_REGULAR_EXPRESSION "nested-overview-folders-public-path:pass")
# [[BPR-1089]]. The Conventional Comments pull request on Overview: the composed
# label counts, Settings' chips, the exact drill-down into Discuss by pointer and
# keyboard, and the list following a resolve on the fixture server.
bpr_add_network_isolated_test(
    NAME application_overview_feedback_public_path
    WINDOWS_UNCONTAINED
    COMMAND test_setup_destination_public_path --overview-feedback
)
set_tests_properties(application_overview_feedback_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 90
    PASS_REGULAR_EXPRESSION "overview-feedback-public-path:pass")
# RFC-BPR-0084. markdown-images-v1's images resolved, fetched, decoded and
# drawn in the description and in comments through the real composition.
bpr_add_network_isolated_test(
    NAME application_markdown_images_public_path
    WINDOWS_UNCONTAINED
    COMMAND test_setup_destination_public_path --markdown-images
)
set_tests_properties(application_markdown_images_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 90
    PASS_REGULAR_EXPRESSION "markdown-images-public-path:pass")
# [[BPR-1089]]. overview-labels-v1, the pull request the owner's Overview look
# opens: its counts in Open and All, Settings' chips in order, the ? count, and
# the Label key, a Comments menu and Discuss's caption in the page's theme.
bpr_add_network_isolated_test(
    NAME application_overview_labels_public_path
    WINDOWS_UNCONTAINED
    COMMAND test_setup_destination_public_path --overview-labels
)
set_tests_properties(application_overview_labels_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 90
    PASS_REGULAR_EXPRESSION "overview-labels-public-path:pass")
# [[BPR-1589]]. status-attention-v1: the Status drawer's role, attention and
# Go to them through the composed application.
bpr_add_network_isolated_test(
    NAME application_status_attention_public_path
    WINDOWS_UNCONTAINED
    COMMAND test_setup_destination_public_path --status-attention
)
set_tests_properties(application_status_attention_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 90
    PASS_REGULAR_EXPRESSION "status-attention-public-path:pass")
# [[BPR-1337]]. Discuss's top section on overview-labels-v1 at 1440x900: the
# whole pull request, one file, a filter and a drill-down, in light and dark.
bpr_add_network_isolated_test(
    NAME application_discuss_top_public_path
    WINDOWS_UNCONTAINED
    COMMAND test_setup_destination_public_path --discuss-top
)
# [[BPR-NNNB]]. Windows Debug (builds 183 to 192) reached 90 s, solo included;
# unbounded, every look finished and the course passed in 94 s, most of it
# applying themes. Under the standing Debug timing policy a bounded Debug-only
# watchdog lets it finish; every other configuration keeps 90 s.
set_tests_properties(application_discuss_top_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT "$<IF:$<CONFIG:Debug>,600,90>"
    PASS_REGULAR_EXPRESSION "discuss-top-public-path:pass")
# [[BPR-1355]]. overview-labels-v1 in Overview, Review, Discuss, Threads and
# Settings: no widget, action, item model or accessibility-tree string calls a
# review thread a conversation ([[BPR-1341]] named them threads).
bpr_add_network_isolated_test(
    NAME application_thread_words_public_path
    WINDOWS_UNCONTAINED
    COMMAND test_setup_destination_public_path --thread-words
)
set_tests_properties(application_thread_words_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 90
    PASS_REGULAR_EXPRESSION "thread-words-public-path:pass")

bpr_add_executable(test_attended_recent_replay attended_recent_replay_tests.cpp)
target_link_libraries(test_attended_recent_replay PRIVATE BetterPullReview::Composition BetterPullReview::AdapterGitHub)
target_include_directories(test_attended_recent_replay PRIVATE "${PROJECT_SOURCE_DIR}/src/adapters/github/src")
target_compile_definitions(test_attended_recent_replay PRIVATE BPR_BUILD_TESTING=1)
target_compile_features(test_attended_recent_replay PRIVATE cxx_std_23)
bpr_enable_hardening(test_attended_recent_replay)
bpr_enable_warnings(test_attended_recent_replay)
bpr_add_network_isolated_test(NAME application_attended_recent_replay WINDOWS_UNCONTAINED COMMAND test_attended_recent_replay)
set_tests_properties(application_attended_recent_replay PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 120
    PASS_REGULAR_EXPRESSION "ATTENDED_RECENT_REPLAY_OK")

bpr_add_executable(test_profile_startup_public_path profile_startup_public_path_tests.cpp)
target_link_libraries(test_profile_startup_public_path PRIVATE BetterPullReview::Composition BetterPullReview::AdapterSQLite)
target_compile_definitions(test_profile_startup_public_path PRIVATE BPR_BUILD_TESTING=1)
target_compile_features(test_profile_startup_public_path PRIVATE cxx_std_23)
bpr_enable_hardening(test_profile_startup_public_path)
bpr_enable_warnings(test_profile_startup_public_path)
bpr_add_network_isolated_test(NAME application_profile_startup_public_path WINDOWS_UNCONTAINED COMMAND test_profile_startup_public_path)
set_tests_properties(application_profile_startup_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 90
    PASS_REGULAR_EXPRESSION "profile-startup-public-path:pass")

bpr_add_executable(test_profile_management_public_path profile_management_public_path_tests.cpp)
target_link_libraries(test_profile_management_public_path PRIVATE BetterPullReview::Composition BetterPullReview::AdapterSQLite)
target_compile_definitions(test_profile_management_public_path PRIVATE BPR_BUILD_TESTING=1)
target_compile_features(test_profile_management_public_path PRIVATE cxx_std_23)
bpr_enable_hardening(test_profile_management_public_path)
bpr_enable_warnings(test_profile_management_public_path)
# [[BPR-1050]]. The course's `shared-parent` section asserts [[BPR-0817]]'s
# refusal of a group-writable parent, so the refusal line is its subject there.
# The section is compiled out on Windows, where the row keeps the refusal entry
# for its main root.
set(bpr_profile_management_refusal "")
if(NOT WIN32)
    set(bpr_profile_management_refusal EXPECTS_WORKSPACE_RECOVERY_REFUSAL)
endif()
bpr_add_network_isolated_test(NAME application_profile_management_public_path WINDOWS_UNCONTAINED ${bpr_profile_management_refusal} COMMAND test_profile_management_public_path)
# [[BPR-0777]]. The course now drives both empty-desktop policies and three
# reopening gestures, so it starts several more profile runtimes than it did at 90 s.
set_tests_properties(application_profile_management_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 300
    PASS_REGULAR_EXPRESSION "profile-management-public-path:pass")

if(WIN32)
    # [[BPR-0806]]. The tests-disabled Windows image could not start its profile
    # desktop. This holds the Qt-boundary path conversion, the strict storage root
    # validator and the private-object admission of an existing store file on the
    # target itself.
    bpr_add_executable(test_windows_profile_storage_startup_contract windows_profile_storage_startup_contract_tests.cpp)
    target_link_libraries(test_windows_profile_storage_startup_contract PRIVATE BetterPullReview::Composition BetterPullReview::AdapterSQLite advapi32)
    target_compile_features(test_windows_profile_storage_startup_contract PRIVATE cxx_std_23)
    bpr_enable_hardening(test_windows_profile_storage_startup_contract)
    bpr_enable_warnings(test_windows_profile_storage_startup_contract)
    bpr_add_network_isolated_test(NAME application_windows_profile_storage_startup_contract WINDOWS_UNCONTAINED COMMAND test_windows_profile_storage_startup_contract)
    set_tests_properties(application_windows_profile_storage_startup_contract PROPERTIES
        TIMEOUT 60
        PASS_REGULAR_EXPRESSION "windows-profile-storage-startup-contract:pass")
    set_property(TEST application_windows_profile_storage_startup_contract APPEND PROPERTY LABELS "BPR-0806;target-native-windows")

    # [[BPR-0653]]. The strip as the Windows title row, on the real windows
    # platform: the host's hit test, the removed title bar, maximise and restore
    # by double-click and by the caption buttons, minimise and close. The
    # offscreen window courses cannot see a frame or a non-client message.
    bpr_add_executable(test_better_pull_review_windows_title_row_host_tests windows_title_row_host_tests.cpp)
    target_link_libraries(test_better_pull_review_windows_title_row_host_tests PRIVATE BetterPullReview::Composition)
    target_compile_features(test_better_pull_review_windows_title_row_host_tests PRIVATE cxx_std_23)
    bpr_enable_hardening(test_better_pull_review_windows_title_row_host_tests)
    bpr_enable_warnings(test_better_pull_review_windows_title_row_host_tests)
    bpr_add_network_isolated_test(NAME application_windows_title_row COMMAND test_better_pull_review_windows_title_row_host_tests)
    set_tests_properties(application_windows_title_row PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=windows"
        TIMEOUT 60
        PASS_REGULAR_EXPRESSION "windows-title-row-host-tests:pass")
    set_property(TEST application_windows_title_row APPEND PROPERTY LABELS "BPR-0653;target-native-windows")

    # [[BPR-0974]]. The tests-disabled image keeps its Qt resources in a bundle
    # beside it and has no tests of its own. This holds the same bundle, built by
    # the same rule here, and the image's own registration code, compiled as the
    # image compiles it: the compiled digest, every refusal, the bundle beside the
    # executable and every resource the application reads from it. It links Qt
    # Core and nothing that embeds a resource.
    get_target_property(bpr_resource_bundle better_pull_review_resource_bundle BPR_BUNDLE_FILE)
    get_target_property(bpr_resource_bundle_header better_pull_review_resource_bundle BPR_BUNDLE_HEADER_DIRECTORY)
    get_property(bpr_syntax_collection GLOBAL PROPERTY BPR_KSYNTAXHIGHLIGHTING_SYNTAX_COLLECTION)
    get_property(bpr_syntax_index GLOBAL PROPERTY BPR_KSYNTAXHIGHLIGHTING_SYNTAX_INDEX)
    get_target_property(bpr_code_font_directory BetterPullReview::CodeFont BPR_CODE_FONT_DIRECTORY)
    bpr_add_executable(
        test_better_pull_review_installed_resources_contract
        installed_resources_contract_tests.cpp
        "${PROJECT_SOURCE_DIR}/src/app/src/installed_resources.cpp"
    )
    target_link_libraries(test_better_pull_review_installed_resources_contract PRIVATE Qt6::Core)
    target_include_directories(test_better_pull_review_installed_resources_contract PRIVATE "${bpr_resource_bundle_header}")
    target_compile_definitions(
        test_better_pull_review_installed_resources_contract
        PRIVATE
            BPR_EXTERNAL_QT_RESOURCES=1
            "BPR_TEST_RESOURCE_BUNDLE=\"${bpr_resource_bundle}\""
            "BPR_TEST_IMAGE_BUNDLE=\"$<TARGET_FILE_DIR:test_better_pull_review_installed_resources_contract>/${BPR_QT_RESOURCE_BUNDLE_NAME}\""
            # The source root only: the Dif boundary verifier admits no graph
            # reference to the Dif asset tree but the accepted products
            # themselves, so the test names that directory in its source.
            "BPR_TEST_SOURCE_ROOT=\"${PROJECT_SOURCE_DIR}\""
            "BPR_TEST_SYNTAX_COLLECTION=\"${bpr_syntax_collection}\""
            "BPR_TEST_SYNTAX_INDEX=\"${bpr_syntax_index}\""
            "BPR_TEST_CODE_FONT_DIRECTORY=\"${bpr_code_font_directory}\""
    )
    target_compile_features(test_better_pull_review_installed_resources_contract PRIVATE cxx_std_23)
    bpr_enable_hardening(test_better_pull_review_installed_resources_contract)
    bpr_enable_warnings(test_better_pull_review_installed_resources_contract)
    add_dependencies(test_better_pull_review_installed_resources_contract better_pull_review_resource_bundle)
    add_custom_command(TARGET test_better_pull_review_installed_resources_contract POST_BUILD
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different
            "${bpr_resource_bundle}"
            "$<TARGET_FILE_DIR:test_better_pull_review_installed_resources_contract>/${BPR_QT_RESOURCE_BUNDLE_NAME}"
        VERBATIM)
    bpr_add_network_isolated_test(NAME application_installed_resources_contract COMMAND test_better_pull_review_installed_resources_contract)
    set_tests_properties(application_installed_resources_contract PROPERTIES
        TIMEOUT 60
        PASS_REGULAR_EXPRESSION "installed-resources-contract:pass")
    set_property(TEST application_installed_resources_contract APPEND PROPERTY LABELS "BPR-0974;target-native-windows")
endif()

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    # [[BPR-1024]]. Which X11 events the activation host keeps from Qt, and that
    # it does nothing off the xcb platform. The window manager's refusal and
    # where keys then go are the native WSLg course's.
    bpr_add_executable(test_better_pull_review_xcb_activation_host_tests xcb_activation_host_tests.cpp)
    target_link_libraries(test_better_pull_review_xcb_activation_host_tests PRIVATE BetterPullReview::Composition PkgConfig::BPR_XCB)
    target_compile_features(test_better_pull_review_xcb_activation_host_tests PRIVATE cxx_std_23)
    bpr_enable_hardening(test_better_pull_review_xcb_activation_host_tests)
    bpr_enable_warnings(test_better_pull_review_xcb_activation_host_tests)
    bpr_add_network_isolated_test(NAME application_xcb_activation_host COMMAND test_better_pull_review_xcb_activation_host_tests)
    set_tests_properties(application_xcb_activation_host PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
        TIMEOUT 30
        PASS_REGULAR_EXPRESSION "xcb-activation-host-tests:pass")
    set_property(TEST application_xcb_activation_host APPEND PROPERTY LABELS "BPR-1024")
endif()

if(APPLE)
    # RFC-BPR-0033 B1 and B2, the native half. The owner's attended review of the
    # shipped build found the macOS menu bar emptied by closing the last window,
    # which the offscreen course above cannot see. This course runs the same
    # desktop composition on the cocoa platform and reads `[NSApp mainMenu]`
    # through AppKit at every event-loop turn of the close, then reopens through
    # the Dock's reopen message, native activation, Command-N and the Profiles
    # menu. It needs the owner's Aqua session; there is no offscreen substitute.
    enable_language(OBJCXX)
    bpr_add_executable(test_profile_empty_desktop_native_menu_bar
        profile_empty_desktop_native_menu_bar_tests.cpp
        native_main_menu_probe_mac.mm)
    set_source_files_properties(native_main_menu_probe_mac.mm PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
    find_library(BPR_TEST_APPKIT_FRAMEWORK AppKit REQUIRED)
    # QtGui's private QPA headers for the focus-window delivery the cocoa plugin
    # itself uses, taken only when the session refuses to activate the process.
    target_link_libraries(test_profile_empty_desktop_native_menu_bar PRIVATE
        BetterPullReview::Composition "${BPR_TEST_APPKIT_FRAMEWORK}" objc)
    file(GLOB bpr_qtgui_private_headers LIST_DIRECTORIES true
        "${Qt6Gui_DIR}/../../QtGui.framework/Headers/[0-9]*.[0-9]*.[0-9]*")
    list(LENGTH bpr_qtgui_private_headers bpr_qtgui_private_header_count)
    if(NOT bpr_qtgui_private_header_count EQUAL 1)
        message(FATAL_ERROR "Expected one versioned QtGui private header directory, found: ${bpr_qtgui_private_headers}")
    endif()
    target_include_directories(test_profile_empty_desktop_native_menu_bar SYSTEM PRIVATE
        "${bpr_qtgui_private_headers}" "${bpr_qtgui_private_headers}/QtGui")
    target_compile_definitions(test_profile_empty_desktop_native_menu_bar PRIVATE BPR_BUILD_TESTING=1)
    target_compile_features(test_profile_empty_desktop_native_menu_bar PRIVATE cxx_std_23)
    bpr_enable_hardening(test_profile_empty_desktop_native_menu_bar)
    bpr_enable_warnings(test_profile_empty_desktop_native_menu_bar)
    bpr_add_network_isolated_test(NAME application_profile_empty_desktop_native_menu_bar COMMAND test_profile_empty_desktop_native_menu_bar)
    set_tests_properties(application_profile_empty_desktop_native_menu_bar PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=cocoa" RUN_SERIAL TRUE TIMEOUT 300
        PASS_REGULAR_EXPRESSION "profile-empty-desktop-native-menu-bar:pass")
endif()

if(APPLE)
    # [[BPR-1295]]. Hide Drawers' Command-B on the native menu bar: an editable
    # note keeps the key, a list gives it to the command. AppKit's View menu
    # carries the key equivalent, which the offscreen window course cannot see.
    # It needs the owner's Aqua session, as the course above does.
    bpr_add_executable(test_hide_drawers_native_menu_key
        hide_drawers_native_menu_key_tests.cpp
        native_main_menu_probe_mac.mm)
    target_link_libraries(test_hide_drawers_native_menu_key PRIVATE
        BetterPullReview::Composition "${BPR_TEST_APPKIT_FRAMEWORK}" objc)
    target_include_directories(test_hide_drawers_native_menu_key SYSTEM PRIVATE
        "${bpr_qtgui_private_headers}" "${bpr_qtgui_private_headers}/QtGui")
    target_compile_features(test_hide_drawers_native_menu_key PRIVATE cxx_std_23)
    bpr_enable_hardening(test_hide_drawers_native_menu_key)
    bpr_enable_warnings(test_hide_drawers_native_menu_key)
    bpr_add_network_isolated_test(NAME qt_hide_drawers_native_menu_key COMMAND test_hide_drawers_native_menu_key)
    set_tests_properties(qt_hide_drawers_native_menu_key PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=cocoa" RUN_SERIAL TRUE TIMEOUT 120
        PASS_REGULAR_EXPRESSION "hide-drawers-native-menu:pass")
endif()

# [[BPR-0891]]'s sweep. The in-place updater is macOS only. Its installation
# transaction and helper are compiled only there, and elsewhere
# `release_update_staging.cpp` answers `unsupported_platform` and stages
# nothing (`src/adapters/update`). Windows and Linux keep manual distribution
# (`docs/architecture/release-readiness.md`), so this is not a waiver: the
# other platforms have nothing of this to run.
if(APPLE)
    bpr_add_executable(test_release_update_transaction release_update_transaction_tests.cpp)
    target_link_libraries(test_release_update_transaction PRIVATE BetterPullReview::AdapterUpdate Qt6::Core)
    bpr_enable_hardening(test_release_update_transaction)
    bpr_enable_warnings(test_release_update_transaction)
    bpr_add_network_isolated_test(NAME release_update_transaction COMMAND test_release_update_transaction)
    set_tests_properties(release_update_transaction PROPERTIES TIMEOUT 120)
    bpr_add_executable(test_release_update_staging release_update_staging_tests.cpp)
    target_link_libraries(test_release_update_staging PRIVATE BetterPullReview::AdapterUpdate Qt6::Core)
    bpr_enable_hardening(test_release_update_staging)
    bpr_enable_warnings(test_release_update_staging)
    bpr_add_network_isolated_test(NAME release_update_native_staging
        COMMAND Python3::Interpreter "${PROJECT_SOURCE_DIR}/tests/scripts/verify_release_update_staging.py"
        --executable "$<TARGET_FILE:test_release_update_staging>")
    set_tests_properties(release_update_native_staging PROPERTIES TIMEOUT 90)
endif()

bpr_add_executable(test_release_update_public_path release_update_public_path_tests.cpp)
bpr_add_executable(test_release_maintenance_public_path release_maintenance_public_path_tests.cpp)
target_link_libraries(test_release_maintenance_public_path PRIVATE BetterPullReview::Composition)
target_compile_definitions(test_release_maintenance_public_path PRIVATE BPR_BUILD_TESTING=1)
target_compile_features(test_release_maintenance_public_path PRIVATE cxx_std_23)
bpr_enable_hardening(test_release_maintenance_public_path)
bpr_enable_warnings(test_release_maintenance_public_path)
bpr_add_network_isolated_test(NAME application_release_maintenance_public_path WINDOWS_UNCONTAINED
    COMMAND test_release_maintenance_public_path)
set_tests_properties(application_release_maintenance_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment};BPR_MAINTENANCE_PUBLIC_RENDER=${CMAKE_CURRENT_BINARY_DIR}/maintenance-public.png"
    RUN_SERIAL TRUE TIMEOUT 90 PASS_REGULAR_EXPRESSION "release-maintenance-public-path:pass")
# [[BPR-1602]]. Troubleshooting on the real profile desktop: each reset closes,
# removes exactly its stores and reopens; a damaged catalog recovers.
bpr_add_executable(test_profile_data_reset_public_path profile_data_reset_public_path_tests.cpp)
target_link_libraries(test_profile_data_reset_public_path PRIVATE BetterPullReview::Composition)
target_compile_definitions(test_profile_data_reset_public_path PRIVATE BPR_BUILD_TESTING=1)
target_compile_features(test_profile_data_reset_public_path PRIVATE cxx_std_23)
bpr_enable_hardening(test_profile_data_reset_public_path)
bpr_enable_warnings(test_profile_data_reset_public_path)
bpr_add_network_isolated_test(NAME application_profile_data_reset_public_path WINDOWS_UNCONTAINED
    COMMAND test_profile_data_reset_public_path)
set_tests_properties(application_profile_data_reset_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}"
    RUN_SERIAL TRUE TIMEOUT 240 PASS_REGULAR_EXPRESSION "profile-data-reset-public-path:pass")
# [[BPR-1602]]. A profile that cannot open, through the shipped entry point:
# the recovery dialog answered without a person, Quit, Clear caches and try
# again, --reset-profile-data, and a healthy profile offered nothing.
bpr_add_network_isolated_test(NAME application_profile_recovery_public_path WINDOWS_UNCONTAINED
    COMMAND Python3::Interpreter -I -S "${CMAKE_CURRENT_SOURCE_DIR}/profile_recovery_course.py"
        $<TARGET_FILE:app_better_pull_review> "${PROJECT_SOURCE_DIR}")
set_tests_properties(application_profile_recovery_public_path PROPERTIES
    RUN_SERIAL TRUE TIMEOUT 300 PASS_REGULAR_EXPRESSION "PROFILE_RECOVERY_COURSE_OK")
# [[BPR-2043]], [[BPR-2044]]. A start the update lifetime refuses says why and
# offers no profile reset; a sealed control folder starts read-only. A clone of
# the bundle named BetterPullReview.app, run outside the automated-test boundary.
if(APPLE)
    bpr_add_network_isolated_test(NAME application_update_lifetime_refusal_public_path
        COMMAND Python3::Interpreter -I -S "${CMAKE_CURRENT_SOURCE_DIR}/update_lifetime_refusal_course.py"
            $<TARGET_FILE:app_better_pull_review>)
    set_tests_properties(application_update_lifetime_refusal_public_path PROPERTIES
        RUN_SERIAL TRUE TIMEOUT 600 PASS_REGULAR_EXPRESSION "UPDATE_LIFETIME_REFUSAL_COURSE_OK")
endif()
bpr_add_executable(test_release_update_recovery release_update_recovery_tests.cpp)
target_link_libraries(test_release_update_recovery PRIVATE BetterPullReview::AdapterSQLite BetterPullReview::SQLite3 Qt6::Core)
bpr_enable_hardening(test_release_update_recovery)
bpr_enable_warnings(test_release_update_recovery)
# [[BPR-1031]]. Uncontained on Windows: its first step narrows a QTemporaryDir
# the container cannot open for WRITE_DAC (dos-volume-name, as BPR-0833).
bpr_add_network_isolated_test(NAME release_update_recovery WINDOWS_UNCONTAINED COMMAND test_release_update_recovery)
target_link_libraries(test_release_update_public_path PRIVATE BetterPullReview::Composition)
target_compile_definitions(test_release_update_public_path PRIVATE BPR_BUILD_TESTING=1)
target_compile_features(test_release_update_public_path PRIVATE cxx_std_23)
bpr_enable_hardening(test_release_update_public_path)
bpr_enable_warnings(test_release_update_public_path)
bpr_add_network_isolated_test(NAME application_release_update_public_path WINDOWS_UNCONTAINED COMMAND test_release_update_public_path)
set_tests_properties(application_release_update_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 90
    PASS_REGULAR_EXPRESSION "release-update-public-path:pass")
# [[BPR-1671]]. The updater panel's states through the real updater
# composition with fixture release access; `--attended` leaves the update
# window and Settings open beside look controls for the owner's look.
bpr_add_executable(test_release_update_look release_update_look.cpp)
target_link_libraries(test_release_update_look PRIVATE BetterPullReview::Composition)
target_compile_definitions(test_release_update_look PRIVATE BPR_BUILD_TESTING=1)
target_compile_features(test_release_update_look PRIVATE cxx_std_23)
bpr_enable_hardening(test_release_update_look)
bpr_enable_warnings(test_release_update_look)
bpr_add_network_isolated_test(NAME application_release_update_look COMMAND test_release_update_look)
set_tests_properties(application_release_update_look PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 90
    PASS_REGULAR_EXPRESSION "release-update-look:pass")

bpr_add_executable(test_profile_multi_window_public_path profile_multi_window_public_path_tests.cpp)
target_link_libraries(test_profile_multi_window_public_path PRIVATE BetterPullReview::Composition BetterPullReview::SQLite3 BetterPullReview::AdapterSQLite)
target_compile_definitions(test_profile_multi_window_public_path PRIVATE BPR_BUILD_TESTING=1)
target_compile_features(test_profile_multi_window_public_path PRIVATE cxx_std_23)
bpr_enable_hardening(test_profile_multi_window_public_path)
bpr_enable_warnings(test_profile_multi_window_public_path)
bpr_add_network_isolated_test(NAME application_profile_multi_window_public_path WINDOWS_UNCONTAINED COMMAND test_profile_multi_window_public_path)
set_tests_properties(application_profile_multi_window_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 180
    PASS_REGULAR_EXPRESSION "profile-multi-window-public-path:pass")

# [[BPR-1027]]. A New Window window closed while the first stays open: its
# close is the last reference to its session, so the session's whole
# destructor runs from the OnClosed erase.
bpr_add_executable(test_profile_second_window_close_public_path profile_second_window_close_public_path_tests.cpp)
target_link_libraries(test_profile_second_window_close_public_path PRIVATE BetterPullReview::Composition)
target_compile_definitions(test_profile_second_window_close_public_path PRIVATE BPR_BUILD_TESTING=1)
target_compile_features(test_profile_second_window_close_public_path PRIVATE cxx_std_23)
bpr_enable_hardening(test_profile_second_window_close_public_path)
bpr_enable_warnings(test_profile_second_window_close_public_path)
bpr_add_network_isolated_test(NAME application_profile_second_window_close_public_path WINDOWS_UNCONTAINED COMMAND test_profile_second_window_close_public_path)
set_tests_properties(application_profile_second_window_close_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 180
    PASS_REGULAR_EXPRESSION "profile-second-window-close:pass")

# [[BPR-0990]]. Personal discovery through the composed application: a saved
# repository with thousands of unrelated open pull requests, two windows, and
# only the bounded personal reads.
bpr_add_executable(test_personal_discovery_public_path personal_discovery_public_path_tests.cpp)
target_link_libraries(test_personal_discovery_public_path PRIVATE BetterPullReview::Composition BetterPullReview::SQLite3)
target_compile_definitions(test_personal_discovery_public_path PRIVATE BPR_BUILD_TESTING=1)
target_compile_features(test_personal_discovery_public_path PRIVATE cxx_std_23)
bpr_enable_hardening(test_personal_discovery_public_path)
bpr_enable_warnings(test_personal_discovery_public_path)
bpr_add_network_isolated_test(NAME application_personal_discovery_public_path WINDOWS_UNCONTAINED COMMAND test_personal_discovery_public_path)
set_tests_properties(application_personal_discovery_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 180
    PASS_REGULAR_EXPRESSION "personal-discovery-public-path:pass")

# RFC-BPR-0070: read-only Home waiting composition through discovery and ordinary open.
bpr_add_network_isolated_test(NAME application_home_waiting_public_path WINDOWS_UNCONTAINED COMMAND test_personal_discovery_public_path --home-waiting)
set_tests_properties(application_home_waiting_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 180
    PASS_REGULAR_EXPRESSION "home-waiting-public-path:pass")
# [[BPR-1866]]. My own pull requests: my replies and pushes are not activity
# for me, and opening then closing one leaves it in Waiting for others.
bpr_add_network_isolated_test(NAME application_home_own_activity_public_path WINDOWS_UNCONTAINED COMMAND test_personal_discovery_public_path --home-own-activity)
set_tests_properties(application_home_own_activity_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 180
    PASS_REGULAR_EXPRESSION "home-own-activity-public-path:pass")
if(APPLE OR WIN32 OR CMAKE_SYSTEM_NAME STREQUAL "Linux")
    bpr_add_network_isolated_test(NAME application_home_waiting_cli_public_path WINDOWS_UNCONTAINED COMMAND test_personal_discovery_public_path --home-waiting --gh-cli)
    set_tests_properties(application_home_waiting_cli_public_path PROPERTIES
        ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 180
        PASS_REGULAR_EXPRESSION "home-waiting-public-path:pass")
endif()

# [[BPR-1379]]. The same composed Home restoration and Refresh course under
# a fixture-qualified CLI account lease, with no native sign-in or live API.
# The CLI sign-in path is composed on macOS, Windows and Linux ([[BPR-1791]]).
if(APPLE OR WIN32 OR CMAKE_SYSTEM_NAME STREQUAL "Linux")
    bpr_add_network_isolated_test(NAME application_personal_discovery_cli_public_path WINDOWS_UNCONTAINED COMMAND test_personal_discovery_public_path --gh-cli)
    set_tests_properties(application_personal_discovery_cli_public_path PROPERTIES
        ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 180
        PASS_REGULAR_EXPRESSION "personal-discovery-cli-public-path:pass")
endif()

# [[BPR-1357]]. Opening a review from Home on a slow network: the clicked row
# says it in the same turn, the step and Cancel after the core's wait, a failure
# and Retry on its row, and the Home bar's opening in Home's status band.
bpr_add_executable(test_home_open_feedback_public_path home_open_feedback_public_path_tests.cpp)
target_link_libraries(test_home_open_feedback_public_path PRIVATE BetterPullReview::Composition BetterPullReview::SQLite3)
target_compile_definitions(test_home_open_feedback_public_path PRIVATE BPR_BUILD_TESTING=1)
target_compile_features(test_home_open_feedback_public_path PRIVATE cxx_std_23)
bpr_enable_hardening(test_home_open_feedback_public_path)
bpr_enable_warnings(test_home_open_feedback_public_path)
bpr_add_network_isolated_test(NAME application_home_open_feedback_public_path WINDOWS_UNCONTAINED COMMAND test_home_open_feedback_public_path)
set_tests_properties(application_home_open_feedback_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 240
    PASS_REGULAR_EXPRESSION "home-open-feedback-public-path:pass")
# [[BPR-1875]]. A CLI account, whose discovery reads on lanes of its own: an
# open from Home and a discovery refresh beside it, in either order.
if(APPLE OR WIN32 OR CMAKE_SYSTEM_NAME STREQUAL "Linux")
    bpr_add_network_isolated_test(NAME application_home_open_feedback_cli_public_path WINDOWS_UNCONTAINED COMMAND test_home_open_feedback_public_path --gh-cli)
    set_tests_properties(application_home_open_feedback_cli_public_path PROPERTIES
        ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 240
        PASS_REGULAR_EXPRESSION "home-open-feedback-cli-public-path:pass")
endif()

# [[BPR-0978]]. Two concurrent profiles, two accounts on one fixture server.
bpr_add_executable(test_profile_two_account_isolation_public_path profile_two_account_isolation_public_path_tests.cpp)
target_link_libraries(test_profile_two_account_isolation_public_path PRIVATE BetterPullReview::Composition BetterPullReview::AdapterSQLite BetterPullReview::SQLite3)
target_compile_definitions(test_profile_two_account_isolation_public_path PRIVATE BPR_BUILD_TESTING=1)
target_compile_features(test_profile_two_account_isolation_public_path PRIVATE cxx_std_23)
bpr_enable_hardening(test_profile_two_account_isolation_public_path)
bpr_enable_warnings(test_profile_two_account_isolation_public_path)
bpr_add_network_isolated_test(NAME application_profile_two_account_isolation_public_path WINDOWS_UNCONTAINED COMMAND test_profile_two_account_isolation_public_path)
set_tests_properties(application_profile_two_account_isolation_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 240
    PASS_REGULAR_EXPRESSION "profile-two-account-isolation-public-path:pass")

bpr_add_executable(test_profile_owner_admission_public_path profile_owner_admission_public_path_tests.cpp)
# [[BPR-0979]]. The activation course runs on Windows too, over the named pipe;
# the Windows row is uncontained for the same private-root reason as the
# admission course below.
bpr_add_executable(test_profile_activation_public_path profile_activation_public_path_tests.cpp)
target_link_libraries(test_profile_activation_public_path PRIVATE BetterPullReview::Composition)
target_compile_definitions(test_profile_activation_public_path PRIVATE BPR_BUILD_TESTING=1)
target_compile_features(test_profile_activation_public_path PRIVATE cxx_std_23)
bpr_enable_hardening(test_profile_activation_public_path)
bpr_enable_warnings(test_profile_activation_public_path)
# [[BPR-1234]]. Without `app_bpr` the pair is absent, not two empty arguments,
# which the script refuses.
set(bpr_activation_tour_arguments "")
if(TARGET app_bpr)
    set(bpr_activation_tour_arguments --tour-application $<TARGET_FILE:app_bpr>)
endif()
bpr_add_network_isolated_test(NAME application_profile_activation_public_path WINDOWS_UNCONTAINED
    COMMAND Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/profile_activation_contract.py"
    --application $<TARGET_FILE:test_profile_activation_public_path>
    --desktop-application $<TARGET_FILE:app_better_pull_review>
    ${bpr_activation_tour_arguments})
set_tests_properties(application_profile_activation_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 260)
target_link_libraries(test_profile_owner_admission_public_path PRIVATE BetterPullReview::Composition)
target_compile_definitions(test_profile_owner_admission_public_path PRIVATE BPR_BUILD_TESTING=1)
target_compile_features(test_profile_owner_admission_public_path PRIVATE cxx_std_23)
bpr_enable_hardening(test_profile_owner_admission_public_path)
bpr_enable_warnings(test_profile_owner_admission_public_path)
bpr_add_network_isolated_test(NAME application_profile_owner_admission_public_path WINDOWS_UNCONTAINED
    COMMAND Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/profile_owner_admission_contract.py"
    --application $<TARGET_FILE:test_profile_owner_admission_public_path>)
set_tests_properties(application_profile_owner_admission_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 240)

# [[BPR-1062]]. A real desktop author and the shipped CLI share one live draft.
if(TARGET app_bpr)
    bpr_add_executable(test_profile_tour_handoff_public_path profile_tour_handoff_public_path_tests.cpp)
    target_link_libraries(test_profile_tour_handoff_public_path PRIVATE BetterPullReview::Composition)
    target_compile_definitions(test_profile_tour_handoff_public_path PRIVATE BPR_BUILD_TESTING=1)
    target_compile_features(test_profile_tour_handoff_public_path PRIVATE cxx_std_23)
    bpr_enable_hardening(test_profile_tour_handoff_public_path)
    bpr_enable_warnings(test_profile_tour_handoff_public_path)
    bpr_add_network_isolated_test(NAME application_profile_tour_handoff_public_path WINDOWS_UNCONTAINED
        COMMAND Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/profile_tour_handoff_contract.py"
        --application $<TARGET_FILE:test_profile_tour_handoff_public_path>
        --tour-application $<TARGET_FILE:app_bpr>)
    set_tests_properties(application_profile_tour_handoff_public_path PROPERTIES
        ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 240)
endif()

bpr_add_executable(test_profile_window_restart_public_path profile_window_restart_public_path_tests.cpp)
target_link_libraries(test_profile_window_restart_public_path PRIVATE BetterPullReview::Composition BetterPullReview::SQLite3)
target_compile_definitions(test_profile_window_restart_public_path PRIVATE BPR_BUILD_TESTING=1)
target_compile_features(test_profile_window_restart_public_path PRIVATE cxx_std_23)
bpr_enable_hardening(test_profile_window_restart_public_path)
bpr_enable_warnings(test_profile_window_restart_public_path)
# [[BPR-0876]]. Uncontained on Windows: contained its seeding executable exits
# 3, the contained std::filesystem::canonical abort (dos-volume-name).
bpr_add_network_isolated_test(NAME application_profile_window_restart_public_path WINDOWS_UNCONTAINED
    COMMAND Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/profile_window_restart_contract.py"
    --application $<TARGET_FILE:test_profile_window_restart_public_path>)
set_tests_properties(application_profile_window_restart_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 260)

# BPR-0899: the production port and host drain through real private SQLite storage.
bpr_add_executable(test_profile_window_layout_drain profile_window_layout_drain_tests.cpp)
target_link_libraries(test_profile_window_layout_drain PRIVATE BetterPullReview::Application BetterPullReview::AdapterSQLite)
if(WIN32)
    # [[BPR-1126]]. scratch_root.hpp makes a Windows root with the platform
    # target's owner-private descriptor.
    target_link_libraries(test_profile_window_layout_drain PRIVATE advapi32 BetterPullReview::Platform)
endif()
bpr_enable_hardening(test_profile_window_layout_drain)
bpr_enable_warnings(test_profile_window_layout_drain)
bpr_add_network_isolated_test(NAME application_profile_window_layout_drain WINDOWS_UNCONTAINED
    COMMAND test_profile_window_layout_drain)
set_tests_properties(application_profile_window_layout_drain PROPERTIES
    TIMEOUT 30 PASS_REGULAR_EXPRESSION "profile-window-layout-drain:pass")

bpr_add_executable(test_profile_window_layout_public_path profile_window_layout_public_path_tests.cpp)
target_link_libraries(test_profile_window_layout_public_path PRIVATE BetterPullReview::Composition)
target_compile_definitions(test_profile_window_layout_public_path PRIVATE BPR_BUILD_TESTING=1)
target_compile_features(test_profile_window_layout_public_path PRIVATE cxx_std_23)
bpr_enable_hardening(test_profile_window_layout_public_path)
bpr_enable_warnings(test_profile_window_layout_public_path)
# [[BPR-0876]]. Uncontained on Windows: contained its seeding executable exits
# 3, the contained std::filesystem::canonical abort (dos-volume-name).
bpr_add_network_isolated_test(NAME application_profile_window_layout_public_path WINDOWS_UNCONTAINED
    COMMAND Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/profile_window_layout_contract.py"
    --application $<TARGET_FILE:test_profile_window_layout_public_path>)
set_tests_properties(application_profile_window_layout_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 500)

# [[BPR-1314]]. The real composition with an admitted synthetic long body.
bpr_add_executable(test_overview_summary_public_path overview_summary_public_path_tests.cpp)
target_link_libraries(test_overview_summary_public_path PRIVATE BetterPullReview::Composition)
target_compile_definitions(test_overview_summary_public_path PRIVATE BPR_BUILD_TESTING=1)
target_compile_features(test_overview_summary_public_path PRIVATE cxx_std_23)
bpr_enable_hardening(test_overview_summary_public_path)
bpr_enable_warnings(test_overview_summary_public_path)
set(bpr_overview_summary_timeout 90)
if(WIN32)
    # [[BPR-1404]]. Isolated Windows x64 Debug/Qt 6.11.2 at 004a9c8ef:
    # all assertions and 72 appearance PNGs finish in 93.644 s at 1.25x
    # and 125.770 s at 2x. Round 3 * 125.770 s upward to 420 s for the
    # whole evidence-output course; its semantic waits remain unchanged.
    set(bpr_overview_summary_timeout 420)
endif()
foreach(summary_scale IN ITEMS 1 1.25 2)
    string(REPLACE "." "_" summary_scale_name "${summary_scale}")
    bpr_add_network_isolated_test(NAME application_overview_summary_${summary_scale_name} WINDOWS_UNCONTAINED
        COMMAND test_overview_summary_public_path)
    set_tests_properties(application_overview_summary_${summary_scale_name} PROPERTIES
        ENVIRONMENT "${bpr_public_path_fixture_environment};QT_SCALE_FACTOR=${summary_scale};BPR_OVERVIEW_RENDER_ROOT=${PROJECT_BINARY_DIR}/overview-renders/${summary_scale_name}"
        TIMEOUT ${bpr_overview_summary_timeout} PASS_REGULAR_EXPRESSION "OVERVIEW_SUMMARY_PUBLIC_PATH_OK")
endforeach()

# [[BPR-1328]]. The file and change arrows are a bounded previous and next
# across every file, through the real composition; `--attended` stops on a
# one-change file for the owner's look.
bpr_add_executable(test_change_arrows_public_path change_arrows_across_files_public_path_tests.cpp)
target_link_libraries(test_change_arrows_public_path PRIVATE BetterPullReview::Composition)
target_compile_definitions(test_change_arrows_public_path PRIVATE BPR_BUILD_TESTING=1)
target_compile_features(test_change_arrows_public_path PRIVATE cxx_std_23)
bpr_enable_hardening(test_change_arrows_public_path)
bpr_enable_warnings(test_change_arrows_public_path)
bpr_add_network_isolated_test(NAME application_change_arrows_across_files WINDOWS_UNCONTAINED
    COMMAND test_change_arrows_public_path)
set_tests_properties(application_change_arrows_across_files PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment};BPR_CHANGE_ARROWS_RENDER_ROOT=${PROJECT_BINARY_DIR}/change-arrows-renders"
    TIMEOUT 120 PASS_REGULAR_EXPRESSION "CHANGE_ARROWS_PUBLIC_PATH_OK")

# [[BPR-1339]]. A file accepted in Review shows as accepted on Overview, and the
# summary counts it as done, through the real composition.
bpr_add_executable(test_accepted_file_in_overview_public_path accepted_file_in_overview_public_path_tests.cpp)
target_link_libraries(test_accepted_file_in_overview_public_path PRIVATE BetterPullReview::Composition)
target_compile_definitions(test_accepted_file_in_overview_public_path PRIVATE BPR_BUILD_TESTING=1)
target_compile_features(test_accepted_file_in_overview_public_path PRIVATE cxx_std_23)
bpr_enable_hardening(test_accepted_file_in_overview_public_path)
bpr_enable_warnings(test_accepted_file_in_overview_public_path)
bpr_add_network_isolated_test(NAME application_accepted_file_in_overview WINDOWS_UNCONTAINED
    COMMAND test_accepted_file_in_overview_public_path)
set_tests_properties(application_accepted_file_in_overview PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment};BPR_ACCEPTED_OVERVIEW_RENDER_ROOT=${PROJECT_BINARY_DIR}/accepted-overview-renders"
    TIMEOUT 120 PASS_REGULAR_EXPRESSION "ACCEPTED_OVERVIEW_PUBLIC_PATH_OK")

# [[BPR-1348]]. Double-clicking a file's row on Overview opens that file in
# Review, not the file that was current, through the real composition.
bpr_add_executable(test_overview_double_click_public_path overview_double_click_public_path_tests.cpp)
target_link_libraries(test_overview_double_click_public_path PRIVATE BetterPullReview::Composition)
target_compile_definitions(test_overview_double_click_public_path PRIVATE BPR_BUILD_TESTING=1)
target_compile_features(test_overview_double_click_public_path PRIVATE cxx_std_23)
bpr_enable_hardening(test_overview_double_click_public_path)
bpr_enable_warnings(test_overview_double_click_public_path)
bpr_add_network_isolated_test(NAME application_overview_double_click WINDOWS_UNCONTAINED
    COMMAND test_overview_double_click_public_path)
set_tests_properties(application_overview_double_click PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}"
    TIMEOUT 120 PASS_REGULAR_EXPRESSION "OVERVIEW_DOUBLE_CLICK_PUBLIC_PATH_OK")

# [[BPR-1336]]. The comparison's zoom through the real composition; `--attended`
# opens the same long file for the owner's look.
bpr_add_executable(test_diff_zoom_public_path diff_zoom_public_path_tests.cpp)
target_link_libraries(test_diff_zoom_public_path PRIVATE BetterPullReview::Composition)
target_compile_definitions(test_diff_zoom_public_path PRIVATE BPR_BUILD_TESTING=1)
target_compile_features(test_diff_zoom_public_path PRIVATE cxx_std_23)
bpr_enable_hardening(test_diff_zoom_public_path)
bpr_enable_warnings(test_diff_zoom_public_path)
bpr_add_network_isolated_test(NAME application_diff_zoom_public_path WINDOWS_UNCONTAINED
    COMMAND test_diff_zoom_public_path)
set_tests_properties(application_diff_zoom_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}"
    TIMEOUT 120 PASS_REGULAR_EXPRESSION "DIFF_ZOOM_PUBLIC_PATH_OK")

# [[BPR-1334]]. Line details through the real composition on long changed
# lines; `--attended` stops on the long SQL line for the owner's look.
bpr_add_executable(test_line_details_public_path line_details_public_path_tests.cpp)
target_link_libraries(test_line_details_public_path PRIVATE BetterPullReview::Composition)
target_compile_definitions(test_line_details_public_path PRIVATE BPR_BUILD_TESTING=1)
target_compile_features(test_line_details_public_path PRIVATE cxx_std_23)
bpr_enable_hardening(test_line_details_public_path)
bpr_enable_warnings(test_line_details_public_path)
bpr_add_network_isolated_test(NAME application_line_details_public_path WINDOWS_UNCONTAINED
    COMMAND test_line_details_public_path)
set_tests_properties(application_line_details_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment};BPR_LINE_DETAILS_RENDER_ROOT=${PROJECT_BINARY_DIR}/line-details-renders"
    TIMEOUT 120 PASS_REGULAR_EXPRESSION "LINE_DETAILS_PUBLIC_PATH_OK")

bpr_add_executable(test_profile_window_review_restoration_public_path profile_window_review_restoration_public_path_tests.cpp)
target_link_libraries(test_profile_window_review_restoration_public_path PRIVATE BetterPullReview::Composition)
target_compile_definitions(test_profile_window_review_restoration_public_path PRIVATE BPR_BUILD_TESTING=1)
target_compile_features(test_profile_window_review_restoration_public_path PRIVATE cxx_std_23)
bpr_enable_hardening(test_profile_window_review_restoration_public_path)
bpr_enable_warnings(test_profile_window_review_restoration_public_path)
# [[BPR-0876]]. Uncontained on Windows: contained its authorization seed exits
# 3, the contained std::filesystem::canonical abort (dos-volume-name).
bpr_add_network_isolated_test(NAME application_profile_window_review_restoration_public_path WINDOWS_UNCONTAINED
    COMMAND Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/profile_window_review_restoration_contract.py"
    --application $<TARGET_FILE:test_profile_window_review_restoration_public_path>)
set_tests_properties(application_profile_window_review_restoration_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment};BPR_REVIEW_RESTORATION_ARTIFACT_ROOT=${CMAKE_BINARY_DIR}/bpr0710-restoration-artifacts" TIMEOUT 1800)

# [[BPR-1132]]. Same composition and native Windows limitation as the reading course.
bpr_add_network_isolated_test(NAME application_document_tabs_restoration_public_path WINDOWS_UNCONTAINED
    COMMAND Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/document_tabs_restoration_contract.py"
    --application $<TARGET_FILE:test_profile_window_review_restoration_public_path>)
set_tests_properties(application_document_tabs_restoration_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment};BPR_REVIEW_RESTORATION_ARTIFACT_ROOT=${CMAKE_BINARY_DIR}/bpr1132-tabs-artifacts"
    TIMEOUT 600 PASS_REGULAR_EXPRESSION "DOCUMENT_TABS_RESTORATION_OK")

# One three-commit ordinary update is observed again after physical catalogue loss.
bpr_add_network_isolated_test(
    NAME application_epoch_ordinary_update_recreated
    WINDOWS_UNCONTAINED
    COMMAND Python3::Interpreter
        "${CMAKE_CURRENT_SOURCE_DIR}/epoch_ordinary_update_public_path.py"
        --application $<TARGET_FILE:app_better_pull_review>
        --budget-ms ${bpr_fixture_run_budget_ms}
        --logs "${PROJECT_BINARY_DIR}/ordinary-update-logs"
)
set_tests_properties(application_epoch_ordinary_update_recreated PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}"
    PASS_REGULAR_EXPRESSION "EPOCH_ORDINARY_RECREATED_OK:1"
)
bpr_bound_automated_run(application_epoch_ordinary_update_recreated
    TIMEOUT 400 BUDGET_MS ${bpr_fixture_run_budget_ms} RUNS 6 RESERVE_MS 10000
)

# [[BPR-1340]]. The Updates line's handles drag apart from the whole-PR pair and
# step by key, and an update left undated is dated again on the next open.
bpr_add_network_isolated_test(
    NAME application_epoch_update_line_public_path
    WINDOWS_UNCONTAINED
    COMMAND Python3::Interpreter
        "${CMAKE_CURRENT_SOURCE_DIR}/epoch_update_line_public_path.py"
        --application $<TARGET_FILE:app_better_pull_review>
        --budget-ms ${bpr_fixture_run_budget_ms}
        --logs "${PROJECT_BINARY_DIR}/update-line-logs"
)
set_tests_properties(application_epoch_update_line_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}"
    PASS_REGULAR_EXPRESSION "EPOCH_UPDATE_LINE_OK:1"
)
bpr_bound_automated_run(application_epoch_update_line_public_path
    TIMEOUT 400 BUDGET_MS ${bpr_fixture_run_budget_ms} RUNS 4 RESERVE_MS 10000
)

bpr_add_executable(test_rate_limit_public_path rate_limit_public_path_tests.cpp)
target_link_libraries(test_rate_limit_public_path PRIVATE BetterPullReview::Composition)
target_compile_definitions(test_rate_limit_public_path PRIVATE BPR_BUILD_TESTING=1)
target_compile_features(test_rate_limit_public_path PRIVATE cxx_std_23)
bpr_enable_hardening(test_rate_limit_public_path)
bpr_enable_warnings(test_rate_limit_public_path)
bpr_add_network_isolated_test(NAME application_rate_limit_render_recovery WINDOWS_UNCONTAINED COMMAND test_rate_limit_public_path)
set_tests_properties(application_rate_limit_render_recovery PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" RUN_SERIAL TRUE TIMEOUT 120
    PASS_REGULAR_EXPRESSION "rate-limit-public-path:full-recovery-pass")

# BPR-0969 inventories present behavior without claiming full offline acceptance.
bpr_add_executable(test_offline_inventory_public_path offline_inventory_public_path_tests.cpp)
target_link_libraries(test_offline_inventory_public_path PRIVATE BetterPullReview::Composition)
target_compile_definitions(test_offline_inventory_public_path PRIVATE BPR_BUILD_TESTING=1)
target_compile_features(test_offline_inventory_public_path PRIVATE cxx_std_23)
bpr_enable_hardening(test_offline_inventory_public_path)
bpr_enable_warnings(test_offline_inventory_public_path)
bpr_add_network_isolated_test(NAME application_offline_inventory WINDOWS_UNCONTAINED
    COMMAND Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/offline_inventory_contract.py"
    --application $<TARGET_FILE:test_offline_inventory_public_path>)
set_tests_properties(application_offline_inventory PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 320
    PASS_REGULAR_EXPRESSION "OFFLINE_INVENTORY_OK")

bpr_add_network_isolated_test(NAME application_recent_account_isolation WINDOWS_UNCONTAINED
    COMMAND Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/offline_inventory_contract.py"
    --application $<TARGET_FILE:test_offline_inventory_public_path> --identity)
set_tests_properties(application_recent_account_isolation PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 320
    PASS_REGULAR_EXPRESSION "OFFLINE_INVENTORY_OK")
# [[BPR-1670]]. These two courses own random private roots and a pipe-only
# synthetic vault; their shared executable is locked by the audited Windows
# policy. b3197149a/da3eea5c56 introduced serial GUI registration without a
# recorded timing/global-resource requirement. Other platforms retain it.
if(NOT WIN32)
    set_tests_properties(application_offline_inventory application_recent_account_isolation
        PROPERTIES RUN_SERIAL TRUE)
endif()

if(UNIX)
    bpr_add_executable(test_terminal_diagnostics terminal_diagnostic_tests.cpp)
    target_link_libraries(test_terminal_diagnostics PRIVATE BetterPullReview::Composition)
    bpr_enable_hardening(test_terminal_diagnostics)
    bpr_enable_warnings(test_terminal_diagnostics)
    bpr_add_network_isolated_test(NAME application_terminal_diagnostics
        COMMAND Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/terminal_diagnostic_contract.py"
            "$<TARGET_FILE:test_terminal_diagnostics>" "$<TARGET_FILE:app_better_pull_review>" "$<TARGET_FILE:test_application_logging>"
            --configuration "$<CONFIG>")
    # BPR-2120: three Debug composed children permit 30 seconds each; seven
    # other children keep 10 seconds. Release remains 60 seconds in total.
    set_tests_properties(application_terminal_diagnostics PROPERTIES TIMEOUT "$<IF:$<CONFIG:Debug>,180,60>")
endif()
if(BPR_BUILD_AGENT_INTEGRATIONS) # [[BPR-1179]]
# Windows x64 Debug's independent enrollment course completed in 172.96 s;
# the old 120 s child backstop killed that same valid course inside this row.
# Keep the other backstops and give enrollment three times that observation,
# rounded up. The four serial children permit 900 s in total, with 30 s for
# startup/teardown, inside three quarters of the 1260 s harness allowance.
set(bpr_diagnostic_child_timeout 120)
set(bpr_diagnostic_enrollment_timeout 540)
bpr_add_network_isolated_test(NAME application_diagnostic_subsystems
    COMMAND Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/diagnostic_subsystem_contract.py"
        --course "${bpr_diagnostic_child_timeout}" "$<TARGET_FILE:test_better_pull_review_application_diff_host_tests>"
        --course "${bpr_diagnostic_child_timeout}" "$<TARGET_FILE:test_better_pull_review_syntax_classification_contract_tests>"
        --course "${bpr_diagnostic_enrollment_timeout}" "$<TARGET_FILE:test_better_pull_review_review_queue_enrollment_tests>"
        --course "${bpr_diagnostic_child_timeout}" "$<TARGET_FILE:test_better_pull_review_agent_protocol_loop_tests>")
math(EXPR bpr_diagnostic_enrollment_ms "${bpr_diagnostic_enrollment_timeout} * 1000")
math(EXPR bpr_diagnostic_reserve_ms "3 * ${bpr_diagnostic_child_timeout} * 1000 + 30000")
bpr_bound_automated_run(application_diagnostic_subsystems TIMEOUT 1260
    BUDGET_MS "${bpr_diagnostic_enrollment_ms}" RUNS 1 RESERVE_MS "${bpr_diagnostic_reserve_ms}")
bpr_add_network_isolated_test(NAME diagnostic_subsystem_contract
    COMMAND Python3::Interpreter "${PROJECT_SOURCE_DIR}/tests/scripts/diagnostic_subsystem_contract_tests.py")
endif()

# BPR-0972 reports structural counterexamples; the marker is not blanket AC2 acceptance.
bpr_add_executable(test_application_scaling application_scaling_tests.cpp)
target_link_libraries(test_application_scaling PRIVATE BetterPullReview::Composition)
target_compile_definitions(test_application_scaling PRIVATE BPR_BUILD_TESTING=1)
target_compile_features(test_application_scaling PRIVATE cxx_std_23)
bpr_enable_hardening(test_application_scaling)
bpr_enable_warnings(test_application_scaling)
bpr_add_network_isolated_test(NAME application_active_changed_scaling WINDOWS_UNCONTAINED COMMAND test_application_scaling $<TARGET_FILE:Git::Git>)
set_tests_properties(application_active_changed_scaling PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" RUN_SERIAL TRUE TIMEOUT 180
    PASS_REGULAR_EXPRESSION "application-scaling:observed")

# RFC-0027 diagnostics exercise the signed-out production Settings composition.
bpr_add_executable(test_diagnostic_controls_public_path diagnostic_controls_public_path_tests.cpp)
set_target_properties(test_diagnostic_controls_public_path PROPERTIES AUTOMOC ON)
target_link_libraries(test_diagnostic_controls_public_path PRIVATE BetterPullReview::Composition BetterPullReview::SQLite3)
target_compile_definitions(test_diagnostic_controls_public_path PRIVATE BPR_BUILD_TESTING=1)
bpr_enable_hardening(test_diagnostic_controls_public_path)
bpr_enable_warnings(test_diagnostic_controls_public_path)
bpr_add_network_isolated_test(NAME application_diagnostic_controls_public_path WINDOWS_UNCONTAINED COMMAND test_diagnostic_controls_public_path)
set_tests_properties(application_diagnostic_controls_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}")

bpr_add_network_isolated_test(NAME application_review_tour_cold_import_public_path
    WINDOWS_UNCONTAINED
    COMMAND test_review_tour_composition_public_path --cold)
set_tests_properties(application_review_tour_cold_import_public_path PROPERTIES
    TIMEOUT 90 ENVIRONMENT "${bpr_public_path_fixture_environment}"
    PASS_REGULAR_EXPRESSION "review-tour-cold-import:pass")
# The description's tour link opens the published tour in the window, with
# no link question and nothing handed to the browser.
bpr_add_network_isolated_test(NAME application_review_tour_link_public_path
    WINDOWS_UNCONTAINED
    COMMAND test_review_tour_composition_public_path --tour-link)
set_tests_properties(application_review_tour_link_public_path PROPERTIES
    TIMEOUT 90 ENVIRONMENT "${bpr_public_path_fixture_environment}"
    PASS_REGULAR_EXPRESSION "review-tour-link:pass")
# RFC-BPR-0133 (question 7, [[BPR-2450]]): a private tour draft on a pull
# request the account did not open is kept and shown nowhere.
bpr_add_network_isolated_test(NAME application_review_tour_others_draft_public_path
    WINDOWS_UNCONTAINED
    COMMAND test_review_tour_composition_public_path --others-draft)
set_tests_properties(application_review_tour_others_draft_public_path PROPERTIES
    TIMEOUT 120 ENVIRONMENT "${bpr_public_path_fixture_environment}"
    PASS_REGULAR_EXPRESSION "review-tour-others-draft:pass")
# [[BPR-2090]]: Home, by its strip button and its key, shows Home while the
# tour's tab (RFC-BPR-0133) is in front; Return brings the tab back at the
# same stop.
bpr_add_network_isolated_test(NAME application_review_tour_page_home_public_path
    WINDOWS_UNCONTAINED
    COMMAND test_review_tour_composition_public_path --tour-page-home)
set_tests_properties(application_review_tour_page_home_public_path PROPERTIES
    TIMEOUT 90 ENVIRONMENT "${bpr_public_path_fixture_environment}"
    PASS_REGULAR_EXPRESSION "review-tour-page-home:pass")

bpr_add_executable(test_review_tour_publication_public_path review_tour_publication_public_path.cpp)
target_link_libraries(test_review_tour_publication_public_path PRIVATE BetterPullReview::Composition)
target_compile_definitions(test_review_tour_publication_public_path PRIVATE BPR_BUILD_TESTING=1)
bpr_enable_hardening(test_review_tour_publication_public_path)
bpr_enable_warnings(test_review_tour_publication_public_path)
# BPR-2088: home-open asks Home for another pull request during the refresh
# that follows the publication; the open takes.
# BPR-2339: held-read holds a refresh over the website's text across the
# cold-profile publication and a push; landing, it moves neither the tour's
# head nor its words.
# BPR-2628: revoked revokes the window's lease at the second write's
# admission; the publication stops there and says the connection was replaced.
# BPR-2676: moved publishes, then a push adds, edits and removes lines; with
# no file opened the tour's tab lists the stops that need the author, the
# update is published over comments GitHub moved or left outdated, and a new
# tour is drafted and published over the old one past a pending review.
foreach(course native compat stop conflict unsupported maintenance reconciliation held-read manual repairs mixed file push home-open revoked moved)
    bpr_add_network_isolated_test(NAME application_review_tour_publication_${course} WINDOWS_UNCONTAINED COMMAND test_review_tour_publication_public_path ${course} "${CMAKE_CURRENT_BINARY_DIR}/review-tour-publication-${course}.png")
    set_tests_properties(application_review_tour_publication_${course} PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 90)
endforeach()

# [[BPR-2679]]. fixed is moved's push, fixed by the agent: Fix 2 stops with
# Fixture agent in the notice, its proposal for each stop, Accept all as one
# edit, and the update published with every stop kept. No real agent runs.
if(BPR_BUILD_AGENT_INTEGRATIONS)
    add_dependencies(test_review_tour_publication_public_path bpr_fixture_agent)
    bpr_add_network_isolated_test(NAME application_review_tour_publication_fixed WINDOWS_UNCONTAINED
        COMMAND test_review_tour_publication_public_path fixed "${CMAKE_CURRENT_BINARY_DIR}/review-tour-publication-fixed" "$<TARGET_FILE:bpr_fixture_agent>")
    set_tests_properties(application_review_tour_publication_fixed PROPERTIES
        ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 180
        PASS_REGULAR_EXPRESSION "review-tour-publication:fixed:pass")
endif()

# [[BPR-2462]]. A tour Draft Tour has just made, on the Fixture agent,
# publishes in one review on github.com and on GHES, its stops the drafted
# head lines with no blob.
if(BPR_BUILD_AGENT_INTEGRATIONS)
    bpr_add_executable(test_drafted_tour_publication_public_path drafted_tour_publication_public_path.cpp)
    target_link_libraries(test_drafted_tour_publication_public_path PRIVATE BetterPullReview::Composition)
    target_compile_definitions(test_drafted_tour_publication_public_path PRIVATE BPR_BUILD_TESTING=1)
    bpr_enable_hardening(test_drafted_tour_publication_public_path)
    bpr_enable_warnings(test_drafted_tour_publication_public_path)
    add_dependencies(test_drafted_tour_publication_public_path bpr_fixture_agent)
    foreach(bpr_drafted_host github-com ghes)
        bpr_add_network_isolated_test(NAME application_drafted_tour_publication_${bpr_drafted_host} WINDOWS_UNCONTAINED
            COMMAND test_drafted_tour_publication_public_path ${bpr_drafted_host} "$<TARGET_FILE:bpr_fixture_agent>")
        set_tests_properties(application_drafted_tour_publication_${bpr_drafted_host} PROPERTIES
            ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 180
            PASS_REGULAR_EXPRESSION "drafted-tour-publication:${bpr_drafted_host}:pass")
    endforeach()
endif()

if(BPR_BUILD_AGENT_INTEGRATIONS) # [[BPR-1179]]
bpr_add_executable(test_scoped_writing_agent scoped_writing_agent.cpp)
target_compile_features(test_scoped_writing_agent PRIVATE cxx_std_23)
bpr_enable_hardening(test_scoped_writing_agent)
bpr_enable_warnings(test_scoped_writing_agent)
# [[BPR-1892]]. The same agent as the `claude` an attended look finds in a
# folder of its own, where it fails every writing request.
add_custom_command(TARGET test_scoped_writing_agent POST_BUILD
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/attended-failing-claude"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different "$<TARGET_FILE:test_scoped_writing_agent>" "${CMAKE_CURRENT_BINARY_DIR}/attended-failing-claude/claude$<$<PLATFORM_ID:Windows>:.exe>"
    # [[BPR-1900]]. And in `attended-drafting-claude`, where a drafting run in
    # the workspace takes a few seconds, so a look sees it in the background.
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/attended-drafting-claude"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different "$<TARGET_FILE:test_scoped_writing_agent>" "${CMAKE_CURRENT_BINARY_DIR}/attended-drafting-claude/claude$<$<PLATFORM_ID:Windows>:.exe>"
    # [[BPR-1913]]. And in `attended-drafting-failing-claude`, where the
    # drafting run reads, runs one command outside the read-only list, then
    # reaches for the network and is ended, so a look shows a failed run's
    # transcript.
    COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_CURRENT_BINARY_DIR}/attended-drafting-failing-claude"
    COMMAND "${CMAKE_COMMAND}" -E copy_if_different "$<TARGET_FILE:test_scoped_writing_agent>" "${CMAKE_CURRENT_BINARY_DIR}/attended-drafting-failing-claude/claude$<$<PLATFORM_ID:Windows>:.exe>"
    VERBATIM)
# RFC-BPR-0116 ([[BPR-2073]], [[BPR-2074]]). A returning pull request's two
# questions, on returning-review-v1 at its next push, with the scoped writing
# stub as the installed Claude.
bpr_add_executable(test_returning_review_public_path returning_review_public_path.cpp)
target_link_libraries(test_returning_review_public_path PRIVATE BetterPullReview::Composition)
target_compile_definitions(test_returning_review_public_path PRIVATE BPR_BUILD_TESTING=1)
bpr_enable_hardening(test_returning_review_public_path)
bpr_enable_warnings(test_returning_review_public_path)
add_dependencies(test_returning_review_public_path test_scoped_writing_agent)
foreach(course IN ITEMS latest addressed gone mark)
    bpr_add_network_isolated_test(NAME application_returning_review_${course}_public_path
        WINDOWS_UNCONTAINED
        COMMAND test_returning_review_public_path ${course} "$<TARGET_FILE:test_scoped_writing_agent>")
    set_tests_properties(application_returning_review_${course}_public_path PROPERTIES
        ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 120 PASS_REGULAR_EXPRESSION "returning-review-${course}:pass")
endforeach()
# RFC-BPR-0141 ([[BPR-2562]]). Prepared answers for a babysat reviewed pull
# request's update, launched with no window as the pressed questions, on
# returning-review-v1 with the scoped writing stub as the installed Claude.
bpr_add_executable(test_babysat_preparation_public_path babysat_preparation_public_path.cpp)
target_link_libraries(test_babysat_preparation_public_path PRIVATE BetterPullReview::Composition)
target_compile_definitions(test_babysat_preparation_public_path PRIVATE BPR_BUILD_TESTING=1)
bpr_enable_hardening(test_babysat_preparation_public_path)
bpr_enable_warnings(test_babysat_preparation_public_path)
add_dependencies(test_babysat_preparation_public_path test_scoped_writing_agent)
bpr_add_network_isolated_test(NAME application_babysat_preparation_public_path
    WINDOWS_UNCONTAINED
    COMMAND test_babysat_preparation_public_path "$<TARGET_FILE:test_scoped_writing_agent>")
set_tests_properties(application_babysat_preparation_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 180 PASS_REGULAR_EXPRESSION "babysat-preparation:pass")
# RFC-BPR-0140 ([[BPR-2559]]). A babysat reviewed pull request's update, read
# in the background into the review window's clone, on returning-review-v1.
bpr_add_executable(test_babysat_update_public_path babysat_update_public_path.cpp)
target_link_libraries(test_babysat_update_public_path PRIVATE BetterPullReview::Composition)
target_compile_definitions(test_babysat_update_public_path PRIVATE BPR_BUILD_TESTING=1)
bpr_enable_hardening(test_babysat_update_public_path)
bpr_enable_warnings(test_babysat_update_public_path)
bpr_add_network_isolated_test(NAME application_babysat_update_public_path
    WINDOWS_UNCONTAINED
    COMMAND test_babysat_update_public_path)
set_tests_properties(application_babysat_update_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 120 PASS_REGULAR_EXPRESSION "babysat-update:pass")
# RFC-BPR-0140 ([[BPR-2559]]). The babysat update fixtures: an update that
# merges the base branch in, each of the four reasons, a carried receipt and
# an automatic Seen.
bpr_add_executable(test_babysat_update_reasons_public_path babysat_update_reasons_public_path.cpp)
target_link_libraries(test_babysat_update_reasons_public_path PRIVATE BetterPullReview::Composition)
target_compile_definitions(test_babysat_update_reasons_public_path PRIVATE BPR_BUILD_TESTING=1)
bpr_enable_hardening(test_babysat_update_reasons_public_path)
bpr_enable_warnings(test_babysat_update_reasons_public_path)
bpr_add_network_isolated_test(NAME application_babysat_update_reasons_public_path
    WINDOWS_UNCONTAINED
    COMMAND test_babysat_update_reasons_public_path)
set_tests_properties(application_babysat_update_reasons_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 300 PASS_REGULAR_EXPRESSION "babysat-reasons:pass")
# RFC-BPR-0117 ([[BPR-2076]]). Explain this file, on nested-folders-v1 with
# the scoped writing stub as the installed Claude.
bpr_add_executable(test_explain_file_public_path explain_file_public_path.cpp)
target_link_libraries(test_explain_file_public_path PRIVATE BetterPullReview::Composition)
target_compile_definitions(test_explain_file_public_path PRIVATE BPR_BUILD_TESTING=1)
bpr_enable_hardening(test_explain_file_public_path)
bpr_enable_warnings(test_explain_file_public_path)
add_dependencies(test_explain_file_public_path test_scoped_writing_agent)
bpr_add_network_isolated_test(NAME application_explain_file_public_path
    WINDOWS_UNCONTAINED
    COMMAND test_explain_file_public_path explain "$<TARGET_FILE:test_scoped_writing_agent>")
set_tests_properties(application_explain_file_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 120 PASS_REGULAR_EXPRESSION "explain-file:pass")
# RFC-BPR-0127 ([[BPR-2160]]). One keep action on the agent surfaces (AC10)
# and the two private-context opt-ins (AC12), on nested-folders-v1 with the
# suggestions fixture agent as the only Codex.
bpr_add_executable(test_update_from_target_public_path update_from_target_public_path.cpp)
target_link_libraries(test_update_from_target_public_path PRIVATE BetterPullReview::Composition)
target_compile_definitions(test_update_from_target_public_path PRIVATE BPR_BUILD_TESTING=1)
bpr_enable_hardening(test_update_from_target_public_path)
bpr_enable_warnings(test_update_from_target_public_path)
add_dependencies(test_update_from_target_public_path bpr_fixture_agent)
bpr_add_network_isolated_test(NAME application_update_from_target_public_path
    WINDOWS_UNCONTAINED
    COMMAND test_update_from_target_public_path)
set_tests_properties(application_update_from_target_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 180 PASS_REGULAR_EXPRESSION "update-from-target:pass")

bpr_add_executable(test_agent_keep_action_public_path agent_keep_action_public_path.cpp)
if(APPLE)
    # Renders for the owner's looks are native with BPR_NATIVE_LOOK=1.
    target_sources(test_agent_keep_action_public_path PRIVATE "${PROJECT_SOURCE_DIR}/tests/adapters_qt/native_look_startup.cpp")
endif()
target_link_libraries(test_agent_keep_action_public_path PRIVATE BetterPullReview::Composition)
target_compile_definitions(test_agent_keep_action_public_path PRIVATE BPR_BUILD_TESTING=1)
bpr_enable_hardening(test_agent_keep_action_public_path)
bpr_enable_warnings(test_agent_keep_action_public_path)
add_dependencies(test_agent_keep_action_public_path test_better_pull_review_agent_suggestions_fixture)
bpr_add_network_isolated_test(NAME application_agent_keep_action_public_path
    WINDOWS_UNCONTAINED
    COMMAND test_agent_keep_action_public_path keep "$<TARGET_FILE:test_better_pull_review_agent_suggestions_fixture>")
set_tests_properties(application_agent_keep_action_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 180 PASS_REGULAR_EXPRESSION "keep-action:pass")
# [[BPR-2227]], RFC-BPR-0129 (AC03, AC07, AC15). The Agent tab presents each
# declared Feature block with its action, notes a missing or malformed one,
# leaves an undeclared one plain, and answers a person's prompt in its Result.
bpr_add_executable(test_feature_block_surfaces_public_path feature_block_surfaces_public_path.cpp)
target_link_libraries(test_feature_block_surfaces_public_path PRIVATE BetterPullReview::Composition)
target_compile_definitions(test_feature_block_surfaces_public_path PRIVATE BPR_BUILD_TESTING=1)
bpr_enable_hardening(test_feature_block_surfaces_public_path)
bpr_enable_warnings(test_feature_block_surfaces_public_path)
add_dependencies(test_feature_block_surfaces_public_path bpr_fixture_agent)
bpr_add_network_isolated_test(NAME application_feature_block_surfaces_public_path
    WINDOWS_UNCONTAINED
    COMMAND test_feature_block_surfaces_public_path "$<TARGET_FILE:bpr_fixture_agent>")
set_tests_properties(application_feature_block_surfaces_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 240 PASS_REGULAR_EXPRESSION "feature-blocks:pass")
# [[BPR-2298]]. A finding whose suggestion rewrites more lines than it names
# drafts and publishes on every line the suggestion replaces.
bpr_add_executable(test_agent_suggestion_range_public_path agent_suggestion_range_public_path.cpp)
target_link_libraries(test_agent_suggestion_range_public_path PRIVATE BetterPullReview::Composition)
target_compile_definitions(test_agent_suggestion_range_public_path PRIVATE BPR_BUILD_TESTING=1)
bpr_enable_hardening(test_agent_suggestion_range_public_path)
bpr_enable_warnings(test_agent_suggestion_range_public_path)
add_dependencies(test_agent_suggestion_range_public_path test_better_pull_review_agent_suggestions_fixture)
bpr_add_network_isolated_test(NAME application_agent_suggestion_range_public_path
    WINDOWS_UNCONTAINED
    COMMAND test_agent_suggestion_range_public_path "$<TARGET_FILE:test_better_pull_review_agent_suggestions_fixture>")
set_tests_properties(application_agent_suggestion_range_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 180 PASS_REGULAR_EXPRESSION "suggestion-range:pass")
# RFC-BPR-0118 ([[BPR-2078]]). Suggest the change, on nested-folders-v1 with
# the scoped writing stub as the installed Claude.
# A draft comment GitHub cannot attach to its line (owner, 2026-12-01): the
# warning on its own backdrop with its corrective actions, in the drawer and on
# Finish your review; Move, Place nearby (the Fixture agent), Post on file
# into the review in progress ([[BPR-2457]]) and the review submitted through
# GitHub's pending review, then Post on file at once with no review in
# progress. `--before` draws the reported
# states of the build before it; `--render DIR` draws the drawer and the sheet.
bpr_add_executable(test_unattachable_comment_public_path unattachable_comment_public_path.cpp)
if(APPLE)
    target_sources(test_unattachable_comment_public_path PRIVATE "${PROJECT_SOURCE_DIR}/tests/adapters_qt/native_look_startup.cpp")
endif()
target_link_libraries(test_unattachable_comment_public_path PRIVATE BetterPullReview::Composition)
target_compile_definitions(test_unattachable_comment_public_path PRIVATE BPR_BUILD_TESTING=1)
bpr_enable_hardening(test_unattachable_comment_public_path)
bpr_enable_warnings(test_unattachable_comment_public_path)
add_dependencies(test_unattachable_comment_public_path bpr_fixture_agent)
bpr_add_network_isolated_test(NAME application_unattachable_comment_public_path
    WINDOWS_UNCONTAINED
    COMMAND test_unattachable_comment_public_path "$<TARGET_FILE:bpr_fixture_agent>")
set_tests_properties(application_unattachable_comment_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 240 PASS_REGULAR_EXPRESSION "unattachable-comment:pass")

bpr_add_executable(test_suggest_change_public_path suggest_change_public_path.cpp)
target_link_libraries(test_suggest_change_public_path PRIVATE BetterPullReview::Composition)
target_compile_definitions(test_suggest_change_public_path PRIVATE BPR_BUILD_TESTING=1)
bpr_enable_hardening(test_suggest_change_public_path)
bpr_enable_warnings(test_suggest_change_public_path)
add_dependencies(test_suggest_change_public_path test_scoped_writing_agent)
if(APPLE OR UNIX)
    add_dependencies(test_suggest_change_public_path bpr_fixture_agent)
    bpr_add_network_isolated_test(NAME application_suggest_change_fixture_public_path
        COMMAND test_suggest_change_public_path suggest --fixture)
    set_tests_properties(application_suggest_change_fixture_public_path PROPERTIES
        ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 150 PASS_REGULAR_EXPRESSION "suggest-change:pass")
endif()
bpr_add_network_isolated_test(NAME application_suggest_change_public_path
    WINDOWS_UNCONTAINED
    COMMAND test_suggest_change_public_path suggest "$<TARGET_FILE:test_scoped_writing_agent>")
set_tests_properties(application_suggest_change_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 150 PASS_REGULAR_EXPRESSION "suggest-change:pass")
bpr_add_network_isolated_test(NAME application_review_tour_writing
    WINDOWS_UNCONTAINED
    COMMAND test_review_tour_composition_public_path --writing "$<TARGET_FILE:test_scoped_writing_agent>" "${CMAKE_CURRENT_BINARY_DIR}/review-tour-outline.png")
set_tests_properties(application_review_tour_writing PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 90 PASS_REGULAR_EXPRESSION "review-tour-writing:pass")
# [[BPR-1225]]. Exercise the qualification driver with an isolated stub.
# The installed account path is opt-in only and never registered with CTest.
bpr_add_network_isolated_test(NAME application_review_tour_writing_qualification_fixture
    WINDOWS_UNCONTAINED
    COMMAND test_review_tour_composition_public_path --writing-qualification-fixture "$<TARGET_FILE:test_scoped_writing_agent>")
set_tests_properties(application_review_tour_writing_qualification_fixture PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 90 PASS_REGULAR_EXPRESSION "review-tour-writing-qualification-fixture:pass")
# [[BPR-1301]]. The shipped bare claude, then the same writing request
# through a Claude process wrapper saved on Settings > Agents.
bpr_add_network_isolated_test(NAME application_review_tour_writing_wrapper
    WINDOWS_UNCONTAINED
    COMMAND test_review_tour_composition_public_path --writing-wrapper "$<TARGET_FILE:test_scoped_writing_agent>")
set_tests_properties(application_review_tour_writing_wrapper PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 90 PASS_REGULAR_EXPRESSION "review-tour-writing-wrapper:pass")

# RFC-BPR-0023 / BPR-0587: three fresh processes use the actual workbench,
# private profile, existing process launcher and designated synthetic wire.
foreach(representation IN ITEMS native file)
    bpr_add_network_isolated_test(NAME application_private_review_${representation}
        WINDOWS_UNCONTAINED
        COMMAND Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/private_review_public_path.py"
            --application $<TARGET_FILE:app_better_pull_review>
            --agent $<TARGET_FILE:test_better_pull_review_agent_finding_canary>
            --representation ${representation}
            --render "${CMAKE_CURRENT_BINARY_DIR}/private-review-${representation}.png")
    set_tests_properties(application_private_review_${representation} PROPERTIES
        ENVIRONMENT "${bpr_public_path_fixture_environment}"
        PASS_REGULAR_EXPRESSION "PRIVATE_REVIEW_PUBLIC_PATH_OK ${representation}"
        RESOURCE_LOCK bpr_private_review_course)
    bpr_bound_automated_run(application_private_review_${representation}
        TIMEOUT 400 BUDGET_MS 90000 RUNS 3 RESERVE_MS 20000)
endforeach()

bpr_add_network_isolated_test(NAME application_private_review_retry
    WINDOWS_UNCONTAINED
    COMMAND Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/private_review_public_path.py"
        --application $<TARGET_FILE:app_better_pull_review>
        --agent $<TARGET_FILE:test_better_pull_review_agent_finding_canary>
        --representation native --lose-first-result)
set_tests_properties(application_private_review_retry PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}"
    PASS_REGULAR_EXPRESSION "PRIVATE_REVIEW_PUBLIC_PATH_OK native"
    RESOURCE_LOCK bpr_private_review_course)
bpr_bound_automated_run(application_private_review_retry
    TIMEOUT 400 BUDGET_MS 90000 RUNS 3 RESERVE_MS 20000)
endif()

# [[BPR-0169]], [[BPR-1222]]. The shipped composition, offscreen, reading the
# owner's designated live target with a second GitHub account in the course.
# Run by hand on macOS (see the source's header); never a registered row: it
# signs in through the active `gh` account and reads live GitHub.
if(APPLE)
    bpr_add_executable(test_live_second_account_course live_second_account_course.cpp)
    target_link_libraries(test_live_second_account_course PRIVATE BetterPullReview::Composition)
    # [[BPR-2569]]. Observe the real profile's press counts and shorten
    # only the disposable draft's wait through the test fixture interface.
    target_compile_definitions(test_live_second_account_course PRIVATE BPR_BUILD_TESTING=1)
    bpr_enable_hardening(test_live_second_account_course)
    bpr_enable_warnings(test_live_second_account_course)
endif()

# RFC-BPR-0104, third review round (F1). The installed Codex and Claude Code
# in a checkout holding a pull request's hostile agent settings, with dead
# model providers. Run by hand on macOS (see the source's header); never a
# registered row: it starts the installed agents.
if(APPLE AND BPR_BUILD_AGENT_INTEGRATIONS)
    bpr_add_executable(test_live_agent_checkout_settings_course live_agent_checkout_settings_course.cpp)
    target_link_libraries(test_live_agent_checkout_settings_course PRIVATE BetterPullReview::Application)
    target_compile_definitions(test_live_agent_checkout_settings_course PRIVATE
        "BPR_CHECKOUT_SETTINGS_FIXTURE=\"${PROJECT_SOURCE_DIR}/tests/fixtures/agent-checkout-settings\"")
    bpr_enable_hardening(test_live_agent_checkout_settings_course)
    bpr_enable_warnings(test_live_agent_checkout_settings_course)
    # Fourth review (2026-11-11): registered as an opt-in row. Never on by
    # default: it starts the installed agents (dead model providers only).
    option(BPR_LIVE_AGENT_COURSES "Register the live courses that start the installed Codex and Claude Code" OFF)
    if(BPR_LIVE_AGENT_COURSES)
        find_program(bpr_live_codex codex)
        find_program(bpr_live_claude claude)
        set(bpr_live_agent_arguments)
        if(bpr_live_codex)
            list(APPEND bpr_live_agent_arguments --codex "${bpr_live_codex}")
        endif()
        if(bpr_live_claude)
            list(APPEND bpr_live_agent_arguments --claude "${bpr_live_claude}")
        endif()
        if(bpr_live_agent_arguments)
            bpr_add_live_agent_course(NAME live_agent_checkout_settings
                COMMAND test_live_agent_checkout_settings_course --root "${CMAKE_CURRENT_BINARY_DIR}/live-agent-checkout-settings" --replace ${bpr_live_agent_arguments}
                PASS "live-agent-checkout-settings-course:pass")
        endif()
    endif()
endif()

# BPR-1409: shared-runtime reopen uses the production metadata store and exact CLI viewer checks.
bpr_add_executable(test_remembered_connection_public_path remembered_connection_public_path_tests.cpp)
target_link_libraries(test_remembered_connection_public_path PRIVATE BetterPullReview::Composition)
target_compile_definitions(test_remembered_connection_public_path PRIVATE BPR_BUILD_TESTING=1)
bpr_enable_hardening(test_remembered_connection_public_path)
bpr_enable_warnings(test_remembered_connection_public_path)
if(APPLE)
    # RFC-BPR-0136 ([[BPR-2541]]): it passes in about three minutes under the
    # hostile profile's jitter (seed 766395317), so its hang bound is 480 s.
    bpr_add_network_isolated_test(NAME application_remembered_connection_public_path COMMAND test_remembered_connection_public_path)
    set_tests_properties(application_remembered_connection_public_path PROPERTIES ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 480 PASS_REGULAR_EXPRESSION "remembered-connection-public-path-tests:pass")
endif()

# BPR-1410: each startup and explicit last-window-close phase runs in a new process.
bpr_add_executable(test_remembered_connection_restart remembered_connection_restart_tests.cpp)
target_link_libraries(test_remembered_connection_restart PRIVATE BetterPullReview::Composition BetterPullReview::SQLite3)
target_compile_definitions(test_remembered_connection_restart PRIVATE BPR_BUILD_TESTING=1)
bpr_enable_hardening(test_remembered_connection_restart)
bpr_enable_warnings(test_remembered_connection_restart)
if(APPLE)
    bpr_add_network_isolated_test(NAME application_remembered_connection_restart COMMAND test_remembered_connection_restart)
    set_tests_properties(application_remembered_connection_restart PROPERTIES ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 240 PASS_REGULAR_EXPRESSION "remembered-connection-restart-tests:pass")
endif()

# [[BPR-1560]]: Whole PR is GitHub's Files changed when the recorded base is
# ahead of the merge base, and says it cannot be when GitHub names none.
bpr_add_executable(test_merge_base_public_path merge_base_public_path_tests.cpp)
target_link_libraries(test_merge_base_public_path PRIVATE BetterPullReview::Composition)
target_compile_definitions(test_merge_base_public_path PRIVATE BPR_BUILD_TESTING=1)
target_compile_features(test_merge_base_public_path PRIVATE cxx_std_23)
bpr_enable_hardening(test_merge_base_public_path)
bpr_enable_warnings(test_merge_base_public_path)
bpr_add_network_isolated_test(NAME application_merge_base_public_path WINDOWS_UNCONTAINED
    COMMAND test_merge_base_public_path)
set_tests_properties(application_merge_base_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment};BPR_MERGE_BASE_RENDER_ROOT=${PROJECT_BINARY_DIR}/merge-base-renders"
    TIMEOUT 180 PASS_REGULAR_EXPRESSION "MERGE_BASE_PUBLIC_PATH_OK")

# RFC-BPR-0089 M1: commit filters through the shipped composition on the
# commit-filter-v1 course (AC01, AC02, AC05).
bpr_add_executable(test_commit_filter_public_path commit_filter_public_path_tests.cpp)
target_link_libraries(test_commit_filter_public_path PRIVATE BetterPullReview::Composition)
target_compile_definitions(test_commit_filter_public_path PRIVATE BPR_BUILD_TESTING=1)
target_compile_features(test_commit_filter_public_path PRIVATE cxx_std_23)
bpr_enable_hardening(test_commit_filter_public_path)
bpr_enable_warnings(test_commit_filter_public_path)
bpr_add_network_isolated_test(NAME application_commit_filter_public_path WINDOWS_UNCONTAINED
    COMMAND test_commit_filter_public_path)
set_tests_properties(application_commit_filter_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}"
    TIMEOUT 420 PASS_REGULAR_EXPRESSION "COMMIT_FILTER_PUBLIC_PATH_OK")

# RFC-BPR-0074: real command, window-system keys andGit-backed selected diffs.
bpr_add_executable(test_header_source_public_path header_source_navigation_public_path_tests.cpp)
target_link_libraries(test_header_source_public_path PRIVATE BetterPullReview::Composition)
target_compile_definitions(test_header_source_public_path PRIVATE BPR_BUILD_TESTING=1)
target_compile_features(test_header_source_public_path PRIVATE cxx_std_23)
bpr_enable_hardening(test_header_source_public_path)
bpr_enable_warnings(test_header_source_public_path)
bpr_add_network_isolated_test(NAME application_header_source_navigation WINDOWS_UNCONTAINED
    COMMAND test_header_source_public_path)
set_tests_properties(application_header_source_navigation PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment};BPR_HEADER_SOURCE_RENDER_ROOT=${PROJECT_BINARY_DIR}/header-source-renders"
    TIMEOUT 120 PASS_REGULAR_EXPRESSION "HEADER_SOURCE_PUBLIC_PATH_OK")

bpr_add_network_isolated_test(NAME application_header_source_navigation_large WINDOWS_UNCONTAINED
    COMMAND test_header_source_public_path --large)
set_tests_properties(application_header_source_navigation_large PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment};BPR_HEADER_SOURCE_RENDER_ROOT=${PROJECT_BINARY_DIR}/header-source-renders"
    TIMEOUT 120 PASS_REGULAR_EXPRESSION "HEADER_SOURCE_LARGE_OK")

# RFC-BPR-0072: both pane rasters and four-variant exchange in fresh processes.
bpr_add_executable(test_cpp_identifier_appearance_public_path cpp_identifier_appearance_public_path_tests.cpp)
target_link_libraries(test_cpp_identifier_appearance_public_path PRIVATE BetterPullReview::Composition BetterPullReview::SQLite3)
target_compile_definitions(test_cpp_identifier_appearance_public_path PRIVATE BPR_BUILD_TESTING=1)
target_compile_features(test_cpp_identifier_appearance_public_path PRIVATE cxx_std_23)
bpr_enable_hardening(test_cpp_identifier_appearance_public_path)
bpr_enable_warnings(test_cpp_identifier_appearance_public_path)
bpr_add_network_isolated_test(NAME application_cpp_identifier_appearance WINDOWS_UNCONTAINED
    COMMAND test_cpp_identifier_appearance_public_path)
set_tests_properties(application_cpp_identifier_appearance PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment};BPR_CPP_IDENTIFIER_RENDER_ROOT=${PROJECT_BINARY_DIR}/cpp-identifier-renders"
    TIMEOUT 240 PASS_REGULAR_EXPRESSION "CPP_IDENTIFIER_APPEARANCE_OK")

# BPR-1558: both panes end classified whichever of classification and diff answers first.
bpr_add_executable(test_syntax_delivery_public_path syntax_delivery_public_path_tests.cpp)
target_link_libraries(test_syntax_delivery_public_path PRIVATE BetterPullReview::Composition)
target_compile_definitions(test_syntax_delivery_public_path PRIVATE BPR_BUILD_TESTING=1)
target_compile_features(test_syntax_delivery_public_path PRIVATE cxx_std_23)
bpr_enable_hardening(test_syntax_delivery_public_path)
bpr_enable_warnings(test_syntax_delivery_public_path)
bpr_add_network_isolated_test(NAME application_syntax_delivery WINDOWS_UNCONTAINED
    COMMAND test_syntax_delivery_public_path)
set_tests_properties(application_syntax_delivery PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}"
    TIMEOUT 120 PASS_REGULAR_EXPRESSION "SYNTAX_DELIVERY_PUBLIC_PATH_OK")

# RFC-BPR-0076: entry, exact tab restoration, bounds and actual window-system keys.
bpr_add_executable(test_review_navigation_entry_public_path review_navigation_entry_public_path_tests.cpp)
target_link_libraries(test_review_navigation_entry_public_path PRIVATE BetterPullReview::Composition)
target_compile_definitions(test_review_navigation_entry_public_path PRIVATE BPR_BUILD_TESTING=1)
target_compile_features(test_review_navigation_entry_public_path PRIVATE cxx_std_23)
bpr_enable_hardening(test_review_navigation_entry_public_path)
bpr_enable_warnings(test_review_navigation_entry_public_path)
bpr_add_network_isolated_test(NAME application_review_navigation_entry WINDOWS_UNCONTAINED
    COMMAND test_review_navigation_entry_public_path)
set_tests_properties(application_review_navigation_entry PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment};BPR_REVIEW_NAVIGATION_RENDER_ROOT=${PROJECT_BINARY_DIR}/review-navigation-renders"
    TIMEOUT 180 PASS_REGULAR_EXPRESSION "REVIEW_NAVIGATION_ENTRY_OK")

# BPR-1573: Close review beside Back to the review releases the window's review
# and keeps the comment being written for when it is opened again.
bpr_add_executable(test_close_review_public_path close_review_public_path_tests.cpp)
target_link_libraries(test_close_review_public_path PRIVATE BetterPullReview::Composition)
target_compile_definitions(test_close_review_public_path PRIVATE BPR_BUILD_TESTING=1)
target_compile_features(test_close_review_public_path PRIVATE cxx_std_23)
bpr_enable_hardening(test_close_review_public_path)
bpr_enable_warnings(test_close_review_public_path)
bpr_add_network_isolated_test(NAME application_close_review WINDOWS_UNCONTAINED
    COMMAND test_close_review_public_path)
set_tests_properties(application_close_review PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}"
    TIMEOUT 180 PASS_REGULAR_EXPRESSION "close review course passed")

# BPR-2324: a pull request opened again by the bar brings back its tabs, in
# the same session and after a restart, dropping a tab whose file is gone.
bpr_add_executable(test_reopened_tabs_public_path reopened_tabs_public_path_tests.cpp)
target_link_libraries(test_reopened_tabs_public_path PRIVATE BetterPullReview::Composition)
target_compile_definitions(test_reopened_tabs_public_path PRIVATE BPR_BUILD_TESTING=1)
target_compile_features(test_reopened_tabs_public_path PRIVATE cxx_std_23)
bpr_enable_hardening(test_reopened_tabs_public_path)
bpr_enable_warnings(test_reopened_tabs_public_path)
bpr_add_network_isolated_test(NAME application_reopened_tabs WINDOWS_UNCONTAINED
    COMMAND test_reopened_tabs_public_path)
set_tests_properties(application_reopened_tabs PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}"
    TIMEOUT 240 PASS_REGULAR_EXPRESSION "reopened tabs course passed")

# RFC-BPR-0077: native Find through the shipped window, epoch actor and installed Git.
bpr_add_executable(test_source_find_public_path source_find_public_path_tests.cpp)
target_link_libraries(test_source_find_public_path PRIVATE BetterPullReview::Composition)
target_compile_definitions(test_source_find_public_path PRIVATE BPR_BUILD_TESTING=1)
target_compile_features(test_source_find_public_path PRIVATE cxx_std_23)
bpr_enable_hardening(test_source_find_public_path)
bpr_enable_warnings(test_source_find_public_path)
bpr_add_network_isolated_test(NAME application_source_find WINDOWS_UNCONTAINED COMMAND test_source_find_public_path)
set_tests_properties(application_source_find PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment};BPR_FIND_RENDER_ROOT=${PROJECT_BINARY_DIR}/source-find-renders"
    TIMEOUT "$<IF:$<CONFIG:Debug>,240,120>" PASS_REGULAR_EXPRESSION "SOURCE_FIND_PUBLIC_PATH_OK")
foreach(bpr_find_scale IN ITEMS 1.25 2.0)
    string(REPLACE "." "_" bpr_find_scale_name "${bpr_find_scale}")
    bpr_add_network_isolated_test(NAME application_source_find_scale_${bpr_find_scale_name} WINDOWS_UNCONTAINED COMMAND test_source_find_public_path)
    set_tests_properties(application_source_find_scale_${bpr_find_scale_name} PROPERTIES
        ENVIRONMENT "${bpr_public_path_fixture_environment};QT_SCALE_FACTOR=${bpr_find_scale};BPR_FIND_RENDER_ROOT=${PROJECT_BINARY_DIR}/source-find-renders-${bpr_find_scale_name}"
        TIMEOUT "$<IF:$<CONFIG:Debug>,240,120>" PASS_REGULAR_EXPRESSION "SOURCE_FIND_PUBLIC_PATH_OK")
endforeach()

bpr_add_executable(test_source_pr_find_public_path source_pr_find_public_path_tests.cpp)
target_link_libraries(test_source_pr_find_public_path PRIVATE BetterPullReview::Composition)
target_compile_definitions(test_source_pr_find_public_path PRIVATE BPR_BUILD_TESTING=1)
target_compile_features(test_source_pr_find_public_path PRIVATE cxx_std_23)
bpr_enable_hardening(test_source_pr_find_public_path)
bpr_enable_warnings(test_source_pr_find_public_path)
bpr_add_network_isolated_test(NAME application_source_pr_find WINDOWS_UNCONTAINED COMMAND test_source_pr_find_public_path)
set_tests_properties(application_source_pr_find PROPERTIES ENVIRONMENT "${bpr_public_path_fixture_environment};BPR_FIND_RENDER_ROOT=${PROJECT_BINARY_DIR}/source-pr-find-renders" TIMEOUT 120 PASS_REGULAR_EXPRESSION "SOURCE_PR_FIND_PUBLIC_PATH_OK")

bpr_add_executable(test_source_pr_search_scope_path source_pr_search_scope_path_tests.cpp)
target_link_libraries(test_source_pr_search_scope_path PRIVATE BetterPullReview::Composition)
target_compile_definitions(test_source_pr_search_scope_path PRIVATE BPR_BUILD_TESTING=1)
target_compile_features(test_source_pr_search_scope_path PRIVATE cxx_std_23)
bpr_enable_hardening(test_source_pr_search_scope_path)
bpr_enable_warnings(test_source_pr_search_scope_path)
bpr_add_network_isolated_test(NAME application_source_pr_search_scope WINDOWS_UNCONTAINED COMMAND test_source_pr_search_scope_path)
set_tests_properties(application_source_pr_search_scope PROPERTIES ENVIRONMENT "${bpr_public_path_fixture_environment};BPR_FIND_RENDER_ROOT=${PROJECT_BINARY_DIR}/source-pr-search-scope-renders" TIMEOUT 120 PASS_REGULAR_EXPRESSION "SOURCE_PR_FIND_SCOPE_PATH_OK")
# RFC0079 ordinary CLI gestures retain exact fixture grants and strict capability.
# [[BPR-1791]]: on every platform that composes the CLI way in.
if(APPLE OR WIN32 OR CMAKE_SYSTEM_NAME STREQUAL "Linux")
    bpr_add_network_isolated_test(NAME application_review_submission_cli_ordinary
        WINDOWS_UNCONTAINED
        COMMAND test_better_pull_review_review_submission_composition_public_path --cli)
    set_tests_properties(application_review_submission_cli_ordinary PROPERTIES
        ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 120
        PASS_REGULAR_EXPRESSION "review-submission-composition:pass")
    # [[BPR-1502]]: reconnect writes a draft, restarts and reconnects through gh.
    foreach(course IN ITEMS native stop reconnect)
        bpr_add_network_isolated_test(NAME application_review_tour_cli_ordinary_${course}
            WINDOWS_UNCONTAINED
            COMMAND test_review_tour_publication_public_path --cli ${course})
        set_tests_properties(application_review_tour_cli_ordinary_${course} PROPERTIES
            ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 180
            PASS_REGULAR_EXPRESSION "review-tour-publication:.*:pass")
    endforeach()
endif()

# RFC0077 full public cold/warm corpus and navigation/cancellation budgets.
bpr_add_executable(test_source_pr_search_performance source_pr_search_performance_tests.cpp)
target_link_libraries(test_source_pr_search_performance PRIVATE BetterPullReview::Composition)
if(WIN32)
    target_link_libraries(test_source_pr_search_performance PRIVATE psapi)
endif()
target_compile_definitions(test_source_pr_search_performance PRIVATE BPR_BUILD_TESTING=1 BPR_SEARCH_PERFORMANCE_THRESHOLDS="${PROJECT_SOURCE_DIR}/tests/fixtures/source-search/regression-v1.json")
target_compile_features(test_source_pr_search_performance PRIVATE cxx_std_23)
bpr_enable_hardening(test_source_pr_search_performance)
bpr_enable_warnings(test_source_pr_search_performance)
bpr_add_network_isolated_test(NAME application_source_pr_search_performance WINDOWS_UNCONTAINED COMMAND test_source_pr_search_performance)
set_tests_properties(application_source_pr_search_performance PROPERTIES ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 120 PASS_REGULAR_EXPRESSION "SOURCE_PR_SEARCH_PERFORMANCE_OK")

foreach(bpr_pr_find_scale IN ITEMS 1.25 2.0)
    string(REPLACE "." "_" bpr_pr_find_scale_name "${bpr_pr_find_scale}")
    bpr_add_network_isolated_test(NAME application_source_pr_find_scale_${bpr_pr_find_scale_name} WINDOWS_UNCONTAINED COMMAND test_source_pr_find_public_path)
    set_tests_properties(application_source_pr_find_scale_${bpr_pr_find_scale_name} PROPERTIES ENVIRONMENT "${bpr_public_path_fixture_environment};QT_SCALE_FACTOR=${bpr_pr_find_scale};BPR_FIND_RENDER_ROOT=${PROJECT_BINARY_DIR}/source-pr-find-renders-${bpr_pr_find_scale_name}" TIMEOUT 120 PASS_REGULAR_EXPRESSION "SOURCE_PR_FIND_PUBLIC_PATH_OK")
endforeach()

if(UNIX)
    bpr_add_network_isolated_test(NAME application_source_pr_search_retry WINDOWS_UNCONTAINED COMMAND test_source_pr_search_scope_path --read-failure)
    set_tests_properties(application_source_pr_search_retry PROPERTIES ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 120 PASS_REGULAR_EXPRESSION "SOURCE_PR_FIND_RETRY_PATH_OK")
endif()
# [[BPR-1576]]. Panes say when their data is not ready: Home's first find and
# the Overview opening section by section, on a slow fixture network.
bpr_add_executable(test_pending_states_public_path pending_states_public_path_tests.cpp)
target_link_libraries(test_pending_states_public_path PRIVATE BetterPullReview::Composition BetterPullReview::SQLite3)
target_compile_definitions(test_pending_states_public_path PRIVATE BPR_BUILD_TESTING=1)
target_compile_features(test_pending_states_public_path PRIVATE cxx_std_23)
bpr_enable_hardening(test_pending_states_public_path)
bpr_enable_warnings(test_pending_states_public_path)
bpr_add_network_isolated_test(NAME application_pending_states_public_path WINDOWS_UNCONTAINED COMMAND test_pending_states_public_path)
# [[BPR-2195]]. A failed run keeps the host's diagnostic log here: the
# network-isolation runner points TMPDIR into a root it removes.
set_tests_properties(application_pending_states_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment};BPR_COURSE_LOG_ROOT=${CMAKE_CURRENT_BINARY_DIR}/course-logs" TIMEOUT 400
    PASS_REGULAR_EXPRESSION "pending-states-public-path:pass")

# [[BPR-2317]]. The first accepted overview can take a file gesture before
# its epoch is installed. Use a fresh fixture with no prior Git catalogue.
bpr_add_network_isolated_test(NAME application_initial_epoch_file_path WINDOWS_UNCONTAINED
    COMMAND test_pending_states_public_path --initial-epoch-click)
set_tests_properties(application_initial_epoch_file_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment};BPR_COURSE_LOG_ROOT=${CMAKE_CURRENT_BINARY_DIR}/course-logs" TIMEOUT 180
    PASS_REGULAR_EXPRESSION "pending-states-public-path:pass")

# [[BPR-1842]]. Opening a pull request becomes usable as its parts arrive: the
# title row and the Overview's file table before the accepted review, on a
# fixture network that holds every read as long as gh takes for one.
bpr_add_executable(test_progressive_open_public_path progressive_open_public_path_tests.cpp)
target_link_libraries(test_progressive_open_public_path PRIVATE BetterPullReview::Composition BetterPullReview::SQLite3)
target_compile_definitions(test_progressive_open_public_path PRIVATE BPR_BUILD_TESTING=1)
target_compile_features(test_progressive_open_public_path PRIVATE cxx_std_23)
bpr_enable_hardening(test_progressive_open_public_path)
bpr_enable_warnings(test_progressive_open_public_path)
bpr_add_network_isolated_test(NAME application_progressive_open_public_path WINDOWS_UNCONTAINED COMMAND test_progressive_open_public_path)
set_tests_properties(application_progressive_open_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 300
    PASS_REGULAR_EXPRESSION "progressive-open-public-path:pass")

# [[BPR-1871]]. A file opened while its pull request's clone is still on its way
# says it is loading that file, never "No file open", and shows by itself once
# the clone lands.
bpr_add_executable(test_file_open_while_loading_public_path file_open_while_loading_public_path_tests.cpp)
target_link_libraries(test_file_open_while_loading_public_path PRIVATE BetterPullReview::Composition BetterPullReview::SQLite3)
target_compile_definitions(test_file_open_while_loading_public_path PRIVATE BPR_BUILD_TESTING=1)
target_compile_features(test_file_open_while_loading_public_path PRIVATE cxx_std_23)
bpr_enable_hardening(test_file_open_while_loading_public_path)
bpr_enable_warnings(test_file_open_while_loading_public_path)
bpr_add_network_isolated_test(NAME application_file_open_while_loading_public_path WINDOWS_UNCONTAINED COMMAND test_file_open_while_loading_public_path)
set_tests_properties(application_file_open_while_loading_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 300
    PASS_REGULAR_EXPRESSION "file-open-while-loading-public-path:pass")
# The same course with a clone that fails: the file says why in its place.
bpr_add_network_isolated_test(NAME application_file_open_while_loading_failure_public_path WINDOWS_UNCONTAINED COMMAND test_file_open_while_loading_public_path --clone-fails)
set_tests_properties(application_file_open_while_loading_failure_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 300
    PASS_REGULAR_EXPRESSION "file-open-while-loading-public-path:pass")

# [[BPR-1851]]. A pull request's refresh brings the file on screen up to date
# first: the reply on its thread arrives before the refresh's remaining reads,
# its comparison stays on screen, and it is not washed over once fresh.
bpr_add_executable(test_refresh_current_file_public_path refresh_current_file_public_path_tests.cpp)
target_link_libraries(test_refresh_current_file_public_path PRIVATE BetterPullReview::Composition BetterPullReview::SQLite3)
target_compile_definitions(test_refresh_current_file_public_path PRIVATE BPR_BUILD_TESTING=1)
target_compile_features(test_refresh_current_file_public_path PRIVATE cxx_std_23)
bpr_enable_hardening(test_refresh_current_file_public_path)
bpr_enable_warnings(test_refresh_current_file_public_path)
bpr_add_network_isolated_test(NAME application_refresh_current_file_public_path WINDOWS_UNCONTAINED COMMAND test_refresh_current_file_public_path)
set_tests_properties(application_refresh_current_file_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 300
    PASS_REGULAR_EXPRESSION "refresh-current-file-public-path:pass")

# [[BPR-1848]]. Coming back to Home from a pull request shows a usable Home at
# once and keeps it usable while any refresh runs, on a fixture network that
# holds every account read as long as gh takes for one.
bpr_add_executable(test_home_return_public_path home_return_public_path_tests.cpp)
target_link_libraries(test_home_return_public_path PRIVATE BetterPullReview::Composition BetterPullReview::SQLite3)
target_compile_definitions(test_home_return_public_path PRIVATE BPR_BUILD_TESTING=1)
target_compile_features(test_home_return_public_path PRIVATE cxx_std_23)
bpr_enable_hardening(test_home_return_public_path)
bpr_enable_warnings(test_home_return_public_path)
bpr_add_network_isolated_test(NAME application_home_return_public_path WINDOWS_UNCONTAINED COMMAND test_home_return_public_path)
set_tests_properties(application_home_return_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 300
    PASS_REGULAR_EXPRESSION "home-return-public-path:pass")

# [[RFC-BPR-0105]]. A long session opening pull requests from Home in one
# window: a submission always ends in a stated condition, another pull
# request's work does not hold it, and each review opens fresh: [[BPR-2505]],
# on Overview's Status, never the tab the last pull request was left on.
bpr_add_executable(test_dependable_session_public_path dependable_session_public_path_tests.cpp)
target_link_libraries(test_dependable_session_public_path PRIVATE BetterPullReview::Composition BetterPullReview::SQLite3)
target_compile_definitions(test_dependable_session_public_path PRIVATE BPR_BUILD_TESTING=1)
target_compile_features(test_dependable_session_public_path PRIVATE cxx_std_23)
bpr_enable_hardening(test_dependable_session_public_path)
bpr_enable_warnings(test_dependable_session_public_path)
bpr_add_network_isolated_test(NAME application_dependable_session_public_path WINDOWS_UNCONTAINED COMMAND test_dependable_session_public_path)
set_tests_properties(application_dependable_session_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 300
    PASS_REGULAR_EXPRESSION "dependable-session-public-path:pass")

# RFC-BPR-0124 AC08 ([[BPR-2112]]). Approve on another pull request, in a
# second window, completes while Push and post replies' reply step runs.
bpr_add_executable(test_feedback_response_across_windows_public_path feedback_response_across_windows_public_path_tests.cpp)
target_link_libraries(test_feedback_response_across_windows_public_path PRIVATE BetterPullReview::Composition BetterPullReview::SQLite3)
target_compile_definitions(test_feedback_response_across_windows_public_path PRIVATE BPR_BUILD_TESTING=1)
target_compile_features(test_feedback_response_across_windows_public_path PRIVATE cxx_std_23)
bpr_enable_hardening(test_feedback_response_across_windows_public_path)
bpr_enable_warnings(test_feedback_response_across_windows_public_path)
bpr_add_network_isolated_test(NAME application_feedback_response_across_windows_public_path WINDOWS_UNCONTAINED COMMAND test_feedback_response_across_windows_public_path)
set_tests_properties(application_feedback_response_across_windows_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 300
    PASS_REGULAR_EXPRESSION "feedback-response-across-windows-public-path:pass")

# [[BPR-1865]]. Home's fuzzy filter through the composed application: Command-F,
# a number, a title word, an author, nothing, Escape twice, typing from the
# list, and Return opening the current result; no filtering reads GitHub.
bpr_add_executable(test_home_filter_public_path home_filter_public_path_tests.cpp)
target_link_libraries(test_home_filter_public_path PRIVATE BetterPullReview::Composition BetterPullReview::SQLite3)
target_compile_definitions(test_home_filter_public_path PRIVATE BPR_BUILD_TESTING=1)
target_compile_features(test_home_filter_public_path PRIVATE cxx_std_23)
bpr_enable_hardening(test_home_filter_public_path)
bpr_enable_warnings(test_home_filter_public_path)
bpr_add_network_isolated_test(NAME application_home_filter_public_path WINDOWS_UNCONTAINED COMMAND test_home_filter_public_path)
set_tests_properties(application_home_filter_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 300
    PASS_REGULAR_EXPRESSION "home-filter-public-path:pass")

# [[RFC-BPR-0098]]. Home says whose move each of my pull requests is: ten
# pull requests of mine, one per next move, through the composed application.
bpr_add_executable(test_home_next_move_public_path home_next_move_public_path_tests.cpp)
target_link_libraries(test_home_next_move_public_path PRIVATE BetterPullReview::Composition BetterPullReview::SQLite3)
target_compile_definitions(test_home_next_move_public_path PRIVATE BPR_BUILD_TESTING=1)
target_compile_features(test_home_next_move_public_path PRIVATE cxx_std_23)
bpr_enable_hardening(test_home_next_move_public_path)
bpr_enable_warnings(test_home_next_move_public_path)
bpr_add_network_isolated_test(NAME application_home_next_move_public_path WINDOWS_UNCONTAINED COMMAND test_home_next_move_public_path)
set_tests_properties(application_home_next_move_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 300
    PASS_REGULAR_EXPRESSION "home-next-move-public-path:pass")

# RFC-BPR-0138 ([[BPR-2552]]). Babysitting through the composed application:
# starting sends nothing, the first read raises nothing, a failed required
# check raises one metadata-only notification, once, and its click opens the
# pull request.
bpr_add_executable(test_babysitting_public_path babysitting_public_path_tests.cpp)
target_link_libraries(test_babysitting_public_path PRIVATE BetterPullReview::Composition BetterPullReview::SQLite3)
target_compile_definitions(test_babysitting_public_path PRIVATE BPR_BUILD_TESTING=1)
target_compile_features(test_babysitting_public_path PRIVATE cxx_std_23)
bpr_enable_hardening(test_babysitting_public_path)
bpr_enable_warnings(test_babysitting_public_path)
bpr_add_network_isolated_test(NAME application_babysitting_public_path WINDOWS_UNCONTAINED COMMAND test_babysitting_public_path)
set_tests_properties(application_babysitting_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 300
    PASS_REGULAR_EXPRESSION "babysitting-public-path:pass")

# [[BPR-2557]]. The owner, 2026-12-09: the Babysitting section shows at once
# on startup from the stored babysat set, before any GitHub read ends.
bpr_add_executable(test_babysitting_startup babysitting_startup_tests.cpp)
target_link_libraries(test_babysitting_startup PRIVATE BetterPullReview::Composition BetterPullReview::SQLite3)
target_compile_definitions(test_babysitting_startup PRIVATE BPR_BUILD_TESTING=1)
target_compile_features(test_babysitting_startup PRIVATE cxx_std_23)
bpr_enable_hardening(test_babysitting_startup)
bpr_enable_warnings(test_babysitting_startup)
bpr_add_network_isolated_test(NAME application_babysitting_startup WINDOWS_UNCONTAINED COMMAND test_babysitting_startup)
set_tests_properties(application_babysitting_startup PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 300
    PASS_REGULAR_EXPRESSION "babysitting-startup:pass")

# [[BPR-2048]] [[BPR-2049]]. One pull request too large to read fails no
# refresh and opens to a card naming what was too large; a reviewed row back
# for new commits keeps its verdict chip and offers no Seen or Approve again
# ([[BPR-2217]]); with --approve-again the review's Approve reads Approve again.
bpr_add_executable(test_home_oversized_public_path home_oversized_public_path_tests.cpp)
if(APPLE)
    # Renders for the owner's looks are native with BPR_NATIVE_LOOK=1.
    target_sources(test_home_oversized_public_path PRIVATE "${PROJECT_SOURCE_DIR}/tests/adapters_qt/native_look_startup.cpp")
endif()
target_link_libraries(test_home_oversized_public_path PRIVATE BetterPullReview::Composition BetterPullReview::SQLite3)
target_compile_definitions(test_home_oversized_public_path PRIVATE BPR_BUILD_TESTING=1)
target_compile_features(test_home_oversized_public_path PRIVATE cxx_std_23)
bpr_enable_hardening(test_home_oversized_public_path)
bpr_enable_warnings(test_home_oversized_public_path)
bpr_add_network_isolated_test(NAME application_home_oversized_public_path WINDOWS_UNCONTAINED COMMAND test_home_oversized_public_path)
set_tests_properties(application_home_oversized_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 300
    PASS_REGULAR_EXPRESSION "home-oversized-public-path:pass")
bpr_add_network_isolated_test(NAME application_home_approve_again_public_path WINDOWS_UNCONTAINED COMMAND test_home_oversized_public_path --approve-again)
set_tests_properties(application_home_approve_again_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 300
    PASS_REGULAR_EXPRESSION "home-oversized-public-path:pass")
# [[BPR-2217]]. Seen and Approve again are the review's: the review of an
# approval with new commits offers Seen beside Approve, which submits nothing
# and leaves the review up to date.
bpr_add_network_isolated_test(NAME application_review_seen_public_path WINDOWS_UNCONTAINED COMMAND test_home_oversized_public_path --seen)
set_tests_properties(application_review_seen_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 300
    PASS_REGULAR_EXPRESSION "home-oversized-public-path:pass")
# [[BPR-2249]]. A recorded Seen leaves the review as Approve does: with
# Approve's finish choice unticked it returns to the pull request; a Seen the
# store does not keep stays open and says so.
bpr_add_network_isolated_test(NAME application_review_seen_stays_public_path WINDOWS_UNCONTAINED COMMAND test_home_oversized_public_path --seen-stays)
set_tests_properties(application_review_seen_stays_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 300
    PASS_REGULAR_EXPRESSION "home-oversized-public-path:pass")
bpr_add_network_isolated_test(NAME application_review_seen_fails_public_path WINDOWS_UNCONTAINED COMMAND test_home_oversized_public_path --seen-fails)
set_tests_properties(application_review_seen_fails_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 300
    PASS_REGULAR_EXPRESSION "home-oversized-public-path:pass")
# [[BPR-2513]]. The bar's Seen shows while the pull request opened from Home is
# still loading; a press then waits for the review and finishes as Seen does.
bpr_add_network_isolated_test(NAME application_review_seen_early_public_path WINDOWS_UNCONTAINED COMMAND test_home_oversized_public_path --seen-early)
set_tests_properties(application_review_seen_early_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 300
    PASS_REGULAR_EXPRESSION "home-oversized-public-path:pass")

# [[BPR-1575]]. Refresh made visible on the pull request and on Home, through
# the composed application with slow, changed, unchanged, offline and
# rate-limited refreshes on the fixture network.
bpr_add_executable(test_refresh_feedback_public_path refresh_feedback_public_path_tests.cpp)
target_link_libraries(test_refresh_feedback_public_path PRIVATE BetterPullReview::Composition BetterPullReview::SQLite3)
target_compile_definitions(test_refresh_feedback_public_path PRIVATE BPR_BUILD_TESTING=1)
target_compile_features(test_refresh_feedback_public_path PRIVATE cxx_std_23)
bpr_enable_hardening(test_refresh_feedback_public_path)
bpr_enable_warnings(test_refresh_feedback_public_path)
bpr_add_network_isolated_test(NAME application_refresh_feedback_public_path WINDOWS_UNCONTAINED COMMAND test_refresh_feedback_public_path)
set_tests_properties(application_refresh_feedback_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 300
    PASS_REGULAR_EXPRESSION "refresh-feedback-public-path:pass")

# [[BPR-1867]]. The open pull request picks up new activity by itself: an
# activity poll's hand-off rereads the shown pull request in place, waits while
# the reviewer writes, and coming back reads an aged one again.
bpr_add_executable(test_open_pull_request_activity_public_path open_pull_request_activity_public_path_tests.cpp)
target_link_libraries(test_open_pull_request_activity_public_path PRIVATE BetterPullReview::Composition BetterPullReview::SQLite3)
target_compile_definitions(test_open_pull_request_activity_public_path PRIVATE BPR_BUILD_TESTING=1)
target_compile_features(test_open_pull_request_activity_public_path PRIVATE cxx_std_23)
bpr_enable_hardening(test_open_pull_request_activity_public_path)
bpr_enable_warnings(test_open_pull_request_activity_public_path)
bpr_add_network_isolated_test(NAME application_open_pull_request_activity_public_path WINDOWS_UNCONTAINED COMMAND test_open_pull_request_activity_public_path)
set_tests_properties(application_open_pull_request_activity_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 300
    PASS_REGULAR_EXPRESSION "open-pull-request-activity-public-path:pass")

# [[BPR-1601]]. Singleton read state through Discuss, Threads, Status and restart.
bpr_add_executable(test_conversation_read_public_path conversation_read_public_path_tests.cpp)
target_link_libraries(test_conversation_read_public_path PRIVATE BetterPullReview::Composition)
target_compile_definitions(test_conversation_read_public_path PRIVATE BPR_BUILD_TESTING=1)
target_compile_features(test_conversation_read_public_path PRIVATE cxx_std_23)
bpr_enable_hardening(test_conversation_read_public_path)
bpr_enable_warnings(test_conversation_read_public_path)
bpr_add_network_isolated_test(NAME application_conversation_read_public_path WINDOWS_UNCONTAINED
    COMMAND test_conversation_read_public_path)
set_tests_properties(application_conversation_read_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment};BPR_CONVERSATION_RENDER_ROOT=${PROJECT_BINARY_DIR}/conversation-renders" TIMEOUT 180
    PASS_REGULAR_EXPRESSION "CONVERSATION_READ_PUBLIC_PATH_OK")

# [[BPR-2171]]. Discuss on a busy pull request: the column, files once with
# folds, the review's verdict on its own comment, Fold bots, Mark as bot and
# Only this file; renders at three sizes (native with BPR_NATIVE_LOOK=1).
bpr_add_executable(test_discuss_busy_public_path discuss_busy_public_path.cpp)
if(APPLE)
    target_sources(test_discuss_busy_public_path PRIVATE "${PROJECT_SOURCE_DIR}/tests/adapters_qt/native_look_startup.cpp")
endif()
target_link_libraries(test_discuss_busy_public_path PRIVATE BetterPullReview::Composition)
target_compile_definitions(test_discuss_busy_public_path PRIVATE BPR_BUILD_TESTING=1)
target_compile_features(test_discuss_busy_public_path PRIVATE cxx_std_23)
bpr_enable_hardening(test_discuss_busy_public_path)
bpr_enable_warnings(test_discuss_busy_public_path)
bpr_add_network_isolated_test(NAME application_discuss_busy_public_path WINDOWS_UNCONTAINED
    COMMAND test_discuss_busy_public_path)
set_tests_properties(application_discuss_busy_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment};BPR_DISCUSS_RENDER_ROOT=${PROJECT_BINARY_DIR}/discuss-busy-renders" TIMEOUT 180
    PASS_REGULAR_EXPRESSION "DISCUSS_BUSY_PUBLIC_PATH_OK")

# RFC-BPR-0146 Stage 3 ([[BPR-2578]]). Every filter in both layouts: each of
# Find, Label, Show, Replies to you, Threads you're in and File changes what Tree
# and Cards list, and under combinations of the bar's filters both list the
# same conversations, save the bot runs Cards folds; my draft and Local comment
# are notes in Cards. On conversations-v1 and on bot-threads-v1.
bpr_add_executable(test_discuss_every_filter_public_path discuss_every_filter_public_path.cpp)
target_link_libraries(test_discuss_every_filter_public_path PRIVATE BetterPullReview::Composition)
target_compile_definitions(test_discuss_every_filter_public_path PRIVATE BPR_BUILD_TESTING=1)
target_compile_features(test_discuss_every_filter_public_path PRIVATE cxx_std_23)
bpr_enable_hardening(test_discuss_every_filter_public_path)
bpr_enable_warnings(test_discuss_every_filter_public_path)
foreach(bpr_every_filter_fixture IN ITEMS conversations-v1 bot-threads-v1)
    string(REPLACE "-" "_" bpr_every_filter_name "${bpr_every_filter_fixture}")
    bpr_add_network_isolated_test(NAME application_discuss_every_filter_public_path_${bpr_every_filter_name} WINDOWS_UNCONTAINED
        COMMAND test_discuss_every_filter_public_path ${bpr_every_filter_fixture})
    set_tests_properties(application_discuss_every_filter_public_path_${bpr_every_filter_name} PROPERTIES
        ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 600
        PASS_REGULAR_EXPRESSION "DISCUSS_EVERY_FILTER_PUBLIC_PATH_OK")
endforeach()

# RFC-BPR-0146 ([[BPR-2576]]). Discuss is one page: List and Cards share the
# page's ground, the bar's place and height, the switch's place and the column
# the threads are read in, in every theme; a thread open under its row is drawn
# once. Renders each layout and theme (native with BPR_NATIVE_LOOK=1).
bpr_add_executable(test_discuss_one_page_public_path discuss_one_page_public_path.cpp)
if(APPLE)
    target_sources(test_discuss_one_page_public_path PRIVATE "${PROJECT_SOURCE_DIR}/tests/adapters_qt/native_look_startup.cpp")
endif()
target_link_libraries(test_discuss_one_page_public_path PRIVATE BetterPullReview::Composition)
target_compile_definitions(test_discuss_one_page_public_path PRIVATE BPR_BUILD_TESTING=1)
target_compile_features(test_discuss_one_page_public_path PRIVATE cxx_std_23)
bpr_enable_hardening(test_discuss_one_page_public_path)
bpr_enable_warnings(test_discuss_one_page_public_path)
foreach(bpr_discuss_one_page_scale IN ITEMS 100 200)
    math(EXPR bpr_discuss_one_page_factor "${bpr_discuss_one_page_scale} / 100")
    bpr_add_network_isolated_test(NAME application_discuss_one_page_public_path_scale_${bpr_discuss_one_page_scale} WINDOWS_UNCONTAINED
        COMMAND test_discuss_one_page_public_path)
    set_tests_properties(application_discuss_one_page_public_path_scale_${bpr_discuss_one_page_scale} PROPERTIES
        ENVIRONMENT "${bpr_public_path_fixture_environment};QT_SCALE_FACTOR=${bpr_discuss_one_page_factor};BPR_DISCUSS_ONE_PAGE_RENDER_ROOT=${PROJECT_BINARY_DIR}/discuss-one-page-renders" TIMEOUT 240
        PASS_REGULAR_EXPRESSION "DISCUSS_ONE_PAGE_PUBLIC_PATH_OK")
endforeach()
if(APPLE)
    # Under the macOS style, which lays a tool button and a combo box out by
    # rectangles of its own: Cards' bar was 6 taller than List's there and
    # nowhere else. The window is kept off the screen (native_look_startup).
    bpr_add_network_isolated_test(NAME application_discuss_one_page_public_path_macos_style WINDOWS_UNCONTAINED
        COMMAND test_discuss_one_page_public_path)
    set_tests_properties(application_discuss_one_page_public_path_macos_style PROPERTIES
        ENVIRONMENT "${bpr_public_path_fixture_environment};QT_QPA_PLATFORM=cocoa;QT_MAC_DISABLE_FOREGROUND_APPLICATION_TRANSFORM=1;BPR_NATIVE_LOOK=1;BPR_DISCUSS_ONE_PAGE_RENDER_ROOT=${PROJECT_BINARY_DIR}/discuss-one-page-renders"
        TIMEOUT 240
        PASS_REGULAR_EXPRESSION "DISCUSS_ONE_PAGE_PUBLIC_PATH_OK")
endif()

# The replies to me that still wait (unread, not resolved, not answered by
# me): the Overview's row counts them and opens Discuss on exactly their
# threads with Replies to you on; a resolve, reads through next new comment
# and a thread the filter would hide move both. Renders each state into
# BPR_REPLIES_RENDER_ROOT (native with BPR_NATIVE_LOOK=1).
bpr_add_executable(test_replies_to_me_public_path replies_to_me_public_path.cpp)
if(APPLE)
    target_sources(test_replies_to_me_public_path PRIVATE "${PROJECT_SOURCE_DIR}/tests/adapters_qt/native_look_startup.cpp")
endif()
target_link_libraries(test_replies_to_me_public_path PRIVATE BetterPullReview::Composition)
target_compile_definitions(test_replies_to_me_public_path PRIVATE BPR_BUILD_TESTING=1)
target_compile_features(test_replies_to_me_public_path PRIVATE cxx_std_23)
bpr_enable_hardening(test_replies_to_me_public_path)
bpr_enable_warnings(test_replies_to_me_public_path)
bpr_add_network_isolated_test(NAME application_replies_to_me_public_path WINDOWS_UNCONTAINED
    COMMAND test_replies_to_me_public_path)
set_tests_properties(application_replies_to_me_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment};BPR_REPLIES_RENDER_ROOT=${PROJECT_BINARY_DIR}/replies-to-me-renders" TIMEOUT 180
    PASS_REGULAR_EXPRESSION "REPLIES_TO_ME_PUBLIC_PATH_OK")

# RFC-BPR-0145 AC07 ([[BPR-2573]]). The replies view through the composed
# window, on a pull request I authored and one I review: every unsent reply on
# one sheet, edited in place, held back and discarded, walked by the keyboard;
# nothing sent. Renders into BPR_REPLIES_VIEW_RENDER_ROOT.
bpr_add_executable(test_replies_view_public_path replies_view_public_path.cpp)
if(APPLE)
    target_sources(test_replies_view_public_path PRIVATE "${PROJECT_SOURCE_DIR}/tests/adapters_qt/native_look_startup.cpp")
endif()
target_link_libraries(test_replies_view_public_path PRIVATE BetterPullReview::Composition)
target_compile_definitions(test_replies_view_public_path PRIVATE BPR_BUILD_TESTING=1)
target_compile_features(test_replies_view_public_path PRIVATE cxx_std_23)
bpr_enable_hardening(test_replies_view_public_path)
bpr_enable_warnings(test_replies_view_public_path)
bpr_add_network_isolated_test(NAME application_replies_view_public_path WINDOWS_UNCONTAINED
    COMMAND test_replies_view_public_path)
set_tests_properties(application_replies_view_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment};BPR_REPLIES_VIEW_RENDER_ROOT=${PROJECT_BINARY_DIR}/replies-view-renders" TIMEOUT 240
    PASS_REGULAR_EXPRESSION "REPLIES_VIEW_PUBLIC_PATH_OK")

# [[BPR-2471]]. threads-im-in-v1: Discuss's Threads you're in lists exactly the
# viewer's threads, outdated and resolved ones included; Hide resolved beside
# it leaves the open ones; next new keeps both; a stranger's thread asked for
# turns it off with a notice. Renders into BPR_THREADS_IM_IN_RENDER_ROOT.
bpr_add_executable(test_threads_im_in_public_path threads_im_in_public_path.cpp)
if(APPLE)
    target_sources(test_threads_im_in_public_path PRIVATE "${PROJECT_SOURCE_DIR}/tests/adapters_qt/native_look_startup.cpp")
endif()
target_link_libraries(test_threads_im_in_public_path PRIVATE BetterPullReview::Composition)
target_compile_definitions(test_threads_im_in_public_path PRIVATE BPR_BUILD_TESTING=1)
target_compile_features(test_threads_im_in_public_path PRIVATE cxx_std_23)
bpr_enable_hardening(test_threads_im_in_public_path)
bpr_enable_warnings(test_threads_im_in_public_path)
bpr_add_network_isolated_test(NAME application_threads_im_in_public_path WINDOWS_UNCONTAINED
    COMMAND test_threads_im_in_public_path)
set_tests_properties(application_threads_im_in_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment};BPR_THREADS_IM_IN_RENDER_ROOT=${PROJECT_BINARY_DIR}/threads-im-in-renders" TIMEOUT 180
    PASS_REGULAR_EXPRESSION "THREADS_IM_IN_PUBLIC_PATH_OK")

# RFC-BPR-0127 ([[BPR-2157]], [[BPR-2158]]): Local comments through the
# composed window and the Comments drawer; the sends that must not carry them.
bpr_add_executable(test_local_comments_composition_public_path local_comments_composition_public_path.cpp)
target_link_libraries(test_local_comments_composition_public_path PRIVATE BetterPullReview::Composition)
target_compile_definitions(test_local_comments_composition_public_path PRIVATE BPR_BUILD_TESTING=1)
target_compile_features(test_local_comments_composition_public_path PRIVATE cxx_std_23)
bpr_enable_hardening(test_local_comments_composition_public_path)
bpr_enable_warnings(test_local_comments_composition_public_path)
bpr_add_network_isolated_test(NAME application_local_comments_composition_public_path WINDOWS_UNCONTAINED
    COMMAND test_local_comments_composition_public_path)
set_tests_properties(application_local_comments_composition_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 240
    PASS_REGULAR_EXPRESSION "LOCAL_COMMENTS_COMPOSITION_OK")

# RFC-BPR-0127 ([[BPR-2159]]): Local comments found and counted through the
# composed window: Threads' state filter, Overview's Local chip and My review,
# Finish your review's Local line and Keep Local.
bpr_add_executable(test_local_comments_found_public_path local_comments_found_public_path.cpp)
target_link_libraries(test_local_comments_found_public_path PRIVATE BetterPullReview::Composition)
target_compile_definitions(test_local_comments_found_public_path PRIVATE BPR_BUILD_TESTING=1)
target_compile_features(test_local_comments_found_public_path PRIVATE cxx_std_23)
bpr_enable_hardening(test_local_comments_found_public_path)
bpr_enable_warnings(test_local_comments_found_public_path)
bpr_add_network_isolated_test(NAME application_local_comments_found_public_path WINDOWS_UNCONTAINED
    COMMAND test_local_comments_found_public_path)
set_tests_properties(application_local_comments_found_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 240
    PASS_REGULAR_EXPRESSION "LOCAL_COMMENTS_FOUND_OK")

# RFC-BPR-0086: the menu, profile host, local inventory and fixed native window.
bpr_add_executable(test_insights_public_path insights_public_path_tests.cpp)
target_link_libraries(test_insights_public_path PRIVATE BetterPullReview::Composition BetterPullReview::SQLite3)
target_compile_definitions(test_insights_public_path PRIVATE BPR_BUILD_TESTING=1)
bpr_enable_hardening(test_insights_public_path)
bpr_enable_warnings(test_insights_public_path)
bpr_add_network_isolated_test(NAME application_insights_public_path WINDOWS_UNCONTAINED COMMAND test_insights_public_path)
set_tests_properties(application_insights_public_path PROPERTIES ENVIRONMENT "${bpr_public_path_fixture_environment}" RUN_SERIAL TRUE TIMEOUT 120 PASS_REGULAR_EXPRESSION "insights-public-path:pass")

# RFC-BPR-0108 ([[BPR-2021]]). Prepare Pull Request… through the real window
# and the local-draft composition, on real Git repositories.
if(TARGET Git::Git)
    bpr_add_executable(test_local_draft_desktop_public_path local_draft_desktop_public_path.cpp)
    target_link_libraries(test_local_draft_desktop_public_path PRIVATE BetterPullReview::Composition BetterPullReview::SQLite3)
    target_include_directories(test_local_draft_desktop_public_path PRIVATE "${PROJECT_SOURCE_DIR}/src/app/src")
    target_compile_features(test_local_draft_desktop_public_path PRIVATE cxx_std_23)
    bpr_enable_hardening(test_local_draft_desktop_public_path)
    if(WIN32)
        target_link_libraries(test_local_draft_desktop_public_path PRIVATE advapi32 BetterPullReview::Platform)
    endif()
    bpr_enable_warnings(test_local_draft_desktop_public_path)
    bpr_add_network_isolated_test(NAME application_local_draft_desktop_public_path WINDOWS_UNCONTAINED
        COMMAND test_local_draft_desktop_public_path --git "$<TARGET_FILE:Git::Git>")
    set_tests_properties(application_local_draft_desktop_public_path PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;BPR_LOCAL_DRAFT_RENDER_DIR=${CMAKE_CURRENT_BINARY_DIR}/local-draft-desktop"
        PASS_REGULAR_EXPRESSION "local-draft-desktop-public-path:pass"
        TIMEOUT 180)
    # The owner's redesign, 2026-11-12 (RFC-BPR-0108, 0113 and 0114 as
    # amended): the local draft in the pull request window in author state,
    # through the window and composition on a real worktree and a local bare
    # "hosted" repository. Native renders with BPR_NATIVE_LOOK=1.
    bpr_add_executable(test_local_draft_author_desktop_public_path local_draft_author_desktop_public_path.cpp "${PROJECT_SOURCE_DIR}/tests/adapters_qt/native_look_startup.cpp")
    target_link_libraries(test_local_draft_author_desktop_public_path PRIVATE BetterPullReview::Composition BetterPullReview::SQLite3)
    target_include_directories(test_local_draft_author_desktop_public_path PRIVATE "${PROJECT_SOURCE_DIR}/src/app/src")
    target_compile_features(test_local_draft_author_desktop_public_path PRIVATE cxx_std_23)
    bpr_enable_hardening(test_local_draft_author_desktop_public_path)
    if(WIN32)
        target_link_libraries(test_local_draft_author_desktop_public_path PRIVATE advapi32 BetterPullReview::Platform)
    endif()
    bpr_enable_warnings(test_local_draft_author_desktop_public_path)
    bpr_add_network_isolated_test(NAME application_local_draft_author_desktop_public_path WINDOWS_UNCONTAINED
        COMMAND test_local_draft_author_desktop_public_path --git "$<TARGET_FILE:Git::Git>" --fixture "${PROJECT_SOURCE_DIR}/tests/fixtures/local-draft/make_author_worktree.sh")
    set_tests_properties(application_local_draft_author_desktop_public_path PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;BPR_LOCAL_DRAFT_RENDER_DIR=${CMAKE_CURRENT_BINARY_DIR}/local-draft-author"
        PASS_REGULAR_EXPRESSION "local-draft-author-desktop-public-path:(pass|skipped)"
        TIMEOUT 240)
    if(bpr_fixture_shell_environment)
        set_property(TEST application_local_draft_author_desktop_public_path APPEND PROPERTY ENVIRONMENT "${bpr_fixture_shell_environment}")
    endif()
    if(APPLE)
        # As the owner's window draws it, every window kept off screen: the
        # macOS style lays its controls out by less than it paints, and their
        # containers cut the rest. Every capture holds them whole.
        bpr_add_network_isolated_test(NAME application_local_draft_author_desktop_public_path_macos_style
            COMMAND test_local_draft_author_desktop_public_path --git "$<TARGET_FILE:Git::Git>" --fixture "${PROJECT_SOURCE_DIR}/tests/fixtures/local-draft/make_author_worktree.sh")
        set_tests_properties(application_local_draft_author_desktop_public_path_macos_style PROPERTIES
            ENVIRONMENT "QT_QPA_PLATFORM=cocoa;QT_MAC_DISABLE_FOREGROUND_APPLICATION_TRANSFORM=1;BPR_NATIVE_LOOK=1;BPR_LOCAL_DRAFT_RENDER_DIR=${CMAKE_CURRENT_BINARY_DIR}/local-draft-author-macos"
            PASS_REGULAR_EXPRESSION "local-draft-author-desktop-public-path:(pass|skipped)"
            TIMEOUT 240)
        if(bpr_fixture_shell_environment)
            set_property(TEST application_local_draft_author_desktop_public_path_macos_style APPEND PROPERTY ENVIRONMENT "${bpr_fixture_shell_environment}")
        endif()
    endif()
    # [[BPR-2674]], [[BPR-2677]]. Author's diff shows the current source and
    # wears a notice only when it is not current: a commit and push from a
    # pull request's worktree are followed with no press and nothing is said
    # over the diff, the window's Refresh reads the worktree, the Edit view
    # and the diff agree on the after side, and GitHub ahead of the branch is
    # one notice with Fetch and Update. A real worktree and a local bare
    # repository standing in for GitHub; no agent runs.
    bpr_add_executable(test_author_source_desktop_public_path author_source_desktop_public_path.cpp "${PROJECT_SOURCE_DIR}/tests/adapters_qt/native_look_startup.cpp")
    target_link_libraries(test_author_source_desktop_public_path PRIVATE BetterPullReview::Composition BetterPullReview::SQLite3)
    target_include_directories(test_author_source_desktop_public_path PRIVATE "${PROJECT_SOURCE_DIR}/src/app/src")
    target_compile_features(test_author_source_desktop_public_path PRIVATE cxx_std_23)
    bpr_enable_hardening(test_author_source_desktop_public_path)
    if(WIN32)
        target_link_libraries(test_author_source_desktop_public_path PRIVATE advapi32 BetterPullReview::Platform)
    endif()
    bpr_enable_warnings(test_author_source_desktop_public_path)
    bpr_add_network_isolated_test(NAME application_author_source_desktop_public_path WINDOWS_UNCONTAINED
        COMMAND test_author_source_desktop_public_path --git "$<TARGET_FILE:Git::Git>")
    set_tests_properties(application_author_source_desktop_public_path PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;BPR_LOCAL_DRAFT_RENDER_DIR=${CMAKE_CURRENT_BINARY_DIR}/author-source-desktop"
        PASS_REGULAR_EXPRESSION "author-source-desktop-public-path:(pass|skipped)"
        TIMEOUT 240)
    # The looks the owner judges reach their state under `--check`.
    foreach(look IN ITEMS current behind github-ahead)
        bpr_add_network_isolated_test(NAME application_author_source_look_${look} WINDOWS_UNCONTAINED
            COMMAND test_author_source_desktop_public_path --git "$<TARGET_FILE:Git::Git>" --look "${look}" --check)
        set_tests_properties(application_author_source_look_${look} PROPERTIES
            ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
            PASS_REGULAR_EXPRESSION "ATTENDED_SOURCE_${look}"
            TIMEOUT 240)
    endforeach()
    # RFC-BPR-0110 ([[BPR-2026]], [[BPR-2027]]). The Description and Tour
    # areas through the same window and composition, with a scripted agent.
    bpr_add_executable(test_local_draft_tour_desktop_public_path local_draft_tour_desktop_public_path.cpp "${PROJECT_SOURCE_DIR}/tests/adapters_qt/native_look_startup.cpp")
    target_link_libraries(test_local_draft_tour_desktop_public_path PRIVATE BetterPullReview::Composition BetterPullReview::SQLite3)
    target_include_directories(test_local_draft_tour_desktop_public_path PRIVATE "${PROJECT_SOURCE_DIR}/src/app/src")
    target_compile_features(test_local_draft_tour_desktop_public_path PRIVATE cxx_std_23)
    bpr_enable_hardening(test_local_draft_tour_desktop_public_path)
    if(WIN32)
        target_link_libraries(test_local_draft_tour_desktop_public_path PRIVATE advapi32 BetterPullReview::Platform)
    endif()
    bpr_enable_warnings(test_local_draft_tour_desktop_public_path)
    bpr_add_network_isolated_test(NAME application_local_draft_tour_desktop_public_path WINDOWS_UNCONTAINED
        COMMAND test_local_draft_tour_desktop_public_path --git "$<TARGET_FILE:Git::Git>")
    set_tests_properties(application_local_draft_tour_desktop_public_path PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;BPR_LOCAL_DRAFT_RENDER_DIR=${CMAKE_CURRENT_BINARY_DIR}/local-draft-tour-desktop"
        PASS_REGULAR_EXPRESSION "local-draft-tour-desktop-public-path:pass"
        TIMEOUT 180)
    # RFC-BPR-0120 ([[BPR-2189]]). Plan and run a check on a local draft, and
    # read its report, with the fixture agent, through the same window and
    # composition.
    bpr_add_executable(test_local_draft_check_desktop_public_path local_draft_check_desktop_public_path.cpp "${PROJECT_SOURCE_DIR}/tests/adapters_qt/native_look_startup.cpp")
    target_link_libraries(test_local_draft_check_desktop_public_path PRIVATE BetterPullReview::Composition BetterPullReview::SQLite3)
    target_include_directories(test_local_draft_check_desktop_public_path PRIVATE "${PROJECT_SOURCE_DIR}/src/app/src")
    target_compile_features(test_local_draft_check_desktop_public_path PRIVATE cxx_std_23)
    bpr_enable_hardening(test_local_draft_check_desktop_public_path)
    if(WIN32)
        target_link_libraries(test_local_draft_check_desktop_public_path PRIVATE advapi32 BetterPullReview::Platform)
    endif()
    bpr_enable_warnings(test_local_draft_check_desktop_public_path)
    add_dependencies(test_local_draft_check_desktop_public_path bpr_fixture_agent)
    bpr_add_network_isolated_test(NAME application_local_draft_check_desktop_public_path WINDOWS_UNCONTAINED
        COMMAND test_local_draft_check_desktop_public_path --git "$<TARGET_FILE:Git::Git>" --agent "$<TARGET_FILE:bpr_fixture_agent>")
    set_tests_properties(application_local_draft_check_desktop_public_path PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;BPR_LOCAL_DRAFT_RENDER_DIR=${CMAKE_CURRENT_BINARY_DIR}/local-draft-check-desktop"
        PASS_REGULAR_EXPRESSION "local-draft-check-desktop-public-path:pass"
        TIMEOUT 240)
    # [[BPR-2509]]. A local draft's Draft Tour says, in the tour's tab under
    # its control, that it drafts from the click, then what it proposed, a
    # failure with Try again, or that Stop stopped it; with the fixture agent.
    bpr_add_executable(test_local_draft_tour_draft_feedback_public_path local_draft_tour_draft_feedback_public_path.cpp "${PROJECT_SOURCE_DIR}/tests/adapters_qt/native_look_startup.cpp")
    target_link_libraries(test_local_draft_tour_draft_feedback_public_path PRIVATE BetterPullReview::Composition BetterPullReview::SQLite3)
    target_include_directories(test_local_draft_tour_draft_feedback_public_path PRIVATE "${PROJECT_SOURCE_DIR}/src/app/src")
    target_compile_features(test_local_draft_tour_draft_feedback_public_path PRIVATE cxx_std_23)
    bpr_enable_hardening(test_local_draft_tour_draft_feedback_public_path)
    if(WIN32)
        target_link_libraries(test_local_draft_tour_draft_feedback_public_path PRIVATE advapi32 BetterPullReview::Platform)
    endif()
    bpr_enable_warnings(test_local_draft_tour_draft_feedback_public_path)
    add_dependencies(test_local_draft_tour_draft_feedback_public_path bpr_fixture_agent)
    bpr_add_network_isolated_test(NAME application_local_draft_tour_draft_feedback_public_path WINDOWS_UNCONTAINED
        COMMAND test_local_draft_tour_draft_feedback_public_path --git "$<TARGET_FILE:Git::Git>" --agent "$<TARGET_FILE:bpr_fixture_agent>")
    set_tests_properties(application_local_draft_tour_draft_feedback_public_path PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;BPR_LOCAL_DRAFT_RENDER_DIR=${CMAKE_CURRENT_BINARY_DIR}/local-draft-tour-draft-feedback"
        PASS_REGULAR_EXPRESSION "local-draft-tour-draft-feedback-public-path:pass"
        TIMEOUT 180)
    if(APPLE)
        bpr_add_network_isolated_test(NAME application_local_draft_tour_draft_feedback_public_path_macos_style
            COMMAND test_local_draft_tour_draft_feedback_public_path --git "$<TARGET_FILE:Git::Git>" --agent "$<TARGET_FILE:bpr_fixture_agent>")
        set_tests_properties(application_local_draft_tour_draft_feedback_public_path_macos_style PROPERTIES
            ENVIRONMENT "QT_QPA_PLATFORM=cocoa;QT_MAC_DISABLE_FOREGROUND_APPLICATION_TRANSFORM=1;BPR_NATIVE_LOOK=1;BPR_LOCAL_DRAFT_RENDER_DIR=${CMAKE_CURRENT_BINARY_DIR}/local-draft-tour-draft-feedback-macos"
            PASS_REGULAR_EXPRESSION "local-draft-tour-draft-feedback-public-path:pass"
            TIMEOUT 180)
    endif()
    # RFC-BPR-0115 ([[BPR-2069]]). Review my change on a local draft, its
    # finding cards kept as Local comments, Fix and Check the fix, with the
    # fixture agent, through the same window and composition.
    bpr_add_executable(test_local_draft_self_review_desktop_public_path local_draft_self_review_desktop_public_path.cpp "${PROJECT_SOURCE_DIR}/tests/adapters_qt/native_look_startup.cpp")
    target_link_libraries(test_local_draft_self_review_desktop_public_path PRIVATE BetterPullReview::Composition BetterPullReview::SQLite3)
    target_include_directories(test_local_draft_self_review_desktop_public_path PRIVATE "${PROJECT_SOURCE_DIR}/src/app/src")
    target_compile_features(test_local_draft_self_review_desktop_public_path PRIVATE cxx_std_23)
    bpr_enable_hardening(test_local_draft_self_review_desktop_public_path)
    if(WIN32)
        target_link_libraries(test_local_draft_self_review_desktop_public_path PRIVATE advapi32 BetterPullReview::Platform)
    endif()
    bpr_enable_warnings(test_local_draft_self_review_desktop_public_path)
    add_dependencies(test_local_draft_self_review_desktop_public_path bpr_fixture_agent)
    bpr_add_network_isolated_test(NAME application_local_draft_self_review_desktop_public_path WINDOWS_UNCONTAINED
        COMMAND test_local_draft_self_review_desktop_public_path --git "$<TARGET_FILE:Git::Git>" --agent "$<TARGET_FILE:bpr_fixture_agent>")
    set_tests_properties(application_local_draft_self_review_desktop_public_path PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;BPR_LOCAL_DRAFT_RENDER_DIR=${CMAKE_CURRENT_BINARY_DIR}/local-draft-self-review-desktop"
        PASS_REGULAR_EXPRESSION "local-draft-self-review-desktop-public-path:(pass|skipped)"
        TIMEOUT 180)
    # RFC-BPR-0123 ([[BPR-2108]]). Evaluate feedback on Feedback.
    # [[BPR-2688]]. A look's check presses Quit's key through
    # QWindowSystemInterface (attended_look_quit_probe.hpp), as a platform
    # plugin delivers it, so the shortcut map sees it as it would from the
    # keyboard. Only QtGui's one versioned header directory is taken.
    if(APPLE)
        file(GLOB bpr_attended_look_qtgui_private LIST_DIRECTORIES true
            "${Qt6Gui_DIR}/../../QtGui.framework/Headers/[0-9]*.[0-9]*.[0-9]*")
    else()
        file(GLOB bpr_attended_look_qtgui_private LIST_DIRECTORIES true
            "${Qt6Gui_DIR}/../../../include/QtGui/[0-9]*.[0-9]*.[0-9]*")
    endif()
    list(LENGTH bpr_attended_look_qtgui_private bpr_attended_look_qtgui_private_count)
    if(NOT bpr_attended_look_qtgui_private_count EQUAL 1)
        message(FATAL_ERROR "Expected one versioned QtGui private header directory, found: ${bpr_attended_look_qtgui_private}")
    endif()
    function(bpr_attended_look_quit_probe target)
        target_include_directories(${target} SYSTEM PRIVATE
            "${bpr_attended_look_qtgui_private}" "${bpr_attended_look_qtgui_private}/QtGui")
    endfunction()
    bpr_add_executable(test_feedback_evaluation_desktop_public_path feedback_evaluation_desktop_public_path.cpp)
    if(APPLE)
        # A look of Feedback is drawn by Cocoa, kept off the screen (BPR_NATIVE_LOOK=1).
        target_sources(test_feedback_evaluation_desktop_public_path PRIVATE "${PROJECT_SOURCE_DIR}/tests/adapters_qt/native_look_startup.cpp")
    endif()
    target_link_libraries(test_feedback_evaluation_desktop_public_path PRIVATE BetterPullReview::Composition BetterPullReview::SQLite3)
    target_include_directories(test_feedback_evaluation_desktop_public_path PRIVATE "${PROJECT_SOURCE_DIR}/src/app/src")
    bpr_attended_look_quit_probe(test_feedback_evaluation_desktop_public_path)
    target_compile_features(test_feedback_evaluation_desktop_public_path PRIVATE cxx_std_23)
    bpr_enable_hardening(test_feedback_evaluation_desktop_public_path)
    if(WIN32)
        target_link_libraries(test_feedback_evaluation_desktop_public_path PRIVATE advapi32 BetterPullReview::Platform)
    endif()
    bpr_enable_warnings(test_feedback_evaluation_desktop_public_path)
    add_dependencies(test_feedback_evaluation_desktop_public_path bpr_fixture_agent)
    bpr_add_network_isolated_test(NAME application_feedback_evaluation_desktop_public_path WINDOWS_UNCONTAINED
        COMMAND test_feedback_evaluation_desktop_public_path --git "$<TARGET_FILE:Git::Git>" --agent "$<TARGET_FILE:bpr_fixture_agent>")
    set_tests_properties(application_feedback_evaluation_desktop_public_path PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;BPR_LOCAL_DRAFT_RENDER_DIR=${CMAKE_CURRENT_BINARY_DIR}/feedback-evaluation-desktop"
        PASS_REGULAR_EXPRESSION "feedback-evaluation-desktop-public-path:(pass|skipped)"
        TIMEOUT 180)
    # [[BPR-2688]]. Its two looks reach their state under `--check` and quit from every field.
    bpr_add_network_isolated_test(NAME application_feedback_evaluation_look_items WINDOWS_UNCONTAINED
        COMMAND test_feedback_evaluation_desktop_public_path --git "$<TARGET_FILE:Git::Git>" --agent "$<TARGET_FILE:bpr_fixture_agent>" --attended-preparation items --check)
    set_tests_properties(application_feedback_evaluation_look_items PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
        PASS_REGULAR_EXPRESSION "QUIT_FROM_FIELDS [0-9]+.*ATTENDED_FEEDBACK_items"
        TIMEOUT 240)
    bpr_add_network_isolated_test(NAME application_feedback_evaluation_look_iterated WINDOWS_UNCONTAINED
        COMMAND test_feedback_evaluation_desktop_public_path --git "$<TARGET_FILE:Git::Git>" --agent "$<TARGET_FILE:bpr_fixture_agent>" --attended-response iterated --check)
    set_tests_properties(application_feedback_evaluation_look_iterated PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
        PASS_REGULAR_EXPRESSION "QUIT_FROM_FIELDS [0-9]+.*ATTENDED_PROPOSAL_iterated"
        TIMEOUT 240)
    # RFC-BPR-0123 ([[BPR-2109]]). Fix accepted items and Check the fix.
    bpr_add_executable(test_feedback_fix_desktop_public_path feedback_fix_desktop_public_path.cpp)
    if(APPLE)
        # A look of Feedback is drawn by Cocoa, kept off the screen (BPR_NATIVE_LOOK=1).
        target_sources(test_feedback_fix_desktop_public_path PRIVATE "${PROJECT_SOURCE_DIR}/tests/adapters_qt/native_look_startup.cpp")
    endif()
    target_link_libraries(test_feedback_fix_desktop_public_path PRIVATE BetterPullReview::Composition BetterPullReview::SQLite3)
    target_include_directories(test_feedback_fix_desktop_public_path PRIVATE "${PROJECT_SOURCE_DIR}/src/app/src")
    target_compile_features(test_feedback_fix_desktop_public_path PRIVATE cxx_std_23)
    bpr_enable_hardening(test_feedback_fix_desktop_public_path)
    if(WIN32)
        target_link_libraries(test_feedback_fix_desktop_public_path PRIVATE advapi32 BetterPullReview::Platform)
    endif()
    bpr_enable_warnings(test_feedback_fix_desktop_public_path)
    add_dependencies(test_feedback_fix_desktop_public_path bpr_fixture_agent)
    bpr_add_network_isolated_test(NAME application_feedback_fix_desktop_public_path WINDOWS_UNCONTAINED
        COMMAND test_feedback_fix_desktop_public_path --git "$<TARGET_FILE:Git::Git>" --agent "$<TARGET_FILE:bpr_fixture_agent>")
    set_tests_properties(application_feedback_fix_desktop_public_path PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;BPR_LOCAL_DRAFT_RENDER_DIR=${CMAKE_CURRENT_BINARY_DIR}/feedback-fix-desktop"
        PASS_REGULAR_EXPRESSION "feedback-fix-desktop-public-path:(pass|skipped)"
        TIMEOUT 240)
    # RFC-BPR-0145 ([[BPR-2572]]). Implement's result and Iterate… on it.
    bpr_add_executable(test_feedback_result_desktop_public_path feedback_result_desktop_public_path.cpp)
    if(APPLE)
        target_sources(test_feedback_result_desktop_public_path PRIVATE "${PROJECT_SOURCE_DIR}/tests/adapters_qt/native_look_startup.cpp")
    endif()
    target_link_libraries(test_feedback_result_desktop_public_path PRIVATE BetterPullReview::Composition BetterPullReview::SQLite3)
    target_include_directories(test_feedback_result_desktop_public_path PRIVATE "${PROJECT_SOURCE_DIR}/src/app/src")
    bpr_attended_look_quit_probe(test_feedback_result_desktop_public_path)
    target_compile_features(test_feedback_result_desktop_public_path PRIVATE cxx_std_23)
    bpr_enable_hardening(test_feedback_result_desktop_public_path)
    if(WIN32)
        target_link_libraries(test_feedback_result_desktop_public_path PRIVATE advapi32 BetterPullReview::Platform)
    endif()
    bpr_enable_warnings(test_feedback_result_desktop_public_path)
    add_dependencies(test_feedback_result_desktop_public_path bpr_fixture_agent)
    bpr_add_network_isolated_test(NAME application_feedback_result_desktop_public_path WINDOWS_UNCONTAINED
        COMMAND test_feedback_result_desktop_public_path --git "$<TARGET_FILE:Git::Git>" --agent "$<TARGET_FILE:bpr_fixture_agent>")
    set_tests_properties(application_feedback_result_desktop_public_path PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;BPR_LOCAL_DRAFT_RENDER_DIR=${CMAKE_CURRENT_BINARY_DIR}/feedback-result-desktop"
        PASS_REGULAR_EXPRESSION "feedback-result-desktop-public-path:(pass|skipped)"
        TIMEOUT 240)
    # [[BPR-2688]]. Its look reaches its state under `--check` and quits from every field.
    bpr_add_network_isolated_test(NAME application_feedback_result_look_iterated WINDOWS_UNCONTAINED
        COMMAND test_feedback_result_desktop_public_path --git "$<TARGET_FILE:Git::Git>" --agent "$<TARGET_FILE:bpr_fixture_agent>" --attended-response iterated --check)
    set_tests_properties(application_feedback_result_look_iterated PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
        PASS_REGULAR_EXPRESSION "QUIT_FROM_FIELDS [0-9]+.*ATTENDED_RESULT_iterated"
        TIMEOUT 240)
    # [[BPR-2683]]. Every item decided, the yellow boxes answered: Implement, and why not when it is not.
    bpr_add_executable(test_feedback_implement_desktop_public_path feedback_implement_desktop_public_path.cpp)
    if(APPLE)
        # A look of Feedback is drawn by Cocoa, kept off the screen (BPR_NATIVE_LOOK=1).
        target_sources(test_feedback_implement_desktop_public_path PRIVATE "${PROJECT_SOURCE_DIR}/tests/adapters_qt/native_look_startup.cpp")
    endif()
    target_link_libraries(test_feedback_implement_desktop_public_path PRIVATE BetterPullReview::Composition BetterPullReview::SQLite3)
    target_include_directories(test_feedback_implement_desktop_public_path PRIVATE "${PROJECT_SOURCE_DIR}/src/app/src")
    bpr_attended_look_quit_probe(test_feedback_implement_desktop_public_path)
    target_compile_features(test_feedback_implement_desktop_public_path PRIVATE cxx_std_23)
    bpr_enable_hardening(test_feedback_implement_desktop_public_path)
    if(WIN32)
        target_link_libraries(test_feedback_implement_desktop_public_path PRIVATE advapi32 BetterPullReview::Platform)
    endif()
    bpr_enable_warnings(test_feedback_implement_desktop_public_path)
    add_dependencies(test_feedback_implement_desktop_public_path bpr_fixture_agent)
    bpr_add_network_isolated_test(NAME application_feedback_implement_desktop_public_path WINDOWS_UNCONTAINED
        COMMAND test_feedback_implement_desktop_public_path --git "$<TARGET_FILE:Git::Git>" --agent "$<TARGET_FILE:bpr_fixture_agent>")
    set_tests_properties(application_feedback_implement_desktop_public_path PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;BPR_LOCAL_DRAFT_RENDER_DIR=${CMAKE_CURRENT_BINARY_DIR}/feedback-implement-desktop"
        PASS_REGULAR_EXPRESSION "feedback-implement-desktop-public-path:(pass|skipped)"
        TIMEOUT 240)
    # The looks the owner judges reach their state under `--check`.
    foreach(look IN ITEMS answer answered undecided)
        bpr_add_network_isolated_test(NAME application_feedback_implement_look_${look} WINDOWS_UNCONTAINED
            COMMAND test_feedback_implement_desktop_public_path --git "$<TARGET_FILE:Git::Git>" --agent "$<TARGET_FILE:bpr_fixture_agent>" --attended-response "${look}" --check)
        set_tests_properties(application_feedback_implement_look_${look} PROPERTIES
            ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
            PASS_REGULAR_EXPRESSION "QUIT_FROM_FIELDS [0-9]+.*ATTENDED_IMPLEMENT_${look}"
            TIMEOUT 240)
    endforeach()
    # RFC-BPR-0111 ([[BPR-2029]], [[BPR-2030]]).
    bpr_add_executable(test_local_draft_publication_desktop_public_path local_draft_publication_desktop_public_path.cpp)
    target_link_libraries(test_local_draft_publication_desktop_public_path PRIVATE BetterPullReview::Composition BetterPullReview::SQLite3)
    target_include_directories(test_local_draft_publication_desktop_public_path PRIVATE "${PROJECT_SOURCE_DIR}/src/app/src")
    target_compile_features(test_local_draft_publication_desktop_public_path PRIVATE cxx_std_23)
    bpr_enable_hardening(test_local_draft_publication_desktop_public_path)
    if(WIN32)
        target_link_libraries(test_local_draft_publication_desktop_public_path PRIVATE advapi32 BetterPullReview::Platform)
    endif()
    bpr_enable_warnings(test_local_draft_publication_desktop_public_path)
    bpr_add_network_isolated_test(NAME application_local_draft_publication_desktop_public_path WINDOWS_UNCONTAINED
        COMMAND test_local_draft_publication_desktop_public_path --git "$<TARGET_FILE:Git::Git>")
    set_tests_properties(application_local_draft_publication_desktop_public_path PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;BPR_LOCAL_DRAFT_RENDER_DIR=${CMAKE_CURRENT_BINARY_DIR}/local-draft-publication-desktop"
        PASS_REGULAR_EXPRESSION "local-draft-publication-desktop-public-path:pass"
        TIMEOUT 180)
    # [[BPR-2591]]. A pull request opened into its worktree publishes its
    # tour's stops on pushed code; the rest stay local, after a warning that
    # offers the push. The author's push runs, so not on Windows, where the
    # author-Git runner is not qualified.
    if(NOT WIN32)
        bpr_add_executable(test_local_tour_publish_desktop_public_path local_tour_publish_desktop_public_path.cpp)
        target_link_libraries(test_local_tour_publish_desktop_public_path PRIVATE BetterPullReview::Composition BetterPullReview::SQLite3)
        target_include_directories(test_local_tour_publish_desktop_public_path PRIVATE "${PROJECT_SOURCE_DIR}/src/app/src")
        target_compile_features(test_local_tour_publish_desktop_public_path PRIVATE cxx_std_23)
        bpr_enable_hardening(test_local_tour_publish_desktop_public_path)
        bpr_enable_warnings(test_local_tour_publish_desktop_public_path)
        bpr_add_network_isolated_test(NAME application_local_tour_publish_desktop_public_path
            COMMAND test_local_tour_publish_desktop_public_path --git "$<TARGET_FILE:Git::Git>")
        set_tests_properties(application_local_tour_publish_desktop_public_path PROPERTIES
            ENVIRONMENT "QT_QPA_PLATFORM=offscreen;BPR_LOCAL_DRAFT_RENDER_DIR=${CMAKE_CURRENT_BINARY_DIR}/local-tour-publish-desktop"
            PASS_REGULAR_EXPRESSION "local-tour-publish-desktop-public-path:pass"
            TIMEOUT 180)
        # RFC-BPR-0124 as amended by A8 ([[BPR-2112]]). Push and post
        # replies from Feedback's result: the author's own commit and push to
        # a local bare repository standing in for GitHub, then the replies,
        # resolutions and review requests in order, through a course-held
        # GitHub. Not on Windows, where the author-Git runner is not qualified.
        bpr_add_executable(test_feedback_response_desktop_public_path feedback_response_desktop_public_path.cpp)
        if(APPLE)
            target_sources(test_feedback_response_desktop_public_path PRIVATE "${PROJECT_SOURCE_DIR}/tests/adapters_qt/native_look_startup.cpp")
        endif()
        target_link_libraries(test_feedback_response_desktop_public_path PRIVATE BetterPullReview::Composition BetterPullReview::SQLite3)
        target_include_directories(test_feedback_response_desktop_public_path PRIVATE "${PROJECT_SOURCE_DIR}/src/app/src")
        bpr_attended_look_quit_probe(test_feedback_response_desktop_public_path)
        target_compile_features(test_feedback_response_desktop_public_path PRIVATE cxx_std_23)
        bpr_enable_hardening(test_feedback_response_desktop_public_path)
        bpr_enable_warnings(test_feedback_response_desktop_public_path)
        add_dependencies(test_feedback_response_desktop_public_path bpr_fixture_agent)
        bpr_add_network_isolated_test(NAME application_feedback_response_desktop_public_path
            COMMAND test_feedback_response_desktop_public_path --git "$<TARGET_FILE:Git::Git>" --agent "$<TARGET_FILE:bpr_fixture_agent>")
        set_tests_properties(application_feedback_response_desktop_public_path PROPERTIES
            ENVIRONMENT "QT_QPA_PLATFORM=offscreen;BPR_LOCAL_DRAFT_RENDER_DIR=${CMAKE_CURRENT_BINARY_DIR}/feedback-response-desktop"
            PASS_REGULAR_EXPRESSION "feedback-response-desktop-public-path:(pass|skipped)"
            TIMEOUT 240)
        # [[BPR-2688]]. Its looks reach their state under `--check` and quit from every field.
        foreach(look IN ITEMS plan published refused replies raised-proposal raised-result behind no-change)
            bpr_add_network_isolated_test(NAME application_feedback_response_look_${look}
                COMMAND test_feedback_response_desktop_public_path --git "$<TARGET_FILE:Git::Git>" --agent "$<TARGET_FILE:bpr_fixture_agent>" --attended-response "${look}" --check)
            set_tests_properties(application_feedback_response_look_${look} PROPERTIES
                ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
                PASS_REGULAR_EXPRESSION "QUIT_FROM_FIELDS [0-9]+.*ATTENDED_RESPONSE_${look}"
                TIMEOUT 240)
        endforeach()
        # [[BPR-2602]]. Update from target with agent in Author, and Status's
        # shortcut to it: an author change run in the author's own worktree,
        # where the fixture agent runs real `git fetch` and `git merge`
        # against a local bare repository standing in for GitHub, and
        # Author's Push sends the merge. Not on Windows, where the author-Git
        # runner is not qualified and the update is not offered.
        bpr_add_executable(test_update_from_target_desktop_public_path update_from_target_desktop_public_path.cpp "${PROJECT_SOURCE_DIR}/tests/adapters_qt/native_look_startup.cpp")
        target_link_libraries(test_update_from_target_desktop_public_path PRIVATE BetterPullReview::Composition BetterPullReview::SQLite3)
        target_include_directories(test_update_from_target_desktop_public_path PRIVATE "${PROJECT_SOURCE_DIR}/src/app/src")
        target_compile_features(test_update_from_target_desktop_public_path PRIVATE cxx_std_23)
        bpr_enable_hardening(test_update_from_target_desktop_public_path)
        bpr_enable_warnings(test_update_from_target_desktop_public_path)
        add_dependencies(test_update_from_target_desktop_public_path bpr_fixture_agent)
        bpr_add_network_isolated_test(NAME application_update_from_target_desktop_public_path
            COMMAND test_update_from_target_desktop_public_path --git "$<TARGET_FILE:Git::Git>" --agent "$<TARGET_FILE:bpr_fixture_agent>")
        set_tests_properties(application_update_from_target_desktop_public_path PROPERTIES
            ENVIRONMENT "QT_QPA_PLATFORM=offscreen;BPR_LOCAL_DRAFT_RENDER_DIR=${CMAKE_CURRENT_BINARY_DIR}/update-from-target-desktop"
            PASS_REGULAR_EXPRESSION "update-from-target-desktop-public-path:pass"
            TIMEOUT 180)
        if(APPLE)
            bpr_add_network_isolated_test(NAME application_update_from_target_desktop_public_path_macos_style
                COMMAND test_update_from_target_desktop_public_path --git "$<TARGET_FILE:Git::Git>" --agent "$<TARGET_FILE:bpr_fixture_agent>")
            set_tests_properties(application_update_from_target_desktop_public_path_macos_style PROPERTIES
                ENVIRONMENT "QT_QPA_PLATFORM=cocoa;QT_MAC_DISABLE_FOREGROUND_APPLICATION_TRANSFORM=1;BPR_NATIVE_LOOK=1;BPR_LOCAL_DRAFT_RENDER_DIR=${CMAKE_CURRENT_BINARY_DIR}/update-from-target-desktop-macos"
                PASS_REGULAR_EXPRESSION "update-from-target-desktop-public-path:pass"
                TIMEOUT 180)
        endif()
        # [[BPR-2070]]. The five look launchers run these same courses.
        foreach(operation IN ITEMS merge_target squash rebase grant changes)
            bpr_add_network_isolated_test(NAME application_local_history_${operation}_desktop_public_path
                COMMAND test_update_from_target_desktop_public_path --git "$<TARGET_FILE:Git::Git>" --agent "$<TARGET_FILE:bpr_fixture_agent>"
                        --attended-history "${operation}" --check)
            set_tests_properties(application_local_history_${operation}_desktop_public_path PROPERTIES
                ENVIRONMENT "QT_QPA_PLATFORM=offscreen;BPR_LOCAL_DRAFT_RENDER_DIR=${CMAKE_CURRENT_BINARY_DIR}/history-${operation}"
                PASS_REGULAR_EXPRESSION "ATTENDED_HISTORY_${operation}"
                TIMEOUT 180)
        endforeach()
    endif()
    # RFC-BPR-0112 ([[BPR-2032]], [[BPR-2033]], [[BPR-2034]]): the synthetic
    # organization companion, run as the author's terminal would.
    if(NOT WIN32)
        bpr_add_executable(test_local_draft_workflow_desktop_public_path local_draft_workflow_desktop_public_path.cpp)
        target_link_libraries(test_local_draft_workflow_desktop_public_path PRIVATE BetterPullReview::Composition BetterPullReview::SQLite3)
        target_include_directories(test_local_draft_workflow_desktop_public_path PRIVATE "${PROJECT_SOURCE_DIR}/src/app/src")
        target_compile_features(test_local_draft_workflow_desktop_public_path PRIVATE cxx_std_23)
        bpr_enable_hardening(test_local_draft_workflow_desktop_public_path)
        bpr_enable_warnings(test_local_draft_workflow_desktop_public_path)
        bpr_add_network_isolated_test(NAME application_local_draft_workflow_desktop_public_path
            COMMAND test_local_draft_workflow_desktop_public_path --git "$<TARGET_FILE:Git::Git>" --companion "${PROJECT_SOURCE_DIR}/tests/fixtures/workflow_companion")
        set_tests_properties(application_local_draft_workflow_desktop_public_path PROPERTIES
            ENVIRONMENT "QT_QPA_PLATFORM=offscreen;BPR_LOCAL_DRAFT_RENDER_DIR=${CMAKE_CURRENT_BINARY_DIR}/local-draft-workflow-desktop"
            PASS_REGULAR_EXPRESSION "local-draft-workflow-desktop-public-path:pass"
            TIMEOUT 180)
    endif()
endif()
# RFC-BPR-0128 ([[BPR-2163]], [[BPR-2164]]). The Ask menus, on
# returning-review-v1 at its next push, with the scoped writing stub as the
# installed Claude.
bpr_add_executable(test_ask_menu_public_path ask_menu_public_path.cpp)
if(APPLE)
    # Renders for the owner's looks are native with BPR_NATIVE_LOOK=1.
    target_sources(test_ask_menu_public_path PRIVATE "${PROJECT_SOURCE_DIR}/tests/adapters_qt/native_look_startup.cpp")
endif()
target_link_libraries(test_ask_menu_public_path PRIVATE BetterPullReview::Composition BetterPullReview::AdapterSQLite BetterPullReview::SQLite3)
target_compile_definitions(test_ask_menu_public_path PRIVATE BPR_BUILD_TESTING=1)
bpr_enable_hardening(test_ask_menu_public_path)
bpr_enable_warnings(test_ask_menu_public_path)
add_dependencies(test_ask_menu_public_path test_scoped_writing_agent)
bpr_add_network_isolated_test(NAME application_ask_menu_public_path
    WINDOWS_UNCONTAINED
    COMMAND test_ask_menu_public_path menu "$<TARGET_FILE:test_scoped_writing_agent>")
set_tests_properties(application_ask_menu_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 180 PASS_REGULAR_EXPRESSION "ask-menu:pass")
bpr_add_network_isolated_test(NAME application_ask_addressed_public_path
    WINDOWS_UNCONTAINED
    COMMAND test_ask_menu_public_path addressed "$<TARGET_FILE:test_scoped_writing_agent>")
set_tests_properties(application_ask_addressed_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 180 PASS_REGULAR_EXPRESSION "ask-menu-addressed:pass")
bpr_add_network_isolated_test(NAME application_ask_report_public_path
    WINDOWS_UNCONTAINED
    COMMAND test_ask_menu_public_path report "$<TARGET_FILE:test_scoped_writing_agent>")
set_tests_properties(application_ask_report_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 180 PASS_REGULAR_EXPRESSION "ask-menu-report:pass")
# [[BPR-2219]]. Review this pull request with the fixture agent, which answers
# as a real agent does (a few words between its tool calls, then the report):
# the report has its verdict and sections and none of those words, every
# finding has its keep action, and Draft comment makes a private draft at the
# finding's lines.
bpr_add_executable(test_review_report_public_path review_report_public_path.cpp)
if(APPLE)
    # Renders for the owner's looks are native with BPR_NATIVE_LOOK=1.
    target_sources(test_review_report_public_path PRIVATE "${PROJECT_SOURCE_DIR}/tests/adapters_qt/native_look_startup.cpp")
endif()
target_link_libraries(test_review_report_public_path PRIVATE BetterPullReview::Composition)
target_compile_definitions(test_review_report_public_path PRIVATE BPR_BUILD_TESTING=1)
bpr_enable_hardening(test_review_report_public_path)
bpr_enable_warnings(test_review_report_public_path)
add_dependencies(test_review_report_public_path bpr_fixture_agent)
if(APPLE OR UNIX)
    bpr_add_network_isolated_test(NAME application_review_report_public_path
        WINDOWS_UNCONTAINED
        COMMAND test_review_report_public_path)
    set_tests_properties(application_review_report_public_path PROPERTIES
        ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 180 PASS_REGULAR_EXPRESSION "review-report:pass")
endif()
# The owner: "Draft comment on a report barely puts the draft on screen in
# the comments drawer". Go to draft from the report shows the whole composer.
bpr_add_executable(test_report_draft_reveal_public_path report_draft_reveal_public_path.cpp)
if(APPLE)
    # Renders for the owner's looks are native with BPR_NATIVE_LOOK=1.
    target_sources(test_report_draft_reveal_public_path PRIVATE "${PROJECT_SOURCE_DIR}/tests/adapters_qt/native_look_startup.cpp")
endif()
target_link_libraries(test_report_draft_reveal_public_path PRIVATE BetterPullReview::Composition)
target_compile_definitions(test_report_draft_reveal_public_path PRIVATE BPR_BUILD_TESTING=1)
bpr_enable_hardening(test_report_draft_reveal_public_path)
bpr_enable_warnings(test_report_draft_reveal_public_path)
add_dependencies(test_report_draft_reveal_public_path bpr_fixture_agent)
if(APPLE OR UNIX)
    bpr_add_network_isolated_test(NAME application_report_draft_reveal_public_path
        WINDOWS_UNCONTAINED
        COMMAND test_report_draft_reveal_public_path)
    # RFC-BPR-0136 ([[BPR-2541]]): about 130 s plain and 175 s under the
    # hostile profile's jitter (seed 3198691808), so its hang bound is 480 s.
    set_tests_properties(application_report_draft_reveal_public_path PROPERTIES
        ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 480 PASS_REGULAR_EXPRESSION "report-draft-reveal:pass")
endif()
# [[BPR-2248]]. The Commits tab's agent prompts on commit-selection-v1 (a merge
# of main among four commits), answered by the fixture agent.
bpr_add_executable(test_commit_asks_public_path commit_asks_public_path.cpp)
target_link_libraries(test_commit_asks_public_path PRIVATE BetterPullReview::Composition)
target_compile_definitions(test_commit_asks_public_path PRIVATE BPR_BUILD_TESTING=1)
bpr_enable_hardening(test_commit_asks_public_path)
bpr_enable_warnings(test_commit_asks_public_path)
add_dependencies(test_commit_asks_public_path bpr_fixture_agent)
if(APPLE OR UNIX)
    bpr_add_network_isolated_test(NAME application_commit_asks_public_path
        WINDOWS_UNCONTAINED
        COMMAND test_commit_asks_public_path)
    set_tests_properties(application_commit_asks_public_path PROPERTIES
        ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 180 PASS_REGULAR_EXPRESSION "commit-asks:pass")
endif()
# RFC-BPR-0119 ([[BPR-2080]]). Ask why a check failed on check-failure-v1
# (failed checks with provider text), answered by the fixture agent.
bpr_add_executable(test_check_failure_public_path check_failure_public_path.cpp)
target_link_libraries(test_check_failure_public_path PRIVATE BetterPullReview::Composition)
target_compile_definitions(test_check_failure_public_path PRIVATE BPR_BUILD_TESTING=1)
bpr_enable_hardening(test_check_failure_public_path)
bpr_enable_warnings(test_check_failure_public_path)
add_dependencies(test_check_failure_public_path bpr_fixture_agent)
if(APPLE OR UNIX)
    bpr_add_network_isolated_test(NAME application_check_failure_public_path
        WINDOWS_UNCONTAINED
        COMMAND test_check_failure_public_path)
    set_tests_properties(application_check_failure_public_path PROPERTIES
        ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 180 PASS_REGULAR_EXPRESSION "check-failure:pass")
endif()
# [[BPR-2280]], [[BPR-2281]]. Draft Description beside Author's description fills its
# editor, Save writes once, a stale save is refused.
bpr_add_executable(test_draft_description_public_path draft_description_public_path.cpp)
target_link_libraries(test_draft_description_public_path PRIVATE BetterPullReview::Composition)
target_compile_definitions(test_draft_description_public_path PRIVATE BPR_BUILD_TESTING=1)
bpr_enable_hardening(test_draft_description_public_path)
bpr_enable_warnings(test_draft_description_public_path)
add_dependencies(test_draft_description_public_path bpr_fixture_agent)
if(APPLE OR UNIX)
    bpr_add_network_isolated_test(NAME application_draft_description_public_path
        WINDOWS_UNCONTAINED
        COMMAND test_draft_description_public_path)
    set_tests_properties(application_draft_description_public_path PROPERTIES
        ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 180 PASS_REGULAR_EXPRESSION "draft-description:pass")
endif()
# [[BPR-2286]]. Ask follow-up on a finding (Agent tab and report) and Ask about
# this on a draft composer and a thread: rounds with the fixture agent, Update
# suggested comment, Update draft and Draft reply, seen first, nothing posted.
bpr_add_executable(test_follow_up_public_path follow_up_public_path.cpp)
target_link_libraries(test_follow_up_public_path PRIVATE BetterPullReview::Composition)
target_compile_definitions(test_follow_up_public_path PRIVATE BPR_BUILD_TESTING=1)
bpr_enable_hardening(test_follow_up_public_path)
bpr_enable_warnings(test_follow_up_public_path)
add_dependencies(test_follow_up_public_path bpr_fixture_agent)
if(APPLE OR UNIX)
    bpr_add_network_isolated_test(NAME application_follow_up_public_path
        WINDOWS_UNCONTAINED
        COMMAND test_follow_up_public_path)
    set_tests_properties(application_follow_up_public_path PROPERTIES
        ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 240 PASS_REGULAR_EXPRESSION "follow-up:pass")
endif()
# [[BPR-2465]]. A finding's chat proposes a move and the reviewer applies it:
# the finding and its draft go to a line GitHub attaches, the report says it
# was moved, a restart keeps it, and Restore original brings the agent's back.
bpr_add_executable(test_finding_edit_public_path finding_edit_public_path.cpp)
if(APPLE)
    # Its looks (BPR_FINDING_EDIT_RENDER_ROOT) are drawn under the native look.
    target_sources(test_finding_edit_public_path PRIVATE "${PROJECT_SOURCE_DIR}/tests/adapters_qt/native_look_startup.cpp")
endif()
target_link_libraries(test_finding_edit_public_path PRIVATE BetterPullReview::Composition)
target_compile_definitions(test_finding_edit_public_path PRIVATE BPR_BUILD_TESTING=1)
bpr_enable_hardening(test_finding_edit_public_path)
bpr_enable_warnings(test_finding_edit_public_path)
add_dependencies(test_finding_edit_public_path bpr_fixture_agent)
if(APPLE OR UNIX)
    bpr_add_network_isolated_test(NAME application_finding_edit_public_path
        WINDOWS_UNCONTAINED
        COMMAND test_finding_edit_public_path)
    set_tests_properties(application_finding_edit_public_path PROPERTIES
        ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 300 PASS_REGULAR_EXPRESSION "finding-edit:pass")
endif()
# [[BPR-2153]], RFC-BPR-0126 AC05. Steer through the window on the session
# queue host: a follow-up steered into the steerable fixture agent's running
# turn, and a queued message's Steer on an agent that can't be steered.
bpr_add_executable(test_agent_steer_public_path agent_steer_public_path.cpp)
target_link_libraries(test_agent_steer_public_path PRIVATE BetterPullReview::Composition)
target_compile_definitions(test_agent_steer_public_path PRIVATE BPR_BUILD_TESTING=1)
bpr_enable_hardening(test_agent_steer_public_path)
bpr_enable_warnings(test_agent_steer_public_path)
add_dependencies(test_agent_steer_public_path bpr_fixture_agent)
if(APPLE OR UNIX)
    foreach(bpr_steer_mode sent unavailable)
        bpr_add_network_isolated_test(NAME application_agent_steer_${bpr_steer_mode}_public_path
            WINDOWS_UNCONTAINED
            COMMAND test_agent_steer_public_path "${CMAKE_BINARY_DIR}/fixture-agent" ${bpr_steer_mode})
        set_tests_properties(application_agent_steer_${bpr_steer_mode}_public_path PROPERTIES
            ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 180 PASS_REGULAR_EXPRESSION "agent-steer-${bpr_steer_mode}:pass")
    endforeach()
endif()
# [[BPR-2177]] (owner, 2026-11-14). A person's session on a tests-on build runs
# the fixture agent and can never start a real one.
# [[BPR-2256]]. The Agent tab's setup while a pull request loads: one loading
# state until the host's policy is known, then that host's own verdicts.
bpr_add_executable(test_agent_setup_host_policy_public_path agent_setup_host_policy_public_path.cpp)
target_link_libraries(test_agent_setup_host_policy_public_path PRIVATE BetterPullReview::Composition)
target_compile_definitions(test_agent_setup_host_policy_public_path PRIVATE BPR_BUILD_TESTING=1)
bpr_enable_hardening(test_agent_setup_host_policy_public_path)
bpr_enable_warnings(test_agent_setup_host_policy_public_path)
if(APPLE OR UNIX)
    bpr_add_network_isolated_test(NAME application_agent_setup_host_policy_public_path
        COMMAND test_agent_setup_host_policy_public_path)
    set_tests_properties(application_agent_setup_host_policy_public_path PROPERTIES
        ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 240 PASS_REGULAR_EXPRESSION "agent-setup-host-policy:pass")
endif()
# [[BPR-2257]]. A second Enterprise server, at host 3, is decided by the
# Enterprise policy, and the fixture agent answers there.
bpr_add_executable(test_agent_policy_second_enterprise_public_path agent_policy_second_enterprise_public_path.cpp)
target_link_libraries(test_agent_policy_second_enterprise_public_path PRIVATE BetterPullReview::Composition)
target_compile_definitions(test_agent_policy_second_enterprise_public_path PRIVATE BPR_BUILD_TESTING=1)
bpr_enable_hardening(test_agent_policy_second_enterprise_public_path)
bpr_enable_warnings(test_agent_policy_second_enterprise_public_path)
add_dependencies(test_agent_policy_second_enterprise_public_path bpr_fixture_agent)
if(APPLE OR UNIX)
    bpr_add_network_isolated_test(NAME application_agent_policy_second_enterprise_public_path
        COMMAND test_agent_policy_second_enterprise_public_path "${CMAKE_BINARY_DIR}/fixture-agent")
    set_tests_properties(application_agent_policy_second_enterprise_public_path PROPERTIES
        ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 240 PASS_REGULAR_EXPRESSION "agent-policy-second-enterprise:pass")
endif()
# RFC-BPR-0131 ([[BPR-2426]]). Antigravity CLI in the composed setup, Settings
# and the pickers: found on a search path of its own, checked by one ACP
# session against the fixture `agy`, its catalog from the session's options.
bpr_add_executable(test_agent_antigravity_setup_public_path agent_antigravity_setup_public_path.cpp)
target_link_libraries(test_agent_antigravity_setup_public_path PRIVATE BetterPullReview::Composition)
target_compile_definitions(test_agent_antigravity_setup_public_path PRIVATE BPR_BUILD_TESTING=1)
bpr_enable_hardening(test_agent_antigravity_setup_public_path)
bpr_enable_warnings(test_agent_antigravity_setup_public_path)
add_dependencies(test_agent_antigravity_setup_public_path bpr_fixture_agent)
if(APPLE OR UNIX)
    bpr_add_network_isolated_test(NAME application_agent_antigravity_setup_public_path
        COMMAND test_agent_antigravity_setup_public_path "${CMAKE_BINARY_DIR}/fixture-agent")
    set_tests_properties(application_agent_antigravity_setup_public_path PROPERTIES
        ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 240 PASS_REGULAR_EXPRESSION "agent-antigravity-setup:pass")
endif()
# RFC-BPR-0134 ([[BPR-2495]]). A question to Antigravity through the composed
# application, checked at start; a launcher's refused start, Try this fix and
# Keep this fix. The fixture agy only.
bpr_add_executable(test_agent_antigravity_question_public_path agent_antigravity_question_public_path.cpp)
target_link_libraries(test_agent_antigravity_question_public_path PRIVATE BetterPullReview::Composition)
target_compile_definitions(test_agent_antigravity_question_public_path PRIVATE BPR_BUILD_TESTING=1)
bpr_enable_hardening(test_agent_antigravity_question_public_path)
bpr_enable_warnings(test_agent_antigravity_question_public_path)
add_dependencies(test_agent_antigravity_question_public_path bpr_fixture_agent)
if(APPLE OR UNIX)
    bpr_add_network_isolated_test(NAME application_agent_antigravity_question_public_path
        COMMAND test_agent_antigravity_question_public_path "${CMAKE_BINARY_DIR}/fixture-agent")
    set_tests_properties(application_agent_antigravity_question_public_path PROPERTIES
        ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 240 PASS_REGULAR_EXPRESSION "agent-antigravity-question:pass")
endif()
bpr_add_executable(test_fixture_agent_guard_public_path fixture_agent_guard_public_path.cpp)
target_link_libraries(test_fixture_agent_guard_public_path PRIVATE BetterPullReview::Composition)
target_compile_definitions(test_fixture_agent_guard_public_path PRIVATE BPR_BUILD_TESTING=1)
bpr_enable_hardening(test_fixture_agent_guard_public_path)
bpr_enable_warnings(test_fixture_agent_guard_public_path)
add_dependencies(test_fixture_agent_guard_public_path bpr_fixture_agent)
if(APPLE OR UNIX)
    bpr_add_network_isolated_test(NAME application_fixture_agent_guard_public_path
        WINDOWS_UNCONTAINED
        COMMAND test_fixture_agent_guard_public_path "${CMAKE_BINARY_DIR}/fixture-agent")
    set_tests_properties(application_fixture_agent_guard_public_path PROPERTIES
        ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 180 PASS_REGULAR_EXPRESSION "fixture-agent-guard:pass")
endif()
# [[BPR-2177]], look ask-v004 ("still doesnt work"). The application itself, as
# a look runs it at the next push: every quick ask it offers, typed questions
# with the line chip, a continuation and a queue, each answered by the fixture
# agent, with no real agent started.
if(APPLE)
    bpr_add_network_isolated_test(NAME application_fixture_agent_every_ask
        COMMAND Python3::Interpreter "${PROJECT_SOURCE_DIR}/tests/scripts/fixture_agent_every_ask.py" "$<TARGET_FILE:app_better_pull_review>")
    set_tests_properties(application_fixture_agent_every_ask PROPERTIES
        TIMEOUT 600 PASS_REGULAR_EXPRESSION "fixture-agent-every-ask:pass" RUN_SERIAL TRUE)
endif()
# [[BPR-2177]]. The fixture agent's own answers, streams and scripted failures.
bpr_add_network_isolated_test(NAME fixture_agent_answers
    COMMAND Python3::Interpreter "${PROJECT_SOURCE_DIR}/tests/scripts/fixture_agent_tests.py" "${CMAKE_BINARY_DIR}/fixture-agent")
set_tests_properties(fixture_agent_answers PROPERTIES PASS_REGULAR_EXPRESSION "fixture-agent-answers:pass" ENVIRONMENT "BPR_FIXTURE_AGENT_PAUSE_MS=1")
# RFC-BPR-0131 ([[BPR-2429]]). The installed-Antigravity qualification course
# run against the fixture `agy` (its protocol steps, refusals, Stop's teardown
# and a planted-customization negative control; a fixture run never qualifies)
# and its recorder, which writes the shipped table only from a passing
# real-runtime result and refuses a table that does not match the kept ones.
# The Windows course runs the recorder in the normal AppContainer.
bpr_add_network_isolated_test(NAME antigravity_qualification_course
    COMMAND Python3::Interpreter "${PROJECT_SOURCE_DIR}/tests/scripts/antigravity_qualification_tests.py" "${CMAKE_BINARY_DIR}/fixture-agent")
set_tests_properties(antigravity_qualification_course PROPERTIES PASS_REGULAR_EXPRESSION "antigravity-qualification:pass" TIMEOUT 300)
# RFC-BPR-0125 milestone 3 ([[BPR-2146]] AC11 to AC13), through the window.
bpr_add_network_isolated_test(NAME application_prompt_macros_public_path
    WINDOWS_UNCONTAINED
    COMMAND test_ask_menu_public_path macros "$<TARGET_FILE:test_scoped_writing_agent>")
set_tests_properties(application_prompt_macros_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 240 PASS_REGULAR_EXPRESSION "ask-menu-macros:pass")
bpr_add_network_isolated_test(NAME application_ask_queue_public_path
    WINDOWS_UNCONTAINED
    COMMAND test_ask_menu_public_path queue "$<TARGET_FILE:test_scoped_writing_agent>")
set_tests_properties(application_ask_queue_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 180 PASS_REGULAR_EXPRESSION "ask-menu-queue:pass")
# [[BPR-2245]]. Review this pull request queued before the agent's setup
# finished runs once Check passes, ends answered, and leaves no Stop all.
bpr_add_network_isolated_test(NAME application_ask_setup_review_public_path
    WINDOWS_UNCONTAINED
    COMMAND test_ask_menu_public_path setup-review "$<TARGET_FILE:test_scoped_writing_agent>")
set_tests_properties(application_ask_setup_review_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 180 PASS_REGULAR_EXPRESSION "ask-menu-setup-review:pass")
# RFC-BPR-0126 AC03 ([[BPR-2151]]), Q1: whole-tour feedback typed while the
# draft runs is the tour conversation's first queued message.
bpr_add_network_isolated_test(NAME application_tour_feedback_queue_public_path
    WINDOWS_UNCONTAINED
    COMMAND test_ask_menu_public_path tour-queue "$<TARGET_FILE:test_scoped_writing_agent>")
set_tests_properties(application_tour_feedback_queue_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 240 PASS_REGULAR_EXPRESSION "ask-menu-tour-queue:pass")
# RFC-BPR-0126 AC04 ([[BPR-2151]]), Q10 as overridden: two windows on one
# session show and edit its one queue; closing one neither pauses nor stops it.
bpr_add_executable(test_agent_queue_windows_public_path agent_queue_windows_public_path.cpp)
target_link_libraries(test_agent_queue_windows_public_path PRIVATE BetterPullReview::Composition)
target_compile_definitions(test_agent_queue_windows_public_path PRIVATE BPR_BUILD_TESTING=1)
bpr_enable_hardening(test_agent_queue_windows_public_path)
bpr_enable_warnings(test_agent_queue_windows_public_path)
add_dependencies(test_agent_queue_windows_public_path bpr_fixture_agent)
bpr_add_network_isolated_test(NAME application_agent_queue_windows_public_path
    WINDOWS_UNCONTAINED
    COMMAND test_agent_queue_windows_public_path "$<TARGET_FILE:bpr_fixture_agent>")
set_tests_properties(application_agent_queue_windows_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 240 PASS_REGULAR_EXPRESSION "agent-queue-windows:pass")
# [[BPR-2181]]. A run that ends while a second window still loads the pull
# request retires, and the session's queue goes on.
bpr_add_network_isolated_test(NAME application_agent_queue_second_window_loading_public_path
    WINDOWS_UNCONTAINED
    COMMAND test_agent_queue_windows_public_path "$<TARGET_FILE:bpr_fixture_agent>" --second-window-loading)
set_tests_properties(application_agent_queue_second_window_loading_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 240 PASS_REGULAR_EXPRESSION "agent-queue-second-window-loading:pass")
# [[BPR-2181]] AC01. Two messages queued behind a running one, the session's
# window closed: the profile's runtime runs every turn; reopened, each shows once.
bpr_add_network_isolated_test(NAME application_agent_queue_close_runs_on_public_path
    WINDOWS_UNCONTAINED
    COMMAND test_agent_queue_windows_public_path "$<TARGET_FILE:bpr_fixture_agent>" --close-runs-on)
set_tests_properties(application_agent_queue_close_runs_on_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 240 PASS_REGULAR_EXPRESSION "agent-queue-close-runs-on:pass")
# [[BPR-2181]] AC04. A queue left at quit is read back from disk on relaunch,
# paused because the app restarted.
bpr_add_network_isolated_test(NAME application_agent_queue_restart_public_path
    WINDOWS_UNCONTAINED
    COMMAND test_agent_queue_windows_public_path "$<TARGET_FILE:bpr_fixture_agent>" --restart)
set_tests_properties(application_agent_queue_restart_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 240 PASS_REGULAR_EXPRESSION "agent-queue-restart:pass")
# [[BPR-2181]] AC11. Tour feedback a crash left (one being sent, one waiting)
# comes back to the tour chat as not sent; the tour's queue goes on.
bpr_add_network_isolated_test(NAME application_agent_queue_tour_feedback_crash_public_path
    WINDOWS_UNCONTAINED
    COMMAND test_agent_queue_windows_public_path "$<TARGET_FILE:bpr_fixture_agent>" --tour-feedback-crash)
set_tests_properties(application_agent_queue_tour_feedback_crash_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 240 PASS_REGULAR_EXPRESSION "agent-queue-tour-feedback-crash:pass")
# RFC-BPR-0126 AC02 ([[BPR-2181]]). On the fixture agent, a failed run pauses
# the queue as failed and a run past the usage limit pauses it as usage limit.
bpr_add_network_isolated_test(NAME application_agent_queue_finish_pauses_public_path
    WINDOWS_UNCONTAINED
    COMMAND test_agent_queue_windows_public_path "$<TARGET_FILE:bpr_fixture_agent>" --finish-pauses)
set_tests_properties(application_agent_queue_finish_pauses_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 240 PASS_REGULAR_EXPRESSION "agent-queue-finish-pauses:pass")
# RFC-BPR-0126 AC01 ([[BPR-2154]]). The tour chats and a local draft's
# discussion queue and steer: a stop's chat, the whole-tour conversation
# after its first draft, and a local draft's discussion on a real worktree.
bpr_add_executable(test_tour_chat_queue_public_path tour_chat_queue_public_path.cpp)
target_link_libraries(test_tour_chat_queue_public_path PRIVATE BetterPullReview::Composition)
target_compile_definitions(test_tour_chat_queue_public_path PRIVATE BPR_BUILD_TESTING=1)
bpr_enable_hardening(test_tour_chat_queue_public_path)
bpr_enable_warnings(test_tour_chat_queue_public_path)
add_dependencies(test_tour_chat_queue_public_path bpr_fixture_agent)
bpr_add_network_isolated_test(NAME application_tour_chat_queue_stop_public_path
    WINDOWS_UNCONTAINED
    COMMAND test_tour_chat_queue_public_path "$<TARGET_FILE:bpr_fixture_agent>" --stop-chat)
set_tests_properties(application_tour_chat_queue_stop_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 240 PASS_REGULAR_EXPRESSION "tour-chat-queue-stop:pass")
bpr_add_network_isolated_test(NAME application_tour_chat_queue_whole_tour_public_path
    WINDOWS_UNCONTAINED
    COMMAND test_tour_chat_queue_public_path "$<TARGET_FILE:bpr_fixture_agent>" --whole-tour)
set_tests_properties(application_tour_chat_queue_whole_tour_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 240 PASS_REGULAR_EXPRESSION "tour-chat-queue-whole:[a-z-]+:pass")
bpr_add_network_isolated_test(NAME application_tour_chat_queue_local_draft_public_path
    WINDOWS_UNCONTAINED
    COMMAND test_tour_chat_queue_public_path "$<TARGET_FILE:bpr_fixture_agent>" --local-draft "${PROJECT_SOURCE_DIR}/tests/fixtures/local-draft/make_worktree.sh")
set_tests_properties(application_tour_chat_queue_local_draft_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 240 PASS_REGULAR_EXPRESSION "tour-chat-queue-local-draft:pass")
if(bpr_fixture_shell_environment)
    set_property(TEST application_tour_chat_queue_local_draft_public_path APPEND PROPERTY ENVIRONMENT "${bpr_fixture_shell_environment}")
endif()

# The right drawer of the composed window never pans sideways and never cuts a
# control off (owner, attended review 2026-11-25: "This made the drawer have a
# horizontal scroll which should have been disallowed by our tests."): the
# desktop composition on returning-review-v1 with the Fixture agent, each state
# of Comments, the Agent tab, the Tour tab and its chat column at 280, 300, 340
# and 420 pixels, at 100% and 200%. A state is what the window shows between
# two gestures: the course stops at the draft running, its proposal waiting
# before Apply all, a text being edited, a question asked before its answer.
# Looks of those surfaces are drawn by this
# course (BPR_COMPOSED_DRAWER_RENDER_ROOT), natively with BPR_NATIVE_LOOK=1.
# On macOS the course also runs under cocoa: only the macOS style lays a push
# button out by a bezel and draws a plain tool button as one, so only there
# does a chip drawn over its neighbour show. Every window is kept off screen
# (WA_DontShowOnScreen), the desktop has no menu bar item and a notification
# is counted, not shown.
bpr_add_executable(test_composed_drawer_fit_public_path composed_drawer_fit_public_path.cpp)
if(APPLE)
    target_sources(test_composed_drawer_fit_public_path PRIVATE "${PROJECT_SOURCE_DIR}/tests/adapters_qt/native_look_startup.cpp")
endif()
target_link_libraries(test_composed_drawer_fit_public_path PRIVATE BetterPullReview::Composition)
target_compile_definitions(test_composed_drawer_fit_public_path PRIVATE BPR_BUILD_TESTING=1)
bpr_enable_hardening(test_composed_drawer_fit_public_path)
bpr_enable_warnings(test_composed_drawer_fit_public_path)
add_dependencies(test_composed_drawer_fit_public_path bpr_fixture_agent)
foreach(bpr_composed_drawer_scale 1 2)
    bpr_add_network_isolated_test(NAME application_composed_drawer_fit_scale_${bpr_composed_drawer_scale}00
        WINDOWS_UNCONTAINED
        COMMAND test_composed_drawer_fit_public_path "$<TARGET_FILE:bpr_fixture_agent>")
    set_tests_properties(application_composed_drawer_fit_scale_${bpr_composed_drawer_scale}00 PROPERTIES
        ENVIRONMENT "${bpr_public_path_fixture_environment};QT_SCALE_FACTOR=${bpr_composed_drawer_scale}" TIMEOUT 420 PASS_REGULAR_EXPRESSION "composed-drawer-fit:pass")
endforeach()
if(APPLE)
    bpr_add_network_isolated_test(NAME application_composed_drawer_fit_cocoa
        WINDOWS_UNCONTAINED
        COMMAND test_composed_drawer_fit_public_path "$<TARGET_FILE:bpr_fixture_agent>")
    set_tests_properties(application_composed_drawer_fit_cocoa PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=cocoa;QT_MAC_DISABLE_FOREGROUND_APPLICATION_TRANSFORM=1;BPR_NATIVE_LOOK=1;BPR_NATIVE_LOOK_SCHEME=light"
        TIMEOUT 420 PASS_REGULAR_EXPRESSION "composed-drawer-fit:pass")
endif()

# [[BPR-2216]]. Opening a pull request from Home is responsive: its page in the
# gesture's turn while GitHub is slow, Return and the Active review on Home
# while it loads, and the loaded review keeps them.
bpr_add_executable(test_home_open_responsive_public_path home_open_responsive_public_path_tests.cpp)
if(APPLE)
    # Renders for the owner's looks are native with BPR_NATIVE_LOOK=1.
    target_sources(test_home_open_responsive_public_path PRIVATE "${PROJECT_SOURCE_DIR}/tests/adapters_qt/native_look_startup.cpp")
endif()
target_link_libraries(test_home_open_responsive_public_path PRIVATE BetterPullReview::Composition BetterPullReview::SQLite3)
target_compile_definitions(test_home_open_responsive_public_path PRIVATE BPR_BUILD_TESTING=1)
target_compile_features(test_home_open_responsive_public_path PRIVATE cxx_std_23)
bpr_enable_hardening(test_home_open_responsive_public_path)
bpr_enable_warnings(test_home_open_responsive_public_path)
bpr_add_network_isolated_test(NAME application_home_open_responsive_public_path WINDOWS_UNCONTAINED COMMAND test_home_open_responsive_public_path)
set_tests_properties(application_home_open_responsive_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 180
    PASS_REGULAR_EXPRESSION "home-open-responsive-public-path:pass")

# [[BPR-2609]]. Opening from Home the pull request this window shows goes back
# to it as it was left (Review, file, scroll, a comment being written) and
# reads nothing, by every way a Home row opens a review.
bpr_add_executable(test_home_reopen_public_path home_reopen_public_path_tests.cpp)
target_link_libraries(test_home_reopen_public_path PRIVATE BetterPullReview::Composition BetterPullReview::SQLite3)
target_compile_definitions(test_home_reopen_public_path PRIVATE BPR_BUILD_TESTING=1)
target_compile_features(test_home_reopen_public_path PRIVATE cxx_std_23)
bpr_enable_hardening(test_home_reopen_public_path)
bpr_enable_warnings(test_home_reopen_public_path)
bpr_add_network_isolated_test(NAME application_home_reopen_public_path WINDOWS_UNCONTAINED COMMAND test_home_reopen_public_path)
set_tests_properties(application_home_reopen_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 300
    PASS_REGULAR_EXPRESSION "home-reopen-public-path:pass")

# [[BPR-2221]]. Every prompt condition reads the window's real state: own
# prompts conditioned on each fact are listed in the Ask menus exactly where
# it holds, and follow a resolve and a file marked reviewed.
bpr_add_executable(test_prompt_facts_public_path prompt_facts_public_path.cpp)
target_link_libraries(test_prompt_facts_public_path PRIVATE BetterPullReview::Composition)
target_compile_definitions(test_prompt_facts_public_path PRIVATE BPR_BUILD_TESTING=1)
bpr_enable_hardening(test_prompt_facts_public_path)
bpr_enable_warnings(test_prompt_facts_public_path)
bpr_add_network_isolated_test(NAME application_prompt_facts_public_path WINDOWS_UNCONTAINED COMMAND test_prompt_facts_public_path)
set_tests_properties(application_prompt_facts_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 240 PASS_REGULAR_EXPRESSION "prompt-facts:pass")

# [[BPR-2282]]. A file dropped onto the shipped window opens the import
# dialog preloaded with it; nothing is imported until Import; an unknown file
# says why in the status bar; two files and a drop over the open dialog open
# nothing.
bpr_add_executable(test_window_file_drop_public_path window_file_drop_public_path.cpp)
target_link_libraries(test_window_file_drop_public_path PRIVATE BetterPullReview::Composition)
target_compile_definitions(test_window_file_drop_public_path PRIVATE BPR_BUILD_TESTING=1)
bpr_enable_hardening(test_window_file_drop_public_path)
bpr_enable_warnings(test_window_file_drop_public_path)
bpr_add_network_isolated_test(NAME application_window_file_drop_public_path WINDOWS_UNCONTAINED COMMAND test_window_file_drop_public_path)
set_tests_properties(application_window_file_drop_public_path PROPERTIES
    ENVIRONMENT "${bpr_public_path_fixture_environment}" TIMEOUT 180 PASS_REGULAR_EXPRESSION "window-file-drop-public-path:pass")
