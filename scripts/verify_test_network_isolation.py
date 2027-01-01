#!/usr/bin/env python3
"""Verify that every configured automated test crosses the network boundary."""

from __future__ import annotations

import argparse
import hashlib
import json
import os
import pathlib
import re
import subprocess
import sys
from dataclasses import dataclass
from typing import Any, Callable


RAW_REGISTRATION = re.compile(r"\badd_test\s*\(", re.IGNORECASE)
ISOLATED_REGISTRATION = re.compile(
    r"\bbpr_add_network_isolated_test\s*\(", re.IGNORECASE
)
LIVE_REGISTRATION = re.compile(
    r"\bbpr_add_designated_live_mutation_test\s*\(", re.IGNORECASE
)
EXACT_LIVE_REGISTRATION = re.compile(
    r"\bbpr_add_designated_live_mutation_test\s*\(\s*\)", re.IGNORECASE
)
ISOLATED_REGISTRATION_ARGUMENTS = re.compile(
    r"\bbpr_add_network_isolated_test\s*\(([^()]*)\)", re.IGNORECASE
)
UNCONTAINED_KEYWORD = re.compile(r"\bWINDOWS_UNCONTAINED\b")
RAW_REGISTRATION_ARGUMENTS = re.compile(r"\badd_test\s*\(([^()]*)\)", re.IGNORECASE)
RAW_REGISTRATION_OWNER = "cmake/BprTestIsolation.cmake"
LIVE_TEST_NAME = "live_review_mutation_designated_target"
LIVE_TEST_LABEL = "bpr_live_mutation"
WINDOWS_BACKEND = "windows-appcontainer"
# [[BPR-1343]]. The label the test wrapper adds, on every platform, to a row
# registered WINDOWS_UNCONTAINED, and the pin a non-Windows author may write
# until the Windows station measures the row: "unmeasured (registered on
# macOS)". Windows refuses that pin until it is replaced by the measured line.
WINDOWS_UNCONTAINED_REGISTRATION_LABEL = "bpr_windows_uncontained_registration"
UNMEASURED_PIN_PREFIX = "unmeasured (registered on "
WINDOWS_UNCONTAINED_LABEL = "bpr_windows_uncontained"
# The Windows boundary is an AppContainer, and three things a lowbox token
# cannot do are needed by the tests below; each was measured on the Windows
# host on 2026-08-22 (BPR-0362), passing uncontained and failing contained at
# exactly the named call. None is a property of the test, and none can be
# granted with a directory ACL, because every object involved is a kernel
# object whose DACL names Everyone, SYSTEM, Administrators and RESTRICTED and
# never ALL APPLICATION PACKAGES.
#
# - `dos-volume-name`: `GetFinalPathNameByHandleW` with VOLUME_NAME_DOS fails
#   while the NT form resolves completely, because translating the volume
#   device into a drive letter needs `\GLOBAL??\C:` and the mount-point
#   manager. The product's retained ancestor chain asks for the DOS form, as do
#   CPython's `realpath` (`Path.resolve(strict=True)`) and Git's `getcwd`.
# - `batch-stub`: `cmd.exe` refuses to run a `.bat` file, so a test whose
#   stand-in tool is a batch script gets no tool at all. CPython's own startup
#   `realpath` warning also lands on stderr, which the format gate compares.
# - `ninja-named-pipe`: `ninja` fails with `CreateNamedPipe: Access is denied`,
#   so a test that configures a CMake fixture stops inside the compiler check.
# - `qprocess-named-pipe`: the same denial reaching `QProcess`, which carries
#   a child's standard streams over a named pipe.
# - `credential-manager`: the Windows Credential Manager refuses a lowbox
#   token; the native vault tests pass uncontained and fail inside.
# - `child-process-denied`: `CreateProcess` is refused outright with WinError 5,
#   before the tool runs at all. Measured on the Windows station on 2026-09-17
#   ([[BPR-0872]]). The image's own ACL is not always the reason: on 2026-09-23
#   `git.exe` under Program Files granted ALL APPLICATION PACKAGES read and
#   execute, while the per-user Python the build resolved granted the container
#   nothing. This is a different obstacle from `dos-volume-name`, which is what
#   Git hits *after* it starts; the pin names the first failure, not the second.
# - `repository-content-outside-checkout`: the row reads content the repository
#   points at but does not contain. `scripts/verify_documentation.py` imports
#   `board_model` from `.agents/skills/spec-toolkit-core/scripts`, which on the
#   Windows station is a symlink out of the checkout into the MASK store under
#   the user profile. The container is denied it, and a Git child lies behind
#   that as well. Measured 2026-09-17 ([[BPR-0873]]). Unlike the others this is
#   not at heart a lowbox limitation -- it is a fact about the checkout that
#   would bite any sandbox -- but it is measured here and it is why these rows
#   cannot be contained.
# - `service-manager-denied`: the Service Control Manager refuses a lowbox
#   token. The row runs the AppContainer launcher itself, and a launcher
#   started inside the container stops at its firewall-service check with
#   `BPR_NETWORK_ISOLATION_UNAVAILABLE:firewall-service:win32=5`, before it
#   reaches the profile. Measured on the Windows station on 2026-09-24
#   ([[BPR-1072]]).
#
# The application tests are `dos-volume-name` through one step: the
# application canonicalises its data root and the catalog walks that root's
# ancestor chain, both of which need the drive letter (BPR-0412, BPR-0436).
#
# The set is exact in both directions: an uncontained test outside it fails
# the manifest gate, and a member found contained fails it too, so the pin has
# to move when the truth does. The value names the measured refusal (and its cause when measured), so the
# next reader does not have to infer an unobserved OS cause.
#
# BPR-0903. `test_network_isolation_external` and `_child` are never pinned
# here: each passes only on the container's own refusal, for itself and for a
# child it starts, and fails uncontained. The reason is beside their
# registration in tests/CMakeLists.txt.
# [[BPR-1525]]. Nine formerly unmeasured registrations were measured on the
# Windows station, Interactive Limited session 1, Git 2.55.0.windows.3, on
# 2026-10-15. All nine pass normally and fail contained at the named boundary.
# The exact commands and normal/contained evidence are recorded in
# docs/verification/BPR-1525-windows-release-gates.md. Three newly measured
# causes are distinct from the historical DOS-name failure above:
# - `ancestor-control-denied`: the store's validate_ancestor_chain opens C:\
#   with FILE_READ_ATTRIBUTES | READ_CONTROL and receives Win32 5, although
#   the retained scratch root's DOS name and own private descriptor work.
# - `owner-private-acl-denied`: QTemporaryDir canonicalization succeeds, but
#   its root refuses the WRITE_DAC needed to narrow it, Win32 5; icacls in the
#   older-theme script reports the same access denial. No broad ancestor ACE
#   is added to make these application courses run inside the container.
# - `git-reference-parent-denied`: Git starts, creates .git and refs, then
#   the exact isolated fixture init command refuses the initial HEAD with
#   "cannot lock ref 'HEAD': unable to create directory for .../.git/HEAD".
#   The probe uses the actual scratch descriptor and fixture git_runner,
#   rather than assuming a process-launch or DOS-name failure. This names
#   Git's measured refusal, without claiming an unobserved Win32 cause.
# No registration, network capability, assertion or deadline is changed.
# [[BPR-1647]]. On 2026-10-19 the complete26-scenario native updater HTTPS
# course passes directly, while its contained Git-for-Windows MSYS OpenSSL
# exits3221225794 at NtCreateDirectoryObject(\BaseNamedObjects\msys-2.0S5-...),
# status0xC0000022. `msys-runtime-object` names that exact external runtime
# namespace refusal, not a child-launch or DOS-name assumption. Only this row
# receives the measured pin; loopback scope and all course assertions remain.
# RFC-BPR-0093: native MSVC/Qt 6.12.0 on Windows 11 build 26200,
# 2026-10-24. All four ownership courses and the disabled-redirect control
# pass directly. In the container the Qt-free products reach LoadLibrary and
# fail with Win32 1114 for their Qt module; Qt-linked images fail startup with
# STATUS_DLL_INIT_FAILED. Turning redirection off preserves that Qt failure.
# [[BPR-2215]]. Fifty rows pinned "unmeasured (registered on macOS)", or
# registered without a pin, were measured on the Windows station on
# 2026-11-17: Interactive Limited session 1, native Release, source 12c1f9250.
# Each configured CTest command ran directly, then unchanged behind the
# zero-capability AppContainer launcher with every property kept. All fifty
# fail contained, each pin names the first contained observation, and no Win32
# or ACL cause is inferred. `child-exit-3-without-output` is a child that exits
# 3 before printing anything; `private-test-root-refused` without its line is
# the course's silent return when `private_data_root` refuses. Twelve direct
# baselines failed natively at that source and were fixed after; when measured,
# `author-state-fixture-failed` failed directly at the same predicate (the
# course's /bin/sh), so it names no containment-specific refusal. Commands,
# exits and observations are in
# docs/verification/release-v050-windows-containment.md.
WINDOWS_UNCONTAINED_TESTS: dict[str, str] = {
    # [[BPR-2609]]. Reopening the shown pull request from Home reads nothing.
    "application_home_reopen_public_path": "private-desktop-root-refused",
    # [[BPR-2151]], [[BPR-2153]], [[BPR-2181]]. The queue and steer public
    # paths, registered on macOS without their pins until now.
    "application_agent_steer_sent_public_path": "unmeasured (registered on macOS)",
    "application_agent_steer_unavailable_public_path": "unmeasured (registered on macOS)",
    # The pinned-session implementer's report, 2026-11-24: a send after the
    # head moved is asked under the comparison the window settled on.
    # Build 104, Windows interactive Release: direct passes. AppContainer
    # refuses the course's private test root before the fixture starts.
    "application_agent_chat_head_move_send_contract": "private-test-root-refused",
    "application_tour_feedback_queue_public_path": "private-data-root-refused",
    "application_agent_queue_windows_public_path": "private-data-root-refused",
    # Build 96 AppContainer course: "update-from-target: private cold fixture root".
    "application_update_from_target_public_path": "private-data-root-refused",
    "application_agent_queue_second_window_loading_public_path": "private-data-root-refused",
    "application_agent_queue_close_runs_on_public_path": "private-data-root-refused",
    "application_agent_queue_restart_public_path": "private-data-root-refused",
    "application_agent_queue_tour_feedback_crash_public_path": "private-data-root-refused",
    "application_agent_queue_finish_pauses_public_path": "private-data-root-refused",
    "application_tour_chat_queue_stop_public_path": "private-data-root-refused",
    "application_tour_chat_queue_whole_tour_public_path": "private-data-root-refused",
    "application_tour_chat_queue_local_draft_public_path": "private-data-root-refused",
    # The composed window's right drawer at its widths: the tour chat queue
    # course's desktop and data root, registered on macOS.
    # Build 104, Windows interactive Release: both pass directly and print
    # "private data root refused" inside AppContainer.
    "application_composed_drawer_fit_scale_100": "private-data-root-refused",
    "application_composed_drawer_fit_scale_200": "private-data-root-refused",
    "application_composed_drawer_fit_cocoa": "unmeasured (registered on macOS)",
    # [[BPR-2462]]. Both host variants passed directly in native Windows
    # Release at build 120. AppContainer refused the private data root.
    "application_drafted_tour_publication_github-com": "private-data-root-refused",
    "application_drafted_tour_publication_ghes": "private-data-root-refused",
    # [[BPR-1933]]. Native Limited interactive Windows Release, source
    # a30ed6f5b, 2026-11-08 UTC: the unchanged course passes normally. The
    # byte-identical image, argv, cwd and configured environment/modifications
    # fail inside the maintained zero-capability AppContainer at
    # "FAILED: fixture git command" (child exit 3). No Win32 cause inferred.
    "repository_skill_reader": "fixture-git-command-failed",
    # [[BPR-1825]]. Source864f98ad9, native Release, 2026-10-30:
    # same-image ordinary custom-agent passes; the unchanged zero-capability
    # helper reaches agent-chat-composition-failure:private-test-root.
    # This names the first predicate, without inferring an unsampled cause.
    "application_agent_chat_custom_agent_contract": "private-test-root-refused",
    # Re-review N2 of RFC-BPR-0104 (2026-11-11). The custom-agent course with a
    # refusing Codex configuration, same private test root.
    "application_agent_chat_custom_agent_refused_contract": "child-exit-3-without-output",
    # [[BPR-2002]]. The question-subject course, same private test root.
    "application_agent_chat_subject_contract": "private-test-root-refused",
    "application_agent_chat_helpers_public_path": "private-test-root-refused",
    # RFC-BPR-0108, 0110 and 0111. The local PR draft courses run installed Git
    # on a real worktree under the test root.
    "local_draft": "profile-root-refused",
    "local_draft_publication": "profile-root-refused",
    # [[BPR-2603]]. The author's own Git on Windows: these courses ran their
    # Windows rows for the first time. Measured on JaegAW 2026-12-10, native
    # Debug, source 09f648254, over SSH (session 0): each passes directly;
    # contained, the three C++ courses exit 0xc0000142 before printing a line
    # and the Python course's ctypes import fails DLL initialization. Not
    # remeasured in an interactive session.
    "local_draft_change_run": "qt-dll-initialization",
    "local_changes": "qt-dll-initialization",
    "author_worktree": "qt-dll-initialization",
    "application_author_worktree_public_path": "python-dll-initialization",
    "application_local_draft_desktop_public_path": "fixture-git-command-failed",
    "application_local_draft_tour_desktop_public_path": "fixture-git-command-failed",
    "application_local_draft_publication_desktop_public_path": "fixture-git-command-failed",
    # The owner's redesign, 2026-11-12: author state's real-worktree courses.
    "application_local_draft_author_desktop_public_path": "author-state-fixture-failed",
    "application_agent_chat_helpers_unfinished_public_path": "private-test-root-refused",
    # [[BPR-1800]]. Source a74c9a875, native Release/Debug on 2026-10-29:
    # same-image direct baselines pass; contained runs fail the exact first
    # predicate "fixture application starts". No Win32 cause was sampled.
    "application_thread_resolution_refresh": "fixture-startup-unavailable",
    # [[BPR-1797]]. Actual paired Release/Debug observations on JaegAW,
    # source144de719a, 2026-10-28. Every named normal baseline passes and every
    # forced zero-capability contained course exits1 before its functional
    # checkpoints. These pins name the first observed predicate, without a
    # guessed Win32/ACL cause. The two tour courses return immediately when
    # private_data_root is absent; only their QTemporaryDir cleanup diagnostic
    # is printed. Exact commands, streams/digests and source controls are in
    # docs/verification/release-v040-windows-contained-observations.md.
    "application_agent_chat_conversation_contract": "private-test-root-refused",
    "application_description_edit_contract": "startup-registry-unavailable",
    "application_comment_edit_contract": "startup-registry-unavailable",
    "application_device_flow_cli_choice": "ineligible-inventory-composition-refused",
    "application_account_setup_public_path": "application-startup-refused",
    "application_profile_settings_export_public_path": "application-startup-refused",
    "application_inline_publish_cli_consent": "private-test-root-refused",
    "application_home_waiting_cli_public_path": "private-test-root-refused",
    "application_personal_discovery_cli_public_path": "private-test-root-refused",
    "application_review_submission_cli_ordinary": "private-test-root-refused",
    "application_review_tour_cli_ordinary_native": "private-test-root-refused",
    "application_review_tour_cli_ordinary_stop": "private-test-root-refused",
    # [[BPR-2580]]. Measured on the Windows station on 2026-12-08 (Release,
    # Interactive Limited session 1, source 0d6938d27): passes directly; behind
    # the AppContainer launcher, child exit 1 at "private data root refused".
    "application_review_tour_cli_ordinary_reconnect": "private-data-root-refused",
    # Plain cmake --version also fails lowbox startup (0xc0000142).
    "mimalloc_provider": "cmake-dll-initialization",
    "mimalloc_tool_better_pull_review_agent_supervisor": "qt-dll-initialization",
    "mimalloc_tool_better_pull_review_mcp_context_helper": "qt-dll-initialization",
    "mimalloc_tool_bpr_update_helper": "unmeasured (registered on macOS)",
    # [[BPR-1866]]. The --home-own-activity mode of the Home waiting course.
    # Historical OpenSSH Debug observation at 54117c6ae exited0xc0000142
    # before main, so it supplies no finite refusal. The approved Limited
    # Interactive source3ccc4369e Release measurement instead passes directly
    # and refuses the private desktop root inside the zero-capability launcher.
    # Preserve that actual measured predicate; see the v0.4.2 verification doc.
    "application_home_own_activity_public_path": "private-desktop-root-refused",
    # [[BPR-1818]]. Prior release-source Release passed in the approved Limited
    # Interactive producer context. Its exact zero-capability replay reported
    # STARTUP_PROFILE_REFUSAL:registry_unavailable. Preserve that measurement;
    # the merged-source candidate still requires its fresh native replay.
    "application_reviewer_request_contract": "startup-registry-unavailable",
    # [[BPR-1811]]. Source3272aeb3a, native Release, 2026-10-31:
    # both same-image direct courses pass. Their unchanged zero-capability
    # replays fail first at "fixture application starts" (exit1) and
    # "an image is stored" (exit3), respectively. These are measured
    # predicates; no lower-level Windows cause was observed.
    "application_closed_thread_resolution": "fixture-startup-unavailable",
    "sqlite_storage_diagnostics": "image-store-unavailable",
    "mimalloc_app_bpr": "qt-dll-initialization",
    "mimalloc_app_better_pull_review": "qt-dll-initialization",
    "mimalloc_disabled_redirect": "qt-dll-initialization",
    "release_update_native_https": "msys-runtime-object",
    "sqlite_device_binding_storage": "dos-volume-name",
    # BPR-0806: measured on JaegAW 2026-09-17. Contained, std::filesystem::canonical
    # on the package temp root reports "Access is denied" before any course step
    # (the registry, restoration and storage contract fixtures), and the profile
    # public paths' make_storage_root_owner_private refuses the same root; all
    # five pass uncontained.
    "sqlite_profile_registry_storage": "dos-volume-name",
    "sqlite_remembered_connection_storage": "ancestor-control-denied",
    # [[BPR-1628]]. Native direct storage course passes on 2026-10-18;
    # the shared ancestor primitive receives Win32 5 for READ_CONTROL on C:\
    # inside the AppContainer. The scratch root and its DOS name succeed.
    "sqlite_insights_storage": "ancestor-control-denied",
    # [[BPR-2084]]. The same Insights store, opened the same way.
    "sqlite_insights_agents_storage": "ancestor-control-denied",
    "sqlite_window_review_restoration_storage": "dos-volume-name",
    "application_windows_profile_storage_startup_contract": "dos-volume-name",
    "application_profile_management_public_path": "dos-volume-name",
    "application_profile_startup_public_path": "dos-volume-name",
    # [[BPR-1631]]. Measured Interactive Limited session 3, 2026-10-18:
    # actual direct/contained courses and native admission probes. See
    # docs/verification/release-v030-engineering.md. Private C++/Python
    # roots reach the ancestor refusal; Qt roots refuse WRITE_DAC first.
    "sqlite_profile_data_reset_files": "ancestor-control-denied",
    "application_profile_data_reset_public_path": "owner-private-acl-denied",
    "application_insights_public_path": "owner-private-acl-denied",
    "application_profile_recovery_public_path": "ancestor-control-denied",
    # BPR-0810: measured on JaegAW 2026-09-17. Contained, both fixtures stop at
    # "FAILED: private desktop test root under the canonical storage policy",
    # make_storage_root_owner_private refusing the package temp root exactly as
    # the BPR-0806 profile rows do; both pass uncontained.
    "application_profile_multi_window_public_path": "dos-volume-name",
    # [[BPR-1027]]: measured on JaegAW 2026-09-23. Contained, the course stops
    # at "FAILED: the test root's parent is owner-private", the same
    # make_storage_root_owner_private refusal of the package temp root as the
    # BPR-0810 rows; it passes uncontained.
    "application_profile_second_window_close_public_path": "dos-volume-name",
    # [[BPR-0978]]. The same two-profile registry, private-root and fixture
    # composition as the BPR-0806 profile rows above, so the same refusal;
    # pinned by that shape, not yet measured contained on Windows.
    "application_profile_two_account_isolation_public_path": "dos-volume-name",
    # [[BPR-0990]]. The multi-window row's private root and fixture composition,
    # so the same refusal; pinned by that shape, not yet measured contained.
    "application_personal_discovery_public_path": "dos-volume-name",
    "application_home_waiting_public_path": "dos-volume-name",
    # [[BPR-1357]]. The personal-discovery row's private root and fixture
    # composition. Measured on JaegAW 2026-10-09 at 66c1cf4c8: passes
    # uncontained; contained through the sandbox launcher it exits 3 with
    # "private desktop root under the canonical storage policy" before any
    # course step.
    "application_home_open_feedback_public_path": "dos-volume-name",
    # [[BPR-1875]]. Measured on JaegAW 2026-11-06 at frozen 4c54c5b91,
    # native Release: the unchanged --gh-cli course reaches the same
    # "private desktop root under the canonical storage policy" refusal
    # before any CLI or Home step; AppContainer child exit 3. The original
    # uncontained --gh-cli control passes in 32.43 s; its registration and
    # every assertion remain unchanged.
    "application_home_open_feedback_cli_public_path": "dos-volume-name",
    "application_setup_destination_public_path": "dos-volume-name",
    # [[BPR-1089]]. Measured on bpr-main-win 2026-10-07 at e31a3f357, each
    # registered contained for the measurement: the courses stop at "FAILED:
    # private overview-feedback course root" and "FAILED: private
    # overview-labels course root" in under 0.2 s, the same refusal of the
    # private storage root as the setup-destination row whose executable they
    # share; both are registered uncontained and pass there.
    "application_overview_feedback_public_path": "dos-volume-name",
    "application_overview_labels_public_path": "dos-volume-name",
    # RFC-BPR-0084. The markdown-images course of the same setup-destination
    # executable; the actual course and shared Qt-root probe now measure its
    # private-root refusal on the Windows station ([[BPR-1631]]).
    "application_markdown_images_public_path": "owner-private-acl-denied",
    "application_merge_base_public_path": "owner-private-acl-denied",
    # RFC-BPR-0089. The commit-filter course, registered uncontained like the
    # merge-base course; the Windows station has not measured it yet.
    # [[BPR-1694]]. Measured on native Windows, Interactive Limited, 2026-10-21,
    # expanded RFC0089 M3 source a023d1d81. The exact registered application
    # command fails at its private course root; a scoped QTemporaryDir probe
    # confirms CreateFileW(WRITE_DAC) refuses that parent with Win32 5.
    # All three fixture builder variants fail Git init at "cannot lock ref
    # 'HEAD': unable to create directory for .../.git/HEAD". Direct courses
    # pass, including all M3 split/rematch assertions. No capability or ACL
    # is widened. See BPR-1694's native containment measurement record.
    "application_commit_filter_public_path": "owner-private-acl-denied",
    # [[BPR-1576]]. Panes waiting on a slow fixture network.
    "application_pending_states_public_path": "owner-private-acl-denied",
    # [[BPR-2317]]. Native Windows Release at 05951379f, Interactive
    # Limited session 1, 2026-11-22. The exact first-epoch command passed
    # directly in 25.92 s. AppContainer stopped it at "private desktop root
    # under the canonical storage policy" before any fixture network step.
    "application_initial_epoch_file_path": "private-test-root-refused",
    # [[BPR-1854]]. Native Windows Release, source 5a86e28ed, 2026-11-04:
    # all six same-image direct courses pass. The zero-capability replays
    # below name only their first observed refusal, without a guessed ACL
    # cause. The draft-state process reports registry_unavailable. The three
    # public paths refuse their private desktop root; the two stores fail
    # their first fresh-profile predicate. See the exact commands and hashes
    # in docs/verification/release-v042-windows-containment.md.
    "application_draft_state_contract": "startup-registry-unavailable",
    # [[BPR-1842]]. A pull request usable as its parts arrive, same fixture.
    "application_progressive_open_public_path": "private-desktop-root-refused",
    # [[BPR-1848]]. Coming back to Home on the same slow fixture network.
    "application_home_return_public_path": "private-desktop-root-refused",
    # [[RFC-BPR-0105]]. The dependable-session course, on the same fixture desktop root.
    "application_dependable_session_public_path": "private-desktop-root-refused",
    # [[BPR-2112]]. The dependable session course's shape: the same private
    # desktop root; pinned by that shape, not yet measured contained on Windows.
    "application_feedback_response_across_windows_public_path": "private-desktop-root-refused",
    # [[BPR-1865]]. Home's filter, same public-path fixture desktop root.
    "application_home_filter_public_path": "private-desktop-root-refused",
    # [[RFC-BPR-0098]]. Home's next moves, same public-path fixture desktop root.
    "application_home_next_move_public_path": "private-desktop-root-refused",
    "application_home_oversized_public_path": "private-desktop-root-refused",
    "application_home_approve_again_public_path": "private-desktop-root-refused",
    "application_enhance_comment_note_public_path": "private-test-root-refused",
    # RFC-BPR-0116. The returning pull request courses, same private test root.
    "application_returning_review_latest_public_path": "private-data-root-refused",
    "application_returning_review_addressed_public_path": "private-data-root-refused",
    "application_returning_review_gone_public_path": "private-data-root-refused",
    "application_explain_file_public_path": "private-data-root-refused",
    "application_suggest_change_public_path": "private-data-root-refused",
    # [[BPR-2215]], measured at b9a0915ec: "private data root refused".
    "application_returning_review_mark_public_path": "private-data-root-refused",
    # RFC-BPR-0127 and BPR-2171, registered on this lane without an entry.
    "sqlite_discuss_preferences_store": "fresh-discuss-preferences-store-predicate-failed",
    "application_agent_keep_action_public_path": "private-data-root-refused",
    "application_discuss_busy_public_path": "private-course-root-refused",
    "application_local_comments_composition_public_path": "private-course-root-refused",
    "application_local_comments_found_public_path": "private-course-root-refused",
    # RFC-BPR-0128 ([[BPR-2164]], [[BPR-2165]]). The Ask menus' courses.
    "application_ask_menu_public_path": "private-data-root-refused",
    "application_ask_addressed_public_path": "private-data-root-refused",
    "application_ask_report_public_path": "private-data-root-refused",
    "application_ask_queue_public_path": "private-data-root-refused",
    # [[BPR-2245]], measured at 877f8091b like the Ask courses above.
    "application_ask_setup_review_public_path": "private-data-root-refused",
    "application_prompt_macros_public_path": "private-data-root-refused",
    "application_fixture_agent_guard_public_path": "unmeasured (registered on macOS)",
    # [[BPR-2215]]. Registered WINDOWS_UNCONTAINED on macOS without an entry
    # (BPR-2216, BPR-2217, BPR-2189, BPR-2219, BPR-2221); the 0.5.0 Windows
    # and Ubuntu risk preflights refused each. The report course is registered
    # only off Windows (`if(APPLE OR UNIX)`), so Windows never measures it.
    "application_review_seen_public_path": "private-desktop-root-refused",
    "application_local_draft_check_desktop_public_path": "fixture-git-command-failed",
    # [[BPR-2509]]. Build 144 Windows Debug passed directly and reported
    # "FAILED: fixture git command" in the AppContainer.
    "application_local_draft_tour_draft_feedback_public_path": "fixture-git-command-failed",
    "application_home_open_responsive_public_path": "private-desktop-root-refused",
    "application_prompt_facts_public_path": "private-data-root-refused",
    "application_review_report_public_path": "unmeasured (registered on macOS)",
    # The report's Go to draft brings the whole composer into the drawer's
    # view; registered only off Windows, like the report course.
    "application_report_draft_reveal_public_path": "unmeasured (registered on macOS)",
    # Measured at b9a0915ec: "private desktop root under the canonical storage
    # policy". The commit-asks course, like the report course, is registered
    # only off Windows.
    "application_review_seen_stays_public_path": "private-desktop-root-refused",
    "application_review_seen_fails_public_path": "private-desktop-root-refused",
    # [[BPR-2513]]. Build 146 Windows Release passed directly and reported
    # "private desktop root under the canonical storage policy" in the AppContainer.
    "application_review_seen_early_public_path": "private-desktop-root-refused",
    "application_commit_asks_public_path": "unmeasured (registered on macOS)",
    # [[BPR-2149]]. The prompt-pack store's course, measured contained at
    # fb60e393e: "FAILED: the sender's prompts are stored".
    "sqlite_prompt_pack_storage": "prompt-pack-store-predicate-failed",
    # [[BPR-2215]], measured contained at cb200dfa9: the agent setup store's
    # restart reads nothing back ("AC07 the store gives the name back after a
    # restart"; "the fresh host reads the one kept card back").
    "qt_prompt_macro_chips": "prompt-turn-name-store-predicate-failed",
    "qt_agent_finding_cards_restart": "agent-finding-card-store-predicate-failed",
    # [[BPR-2280]], [[BPR-2281]]. Draft Description with the fixture agent
    # and Save in Author. Registered only off Windows (`if(APPLE OR UNIX)`).
    "application_draft_description_public_path": "unmeasured (registered on macOS)",
    # RFC-BPR-0119 ([[BPR-2080]]). Ask why a check failed with the fixture
    # agent. Registered only off Windows (`if(APPLE OR UNIX)`): [[BPR-2580]]
    # found no such row in the Windows station's CTest manifest on
    # 2026-12-08, so there is nothing to measure until Windows registers it.
    "application_check_failure_public_path": "unmeasured (registered on macOS)",
    # RFC-BPR-0115 ([[BPR-2069]]). Review my change, Keep local, Fix and
    # Check the fix on a local draft with the fixture agent and the build's
    # Git, as its sibling application_local_draft_check_desktop_public_path.
    # [[BPR-2580]] measured it on the Windows station on 2026-12-08 (Release,
    # source 0d6938d27): behind the AppContainer launcher, child exit 3 at
    # "FAILED: fixture git command", as its siblings. [[BPR-2586]] found why
    # it then failed directly at "AC01: a change run, briefed with the Local
    # comment": the author's Git runs on POSIX only, so on Windows the course
    # now ends at the Fix's refusal. Re-measured the same day (Release): passes
    # directly; contained, child exit 3 at "FAILED: fixture git command".
    "application_local_draft_self_review_desktop_public_path": "fixture-git-command-failed",
    # RFC-BPR-0123 ([[BPR-2108]]). Evaluate feedback on a local draft with the
    # fixture agent and the build's Git, as its sibling above. Pinned as
    # measured with the babysitting rows below (2026-12-11, SSH session 0).
    "application_feedback_evaluation_desktop_public_path": "qt-dll-initialization",
    # RFC-BPR-0123 ([[BPR-2109]]). Fix accepted items in the draft's own
    # worktree with the fixture agent and the build's Git. Pinned as
    # measured with the babysitting rows below (2026-12-11, SSH session 0).
    "application_feedback_fix_desktop_public_path": "qt-dll-initialization",
    # RFC-BPR-0145 ([[BPR-2572]]). Implement's result and Iterate… on it, as
    # its fix sibling above; classified like it, not yet measured on Windows.
    "application_feedback_result_desktop_public_path": "qt-dll-initialization",
    # RFC-BPR-0140 ([[BPR-2559]]) and RFC-BPR-0141 ([[BPR-2562]]). A babysat
    # reviewed pull request's update read in the background, its four
    # reasons, and its prepared answers launched with no window. Registered
    # without an entry; pinned as measured with the babysitting rows below (2026-12-11, SSH session 0).
    "application_babysat_preparation_public_path": "qt-dll-initialization",
    "application_babysat_update_public_path": "qt-dll-initialization",
    "application_babysat_update_reasons_public_path": "qt-dll-initialization",
    # RFC-BPR-0145 AC07 ([[BPR-2573]]). The Replies sheet. Registered without
    # an entry; pinned as measured with the babysitting rows below (2026-12-11, SSH session 0).
    "application_replies_view_public_path": "qt-dll-initialization",
    # [[BPR-2290]] and [[BPR-2298]] rows main added at bafdd264f, measured
    # contained at 4d26a890d (Release; each passed directly): "QProcess:
    # CreateNamedPipe failed. (Access is denied.)" then "FAILED: start fixture
    # Git", and "private data root refused".
    "git_haves_trimmed_pack_historical": "qprocess-named-pipe",
    "git_haves_trimmed_pack_historical-wall": "qprocess-named-pipe",
    "application_agent_suggestion_range_public_path": "private-data-root-refused",
    # [[BPR-2261]]. A held turn restored after quit, the agent-chat course's
    # own binary; measured contained at fb60e393e it exits silently, as its
    # sibling helpers courses do when the private test root is refused.
    "application_agent_chat_held_turn_public_path": "private-test-root-refused",
    # Registered on main without an entry; measured contained at 4d26a890d
    # (Release; passed directly): "private data root refused".
    "application_window_file_drop_public_path": "private-data-root-refused",
    "application_follow_up_public_path": "unmeasured (registered on macOS)",
    "application_finding_edit_public_path": "unmeasured (registered on macOS)",
    # [[BPR-2227]]. The Agent tab's Feature blocks on the Fixture agent.
    # Measured contained at 4cb059386 (Release; passed directly in 11.0 s):
    # "private data root refused" ([[BPR-2580]]).
    "application_feature_block_surfaces_public_path": "private-data-root-refused",
    # [[BPR-1867]]. Automatic activity refresh uses the same fixture desktop root.
    "application_open_pull_request_activity_public_path": "private-desktop-root-refused",
    # [[BPR-1862]]. Draft deletion uses the private fixture profile and store.
    "application_draft_delete_contract": "private-root-permissions-refused",
    # [[BPR-1851]]. The file on screen refreshed first, same slow fixture network.
    "application_refresh_current_file_public_path": "private-desktop-root-refused",
    # [[BPR-1871]]. A file opened during a held clone, same fixture desktop root.
    "application_file_open_while_loading_public_path": "private-desktop-root-refused",
    "application_file_open_while_loading_failure_public_path": "private-desktop-root-refused",
    # [[BPR-1844]]. The remembered view-filter store, same SQLite profile root.
    "sqlite_view_filter_memory_store": "fresh-view-filter-store-predicate-failed",
    # [[BPR-1850]]. Activity notifications' store, same SQLite profile root.
    "sqlite_pull_request_activity_store": "fresh-activity-store-predicate-failed",
    # [[BPR-1575]]. Refresh made visible on a slow fixture network.
    "application_refresh_feedback_public_path": "owner-private-acl-denied",
    # [[BPR-1589]]. Status attention for the signed-in reviewer.
    "application_status_attention_public_path": "owner-private-acl-denied",
    # [[BPR-1601]]. Durable read state for PR comments and review summaries.
    "application_conversation_read_public_path": "owner-private-acl-denied",
    "merge_base_fixture_contract": "git-reference-parent-denied",
    # RFC-BPR-0089. Builds its fixture with the same tool chain as the
    # merge-base contract; the Windows station has not measured it yet.
    "commit_filter_fixture_contract": "git-reference-parent-denied",
    "sqlite_markdown_image_disk_cache": "ancestor-control-denied",
    # [[BPR-1749]], [[BPR-1694]]. R148 on Windows, 2026-10-24 at
    # 958a86e963: identical argv/environment/cwd passes uncontained (0.541s),
    # but contained fails the first load: "a profile with nothing stored
    # reads defaults" (0.024s). This pin names that observed store refusal.
    "sqlite_agent_setup_storage": "agent-setup-default-read-refused",
    # Build 121, Windows Release: the exact child passed directly and
    # AppContainer refused to admit the first session in its scratch store.
    "sqlite_agent_session_management": "agent-session-admission-refused",
    "sqlite_agent_configuration_storage": "agent-configuration-store-predicate-failed",
    # [[BPR-1573]]. Close review's composed course, registered uncontained like
    # application_review_navigation_entry, with its actual Qt-root refusal now
    # measured ([[BPR-1631]]).
    "application_close_review": "owner-private-acl-denied",
    # [[BPR-2324]]. A reopened pull request's tabs, the same fixture
    # profile root as Close review. Measured contained at 5389a35c9 (Release;
    # passed directly in 18.3 s): "FAILED: private reopened tabs course root".
    "application_reopened_tabs": "private-data-root-refused",
    # [[BPR-1355]]. The thread-words course of the same setup-destination
    # executable. Measured on JaegAW 2026-10-09 at 64e145116: passes
    # uncontained; contained through the sandbox launcher it fails "private
    # thread-words course root" before any course step, like its siblings.
    "application_thread_words_public_path": "dos-volume-name",
    # Measured on bpr-main-win 2026-10-08 at 7fc367064, each registered
    # contained for the measurement: overview_summary_public_path.exe stops at
    # "FAILED: private composed course root" (exit 3) in under 0.1 s at every
    # scale, the same refusal of the private storage root as the rows above.
    "application_overview_summary_1": "dos-volume-name",
    "application_overview_summary_1_25": "dos-volume-name",
    "application_overview_summary_2": "dos-volume-name",
    # [[BPR-1326]]. Measured on bpr-main-win 2026-10-08 at e3163bbbe, registered
    # contained for the measurement: the application refuses startup at the
    # registry ("STARTUP_FAILED_CAUSE: startup_failure=registry"), the same
    # refusal the BPR-0834 rows measured.
    "application_published_file_switch_contract": "dos-volume-name",
    # [[BPR-1478]]. The file-switch row's composed application over the same
    # fixture, with no data root of its own; pinned by that shape, not yet
    # measured contained on Windows.
    "application_refresh_pick_contract": "dos-volume-name",
    # [[BPR-1328]]. Measured the same day: change_arrows_public_path.exe stops at
    # "FAILED: private composed course root" (exit 3), as the overview summary
    # rows above do.
    "application_change_arrows_across_files": "dos-volume-name",
    # [[BPR-1337]], [[BPR-1339]]. Measured on bpr-main-win 2026-10-08 at
    # 5964dd6f1, registered contained for the measurement: the courses stop at
    # "FAILED: private discuss-top course root" and "FAILED: private composed
    # course root", the private storage root refused as above.
    "application_discuss_top_public_path": "dos-volume-name",
    "application_accepted_file_in_overview": "dos-volume-name",
    # [[BPR-1348]]. The same private composed course root and fixture
    # composition as application_accepted_file_in_overview. Measured on
    # JaegAW 2026-10-09 at 7672d5a8b: passes uncontained; contained through
    # the sandbox launcher it fails "private composed course root" before any
    # course step.
    "application_overview_double_click": "dos-volume-name",
    # Measured on bpr-main-win 2026-10-08 at 47f6d5882, each registered
    # contained for the measurement, every one refused its private storage
    # before any course step: comment_range_draft_store at "FAILED: the private
    # review store opens", the line-draft contract's application at startup
    # ("STARTUP_PROFILE_REFUSAL:registry_unavailable"), and the diff-zoom and
    # line-details courses at "FAILED: private composed course root".
    # [[BPR-1345]]. The line-draft contract's composed application over a
    # private data root, five courses. Measured on bpr-main-win 2026-10-09 at
    # 3947245ca in windows-dev-tour-cli Debug: contained through the sandbox
    # launcher, the driver cannot narrow its data root before any course
    # ("Failed to set permissions", bpr_narrow_owner_private.cmake:62 via
    # application_start_review_contract.cmake:43). Uncontained it passes in
    # Release; the Debug stall is BPR-1345's finding, not the container's.
    "application_start_review_contract": "dos-volume-name",
    # [[BPR-1374]]. The start-review contract's composed application over a
    # private data root, and the comment-range store test's private review
    # store; pinned by that shape, not yet measured contained on Windows.
    "application_reply_draft_contract": "dos-volume-name",
    "application_reply_draft_survival": "dos-volume-name",
    "application_comment_range_draft_store": "dos-volume-name",
    "application_line_draft_contract": "dos-volume-name",
    "application_diff_zoom_public_path": "dos-volume-name",
    "application_line_details_public_path": "dos-volume-name",
    "application_review_navigation_entry": "dos-volume-name",
    "application_header_source_navigation": "dos-volume-name",
    "application_source_find": "owner-private-acl-denied",
    "application_source_find_scale_1_25": "owner-private-acl-denied",
    "application_source_find_scale_2_0": "owner-private-acl-denied",
    "application_header_source_navigation_large": "dos-volume-name",
    "application_cpp_identifier_appearance": "owner-private-acl-denied",
    # [[BPR-1423]], pinned by [[BPR-1484]]. PR Search's courses compose the
    # shipped application over `e2e::private_data_root`, whose first step
    # application_overview_double_click was measured refusing contained
    # ("private composed course root"); pinned by that shape, not yet measured
    # contained on Windows. The retry row is registered only on UNIX.
    "application_source_pr_find": "dos-volume-name",
    "application_source_pr_find_scale_1_25": "dos-volume-name",
    "application_source_pr_find_scale_2_0": "dos-volume-name",
    "application_source_pr_search_scope": "dos-volume-name",
    "application_source_pr_search_retry": "dos-volume-name",
    "application_source_pr_search_performance": "dos-volume-name",
    # [[BPR-1327]], [[BPR-1340]]. Measured on bpr-main-win 2026-10-08 at
    # 9809b3786, registered contained for the measurement: the prepared-open
    # benchmark stops at "large-review-benchmark-failed: private data root
    # parent", and the Updates-line course's composed application refuses
    # startup at the registry ("STARTUP_PROFILE_REFUSAL:registry_unavailable").
    "application_large_review_prepared_open": "dos-volume-name",
    "application_epoch_update_line_public_path": "dos-volume-name",
    # BPR-0622: measured on JaegAW 2026-09-17. Contained, the canary course exits
    # 3 with no output at std::filesystem::canonical of its root argument, the
    # same lowbox refusal as the BPR-0806 rows; it passes uncontained.
    "agent_parent_death": "dos-volume-name",
    # BPR-0622: measured on JaegAW 2026-09-17. Contained, the journal course stops
    # in CPython realpath (Path.resolve(strict=True)) of its fixture executable with
    # "[WinError 5] Access is denied" before any course step; it passes uncontained.
    "agent_workspace_ownership": "dos-volume-name",
    # BPR-0622: measured on JaegAW 2026-09-17. Contained, the composed
    # application exits `application-startup-failed:failure=registry` before
    # the first checkpoint (its data-root canonicalisation); both pass uncontained.
    "application_agent_crash_recovery": "dos-volume-name",
    "application_agent_materialization_crash_recovery": "dos-volume-name",
    # BPR-0812: measured on JaegAW 2026-09-17, each passing uncontained.
    # Contained, std::filesystem::canonical of the test root (lease) or of the
    # Git executable (sparse cache) throws "Access is denied" and aborts.
    "sqlite_profile_runtime_lease": "dos-volume-name",
    # [[BPR-0979]]. The activation contract now binds a real lease over the same
    # canonical private root before creating its named pipe, and its public course
    # composes the same profile roots as the BPR-0806 rows. Measured on JaegAW
    # 2026-10-01 ([[BPR-1234]]): contained, the contract stops at `canonical: Access
    # is denied.` on its root, and the course's seed refuses the registry; both
    # pass uncontained.
    "sqlite_profile_activation": "dos-volume-name",
    "application_profile_activation_public_path": "dos-volume-name",
    # BPR-0813: measured on JaegAW 2026-09-17. Contained, the contract's scratch
    # root stops at `canonical: Access is denied.` of the temporary directory.
    "sqlite_private_store_open": "dos-volume-name",
    # BPR-0833: measured on JaegAW 2026-09-17. Contained, the scratch root stops at
    # `canonical: Access is denied.` before any course step; it passes uncontained.
    "sqlite_profile_storage_root": "dos-volume-name",
    # BPR-0845: measured on JaegAW 2026-09-17, both passing uncontained once the
    # course root is owner-private. Contained, open_state_directory stops at
    # validate_ancestor_chain with ERROR_ACCESS_DENIED, the retained ancestor
    # chain step described above.
    "sqlite_queue_enrollment_storage": "dos-volume-name",
    "sqlite_workbench_settings_storage": "dos-volume-name",
    # BPR-0833 (integrator decision: pin). Measured on JaegAW 2026-09-17, both passing
    # uncontained. Contained, the automated run's private profile is refused before
    # composition (AUTOMATED_PROFILE_PRIVATE_FAILED): make_storage_root_owner_private
    # cannot open the QTemporaryDir for WRITE_DAC (error 5), because Qt writes it with
    # an owner-only DACL that excludes the container. Creating the root with the
    # container SID instead (option (i), measured, not applied) then stops at the
    # stores' validate_ancestor_chain (error 5): the application step described above.
    "application_composition_capabilities_inside_boundary": "dos-volume-name",
    "application_composition_capabilities_product_run": "dos-volume-name",
    # BPR-0834: measured on JaegAW 2026-09-17, both passing uncontained once the
    # course root and its parent are owner-private. Contained, with both narrowed
    # to the user and the container, the composed application still refuses
    # startup with startup_failure::registry: the application step described
    # above, the same refusal the agent crash courses measured.
    "application_epoch_portable_occurrence_two_catalogues": "dos-volume-name",
    "application_epoch_ordinary_update_recreated": "dos-volume-name",
    "git_sparse_cache_contract": "dos-volume-name",
    # Contained, `git init` in the fixture root fails "unable to get current
    # working directory: Permission denied".
    "profile_window_restoration_fixture_contract": "dos-volume-name",
    # Contained, narrowing the composed course's own data root to the
    # owner-private shape fails before any course step
    # (`agent-*-composition-failure:private-test-root`).
    "application_agent_chat_anchored_continuation_contract": "dos-volume-name",
    "application_agent_finding_dif_context_contract": "dos-volume-name",
    "application_device_binding_restart": "dos-volume-name",
    "sqlite_epoch_catalog_storage_contract": "dos-volume-name",
    "sqlite_epoch_catalog_behavior_contract": "dos-volume-name",
    "sqlite_review_mutation_recovery_storage": "dos-volume-name",
    # Whole-review fixtures reuse open_state_directory and the retained ancestor
    # walk: the measured BPR-0362 DOS-volume cause, not new native evidence.
    "sqlite_review_submission_recovery_storage": "dos-volume-name",
    "live_review_submission_provider": "dos-volume-name",
    "live_review_submission_restart_recovery": "dos-volume-name",
    "sqlite_review_ledger_storage": "dos-volume-name",
    # Measured on JaegAW 2026-09-29, passing uncontained. Contained, it stops
    # with exit 3 after "each command client edit advances shared history",
    # under its scratch root. Not traced further; the same class as the
    # BPR-0813 and [[BPR-1126]] scratch-root rows.
    "sqlite_review_tour_storage": "dos-volume-name",
    # [[BPR-1230]]. Measured on JaegAW 2026-09-29: passes uncontained; contained
    # it stops at "publication SQLite journal opens" under its scratch root.
    "github_review_comment_permalink": "dos-volume-name",
    # [[BPR-0900]]. Measured on JaegAW 2026-10-01: it compares the descriptors
    # that uncontained courses narrow, so it runs where they do. Contained, the
    # lowbox token cannot walk the container temporary directory's ancestors,
    # so the product refuses every directory, including the product's own, and
    # the CMake-narrowed one, which carries no container grant, cannot even be
    # removed.
    "owner_private_descriptor_agreement": "dos-volume-name",
    # [[BPR-1240]]. Measured on JaegAW 2026-09-30: passes uncontained; contained it
    # exits 1 before printing a line. Not traced further; the same composed tour
    # course as application_review_tour_composition_public_path.
    "application_review_tour_writing": "dos-volume-name",
    # [[BPR-1225]]. Replays the opt-in course on a private writing stub.
    "application_review_tour_writing_qualification_fixture": "private-data-root-refused",
    # [[BPR-1301]]. Measured on bpr-main-win 2026-10-07 at e31a3f357, registered
    # contained for the measurement: like application_review_tour_writing, the
    # same composed tour course, it exits 1 before printing a line (0.09 s).
    # Registered uncontained, it passes.
    "application_review_tour_writing_wrapper": "dos-volume-name",
    # [[BPR-1148]], [[BPR-1149]]. The product opens a chosen root and resolves it
    # with GetFinalPathNameByHandleW(VOLUME_NAME_DOS) and builds fixtures with
    # Git. Measured on JaegAW 2026-09-29: it passes uncontained, and contained
    # it fails at "open root".
    "workspace_source": "dos-volume-name",
    # [[BPR-1454]], [[BPR-1457]]. The Git metadata readers' scale bench and
    # adversarial cases, with the build's Git making fixtures.
    "review_cycle_git_reader_scale": "git-reference-parent-denied",
    # [[BPR-1455]] and [[BPR-1456]]. The Git metadata differential harness and
    # canary course: the same scratch-root store course, with the build's Git
    # making fixtures and answering as the oracle.
    "git_metadata_harness": "git-reference-parent-denied",
    "rfc0016_device_capture_security": "dos-volume-name",
    "test_network_isolation_structure_contract": "dos-volume-name",
    "operator_response_validation_contract": "dos-volume-name",
    "coding_standard_format_gate_contract": "batch-stub",
    "dependency_modernization_contract": "ninja-named-pipe",
    "sqlite_storage_root_contract": "dos-volume-name",
    "application_public_path": "dos-volume-name",
    "application_public_path_ghes_cli_unavailable": "dos-volume-name",
    "application_queue_composition_contract": "dos-volume-name",
    "application_native_notification_attended_contract": "dos-volume-name",
    "application_poller_liveness": "dos-volume-name",
    "application_native_appearance_probe_contract": "dos-volume-name",
    "application_github_public_path_github_com": "dos-volume-name",
    "application_github_public_path_uiforetw_74": "dos-volume-name",
    # [[BPR-1213]]. The same public path over the constructed nested-folders fixture.
    # Measured on JaegAW 2026-10-02: contained, startup refuses at the registry
    # (STARTUP_PROFILE_REFUSAL:registry_unavailable, its ancestor-chain walk);
    # uncontained it passes with PUBLIC_PATH_OK, GITHUB_FIXTURE_OK and RENDER_OK.
    "application_github_public_path_nested_folders_v1": "dos-volume-name",
    "application_uiforetw_selected_diff_contract": "dos-volume-name",
    "application_diff_workbench_public_path": "dos-volume-name",
    "application_workbench_composition_contract": "dos-volume-name",
    "application_review_ledger_composition_contract": "dos-volume-name",
    "application_review_round_trip_composition_contract": "dos-volume-name",
    "application_review_submission_composition_public_path": "dos-volume-name",
    "application_defect_composition_contract": "dos-volume-name",
    "application_overview_since_review_contract": "dos-volume-name",
    "application_review_behaviour_contract": "dos-volume-name",
    "application_saved_server_contract": "dos-volume-name",
    "application_threaded_reply_contract": "dos-volume-name",
    # [[BPR-2112]]. The threaded-reply contract's shape over the same fixture;
    # pinned by that shape, not yet measured contained on Windows.
    "application_feedback_response_contract": "dos-volume-name",
    "application_appearance_theme_customization_contract": "dos-volume-name",
    "application_appearance_older_theme_contract": "owner-private-acl-denied",
    "application_fixture_verdict_contract": "dos-volume-name",
    "application_attended_launch_contract": "dos-volume-name",
    "application_diff_workbench_shutdown_public_path": "dos-volume-name",
    "application_automated_run_budget": "dos-volume-name",
    "application_github_public_path_ghes_3_18": "dos-volume-name",
    "application_device_authorization_public_path": "dos-volume-name",
    "application_device_authorization_unavailable": "dos-volume-name",
    "application_device_authorization_registered_course": "dos-volume-name",
    "application_device_authorization_browser_handoff": "dos-volume-name",
    "application_device_authorization_browser_absent": "dos-volume-name",
    "application_device_authorization_panel_course": "dos-volume-name",
    "application_device_authorization_panel_absent": "dos-volume-name",
    "application_device_authorization_ghes_refusal": "dos-volume-name",
    "application_device_authorization_refresh_course": "dos-volume-name",
    "application_device_authorization_orphan_course": "dos-volume-name",
    "application_mcp_context_helper": "dos-volume-name",
    "rfc0017_test_inventory": "dos-volume-name",
    "rfc0016_test_inventory": "dos-volume-name",
    # BPR-0317: the anonymous Git cache and catalog suites walk the same
    # data-root ancestor chain as their siblings above.
    "git_anonymous_public_read": "qprocess-named-pipe",
    "sqlite_anonymous_epoch_authority": "dos-volume-name",
    # BPR-0305: the public-preview composition rows walk the application's
    # data-root ancestor chain like the device-authorization rows above.
    "application_anonymous_public_preview_unavailable": "dos-volume-name",
    "application_anonymous_public_preview_release_contract": "dos-volume-name",
    "application_anonymous_public_preview_ghes_refusal": "dos-volume-name",
    "application_anonymous_public_preview_public_path": "dos-volume-name",
    "application_anonymous_public_preview_enabled_probe": "dos-volume-name",
    "application_anonymous_public_preview_live_candidate_wiring": "dos-volume-name",
    "github_device_authorization_refresh_contract": "dos-volume-name",
    "application_device_authorization_release_contract": "dos-volume-name",
    "application_epoch_maintenance_public_path": "dos-volume-name",
    "application_appearance_gesture_contract": "dos-volume-name",
    "application_appearance_store_fallback_contract": "dos-volume-name",
    "runtime_process_surface": "dos-volume-name",
    "application_render": "dos-volume-name",
    "gh_cli_transport": "dos-volume-name",
    "native_https_transport_fixture": "dos-volume-name",
    # BPR-0452's device-authorization loopback fixture, mirrored onto Windows
    # beside the transport fixture above and uncontained for the same reason.
    "native_https_device_authorization_fixture": "dos-volume-name",
    "epoch_history_fixture_contract": "dos-volume-name",
    # [[BPR-0880]]. Rebuilds the fsck-severity packs from their recipe and asks
    # the installed Git about every message identifier the adapter ships, so it
    # needs a Git child.
    "fsck_severity_fixture_contract": "child-process-denied",
    # [[BPR-0872]]. Eleven tooling rows measured uncontained on the Windows
    # station on 2026-09-17: each launches Git or another interpreter, and the
    # container refuses the child before the tool runs at all.
    "application_agent_finding_protocol": "child-process-denied",
    "attended_review_verdict_contract": "child-process-denied",
    "dif_assets_contract": "child-process-denied",
    "github_recorded_fixture_contract": "child-process-denied",
    "issue_id_allocation_contract": "child-process-denied",
    "large_review_fixture_contract": "child-process-denied",
    "project_source_dump_contract": "child-process-denied",
    "rfc0016_production_identity_security": "child-process-denied",
    "rfc0016_relocated_operator_contract": "child-process-denied",
    "rfc0017_public_preview_decision_contract": "child-process-denied",
    # [[BPR-0873]]. The documentation gate imports a module from outside the
    # checkout, and needs a Git child behind that.
    "documentation_structure": "repository-content-outside-checkout",
    "documentation_issue_graph_contract": "repository-content-outside-checkout",
    # [[BPR-1067]]. Measured on bpr-main-win 2026-10-06 at 1992ee1eb in a
    # tour-cli tree with tests, as registered contained, after `mask repair`
    # deployed `.claude/skills/pr-tour` and `.agents/skills/pr-tour` as links
    # into the MASK store: the copy check fails at ".claude/skills/pr-tour
    # differs from the package; import it again". Uncontained, the store's copy
    # has the package's own tree digest.
    "skill_pr_tour_package": "repository-content-outside-checkout",
    # [[BPR-1302]]. Measured on bpr-main-win 2026-10-07 at 399aade8e, as
    # registered contained: before the course starts,
    # `Path(arguments.binary).resolve(strict=True)` raises "PermissionError:
    # [WinError 5] Access is denied" on the built bpr.exe, CPython's realpath
    # in the container. Uncontained with the row's environment it prints
    # `tour-cli-loopback:never-signed-in-open:pass:0.1s` and
    # `tour-cli-loopback:pass`.
    "tour_cli_loopback_provider": "dos-volume-name",
    # [[BPR-1020]]. Measured on JaegAW 2026-09-23, each registered contained by
    # a reverted trial hook; the first contained failure is named. The release
    # scripts and the modified-endpoint fixture stop at the DOS form: Git starts
    # but cannot read its working directory ("unable to get current working
    # directory: Permission denied", probed directly), or CPython's realpath of
    # the package build directory raises [WinError 5].
    "package_runtime_contract": "dos-volume-name",
    "release_source_assets_contract": "dos-volume-name",
    # Measured on JaegAW 2026-10-10 with the native-release snapshot:
    # AppContainer reaches the test, then package.py's build.resolve(strict=True)
    # raises [WinError 5] on its own build-WIX/DEB/RPM scratch roots. All eleven
    # cases pass uncontained except the declared Bash-only publisher skip.
    "native_release_contract": "dos-volume-name",
    "modified_endpoint_fixture_contract": "dos-volume-name",
    # [[BPR-1108]]. The owner reverted BPR-1020's pins for
    # sqlite_release_maintenance_files, application_attended_recent_replay,
    # application_release_maintenance_public_path and
    # application_release_update_public_path on 2026-09-24. Those rows stay
    # unpinned, as BPR-0812 left its epoch rows, and this gate reports them on
    # Windows until each runs contained.
    #
    # Contained, each composed course stops at its first step, narrowing its
    # temporary root owner-private, as the BPR-0833 application rows do
    # ("native private root before composed startup", "private folder course
    # root").
    "application_logging": "dos-volume-name",
    # [[BPR-0885]]. Measured on JaegAW 2026-09-23 at 664d6e36: contained, the row
    # stops at its own setup, "test owner creates private root before logger
    # admission", where make_storage_root_owner_private narrows a QTemporaryDir
    # under the container's temporary directory. That is the helper and root
    # shape BPR-0833 measured refused; the refusing call here was not traced.
    # The same executable run uncontained passes every assertion, the Windows
    # log's properties among them.
    "quill_logging": "dos-volume-name",
    "application_selected_file_safety_public_path": "dos-volume-name",
    # [[BPR-1213]]. The same composed course executable, nested-folders mode.
    # Measured on JaegAW 2026-10-02: contained, private_data_root's
    # canonicalFilePath is refused ("private nested-folders course root");
    # uncontained the course passes.
    "application_nested_overview_folders_public_path": "dos-volume-name",
    # [[BPR-1031]]. Measured on JaegAW 2026-09-23: contained, the course stops
    # at its first step, "disposable private state". A reverted probe showed the
    # WRITE_DAC open of its QTemporaryDir under AC\Temp refused with error 5,
    # the refusal BPR-0833 measured for the same narrowing. Uncontained it
    # passes.
    "release_update_recovery": "dos-volume-name",
    # [[BPR-0876]]. Measured on JaegAW 2026-09-23 at 470920d5, contained as
    # registered and uncontained through a reverted trial keyword. Contained,
    # the renewal course stops at "private desktop test root under the
    # canonical storage policy", and the restart course's seeding executable
    # exits 3, the contained canonical abort BPR-0833 and BPR-0845 recorded.
    # Uncontained both pass (32.31 s and 16.48 s).
    "application_device_binding_launch_renewal": "dos-volume-name",
    "application_profile_window_restart_public_path": "dos-volume-name",
    # [[BPR-0876]]. The same measurement for three more courses, each of which
    # had a second obstacle behind the container. Contained, the relaunch
    # seed stops at SEED_STARTUP_PROFILE_REFUSAL:registry_unavailable, and the
    # layout and review-restoration seeds exit 3. Uncontained, relaunch and
    # layout pass once their course closes its own store connections
    # ([[BPR-1039]]), and review restoration passes once its copied roots carry
    # the owner-private descriptor its stores require.
    "application_device_binding_relaunch": "dos-volume-name",
    "application_profile_window_layout_public_path": "dos-volume-name",
    "application_profile_window_review_restoration_public_path": "dos-volume-name",
    # [[BPR-0907]], [[BPR-1235]]. Measured on JaegAW 2026-10-01. Contained, the seed
    # refuses the registry (SEED_REGISTRY_REFUSAL:0): the store walks the data
    # root's retained ancestor chain, which asks for the DOS form above the
    # container's AC\Temp. Uncontained, the whole course passes once its
    # Windows-only branches, stale since [[BPR-0979]], are gone.
    "application_profile_owner_admission_public_path": "dos-volume-name",
    # [[BPR-0874]]. Measured on JaegAW 2026-09-23: with the data root in a
    # private temporary parent, as on POSIX, the three large-review courses
    # compose uncontained. Contained they stop at their first step, "private
    # data root parent": narrowing the QTemporaryDir needs WRITE_DAC, the
    # refusal BPR-0833 measured.
    "application_large_review_benchmark": "dos-volume-name",
    "application_unavailable_diff_public_path": "dos-volume-name",
    "application_approximate_diff_public_path": "dos-volume-name",
    "epoch_maintenance_integration": "dos-volume-name",
    # BPR-0846: the same real host, cache and catalog composition as
    # epoch_maintenance_integration, not yet measured contained on Windows.
    "git_haves_trimmed_pack_update": "dos-volume-name",
    "git_haves_trimmed_pack_missing-object": "dos-volume-name",
    "git_haves_trimmed_pack_unconnected": "dos-volume-name",
    "epoch_kill_recovery": "dos-volume-name",
    "epoch_transaction_kill_recovery": "dos-volume-name",
    "git_process_contract": "qprocess-named-pipe",
    "git_cache_contract": "qprocess-named-pipe",
    "live_review_mutation_restart_recovery": "dos-volume-name",
    # [[BPR-1694]]. R148 at 958a86e963 measures only --only
    # an_outdated_threads_reply_is_bound_to_its_thread: uncontained passes
    # (0.120s); contained reports RECOVERY_OPEN_FAILURE attempt=1 failure=0
    # (unavailable), then "persistent recovery store opens for exact scope"
    # (0.031s). The default in-memory provider suite stays contained.
    "live_review_mutation_outdated_reply_recovery": "persistent-recovery-open-unavailable",
    "application_agent_invocation_composition_contract": "dos-volume-name",
    # [[BPR-1964]]. JaegAW Release, source8396d01c3 (8f7e8caf5 plus the
    # BPR-1967 fixture): all six original sessions pass uncontained. Inside
    # the AppContainer the initial settings store refuses before state/v1.
    # Same-image child/parent tokens are contained; the exact data handle
    # resolves in both DOS and NT form. The first retained ancestor,
    # \\?\C:\, instead refuses the production attributes/control open (5).
    # This names that measured prerequisite, not a guessed DOS-name failure.
    "application_native_agent_sessions": "ancestor-control-denied",
    "application_agent_invocation_construction_cut_contract": "dos-volume-name",
    "application_agent_invocation_launcher_construction_cut_contract": "dos-volume-name",
    "application_agent_invocation_gesture_cut_contract": "dos-volume-name",
    "application_agent_invocation_cancellation_contract": "dos-volume-name",
    # BPR-0514 and BPR-0503's chat and finding composition courses, generated
    # by foreach in tests/end_to_end/CMakeLists.txt and uncontained for the
    # same data-root reason as the invocation courses beside them.
    "application_agent_chat_composition_contract": "dos-volume-name",
    "application_agent_chat_construction_cut_contract": "dos-volume-name",
    "application_agent_chat_continued_contract": "dos-volume-name",
    "application_agent_chat_stale_contract": "dos-volume-name",
    # [[BPR-2121]]. The same course runner's setup-list course.
    "application_agent_chat_setup_list_contract": "child-exit-3-without-output",
    "application_agent_finding_chat_panel_construction_cut_contract": "dos-volume-name",
    "application_agent_finding_composition_contract": "dos-volume-name",
    "application_agent_finding_workshop_press_contract": "dos-volume-name",
    # [[BPR-1091]]. The review-feedback guidance courses, the same composed
    # course and data-root obstacle as the workshop press beside them.
    "application_agent_finding_workshop_guidance_default_contract": "dos-volume-name",
    "application_agent_finding_workshop_guidance_custom_contract": "dos-volume-name",
    "application_agent_finding_workshop_guidance_no_agent_contract": "dos-volume-name",
    # [[BPR-1093]]. The injection course of the same composition. Measured on
    # JaegAW 2026-10-09 at 64e145116: passes uncontained; contained through the
    # sandbox launcher it stops at `agent-finding-composition-failure:private-test-root`,
    # like its siblings above.
    "application_agent_finding_workshop_injection_contract": "dos-volume-name",
    "application_agent_finding_finding_host_construction_cut_contract": "dos-volume-name",
    "application_agent_finding_full_agent_contract": "dos-volume-name",
    "application_agent_finding_mcp_construction_cut_contract": "dos-volume-name",
    "application_agent_finding_queue_construction_cut_contract": "dos-volume-name",
    "application_agent_finding_workshop_construction_cut_contract": "dos-volume-name",
    # [[BPR-1748]], [[BPR-1694]]. R148 at 958a86e963: the exact
    # codex-found course passes uncontained (4.048s); contained stops before
    # launch at agent-finding-composition-failure:private-test-root (0.056s).
    "application_agent_finding_codex_found_contract": "private-test-root-refused",
    "application_agent_invocation_staleness_contract": "dos-volume-name",
    "application_agent_invocation_cleanup_retry_contract": "dos-volume-name",
    "application_agent_invocation_workspace_diagnostic_contract": "dos-volume-name",
    # Build 104, Windows interactive Release: direct passes. AppContainer
    # refuses the course's private test root before the fixture starts.
    "application_agent_invocation_native_pinned_contract": "private-test-root-refused",
    "application_epoch_persistence_github-com": "dos-volume-name",
    "application_epoch_persistence_ghes-3_18": "dos-volume-name",
    "application_composition_contract": "ninja-named-pipe",
    "windows_credential_manager_native_setup": "credential-manager",
    "windows_credential_manager_native": "credential-manager",
    "windows_credential_manager_native_cleanup": "credential-manager",
    "github_cli_process_runner": "qprocess-named-pipe",
    # [[BPR-1072]]. Starts the launcher four at a time to prove its profile step
    # holds under concurrency. Registered contained on JaegAW 2026-09-24, every
    # launch stopped at firewall-service:win32=5.
    "test_network_isolation_concurrent_launch": "service-manager-denied",
    # [[BPR-1237]], [[BPR-0967]]. Measured on JaegAW 2026-10-02 at dbe6966ea: each row
    # below run through the sandbox launcher with its own registered environment,
    # and as registered. Every one fails contained at the step its comment
    # names and passes uncontained. The steps are the private data root's
    # canonicalisation or owner-private narrowing, the profile registry's
    # ancestor-chain walk, or a store opened under such a root: the drive-letter
    # translation and WRITE_DAC refusal this file files under dos-volume-name
    # (BPR-0833, BPR-0874, BPR-1031).
    # [[BPR-0967]]. The large-review courses registered uncontained by cef11b982:
    # contained, each stops at "large-review-benchmark-failed: private data root parent".
    "application_large_review_active_work": "dos-volume-name",
    "application_large_review_cache_bytes": "dos-volume-name",
    "application_large_review_cache_entries": "dos-volume-name",
    "application_large_review_history": "dos-volume-name",
    "application_large_review_launch": "dos-volume-name",
    "application_large_review_loaded_close": "dos-volume-name",
    "application_large_review_pathological": "dos-volume-name",
    "application_large_review_provider_cancel": "dos-volume-name",
    "application_large_review_resources": "dos-volume-name",
    "application_large_review_responsiveness": "dos-volume-name",
    # [[BPR-1237]]. The same benchmark's other courses stop at the same step.
    "application_large_review_timing_control": "dos-volume-name",
    "application_first_tab_comparison": "dos-volume-name",
    # Native Windows Release build 113: both direct courses passed. AppContainer
    # refused the private composed course root before either course could proceed.
    "application_replies_to_me_public_path": "private-test-root-refused",
    "application_unattachable_comment_public_path": "private-test-root-refused",
    # [[BPR-1237]]. Composed courses that stop at e2e::private_data_root(), the
    # QTemporaryDir's canonicalFilePath: the tour courses exit there silently, the
    # others say "private data root" ("private data root exists" for the drain).
    "application_review_tour_cold_import_public_path": "dos-volume-name",
    # The cold course's sibling: the description's tour link opens the tour.
    "application_review_tour_link_public_path": "private-test-root-refused",
    # [[BPR-2090]]. Home over the Tour tab. This and the following private
    # draft course passed directly on Windows Release; AppContainer refused
    # opening the private test root in both.
    "application_review_tour_page_home_public_path": "private-test-root-refused",
    # RFC-BPR-0133 ([[BPR-2450]]). Its sibling: a private draft on someone
    # else's pull request is kept and shown nowhere.
    "application_review_tour_others_draft_public_path": "private-test-root-refused",
    # [[BPR-2088]]. Windows Release passed directly after waiting for the
    # cancellation log. AppContainer refused at private_data_root.
    "application_review_tour_publication_home-open": "private-test-root-refused",
    # [[BPR-2339]]. The held-read variant also stops at private_data_root
    # inside AppContainer. The unchanged Windows Release registration passes.
    "application_review_tour_publication_held-read": "private-test-root-refused",
    "application_review_tour_composition_public_path": "dos-volume-name",
    "application_review_tour_composition_scale_125": "dos-volume-name",
    "application_review_tour_composition_scale_200": "dos-volume-name",
    "application_review_tour_publication_compat": "dos-volume-name",
    "application_review_tour_publication_conflict": "dos-volume-name",
    "application_review_tour_publication_description": "dos-volume-name",
    "application_review_tour_publication_maintenance": "dos-volume-name",
    "application_review_tour_publication_manual": "dos-volume-name",
    "application_review_tour_publication_native": "dos-volume-name",
    # [[BPR-1984]]. JaegAW Windows Release, source4eab682639a, 2026-11-09:
    # each unchanged normal course passes; its exact contained variant exits1.
    # Failure-only helper metadata identifies parent-owner-private: the existing
    # make_storage_root_owner_private(parent) guard refuses before child-root
    # creation. This names the observed fixture predicate, not a DOS/Win32 cause.
    "application_review_tour_publication_file": "private-test-root-refused",
    "application_review_tour_publication_mixed": "private-test-root-refused",
    "application_review_tour_publication_repairs": "private-test-root-refused",
    "application_review_tour_publication_reconciliation": "dos-volume-name",
    "application_review_tour_publication_stop": "dos-volume-name",
    # [[BPR-2117]]. The composed push course, same private test root as its
    # siblings; not yet measured on Windows.
    "application_review_tour_publication_push": "private-test-root-refused",
    "application_review_tour_publication_unsupported": "dos-volume-name",
    # [[BPR-2628]]. The revoked-lease course, the same executable and private
    # test root as its siblings. Measured on the Windows station on 2026-12-15
    # (Release, source f79cfcad1, Interactive Limited session 1): passes
    # directly (5.70 s); contained, "private data root refused".
    "application_review_tour_publication_revoked": "private-data-root-refused",
    # [[BPR-2676]] added moved to the courses' foreach and [[BPR-2679]] added
    # fixed beside it, the same executable and private test root as their
    # siblings. Measured on the Windows station on 2026-12-19 (Release, source
    # 67881ddf0, Interactive Limited session 1): both pass directly (moved
    # 12.02 s, fixed 13.49 s); contained, "private data root refused".
    "application_review_tour_publication_moved": "private-data-root-refused",
    "application_review_tour_publication_fixed": "private-data-root-refused",
    "application_diagnostic_controls_public_path": "dos-volume-name",
    "application_review_submission_composition_scale_125": "dos-volume-name",
    "application_review_submission_composition_scale_200": "dos-volume-name",
    "application_profile_window_layout_drain": "dos-volume-name",
    # [[BPR-1404]]. Measured on JaegAW 2026-10-12 at 004a9c8ef. Contained,
    # the real SQLite private store stops at "the course makes its data root
    # owner-private" in 0.17 s. Its retained ancestor chain resolves DOS volume
    # names. The identical binary with the configured environment passes
    # uncontained in 0.341 s, without storage-policy or ACL changes.
    "application_private_draft_restore": "dos-volume-name",
    # [[BPR-1237]]. Courses whose own private root cannot be narrowed contained:
    # "owner-private root", "wire fixture root is owner-private", "owner-private data
    # root", "private application root", "private fixture state root", "native private
    # root before composed startup" (the four logging courses), "private test root",
    # "test owner creates private root before logger admission", and the crash
    # recovery's session_retention child, which stops at its private test root
    # before it reaches "flushed".
    "application_active_changed_scaling": "dos-volume-name",
    "application_attended_recent_replay": "dos-volume-name",
    "application_rate_limit_render_recovery": "dos-volume-name",
    "application_release_maintenance_public_path": "dos-volume-name",
    "application_release_update_public_path": "dos-volume-name",
    "application_logging_cancel_startup": "dos-volume-name",
    "application_logging_capability-failure": "dos-volume-name",
    "application_logging_full": "dos-volume-name",
    "application_logging_unavailable": "dos-volume-name",
    "logging_session_retention": "dos-volume-name",
    "quill_logging_content_policy": "dos-volume-name",
    "logging_crash_recovery": "dos-volume-name",
    # [[BPR-1237]]. QTemporaryDir roots under AC\Temp that the course then writes in:
    # "create_directory: Access is denied" inside qt_temp-*, the refusal BPR-1031
    # measured for the same root.
    "diagnostic_context_age": "dos-volume-name",
    "diagnostic_controls": "dos-volume-name",
    # [[BPR-1237]]. "canonical: Access is denied" on the course's AC\Temp root.
    "git_haves_trimmed_pack_tour-source": "dos-volume-name",
    "sqlite_release_maintenance_files": "dos-volume-name",
    # [[BPR-1237]]. Startup refuses at the profile registry
    # (STARTUP_PROFILE_REFUSAL:registry_unavailable, the private-review seed),
    # "desktop admitted" (the seed's desktop, refused the same way), or the
    # auth seed's exit 3, this station's contained abort for canonical.
    "application_private_review_file": "dos-volume-name",
    "application_private_review_native": "dos-volume-name",
    "application_private_review_retry": "dos-volume-name",
    "application_offline_inventory": "dos-volume-name",
    "application_recent_account_isolation": "dos-volume-name",
    "application_document_tabs_restoration_public_path": "dos-volume-name",
    # [[BPR-1237]]. A store opened under such a root is refused: "production staged
    # journal opens", "accepted overview saves", "public factory opens migrated
    # ledger", and the private-review host's store, an unchecked std::expected.
    "staged_review_session": "dos-volume-name",
    "staged_review_restart": "dos-volume-name",
    "sqlite_cached_review_overview": "dos-volume-name",
    "sqlite_private_review_storage": "dos-volume-name",
    "application_private_review_host": "dos-volume-name",
    # [[BPR-1082]], [[BPR-1083]]. Measured on JaegAW 2026-10-05 at fcd0aebea in
    # windows-dev, contained through the sandbox launcher. Each passes
    # uncontained. The draft store's fixture stops at its first private-review
    # store (feedback_draft_store_tests.cpp:51), an unchecked std::expected
    # ("operator*() called on a std::expected that contains an error"); the
    # label authoring application at "STARTUP_PROFILE_REFUSAL:registry_unavailable".
    # [[BPR-1229]]. Measured on JaegAW 2026-10-05 at f8a29f167 in windows-dev,
    # contained as qt_agent_launch_canary then registered: the durable course's
    # private-review store under its scratch root is refused, "FAILED: open
    # durable child course" (agent_launch_canary_tests.cpp:281). The course is
    # its own row so the canary's launch courses stay contained.
    "qt_agent_launch_canary_durable_course": "dos-volume-name",
    "application_feedback_draft_store": "dos-volume-name",
    "application_label_authoring_contract": "dos-volume-name",
    # [[BPR-1093]]. The label authoring course's composition and private store.
    # Measured on JaegAW 2026-10-09 at 64e145116: passes uncontained; contained
    # through the sandbox launcher it fails "private desktop test root under the
    # canonical storage policy" before any course step.
    "application_label_publication_recovery": "dos-volume-name",
    # [[BPR-1167]], [[BPR-1168]]. Measured on JaegAW 2026-10-02 at 3e3b3fa17 in a
    # BPR_BUILD_TOUR_CLI tree, contained through the sandbox launcher and as
    # registered. Each passes uncontained. Contained, the tour CLI rows stop
    # at "profile_unavailable: The application root is
    # unavailable or is not owner-private" ("public open" in the publication
    # course); the tour handoff's desktop at "owner startup succeeds"; the tour
    # owner channel at "canonical: Access is denied" on its AC\Temp root, before
    # its named pipe. These rows exist only where BPR_BUILD_TOUR_CLI is on.
    "tour_cli_publication": "dos-volume-name",
    "tour_cli_composition": "dos-volume-name",
    "tour_cli_process_commands": "dos-volume-name",
    # [[BPR-1092]]. The tour CLI rows' profile root. Measured on JaegAW
    # 2026-10-09 at 64e145116 in the tour-cli tree: passes uncontained;
    # contained through the sandbox launcher its first `tour open` exits 7 with
    # profile_unavailable, "The application root is unavailable or is not
    # owner-private.", as tour_cli_composition does.
    "tour_cli_labels": "dos-volume-name",
    "application_profile_tour_handoff_public_path": "dos-volume-name",
    "sqlite_tour_owner_channel": "dos-volume-name",
    # [[BPR-1331]]. The published file switch row's fixture and composed
    # application. Measured on JaegAW 2026-10-09 at 64e145116: passes
    # uncontained; contained through the sandbox launcher its CMake driver
    # cannot narrow its own data root ("Failed to set permissions",
    # bpr_narrow_owner_private.cmake:16), before the application starts.
    "application_review_progress_push_contract": "dos-volume-name",
    # [[BPR-1558]]. The syntax delivery course composes the shipped
    # application over `e2e::private_data_root` exactly as
    # application_header_source_navigation does; pinned by that shape, not yet
    # measured contained on Windows.
    "application_syntax_delivery": "dos-volume-name",
    # [[BPR-2471]]. Build 144 Windows Debug passed directly and reported
    # "FAILED: private composed course root" in the AppContainer.
    "application_threads_im_in_public_path": "private-course-root-refused",
    # RFC-BPR-0138 ([[BPR-2552]], [[BPR-2553]]). Registered on macOS by the
    # babysitting milestone; the pins were missing until [[BPR-2557]].
    # The store was measured on the Windows station on 2026-12-11 (Release,
    # source 976955e40, SSH session 0): it passes directly
    # ("babysitting-store:pass"); behind the AppContainer launcher, with every
    # configured property kept, it exits 1 at "FAILED: the state is written".
    # The application rows here, the babysat and Replies rows and the two
    # Feedback desktop rows were measured in the same run, as [[BPR-2603]]
    # measured its rows: each passes directly (except
    # application_babysat_update_reasons_public_path, which fails directly
    # at "Home lists the pull request at its update" in that session) and
    # contained exits 0xC0000142 before printing a line. In session 0 every
    # Qt-linked image does that, as ctest.exe and cmake.exe do; in the
    # interactive session the launcher starts Qt images (qt_agent_report_view
    # passes contained there). Not remeasured in an interactive session.
    "sqlite_babysitting_store": "babysitting-store-predicate-failed",
    "application_babysitting_public_path": "qt-dll-initialization",
    "application_babysitting_startup": "qt-dll-initialization",
    # RFC-BPR-0146 Stage 1 ([[BPR-2576]]). The one-page Discuss courses were
    # registered on macOS without their pins until the 0.6.0 macOS release
    # qualification found them.
    "application_discuss_one_page_public_path_scale_100": "qt-dll-initialization",
    "application_discuss_one_page_public_path_scale_200": "qt-dll-initialization",
    "application_discuss_one_page_public_path_macos_style": "unmeasured (registered on macOS)",
    # RFC-BPR-0146 Stage 3 ([[BPR-2578]]).
    "application_discuss_every_filter_public_path_conversations_v1": "qt-dll-initialization",
    "application_discuss_every_filter_public_path_bot_threads_v1": "qt-dll-initialization",
    # [[BPR-2674]], [[BPR-2677]]. Author's diff and its notice on a real
    # worktree and a local bare repository. [[BPR-2674]] registered the course
    # and its three looks without their pins; [[BPR-2677]] found them when it
    # ran this gate. Measured on the Windows station on 2026-12-19 (Release,
    # source 67881ddf0, Interactive Limited session 1): all four pass
    # directly; contained, child exit 1 at "FAILED: fixture git command".
    "application_author_source_desktop_public_path": "fixture-git-command-failed",
    "application_author_source_look_current": "fixture-git-command-failed",
    "application_author_source_look_behind": "fixture-git-command-failed",
    "application_author_source_look_github-ahead": "fixture-git-command-failed",
    # [[BPR-2683]]. The Feedback report's Implement on a real worktree with
    # the fixture agent, and the three looks the owner judges. Measured with
    # the rows above: contained, child exit 1 at "FAILED: fixture git
    # command". Directly, answer and undecided pass; the course and the
    # answered look fail natively, twice, at "the answer is typed in a box the
    # page was scrolled to: thread:T3", before any containment.
    "application_feedback_implement_desktop_public_path": "fixture-git-command-failed",
    "application_feedback_implement_look_answer": "fixture-git-command-failed",
    "application_feedback_implement_look_answered": "fixture-git-command-failed",
    "application_feedback_implement_look_undecided": "fixture-git-command-failed",
    # [[BPR-2688]]. The Feedback looks' checks, which quit from every field.
    # Measured with the rows above: all three pass directly; contained, child
    # exit 3 at "FAILED: fixture git command".
    "application_feedback_evaluation_look_items": "fixture-git-command-failed",
    "application_feedback_evaluation_look_iterated": "fixture-git-command-failed",
    "application_feedback_result_look_iterated": "fixture-git-command-failed",
}
# BPR-0573 integration audit at 0ff88046 listed source registrations with no
# measured Windows exception, counted only as pending source inventory so they
# could not break another platform's contained manifest, and never allowed by
# configured_failures on Windows. [[BPR-1237]] measured every one on JaegAW on
# 2026-10-02 and pinned it above, or moved it into the container, so none is
# pending. A registration added here grants no executable or network authority.
WINDOWS_PENDING_REGISTRATIONS: frozenset[tuple[str, str]] = frozenset()

# BPR-0802. The macOS rows that cannot run under the sandbox runner, because
# they start a sandbox of their own and macOS refuses nested sandbox
# initialization. Each is registered by the one raw `add_test` its source file
# is allowed, runs its executable directly with no arguments, and still
# carries the seam's boundary marker and pre-boundary scrubs.
#
# Standing outside the sandbox is safe only while the row cannot reach the
# application: no `bpr::app::` symbol means no `github_application`, so no
# system browser opener and no GitHub CLI transport factory. That is asserted
# against the built executable on every run, not assumed from the link line.
#
# The set is exact: a row outside it that skips the runner fails as before, a
# member found under the runner is a stale pin, and the exception exists on no
# other backend.
@dataclass(frozen=True)
class MacosUnsandboxedTest:
    source: str
    target: str
    executable: str
    cause: str


MACOS_UNSANDBOXED_TESTS: dict[str, MacosUnsandboxedTest] = {
    # Every `gh` request the adapter compiles runs through /usr/bin/sandbox-exec
    # (`constrain_gh_writes`), the production write containment this course
    # exercises against a fake `gh`. Under the runner the first launch fails
    # and the course stops at "fixture sandbox version launch"; run directly
    # it passes. Measured on macOS 2026-09-17 (BPR-0802).
    "gh_cli_git_smart_transport": MacosUnsandboxedTest(
        source="tests/github_contract/CMakeLists.txt",
        target="test_better_pull_review_gh_cli_git_smart_transport_tests",
        executable="better_pull_review_gh_cli_git_smart_transport_tests",
        cause="nested-sandbox",
    ),
}
MACOS_UNSANDBOXED_LABEL = "bpr_local_only_fixture"
MACOS_NM = pathlib.Path("/usr/bin/nm")
COMPOSITION_SYMBOL_NAMESPACE = "bpr::app::"
EXIT_VERDICT_TESTS = {
    LIVE_TEST_NAME,
    "architecture_boundaries",
    "architecture_boundary_contract",
    "designated_live_mutation_gate",
    "designated_live_mutation_runner_digest_mismatch",
    "test_network_isolation_structure_contract",
    "test_network_isolation_manifest",
    "test_network_isolation_external",
    "test_network_isolation_loopback",
    "test_network_isolation_unrelated",
    "test_network_isolation_child",
    "test_network_isolation_application",
    "live_mutation_isolation",
    "live_mutation_isolation_contract",
}
FORBIDDEN_EXIT_VERDICT_PROPERTIES = {
    "PASS_REGULAR_EXPRESSION",
    "FAIL_REGULAR_EXPRESSION",
    "SKIP_REGULAR_EXPRESSION",
    "WILL_FAIL",
    "SKIP_RETURN_CODE",
    "DISABLED",
}
# BPR-0552 and BPR-0890. The exact error expressions
# `bpr_add_network_isolated_test` writes on every ordinary row, in the order it
# writes them. `PUBLIC_PATH_FAILED` is the run's own verdict.
# `TEST_RUNNER_CHILD_EXIT_FAILED` is the launcher's statement that the child
# exited non-zero, which is the only verdict left once a row carries a
# `PASS_REGULAR_EXPRESSION`: CTest computes success as `retVal == 0 ||
# !RequiredRegularExpressions.empty()`, so on such a row the exit status is
# ignored outright and an abort after the marker was printed passed.
#
# Held here as a literal rather than parsed out of the CMake that sets it. The
# CMake is the claim; this is the independent record, and it is checked against
# CTest's own manifest because that is where a later row-level
# `set_tests_properties(<row> PROPERTIES FAIL_REGULAR_EXPRESSION ...)` would
# show up. That statement replaces the whole property, runs after the seam has
# returned, and cannot be defended against from inside the seam by any amount
# of APPEND; until this record existed nothing noticed it at all.
RUN_VERDICT_EXPRESSION = "PUBLIC_PATH_FAILED"
CHILD_EXIT_EXPRESSION = "TEST_RUNNER_CHILD_EXIT_FAILED"
# BPR-1050. The application's own line when startup recovery refuses the agent
# workspace neighbourhood's parent, which is what a course rooted directly in a
# bare temporary directory prints on Linux and Windows. It is independent of
# the verdict entries above: a row exempt from those still fails on it, and
# only a row whose subject is the refusal drops it.
WORKSPACE_REFUSAL_EXPRESSION = "AGENT_WORKSPACE_RECOVERY_REFUSED"
INHERITED_FAILURE_EXPRESSIONS = [
    RUN_VERDICT_EXPRESSION,
    CHILD_EXIT_EXPRESSION,
    WORKSPACE_REFUSAL_EXPRESSION,
]
EXPECTS_FAILED_RUN_LABEL = "bpr_expects_failed_run"
EXPECTS_NONZERO_EXIT_LABEL = "bpr_expects_nonzero_exit"
# The narrower exemption: a row whose child exits non-zero because that is the
# answer it asserts, which is not a reason to stop reading the run's own
# verdict. So it keeps `PUBLIC_PATH_FAILED` and drops only the exit entry.
#
# `rfc0017_release_absence_negative_control` runs the shipped-artifact scan
# against the tests-enabled binary, where it must fail naming the test-seam
# factory; the row pins that text with a `PASS_REGULAR_EXPRESSION` and the
# scanner exits 1. Measured green with a child exit of 1 under BPR-0890, which
# is the same green an abort in a shutdown tail produced.
EXPECTS_NONZERO_EXIT_TESTS = {"rfc0017_release_absence_negative_control"}
EXPECTS_NONZERO_EXIT_EXPRESSIONS = [RUN_VERDICT_EXPRESSION, WORKSPACE_REFUSAL_EXPRESSION]
# The rows whose subject is a failed run, so the rows that inherit neither
# verdict entry: the marker they exist to observe must not fail them, and the
# non-zero exit they end on is the thing being asserted rather than a fault.
# Exact in one direction only. A row that takes the exemption without being
# written down here fails the gate; a name here that is not configured does
# not, because a row registered on one platform must not turn the gate red on
# the others.
EXPECTS_FAILED_RUN_TESTS = {"application_automated_run_budget"}
EXPECTS_FAILED_RUN_EXPRESSIONS = [WORKSPACE_REFUSAL_EXPRESSION]
# BPR-1050. The rows whose subject is the workspace recovery refusal itself, so
# the rows that drop `WORKSPACE_REFUSAL_EXPRESSION` and keep everything else.
# `application_profile_management_public_path`'s `shared-parent` section builds
# a group-writable parent on purpose and asserts that recovery refuses it
# (BPR-0817). The section is compiled out on Windows, so the row takes the
# exemption only where the section runs. Exact in one direction only, for that
# reason: a recorded row configured without the label is merely held to the
# stricter rule.
EXPECTS_WORKSPACE_RECOVERY_REFUSAL_LABEL = "bpr_expects_workspace_recovery_refusal"
EXPECTS_WORKSPACE_RECOVERY_REFUSAL_TESTS = {
    "application_profile_management_public_path",
}
REQUIRED_COMMAND_BOUND_TESTS = {
    "architecture_boundaries",
    "architecture_boundary_contract",
}
# The recorded authorization for binding loopback, and how many ports each test
# may take. A test absent from this table is expected to take zero, so the gate
# fails closed on any loopback authority nobody wrote down. Do not derive this
# from the CMake declaration: the declaration is the claim and this is the
# independent record, and a table generated from the thing it checks checks
# nothing.
MACOS_LOOPBACK_AUTHORITIES = {
    "test_network_isolation_loopback": 1,
    "test_network_isolation_unrelated": 1,
    "designated_live_public_observer_fixture": 1,
    "native_https_transport_fixture": 2,
    "native_git_smart_transport_fixture": 1,
    "rfc0017_credential_free_native_https": 2,
    # BPR-0301. The anonymous-read wire suite runs the same
    # verify_native_https_transport.py course as the fixture above: one
    # loopback CONNECT proxy and one loopback TLS origin, nothing outbound.
    "native_https_anonymous_read_fixture": 2,
    # BPR-0452. Both drive verify_native_https_device_authorization.py, which
    # binds one listener at 127.0.0.1, refuses a non-loopback peer, and issues
    # no outbound request; its only github.com string is a verification_uri
    # value inside a response body the fixture itself serves.
    "native_https_device_authorization_fixture": 1,
    "github_device_authorization_refresh_contract": 1,
    # RFC-BPR-0084. verify_native_https_images.py binds its one configured
    # port at 127.0.0.1 as the CONNECT proxy and TLS origin for its fixture
    # image authorities, refuses any other authority at CONNECT, and issues no
    # outbound request; the camo, github.com and S3 hosts are names inside the
    # tunnel only.
    "native_https_image_fixture": 1,
    # [[BPR-1846]]. verify_gh_cli_avatar_helper.py binds its one configured
    # port at 127.0.0.1 as the CONNECT proxy and TLS origin for its fake
    # private-mode GHES authorities, refuses any other authority at CONNECT,
    # and issues no outbound request; the fixture avatar helper is pointed at
    # that port by a file beside it and connects nowhere else.
    "gh_cli_avatar_helper_fixture": 1,
    # BPR-0947, recorded by [[BPR-0854]]. verify_release_update_transport.py
    # binds its one configured port at 127.0.0.1 and is both the CONNECT proxy
    # and the TLS origin, under a fixture authority it generates. The executable
    # is handed that port and connects nowhere else. Nothing leaves the host:
    # the api.github.com and release-assets hosts are only names inside the
    # tunnel.
    "release_update_native_https": 1,
    # [[BPR-1302]]. tour_cli_loopback_tests.py binds its one configured port at
    # 127.0.0.1 as the CONNECT proxy and TLS origin under a fixture authority it
    # generates, refuses a non-loopback peer, and hands the built `bpr` that
    # port through the test-only seam. github.com and api.github.com are only
    # names inside the tunnel.
    "tour_cli_loopback_provider": 1,
}
MACOS_UNRELATED_ENDPOINT_PROBE = "test_network_isolation_unrelated"
PRE_BOUNDARY_INJECTION_VARIABLES = (
    "PYTHONPATH",
    "PYTHONHOME",
    "PYTHONUSERBASE",
    "PYTHONINSPECT",
    "PYTHONSTARTUP",
    "DYLD_INSERT_LIBRARIES",
    "DYLD_LIBRARY_PATH",
    "DYLD_FRAMEWORK_PATH",
    "DYLD_VERSIONED_LIBRARY_PATH",
    "DYLD_VERSIONED_FRAMEWORK_PATH",
    "DYLD_FALLBACK_LIBRARY_PATH",
    "DYLD_FALLBACK_FRAMEWORK_PATH",
    "DYLD_IMAGE_SUFFIX",
    "DYLD_ROOT_PATH",
    "DYLD_SHARED_REGION",
    "LD_PRELOAD",
    "LD_LIBRARY_PATH",
    "LD_AUDIT",
    "LD_DEBUG",
    "LD_PROFILE",
)
LIVE_CREDENTIAL_VARIABLES = (
    "GH_TOKEN",
    "GITHUB_TOKEN",
    "GH_ENTERPRISE_TOKEN",
    "GITHUB_ENTERPRISE_TOKEN",
)
# BPR-0797. The run-time answer to "am I inside the automated test boundary?".
# The composition in `src/app` reads it before it may bind the real system
# browser opener and the real GitHub CLI transport, so a row whose child does
# not see it is a row allowed to open a browser on whoever runs the suite.
# `bpr_add_network_isolated_test` sets it for every row it registers; this
# reads it back out of CTest's own manifest rather than out of the CMake
# source, because the source says what was asked for and the manifest says
# what the row will actually run with.
#
# The marker lives in ENVIRONMENT_MODIFICATION, not ENVIRONMENT, and the check
# follows it there. `set_tests_properties(<row> PROPERTIES ENVIRONMENT ...)`
# replaces ENVIRONMENT outright after the seam returns, which on this tree
# would strip an ENVIRONMENT marker from the hundred-odd rows that go on to
# set their own `QT_QPA_PLATFORM=offscreen` - among them every
# `application_device_authorization_*` course. CTest applies
# ENVIRONMENT_MODIFICATION after ENVIRONMENT, so no row-level write reaches it.
AUTOMATED_TEST_BOUNDARY_VARIABLE = "BPR_AUTOMATED_TEST_BOUNDARY"
AUTOMATED_TEST_BOUNDARY_MODIFICATION = f"{AUTOMATED_TEST_BOUNDARY_VARIABLE}=set:1"
# The one row that stands outside the boundary on purpose. It composes the
# application the way a person's own build does - real opener, real GitHub CLI
# offer - and asserts that identity without beginning a flow, against a closed
# loopback port. It carries the seam's `set:1` like every other row and then
# erases it with its own `unset:`, in that order, so the manifest shows both
# the rule and the one named exception rather than a row the seam missed.
AUTOMATED_TEST_BOUNDARY_PRODUCT_RUN_TEST = (
    "application_composition_capabilities_product_run"
)
AUTOMATED_TEST_BOUNDARY_ERASURE = f"{AUTOMATED_TEST_BOUNDARY_VARIABLE}=unset:"

STAGE_ZERO_PRELOADER_SOURCE = """import hashlib
import os
import stat
import sys

path = sys.argv[1]
expected = sys.argv[2]
descriptor = os.open(path, os.O_RDONLY | os.O_CLOEXEC | os.O_NOFOLLOW)
try:
    before = os.fstat(descriptor)
    if not stat.S_ISREG(before.st_mode) or before.st_size <= 0 or before.st_size > 1048576:
        raise SystemExit("designated-live-stage-zero: launcher is not a bounded regular file")
    source = bytearray()
    while len(source) <= 1048576:
        block = os.read(descriptor, min(65536, 1048577 - len(source)))
        if not block:
            break
        source.extend(block)
    after = os.fstat(descriptor)
finally:
    os.close(descriptor)

identity = lambda value: (
    value.st_dev,
    value.st_ino,
    value.st_mode,
    value.st_uid,
    value.st_gid,
    value.st_size,
    value.st_mtime_ns,
    value.st_ctime_ns,
)
captured = bytes(source)
if identity(before) != identity(after) or len(captured) != before.st_size:
    raise SystemExit("designated-live-stage-zero: launcher changed while captured")
if hashlib.sha256(captured).hexdigest() != expected:
    raise SystemExit("designated-live-stage-zero: launcher digest mismatch")
sys.argv = [path, *sys.argv[3:]]
scope = {"__name__": "__main__", "__file__": path}
exec(compile(captured, path, "exec"), scope, scope)
"""
STAGE_ZERO_PRELOADER = f"exec({STAGE_ZERO_PRELOADER_SOURCE!r})"
LIVE_SOURCE_REQUIRED = {
    "src/app/CMakeLists.txt",
    "cmake/BprDesignatedLiveStageZero.cmake",
    "cmake/BprTestIsolation.cmake",
    "scripts/designated_live_macos_capsule.py",
}
MAXIMUM_LIVE_SOURCE_MANIFEST_BYTES = 1024 * 1024


@dataclass(frozen=True)
class LiveImageIdentity:
    source_sha256: str
    stage_zero_sha256: str


def sha256_path(path: pathlib.Path) -> str:
    digest = hashlib.sha256()
    with path.open("rb") as source:
        while block := source.read(1024 * 1024):
            digest.update(block)
    return digest.hexdigest()


def cmake_sources(root: pathlib.Path) -> list[pathlib.Path]:
    """Read this checkout's sources without descending into nested repositories.

    A nested checkout has its own registrations, whether its .git marker is a
    directory or a worktree file. Prune those roots and generated directories
    before walking them; exclusions apply only below the requested root.
    """
    result: list[pathlib.Path] = []
    for directory, directories, files in os.walk(root):
        base = pathlib.Path(directory)
        directories[:] = [
            name
            for name in directories
            if name not in {".git", "build", "_build"}
            and (base / name).relative_to(root).parts != (".mask", "sessions")
            and not (base / name / ".git").exists()
        ]
        for name in files:
            path = base / name
            if path.is_file() and (path.name == "CMakeLists.txt" or path.suffix == ".cmake"):
                result.append(path)
    return sorted(result)


def registration_inventory(root: pathlib.Path) -> tuple[list[str], int, int, int]:
    raw: list[str] = []
    isolated = 0
    live = 0
    exact_live = 0
    for path in cmake_sources(root):
        text = path.read_text(encoding="utf-8", errors="strict")
        if RAW_REGISTRATION.search(text):
            raw.append(path.relative_to(root).as_posix())
        isolated += len(ISOLATED_REGISTRATION.findall(text))
        live += len(LIVE_REGISTRATION.findall(text))
        exact_live += len(EXACT_LIVE_REGISTRATION.findall(text))
    return raw, isolated, live, exact_live


def raw_registration_failures(root: pathlib.Path, raw: list[str]) -> list[str]:
    """Check that every raw `add_test` is the seam's own or an enumerated row.

    A file named by `MACOS_UNSANDBOXED_TESTS` may hold exactly the raw
    registrations enumerated for it, each spelled `NAME <test> COMMAND
    <target>` with nothing else, so a second row or an argument cannot ride
    in on the exception.
    """
    allowed: dict[str, set[str]] = {}
    for name, exception in MACOS_UNSANDBOXED_TESTS.items():
        allowed.setdefault(exception.source, set()).add(
            f"NAME {name} COMMAND {exception.target}"
        )
    unowned = [
        path for path in raw if path != RAW_REGISTRATION_OWNER and path not in allowed
    ]
    if RAW_REGISTRATION_OWNER not in raw or unowned:
        return [
            f"raw add_test ownership is {raw!r}, expected only "
            f"{RAW_REGISTRATION_OWNER} and the enumerated macOS exceptions "
            f"{sorted(allowed)!r}"
        ]
    failures: list[str] = []
    for path in raw:
        if path not in allowed:
            continue
        text = (root / path).read_text(encoding="utf-8", errors="strict")
        calls = RAW_REGISTRATION.findall(text)
        registrations = [
            " ".join(arguments.split())
            for arguments in RAW_REGISTRATION_ARGUMENTS.findall(text)
        ]
        if len(calls) != len(registrations) or sorted(registrations) != sorted(
            allowed[path]
        ):
            failures.append(
                f"raw add_test registrations in {path} are {registrations!r} "
                f"across {len(calls)} calls, expected exactly "
                f"{sorted(allowed[path])!r}"
            )
    return failures


def composition_symbols(
    executable: pathlib.Path, nm: pathlib.Path = MACOS_NM
) -> list[str] | None:
    """The `bpr::app::` symbols an executable carries, or None if unknowable.

    None when the table cannot be read, and when it holds no `bpr::` symbol at
    all: every enumerated row links the adapters it tests, so an empty or
    stripped table would make "no composition symbol" true of anything.
    """
    try:
        listed = subprocess.run(
            [str(nm), "-C", str(executable)],
            capture_output=True,
            text=True,
            errors="replace",
            check=False,
            timeout=300,
        )
    except (OSError, subprocess.TimeoutExpired):
        return None
    if listed.returncode != 0:
        return None
    lines = listed.stdout.splitlines()
    if not any("bpr::" in line for line in lines):
        return None
    return [line for line in lines if COMPOSITION_SYMBOL_NAMESPACE in line]


def macos_unsandboxed_failures(
    name: str,
    command: Any,
    labels: Any,
    prefix: list[str],
    exception: MacosUnsandboxedTest,
    symbol_probe: Callable[[pathlib.Path], list[str] | None] | None,
) -> list[str]:
    """Check an enumerated macOS row that runs outside the sandbox runner."""
    failures: list[str] = []
    if isinstance(command, list) and command[: len(prefix)] == prefix:
        failures.append(
            f"{name} is pinned as running outside the macOS sandbox but is "
            "registered under it; retire it from the pinned set"
        )
        return failures
    if command is None:
        # CTest omits a raw row's command when its executable is not on disk:
        # a partial build. Unlike a runner-prefixed row, whose command is the
        # runner, this row's symbol table cannot be checked until it is built.
        failures.append(
            f"{name} runs outside the macOS sandbox and its executable is not "
            f"built, so it cannot be inspected for {COMPOSITION_SYMBOL_NAMESPACE} "
            f"symbols; build target {exception.target} first"
        )
        return failures
    if (
        not isinstance(command, list)
        or len(command) != 1
        or not isinstance(command[0], str)
        or pathlib.PurePosixPath(command[0]).name != exception.executable
    ):
        failures.append(
            f"{name} must run only its own executable {exception.executable} "
            f"with no wrapper or argument: {command!r}"
        )
        return failures
    if not isinstance(labels, list) or set(labels) != {MACOS_UNSANDBOXED_LABEL}:
        failures.append(
            f"{name} labels are {labels!r}, expected only {MACOS_UNSANDBOXED_LABEL}"
        )
    symbols = (
        symbol_probe(pathlib.Path(command[0])) if symbol_probe is not None else None
    )
    if symbols is None:
        failures.append(
            f"{name} runs outside the macOS sandbox and its executable could not "
            f"be inspected for {COMPOSITION_SYMBOL_NAMESPACE} symbols"
        )
    elif symbols:
        failures.append(
            f"{name} runs outside the macOS sandbox but links {len(symbols)} "
            f"{COMPOSITION_SYMBOL_NAMESPACE} symbols, so it can compose the "
            f"application: {symbols[0]}"
        )
    return failures


def uncontained_registration_count(
    root: pathlib.Path, *, exclude_pending: bool = False
) -> int:
    """Count the registrations that opt a test out of Windows containment.

    Only the argument list of a `bpr_add_network_isolated_test(...)` call
    counts; the wrapper's own option declaration and comments do not.
    """
    count = 0
    for path in cmake_sources(root):
        text = path.read_text(encoding="utf-8", errors="strict")
        for arguments in ISOLATED_REGISTRATION_ARGUMENTS.findall(text):
            if UNCONTAINED_KEYWORD.search(arguments):
                name = re.search(r"\bNAME\s+(\S+)", arguments)
                registration = (path.relative_to(root).as_posix(), name[1] if name else "")
                if exclude_pending and registration in WINDOWS_PENDING_REGISTRATIONS:
                    continue
                count += 1
    return count


def pin_registration_failures(manifest: dict[str, Any], *, windows: bool) -> list[str]:
    """[[BPR-1343]]. Every WINDOWS_UNCONTAINED registration has its Windows pin.

    The wrapper labels such a row on every platform, so a macOS or Linux author
    learns at once that the row needs an entry in WINDOWS_UNCONTAINED_TESTS.
    An unmeasured pin is accepted there; on Windows it is refused until the
    row has been measured contained and its measured refusal recorded.
    """
    failures: list[str] = []
    tests = manifest.get("tests")
    if not isinstance(tests, list):
        return failures
    for test in tests:
        name = test.get("name")
        labels = property_value(test, "LABELS")
        if not isinstance(name, str) or not isinstance(labels, list):
            continue
        if WINDOWS_UNCONTAINED_REGISTRATION_LABEL not in labels:
            continue
        pin = WINDOWS_UNCONTAINED_TESTS.get(name)
        if pin is None:
            failures.append(
                f"{name} is registered WINDOWS_UNCONTAINED without an entry in "
                "WINDOWS_UNCONTAINED_TESTS; add one in the same commit, "
                f'"{UNMEASURED_PIN_PREFIX}<platform>)" until Windows measures it'
            )
        elif windows and pin.startswith(UNMEASURED_PIN_PREFIX):
            failures.append(
                f"{name} is pinned {pin!r}; measure it contained on Windows and "
                "record its measured refusal"
            )
    return failures


def property_value(test: dict[str, Any], name: str) -> Any | None:
    for candidate in test.get("properties", []):
        if candidate.get("name") == name:
            return candidate.get("value")
    return None


def exit_verdict_failures(test: dict[str, Any], name: str) -> list[str]:
    # The ordinary registration seam adds these exact failure-only guards.
    # Neither can turn a failed process into a pass; the live lane still
    # accepts no verdict property because its reviewed command has a separate
    # owner. The value is compared whole, so a row that keeps the property name
    # while widening what it matches is not mistaken for the inherited one.
    present = sorted(
        candidate.get("name")
        for candidate in test.get("properties", [])
        if candidate.get("name") in FORBIDDEN_EXIT_VERDICT_PROPERTIES
        and not (
            name != LIVE_TEST_NAME
            and candidate.get("name") == "FAIL_REGULAR_EXPRESSION"
            and candidate.get("value") == INHERITED_FAILURE_EXPRESSIONS
        )
    )
    return (
        [f"{name} must use process exit as its only verdict; found {present!r}"]
        if present
        else []
    )


def inherited_verdict_failures(
    manifest: dict[str, Any],
    macos_unsandboxed: dict[str, MacosUnsandboxedTest] | None = None,
) -> list[str]:
    """Check that every configured row still carries the seam's own verdict.

    `cmake/BprTestIsolation.cmake` claims a row added later inherits the
    fail-closed verdict and that the guarantee cannot drift. Nothing enforced
    that claim: a row-level `set_tests_properties(... FAIL_REGULAR_EXPRESSION
    ...)` replaces the property outright and the manifest gate passed anyway.
    This asserts the property's presence and its exact value on every row,
    which is where such a replacement becomes visible.

    Three kinds of row are exempt, each for a reason that is written down
    rather than inferred: the live lane, which accepts no verdict property at
    all; the rows labelled `bpr_expects_failed_run`, whose subject is a failed
    run and which keep only the workspace refusal entry; and the enumerated
    macOS rows registered outside the seam, which cannot inherit anything and
    are held to the stronger rule instead - no pass expression, so their exit
    status is the only thing that decides them. Independently of those, a row
    labelled `bpr_expects_workspace_recovery_refusal` drops the workspace
    refusal entry and keeps the rest (BPR-1050).
    """
    failures: list[str] = []
    exempt = set(macos_unsandboxed or {})
    tests = manifest.get("tests")
    if not isinstance(tests, list):
        return failures
    for test in tests:
        name = test.get("name", "<unnamed>")
        if name == LIVE_TEST_NAME:
            continue
        if name in exempt:
            if property_value(test, "PASS_REGULAR_EXPRESSION") is not None:
                failures.append(
                    f"{name} runs outside the registration seam and so inherits "
                    "no failure verdict; it must keep process exit as its only "
                    "verdict and carry no PASS_REGULAR_EXPRESSION"
                )
            continue
        value = property_value(test, "FAIL_REGULAR_EXPRESSION")
        labels = property_value(test, "LABELS") or []
        labels = labels if isinstance(labels, list) else []
        refusal_exempt = EXPECTS_WORKSPACE_RECOVERY_REFUSAL_LABEL in labels
        if refusal_exempt and name not in EXPECTS_WORKSPACE_RECOVERY_REFUSAL_TESTS:
            failures.append(
                f"{name} takes the {EXPECTS_WORKSPACE_RECOVERY_REFUSAL_LABEL} "
                "exemption without being recorded in "
                "EXPECTS_WORKSPACE_RECOVERY_REFUSAL_TESTS"
            )

        def expected(expressions: list[str]) -> list[str] | None:
            kept = [
                expression
                for expression in expressions
                if not (refusal_exempt and expression == WORKSPACE_REFUSAL_EXPRESSION)
            ]
            return kept or None

        if EXPECTS_FAILED_RUN_LABEL in labels and EXPECTS_NONZERO_EXIT_LABEL in labels:
            failures.append(
                f"{name} carries both {EXPECTS_FAILED_RUN_LABEL} and "
                f"{EXPECTS_NONZERO_EXIT_LABEL}; the first already covers the second"
            )
            continue
        if EXPECTS_FAILED_RUN_LABEL in labels:
            if name not in EXPECTS_FAILED_RUN_TESTS:
                failures.append(
                    f"{name} takes the {EXPECTS_FAILED_RUN_LABEL} exemption "
                    "without being recorded in EXPECTS_FAILED_RUN_TESTS"
                )
            if value != expected(EXPECTS_FAILED_RUN_EXPRESSIONS):
                failures.append(
                    f"{name} is an expected-failure row and must carry no "
                    "verdict expression, only "
                    f"{expected(EXPECTS_FAILED_RUN_EXPRESSIONS)!r}; found {value!r}"
                )
            continue
        if EXPECTS_NONZERO_EXIT_LABEL in labels:
            if name not in EXPECTS_NONZERO_EXIT_TESTS:
                failures.append(
                    f"{name} takes the {EXPECTS_NONZERO_EXIT_LABEL} exemption "
                    "without being recorded in EXPECTS_NONZERO_EXIT_TESTS"
                )
            if value != expected(EXPECTS_NONZERO_EXIT_EXPRESSIONS):
                failures.append(
                    f"{name} asserts its own non-zero exit and must still carry "
                    f"{expected(EXPECTS_NONZERO_EXIT_EXPRESSIONS)!r}; found {value!r}"
                )
            continue
        if name in EXPECTS_NONZERO_EXIT_TESTS or name in EXPECTS_FAILED_RUN_TESTS:
            failures.append(
                f"{name} is recorded as an exempt row but carries neither "
                f"{EXPECTS_FAILED_RUN_LABEL} nor {EXPECTS_NONZERO_EXIT_LABEL}"
            )
            continue
        if value != expected(INHERITED_FAILURE_EXPRESSIONS):
            failures.append(
                f"{name} must carry the inherited fail-closed verdict "
                f"{expected(INHERITED_FAILURE_EXPRESSIONS)!r}; found {value!r}"
            )
    return failures


def environment_injection_failures(test: dict[str, Any], name: str) -> list[str]:
    failures: list[str] = []
    dangerous = set(PRE_BOUNDARY_INJECTION_VARIABLES)
    environment = property_value(test, "ENVIRONMENT")
    if isinstance(environment, list):
        for entry in environment:
            variable = entry.split("=", 1)[0] if isinstance(entry, str) else ""
            if variable in dangerous:
                failures.append(f"{name} sets pre-boundary variable {variable}")

    modifications = property_value(test, "ENVIRONMENT_MODIFICATION")
    expected = {f"{variable}=unset:" for variable in PRE_BOUNDARY_INJECTION_VARIABLES}
    actual = set(modifications) if isinstance(modifications, list) else set()
    missing = sorted(expected - actual)
    if missing:
        failures.append(f"{name} lacks pre-boundary environment scrubs: {missing!r}")
    for entry in actual:
        variable = entry.split("=", 1)[0]
        if variable in dangerous and entry not in expected:
            failures.append(f"{name} modifies pre-boundary variable: {entry}")
    return failures


def boundary_marker_failures(test: dict[str, Any], name: str) -> list[str]:
    """Check that a row tells its child process it is inside the boundary."""
    failures: list[str] = []
    environment = property_value(test, "ENVIRONMENT")
    if isinstance(environment, list):
        for entry in environment:
            variable = entry.split("=", 1)[0] if isinstance(entry, str) else ""
            if variable == AUTOMATED_TEST_BOUNDARY_VARIABLE:
                failures.append(
                    f"{name} carries the boundary marker in ENVIRONMENT, where "
                    "a row-level write erases it"
                )

    modifications = property_value(test, "ENVIRONMENT_MODIFICATION")
    ordered = [
        entry for entry in modifications if isinstance(entry, str)
    ] if isinstance(modifications, list) else []
    actual = set(ordered)
    if AUTOMATED_TEST_BOUNDARY_MODIFICATION not in actual:
        failures.append(
            f"{name} lacks the automated-test boundary marker "
            f"{AUTOMATED_TEST_BOUNDARY_MODIFICATION}"
        )
    # The product-run row is the one row allowed a second entry, and only the
    # erasure, and only after the seam's own marker: CTest applies the list in
    # order, so `unset:` before `set:1` would leave the row inside after all.
    erasure_allowed = name == AUTOMATED_TEST_BOUNDARY_PRODUCT_RUN_TEST
    if erasure_allowed:
        marker_at = (
            ordered.index(AUTOMATED_TEST_BOUNDARY_MODIFICATION)
            if AUTOMATED_TEST_BOUNDARY_MODIFICATION in actual
            else -1
        )
        erasure_at = (
            ordered.index(AUTOMATED_TEST_BOUNDARY_ERASURE)
            if AUTOMATED_TEST_BOUNDARY_ERASURE in actual
            else -1
        )
        if erasure_at < 0:
            failures.append(
                f"{name} is the product-run row and must erase the boundary "
                f"marker with {AUTOMATED_TEST_BOUNDARY_ERASURE}"
            )
        elif marker_at >= 0 and erasure_at < marker_at:
            failures.append(
                f"{name} erases the boundary marker before the seam sets it, "
                "so the row would run inside the boundary after all"
            )
    for entry in sorted(actual):
        variable = entry.split("=", 1)[0]
        if variable != AUTOMATED_TEST_BOUNDARY_VARIABLE:
            continue
        if entry == AUTOMATED_TEST_BOUNDARY_MODIFICATION:
            continue
        if erasure_allowed and entry == AUTOMATED_TEST_BOUNDARY_ERASURE:
            continue
        failures.append(f"{name} modifies the boundary marker: {entry}")
    return failures


def live_credential_failures(test: dict[str, Any], name: str) -> list[str]:
    failures: list[str] = []
    credentials = set(LIVE_CREDENTIAL_VARIABLES)
    environment = property_value(test, "ENVIRONMENT")
    if isinstance(environment, list):
        for entry in environment:
            variable = entry.split("=", 1)[0] if isinstance(entry, str) else ""
            if variable in credentials:
                failures.append(f"{name} sets ambient credential {variable}")

    modifications = property_value(test, "ENVIRONMENT_MODIFICATION")
    expected = {f"{variable}=unset:" for variable in LIVE_CREDENTIAL_VARIABLES}
    actual = set(modifications) if isinstance(modifications, list) else set()
    missing = sorted(expected - actual)
    if missing:
        failures.append(f"{name} lacks ambient credential scrubs: {missing!r}")
    for entry in actual:
        variable = entry.split("=", 1)[0]
        if variable in credentials and entry not in expected:
            failures.append(f"{name} modifies ambient credential: {entry}")
    return failures


def expected_prefix(
    backend: str,
    profile: pathlib.Path | None,
    linux_launcher: pathlib.Path | None,
    windows_launcher: pathlib.Path | None,
    python: pathlib.Path | None,
    macos_runner: pathlib.Path | None,
) -> list[str]:
    if backend == "macos-sandbox-exec":
        if profile is None or python is None or macos_runner is None:
            raise ValueError("macOS backend requires profile, Python, and runner")
        return [
            str(python.absolute()),
            "-I",
            "-S",
            str(macos_runner.resolve()),
            "--sandbox-exec",
            "/usr/bin/sandbox-exec",
            "--profile-template",
            str(profile.resolve()),
        ]
    if backend == "linux-network-namespace":
        if linux_launcher is None:
            raise ValueError("Linux backend requires a launcher")
        return [str(linux_launcher.resolve())]
    if backend == "windows-appcontainer":
        if windows_launcher is None:
            raise ValueError("Windows backend requires a launcher")
        return [str(windows_launcher.resolve())]
    raise ValueError(f"unknown backend: {backend}")


def manifest_command(
    ctest: pathlib.Path, build_dir: pathlib.Path, build_config: str | None
) -> list[str]:
    """The `ctest --show-only` invocation that yields the configured manifest.

    A multi-configuration generator lists nothing until told which
    configuration, so the registration names the one it runs in.
    """
    command = [str(ctest), "--test-dir", str(build_dir)]
    if build_config:
        command.extend(["--build-config", build_config])
    command.append("--show-only=json-v1")
    return command


def comparable_command(value: Any) -> Any:
    """Compare a configured command the way the host compares paths.

    CTest writes every path in its JSON manifest with forward slashes, while
    `pathlib` resolves one with the platform separator. On Windows that makes
    the very same program compare unequal on separator alone, which reads as a
    substituted command when nothing was substituted. Windows treats the two
    separators as one path, so folding them keeps this comparison exact in
    meaning rather than merely looser, and no other platform is affected.
    """
    if os.name != "nt" or not isinstance(value, list):
        return value
    return [
        item.replace("\\", "/") if isinstance(item, str) else item for item in value
    ]


def configured_failures(
    manifest: dict[str, Any],
    prefix: list[str],
    macos_runner: bool = False,
    live_command: list[str] | None = None,
    required_commands: dict[str, list[str]] | None = None,
    windows_uncontained: frozenset[str] = frozenset(),
    macos_unsandboxed: dict[str, MacosUnsandboxedTest] | None = None,
    symbol_probe: Callable[[pathlib.Path], list[str] | None] | None = None,
) -> list[str]:
    """Check every configured test against the boundary.

    `windows_uncontained` is the exact set of test names permitted to run
    without the launcher prefix; it is non-empty only for the Windows backend.
    `macos_unsandboxed` is the enumerated set permitted to run without the
    sandbox runner, each checked through `symbol_probe`; it is given only for
    the macOS backend.
    """
    macos_unsandboxed = macos_unsandboxed or {}
    failures: list[str] = []
    tests = manifest.get("tests")
    if not isinstance(tests, list) or not tests:
        return ["CTest JSON contains no tests"]
    prefix = comparable_command(prefix)
    live_command = comparable_command(live_command)
    if required_commands is not None:
        required_commands = {
            name: comparable_command(command)
            for name, command in required_commands.items()
        }
    live_named = [test for test in tests if test.get("name") == LIVE_TEST_NAME]
    if live_command is None:
        if live_named:
            failures.append(f"{LIVE_TEST_NAME} is configured while the live lane is disabled")
    elif len(live_named) != 1:
        failures.append(
            f"configured live exception count is {len(live_named)}, expected exactly one"
        )

    if required_commands is not None:
        if set(required_commands) != REQUIRED_COMMAND_BOUND_TESTS:
            failures.append(
                "required command bindings must contain the exact protected pair: "
                f"{sorted(required_commands)!r}"
            )
        for required_name in sorted(REQUIRED_COMMAND_BOUND_TESTS):
            expected_command = required_commands.get(required_name)
            named = [test for test in tests if test.get("name") == required_name]
            if len(named) != 1:
                failures.append(
                    f"protected test {required_name} count is {len(named)}, expected one"
                )
            elif comparable_command(named[0].get("command")) != expected_command:
                failures.append(
                    f"protected test {required_name} does not use its exact command: "
                    f"{named[0].get('command')!r}"
                )
            if expected_command is not None:
                renamed = [
                    test.get("name", "<unnamed>")
                    for test in tests
                    if test.get("name") != required_name
                    and comparable_command(test.get("command")) == expected_command
                ]
                if renamed:
                    failures.append(
                        f"protected command for {required_name} is registered under "
                        f"other names: {renamed!r}"
                    )

    for test in tests:
        name = test.get("name", "<unnamed>")
        failures.extend(environment_injection_failures(test, name))
        if name in EXIT_VERDICT_TESTS:
            failures.extend(exit_verdict_failures(test, name))
        command = comparable_command(test.get("command"))
        labels = property_value(test, "LABELS")
        if name == LIVE_TEST_NAME:
            if live_command is not None and command != live_command:
                failures.append(
                    f"{name} does not use the exact runner/approval command: {command!r}"
                )
            if not isinstance(labels, list) or set(labels) != {LIVE_TEST_LABEL}:
                failures.append(
                    f"{name} labels are {labels!r}, expected only {LIVE_TEST_LABEL}"
                )
            if property_value(test, "TIMEOUT") != 1800.0:
                failures.append(f"{name} must retain its exact 1800-second timeout")
            failures.extend(live_credential_failures(test, name))
            continue
        # Every row past this point runs inside the automated boundary and has
        # to say so. The live lane above is the one row that must not: it drives
        # the shipped application against real GitHub on purpose, from an image
        # this file already requires to be built with BUILD_TESTING=OFF, and a
        # marker there would hand it the recording stand-ins it exists to avoid.
        failures.extend(boundary_marker_failures(test, name))
        if isinstance(labels, list) and LIVE_TEST_LABEL in labels:
            failures.append(
                f"{name} uses {LIVE_TEST_LABEL}; only {LIVE_TEST_NAME} may be live"
            )
        uncontained_labelled = isinstance(labels, list) and WINDOWS_UNCONTAINED_LABEL in labels
        if name in windows_uncontained:
            if isinstance(command, list) and command[: len(prefix)] == prefix:
                failures.append(
                    f"{name} is pinned as {WINDOWS_UNCONTAINED_LABEL} but is registered "
                    "contained; retire it from the pinned set"
                )
            if not uncontained_labelled:
                failures.append(f"{name} lacks the {WINDOWS_UNCONTAINED_LABEL} label")
            if isinstance(labels, list) and "bpr_network_isolated" in labels:
                failures.append(
                    f"{name} carries bpr_network_isolated while running uncontained"
                )
            continue
        if name in macos_unsandboxed:
            failures.extend(
                macos_unsandboxed_failures(
                    name,
                    command,
                    labels,
                    prefix,
                    macos_unsandboxed[name],
                    symbol_probe,
                )
            )
            continue
        if uncontained_labelled:
            failures.append(
                f"{name} uses {WINDOWS_UNCONTAINED_LABEL} but is not in the pinned "
                "Windows set"
            )
        if not isinstance(command, list) or command[: len(prefix)] != prefix:
            failures.append(f"{name} does not start with {prefix!r}: {command!r}")
        elif macos_runner:
            tail = command[len(prefix) :]
            if (
                len(tail) < 4
                or tail[0] != "--loopback-port-count"
                or not tail[1].isdigit()
                or int(tail[1]) > 8
            ):
                failures.append(f"{name} has invalid runner authority: {tail!r}")
            else:
                delimiter = 3 if tail[2:3] == ["--unrelated-endpoint-probe"] else 2
                if tail[delimiter : delimiter + 1] != ["--"] or len(tail) <= delimiter + 1:
                    failures.append(f"{name} has no runner command delimiter: {tail!r}")
        if not isinstance(labels, list) or "bpr_network_isolated" not in labels:
            failures.append(f"{name} lacks the bpr_network_isolated label")
        if macos_runner and isinstance(command, list) and command[: len(prefix)] == prefix:
            tail = command[len(prefix) :]
            if len(tail) >= 2 and tail[0] == "--loopback-port-count" and tail[1].isdigit():
                count = int(tail[1])
                has_fixture_label = isinstance(labels, list) and "bpr_loopback_fixture" in labels
                if (count > 0) != has_fixture_label:
                    failures.append(f"{name} loopback count and label disagree")
                expected_count = MACOS_LOOPBACK_AUTHORITIES.get(name, 0)
                if count != expected_count:
                    failures.append(
                        f"{name} has loopback count {count}, expected {expected_count}"
                    )
                has_unrelated_flag = tail[2:3] == ["--unrelated-endpoint-probe"]
                has_unrelated_label = (
                    isinstance(labels, list)
                    and "bpr_unrelated_endpoint_probe" in labels
                )
                expected_unrelated = name == MACOS_UNRELATED_ENDPOINT_PROBE
                if has_unrelated_flag != expected_unrelated:
                    failures.append(f"{name} unrelated-probe flag is incorrect")
                if has_unrelated_label != expected_unrelated:
                    failures.append(f"{name} unrelated-probe label is incorrect")
    return failures


def inspect_live_image(
    image: pathlib.Path,
    expected_sha256: str,
    mount_parent: pathlib.Path,
    build_dir: pathlib.Path,
    root: pathlib.Path,
    approval: pathlib.Path,
) -> tuple[LiveImageIdentity | None, list[str]]:
    """Validate the tests-disabled producer and exact read-only image inputs."""
    failures: list[str] = []
    if not hasattr(os, "geteuid"):
        # The identity contract below is written in POSIX owner terms, and the
        # designated live lane exists only on macOS. Refuse rather than crash
        # on a platform that cannot express the check.
        return None, [
            "live image identity requires POSIX owner semantics this "
            "platform does not provide"
        ]
    if not all(
        path.is_absolute()
        for path in (image, mount_parent, build_dir, approval)
    ):
        return None, [
            "live image, mount parent, producer build, and approval must be absolute"
        ]
    if len(expected_sha256) != 64 or any(
        character not in "0123456789abcdef" for character in expected_sha256
    ):
        return None, ["live image SHA-256 is not a literal canonical digest"]
    try:
        resolved_image = image.resolve(strict=True)
        resolved_mount_parent = mount_parent.resolve(strict=True)
        resolved_build = build_dir.resolve(strict=True)
        resolved_approval = approval.resolve(strict=True)
    except OSError as error:
        return None, [f"live image producer input is unavailable: {error}"]
    if (
        image != resolved_image
        or mount_parent != resolved_mount_parent
        or build_dir != resolved_build
        or approval != resolved_approval
    ):
        failures.append("live image producer paths must be resolved and immutable")
    if image.is_symlink() or not resolved_image.is_file():
        failures.append("live image is not a non-symlink regular file")
    if mount_parent.is_symlink() or not resolved_mount_parent.is_dir():
        failures.append("live mount parent is not a non-symlink directory")
    else:
        mount_status = resolved_mount_parent.stat()
        if mount_status.st_uid != os.geteuid() or mount_status.st_mode & 0o077:
            failures.append("live mount parent is not owner-private")
    if approval.is_symlink() or not resolved_approval.is_file():
        failures.append("live approval is not a non-symlink regular file")
    else:
        approval_status = resolved_approval.stat()
        parent_status = resolved_approval.parent.stat()
        if (
            approval_status.st_uid != os.geteuid()
            or approval_status.st_mode & 0o077
            or parent_status.st_uid != os.geteuid()
            or parent_status.st_mode & 0o077
        ):
            failures.append("live approval is not external and owner-private")
    try:
        resolved_image.relative_to(resolved_build)
    except ValueError:
        failures.append("live image is outside its explicit producer build directory")
    for private_scope in (resolved_build, resolved_mount_parent):
        try:
            resolved_approval.relative_to(private_scope)
        except ValueError:
            continue
        failures.append("live approval is not external to producer and mount paths")

    if resolved_image.is_file():
        observed_image_sha256 = sha256_path(resolved_image)
        if observed_image_sha256 != expected_sha256:
            failures.append("live image digest differs from its literal expected SHA-256")

    cache = resolved_build / "CMakeCache.txt"
    if not cache.is_file():
        failures.append("live producer build has no CMakeCache.txt")
        return None, failures
    text = cache.read_text(encoding="utf-8", errors="strict")
    required_cache = {
        "BUILD_TESTING:BOOL": "OFF",
        "BPR_BUILD_QT:BOOL": "ON",
        "BPR_BUILD_DESIGNATED_LIVE_MACOS_CAPSULE:BOOL": "ON",
        "CMAKE_BUILD_TYPE:STRING": "Release",
        "CMAKE_HOME_DIRECTORY:INTERNAL": str(root.resolve()),
    }
    for key, expected in required_cache.items():
        match = re.search(rf"^{re.escape(key)}=(.*)$", text, re.MULTILINE)
        if match is None or match.group(1) != expected:
            failures.append(
                f"live producer cache {key} is "
                f"{None if match is None else match.group(1)!r}, expected {expected!r}"
            )

    source_manifest = resolved_image.parent / "source-manifest.txt"
    source_sha256: str | None = None
    stage_zero_sha256: str | None = None
    if source_manifest.is_symlink() or not source_manifest.is_file():
        failures.append("live producer source-manifest.txt is unavailable")
    else:
        with source_manifest.open("rb") as source:
            source_bytes = source.read(MAXIMUM_LIVE_SOURCE_MANIFEST_BYTES + 1)
        if (
            not source_bytes
            or len(source_bytes) > MAXIMUM_LIVE_SOURCE_MANIFEST_BYTES
            or not source_bytes.endswith(b"\n")
            or b"\r" in source_bytes
            or b"\n\n" in source_bytes
        ):
            failures.append(
                "live producer source manifest framing is not bounded canonical ASCII/LF"
            )
        source_sha256 = hashlib.sha256(source_bytes).hexdigest()
        if source_sha256 != resolved_image.parent.name:
            failures.append(
                "live producer source manifest digest differs from source identity"
            )
        seen: set[str] = set()
        try:
            lines = source_bytes.removesuffix(b"\n").decode("ascii").split("\n")
        except UnicodeDecodeError:
            lines = []
            failures.append("live producer source manifest is not ASCII")
        for line in lines:
            match = re.fullmatch(r"([A-Za-z0-9_./+-]+)=([0-9a-f]{64})", line)
            if match is None:
                failures.append("live producer source manifest entry is malformed")
                continue
            relative, digest = match.groups()
            pure = pathlib.PurePosixPath(relative)
            if (
                pure.is_absolute()
                or ".." in pure.parts
                or relative in seen
                or pure.as_posix() != relative
            ):
                failures.append("live producer source manifest entry is unsafe")
                continue
            seen.add(relative)
            current = root / relative
            if current.is_symlink() or not current.is_file():
                failures.append(f"live current source entry is unavailable: {relative}")
                continue
            current_digest = sha256_path(current)
            if current_digest != digest:
                failures.append(f"live current source differs from producer: {relative}")
            if relative == "scripts/designated_live_macos_capsule.py":
                stage_zero_sha256 = digest
        for required in sorted(LIVE_SOURCE_REQUIRED - seen):
            failures.append(f"live producer source manifest lacks {required}")

    source_candidates = [
        path
        for base in (root / "src", root / "cmake")
        if base.is_dir()
        for path in base.rglob("*")
        if path.is_file()
    ]
    source_candidates.extend(
        path
        for path in (root / "CMakeLists.txt", root / "CMakePresets.json")
        if path.is_file()
    )
    if not source_candidates:
        failures.append("live freshness inventory found no product source")
    elif resolved_image.stat().st_mtime_ns < max(
        path.stat().st_mtime_ns for path in source_candidates
    ):
        failures.append("live image predates product source or build configuration")
    identity = (
        LiveImageIdentity(source_sha256, stage_zero_sha256)
        if source_sha256 is not None and stage_zero_sha256 is not None
        else None
    )
    return identity, failures


def live_image_failures(
    image: pathlib.Path,
    expected_sha256: str,
    mount_parent: pathlib.Path,
    build_dir: pathlib.Path,
    root: pathlib.Path,
    approval: pathlib.Path,
) -> list[str]:
    return inspect_live_image(
        image,
        expected_sha256,
        mount_parent,
        build_dir,
        root,
        approval,
    )[1]


def live_stage_zero_command(
    root: pathlib.Path,
    image: pathlib.Path,
    expected_sha256: str,
    mount_parent: pathlib.Path,
    approval: pathlib.Path,
    identity: LiveImageIdentity,
    profile: str | None = None,
) -> list[str]:
    command = [
        "/usr/bin/python3",
        "-I",
        "-S",
        "-c",
        STAGE_ZERO_PRELOADER,
        str((root / "scripts/designated_live_macos_capsule.py").absolute()),
        identity.stage_zero_sha256,
        "stage-zero",
        "--image",
        str(image.absolute()),
        "--expected-image-sha256",
        expected_sha256,
        "--mount-parent",
        str(mount_parent.absolute()),
        "--source-sha256",
        identity.source_sha256,
        "--attended-launch",
        "--approval",
        str(approval.absolute()),
    ]
    if profile is not None:
        if not re.fullmatch(r"[1-9][0-9]*", profile) or int(profile) > (1 << 64) - 1:
            raise ValueError("live profile must be a canonical positive uint64")
        command.extend(["--bpr-profile", profile])
    return command


def main() -> int:
    parser = argparse.ArgumentParser()
    parser.add_argument("--root", required=True, type=pathlib.Path)
    parser.add_argument("--build-dir", required=True, type=pathlib.Path)
    parser.add_argument("--ctest", required=True, type=pathlib.Path)
    parser.add_argument("--backend", required=True)
    # A multi-configuration generator registers its tests per configuration,
    # and `ctest --show-only` lists nothing for such a tree until told which
    # one; without this the gate saw an empty manifest on Windows (BPR-0432).
    parser.add_argument("--build-config")
    parser.add_argument("--profile", type=pathlib.Path)
    parser.add_argument("--python", type=pathlib.Path)
    parser.add_argument("--macos-runner", type=pathlib.Path)
    parser.add_argument("--linux-launcher", type=pathlib.Path)
    parser.add_argument("--windows-launcher", type=pathlib.Path)
    parser.add_argument("--live-image", type=pathlib.Path)
    parser.add_argument("--live-image-sha256")
    parser.add_argument("--live-mount-parent", type=pathlib.Path)
    parser.add_argument("--live-build-dir", type=pathlib.Path)
    parser.add_argument("--live-approval", type=pathlib.Path)
    parser.add_argument("--live-profile")
    arguments = parser.parse_args()

    raw, isolated, live, exact_live = registration_inventory(arguments.root)
    failures: list[str] = raw_registration_failures(arguments.root, raw)
    if isolated < 1:
        failures.append("no isolated test registrations were found")
    if live != 1 or exact_live != 1:
        failures.append(
            "designated live source registration must be exactly one empty fixed call: "
            f"calls={live}, exact={exact_live}"
        )
    # A registration inside a foreach covers several pinned names, so the
    # source count bounds the set from above rather than matching it; the
    # manifest check below pins every name exactly, in both directions.
    uncontained = uncontained_registration_count(arguments.root, exclude_pending=True)
    if uncontained == 0 or uncontained > len(WINDOWS_UNCONTAINED_TESTS):
        failures.append(
            f"WINDOWS_UNCONTAINED has {uncontained} registrations outside the explicit pending inventory, "
            f"expected between one and {len(WINDOWS_UNCONTAINED_TESTS)}, the "
            "size of the pinned set"
        )

    shown = subprocess.run(
        manifest_command(arguments.ctest, arguments.build_dir, arguments.build_config),
        capture_output=True,
        text=True,
        check=False,
    )
    if shown.returncode != 0:
        # The exit names a failure that prints nothing: inside an
        # AppContainer started from a non-interactive (SSH or service)
        # session, ctest.exe stops at 0xC0000142 before its first line.
        failures.append(
            f"ctest manifest failed with exit {shown.returncode} "
            f"(0x{shown.returncode & 0xFFFFFFFF:08X}): {shown.stderr.strip()}"
        )
        manifest: dict[str, Any] = {"tests": []}
    else:
        try:
            manifest = json.loads(shown.stdout)
        except json.JSONDecodeError as error:
            failures.append(f"ctest manifest is not JSON: {error}")
            manifest = {"tests": []}
    failures.extend(
        pin_registration_failures(manifest, windows=arguments.backend == WINDOWS_BACKEND)
    )

    try:
        prefix = expected_prefix(
            arguments.backend,
            arguments.profile,
            arguments.linux_launcher,
            arguments.windows_launcher,
            arguments.python,
            arguments.macos_runner,
        )
    except ValueError as error:
        failures.append(str(error))
        prefix = []
    if prefix:
        live_arguments = (
            arguments.live_image,
            arguments.live_image_sha256,
            arguments.live_mount_parent,
            arguments.live_build_dir,
            arguments.live_approval,
        )
        if any(value is not None for value in live_arguments) and not all(
            value is not None for value in live_arguments
        ):
            failures.append(
                "live image, literal digest, mount parent, producer build, and approval arguments must be supplied together"
            )
            live_command = None
        elif all(value is not None for value in live_arguments):
            identity, live_failures = inspect_live_image(
                arguments.live_image,
                arguments.live_image_sha256,
                arguments.live_mount_parent,
                arguments.live_build_dir,
                arguments.root,
                arguments.live_approval,
            )
            failures.extend(live_failures)
            live_command = (
                live_stage_zero_command(
                    arguments.root,
                    arguments.live_image,
                    arguments.live_image_sha256,
                    arguments.live_mount_parent,
                    arguments.live_approval,
                    identity,
                    arguments.live_profile,
                )
                if identity is not None
                else None
            )
        else:
            live_command = None
        if arguments.python is None:
            failures.append("exact protected command binding requires Python")
            required_commands = None
        else:
            protected_prefix = (
                [*prefix, "--loopback-port-count", "0", "--"]
                if arguments.backend == "macos-sandbox-exec"
                else prefix
            )
            required_commands = {
                "architecture_boundaries": [
                    *protected_prefix,
                    str(arguments.python.absolute()),
                    str(
                        (
                            arguments.root
                            / "scripts"
                            / "verify_architecture_boundaries.py"
                        ).resolve()
                    ),
                    "--root",
                    str(arguments.root.resolve()),
                    "--gate",
                    "architecture",
                ],
                "architecture_boundary_contract": [
                    *protected_prefix,
                    str(arguments.python.absolute()),
                    str(
                        (
                            arguments.root
                            / "tests"
                            / "scripts"
                            / "architecture_boundary_tests.py"
                        ).resolve()
                    ),
                ],
            }
        macos_unsandboxed = (
            MACOS_UNSANDBOXED_TESTS
            if arguments.backend == "macos-sandbox-exec"
            else None
        )
        failures.extend(
            configured_failures(
                manifest,
                prefix,
                macos_runner=arguments.backend == "macos-sandbox-exec",
                live_command=live_command,
                required_commands=required_commands,
                windows_uncontained=(
                    frozenset(WINDOWS_UNCONTAINED_TESTS)
                    if arguments.backend == WINDOWS_BACKEND
                    else frozenset()
                ),
                macos_unsandboxed=macos_unsandboxed,
                symbol_probe=composition_symbols,
            )
        )
        failures.extend(
            inherited_verdict_failures(
                manifest,
                macos_unsandboxed=macos_unsandboxed,
            )
        )

    if failures:
        for failure in failures:
            print(f"TEST_NETWORK_ISOLATION_FAILED:{failure}", flush=True)
        return 1
    print(
        "TEST_NETWORK_ISOLATION_OK:"
        f"configured={len(manifest['tests'])}:registrations={isolated}:"
        f"backend={arguments.backend}",
        flush=True,
    )
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
