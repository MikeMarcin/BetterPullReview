# [[BPR-1674]] Built with the same configuration and hardening as the tests.
bpr_add_executable(test_qualification_assertion_probe ../support/qualification_assertion_probe.cpp)
bpr_enable_hardening(test_qualification_assertion_probe)
bpr_enable_warnings(test_qualification_assertion_probe)

bpr_add_executable(test_release_maintenance_core release_maintenance_tests.cpp)
target_link_libraries(test_release_maintenance_core PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_release_maintenance_core)
bpr_enable_warnings(test_release_maintenance_core)
bpr_add_network_isolated_test(NAME core_release_maintenance COMMAND test_release_maintenance_core)

bpr_add_executable(test_profile_data_reset_core profile_data_reset_tests.cpp)
target_link_libraries(test_profile_data_reset_core PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_profile_data_reset_core)
bpr_enable_warnings(test_profile_data_reset_core)
bpr_add_network_isolated_test(NAME core_profile_data_reset COMMAND test_profile_data_reset_core)

# [[BPR-2377]]
bpr_add_executable(test_agent_session_management_core agent_session_management_tests.cpp)
target_link_libraries(test_agent_session_management_core PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_agent_session_management_core)
bpr_enable_warnings(test_agent_session_management_core)
bpr_add_network_isolated_test(NAME core_agent_session_management COMMAND test_agent_session_management_core)

# The History menu of a chat with an agent: New session's offer and the items.
bpr_add_executable(test_chat_history_core chat_history_tests.cpp)
target_link_libraries(test_chat_history_core PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_chat_history_core)
bpr_enable_warnings(test_chat_history_core)
bpr_add_network_isolated_test(NAME core_chat_history COMMAND test_chat_history_core)

# RFC-BPR-0130. The one header row of a chat with an agent, and its words.
bpr_add_executable(test_chat_header_core chat_header_tests.cpp)
target_link_libraries(test_chat_header_core PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_chat_header_core)
bpr_enable_warnings(test_chat_header_core)
bpr_add_network_isolated_test(NAME core_chat_header COMMAND test_chat_header_core)

# Expand and Restore of a chat with an agent: one chat over the code at a time.
bpr_add_executable(test_chat_expansion_core chat_expansion_tests.cpp)
target_link_libraries(test_chat_expansion_core PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_chat_expansion_core)
bpr_enable_warnings(test_chat_expansion_core)
bpr_add_network_isolated_test(NAME core_chat_expansion COMMAND test_chat_expansion_core)
set_tests_properties(core_chat_expansion PROPERTIES PASS_REGULAR_EXPRESSION "chat-expansion-core:pass")

# RFC-BPR-0130 stage 2. The one Send and Stop rule of every chat.
bpr_add_executable(test_chat_send_core chat_send_tests.cpp)
target_link_libraries(test_chat_send_core PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_chat_send_core)
bpr_enable_warnings(test_chat_send_core)
bpr_add_network_isolated_test(NAME core_chat_send COMMAND test_chat_send_core)

# RFC-BPR-0130 stage 6. The one notice of every chat.
bpr_add_executable(test_chat_notice_core chat_notice_tests.cpp)
target_link_libraries(test_chat_notice_core PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_chat_notice_core)
bpr_enable_warnings(test_chat_notice_core)
bpr_add_network_isolated_test(NAME core_chat_notice COMMAND test_chat_notice_core)

# RFC-BPR-0130 stage 3. A chat's conversation as one value, its delta and the
# one ending line.
bpr_add_executable(test_chat_transcript_core chat_transcript_tests.cpp)
target_link_libraries(test_chat_transcript_core PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_chat_transcript_core)
bpr_enable_warnings(test_chat_transcript_core)
bpr_add_network_isolated_test(NAME core_chat_transcript COMMAND test_chat_transcript_core)

# RFC-BPR-0130 stage 5. The Agent tab's running turn, folded from what the
# host observes of its run, and what an ended turn's answer is made of.
bpr_add_executable(test_agent_live_turn_core agent_live_turn_tests.cpp)
target_link_libraries(test_agent_live_turn_core PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_agent_live_turn_core)
bpr_enable_warnings(test_agent_live_turn_core)
bpr_add_network_isolated_test(NAME core_agent_live_turn COMMAND test_agent_live_turn_core)

bpr_add_executable(test_release_update_core release_update_tests.cpp)
target_link_libraries(test_release_update_core PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_release_update_core)
bpr_enable_warnings(test_release_update_core)
bpr_add_network_isolated_test(NAME core_release_update COMMAND test_release_update_core)

bpr_add_executable(
    test_better_pull_review_core_tests
    foundation_tests.cpp
)

target_link_libraries(
    test_better_pull_review_core_tests
    PRIVATE
        BetterPullReview::Core
)
bpr_enable_hardening(test_better_pull_review_core_tests)
bpr_enable_warnings(test_better_pull_review_core_tests)

bpr_add_network_isolated_test(NAME core_foundation COMMAND test_better_pull_review_core_tests)

bpr_add_executable(
    test_better_pull_review_github_core_tests
    github_policy_tests.cpp
)

target_link_libraries(
    test_better_pull_review_github_core_tests
    PRIVATE
        BetterPullReview::Core
)
bpr_enable_hardening(test_better_pull_review_github_core_tests)
bpr_enable_warnings(test_better_pull_review_github_core_tests)

bpr_add_network_isolated_test(
    NAME core_github_policy
    COMMAND test_better_pull_review_github_core_tests
)

bpr_add_executable(
    test_better_pull_review_epoch_core_tests
    epoch_policy_tests.cpp
)

target_link_libraries(
    test_better_pull_review_epoch_core_tests
    PRIVATE
        BetterPullReview::Core
)
bpr_enable_hardening(test_better_pull_review_epoch_core_tests)
bpr_enable_warnings(test_better_pull_review_epoch_core_tests)

bpr_add_network_isolated_test(
    NAME core_epoch_policy
    COMMAND test_better_pull_review_epoch_core_tests
)

# [[BPR-1557]] The Updates line's places, stops and steps, the base first.
bpr_add_executable(
    test_better_pull_review_update_line_core_tests
    update_line_tests.cpp
)

target_link_libraries(
    test_better_pull_review_update_line_core_tests
    PRIVATE
        BetterPullReview::Core
)
bpr_enable_hardening(test_better_pull_review_update_line_core_tests)
bpr_enable_warnings(test_better_pull_review_update_line_core_tests)

bpr_add_network_isolated_test(
    NAME core_update_line
    COMMAND test_better_pull_review_update_line_core_tests
)

bpr_add_executable(
    test_better_pull_review_diff_core_tests
    diff_model_tests.cpp
)

target_link_libraries(
    test_better_pull_review_diff_core_tests
    PRIVATE
        BetterPullReview::Core
)
bpr_enable_hardening(test_better_pull_review_diff_core_tests)
bpr_enable_warnings(test_better_pull_review_diff_core_tests)

bpr_add_network_isolated_test(
    NAME core_diff_model
    COMMAND test_better_pull_review_diff_core_tests
)

bpr_add_executable(
    test_better_pull_review_diff_compute_core_tests
    diff_compute_tests.cpp
)

target_link_libraries(
    test_better_pull_review_diff_compute_core_tests
    PRIVATE
        BetterPullReview::Core
)
bpr_enable_hardening(test_better_pull_review_diff_compute_core_tests)
bpr_enable_warnings(test_better_pull_review_diff_compute_core_tests)

bpr_add_network_isolated_test(
    NAME core_diff_compute
    COMMAND test_better_pull_review_diff_compute_core_tests
)

# [[BPR-1481]] Intraline ranges from dtl's common scalars.
bpr_add_executable(
    test_better_pull_review_diff_intraline_core_tests
    diff_intraline_tests.cpp
)

target_link_libraries(
    test_better_pull_review_diff_intraline_core_tests
    PRIVATE
        BetterPullReview::Core
)
bpr_enable_hardening(test_better_pull_review_diff_intraline_core_tests)
bpr_enable_warnings(test_better_pull_review_diff_intraline_core_tests)

bpr_add_network_isolated_test(
    NAME core_diff_intraline
    COMMAND test_better_pull_review_diff_intraline_core_tests
)

# [[BPR-1465]] The diff engine's evaluation seam.
bpr_add_executable(
    test_better_pull_review_diff_compute_components_core_tests
    diff_compute_components_tests.cpp
)

target_link_libraries(
    test_better_pull_review_diff_compute_components_core_tests
    PRIVATE
        BetterPullReview::Core
)
bpr_enable_hardening(test_better_pull_review_diff_compute_components_core_tests)
bpr_enable_warnings(test_better_pull_review_diff_compute_components_core_tests)

bpr_add_network_isolated_test(
    NAME core_diff_compute_components
    COMMAND test_better_pull_review_diff_compute_components_core_tests
)

# [[BPR-1366]] Uninterrupted diff timings over large synthetic pairs. The row
# runs the smallest size as a check; run the executable with no arguments in an
# optimized tree for the timing table.
bpr_add_executable(
    bench_better_pull_review_diff_compute
    diff_compute_benchmark.cpp
)

target_link_libraries(
    bench_better_pull_review_diff_compute
    PRIVATE
        BetterPullReview::Core
)
bpr_enable_hardening(bench_better_pull_review_diff_compute)
bpr_enable_warnings(bench_better_pull_review_diff_compute)

bpr_add_network_isolated_test(
    NAME core_diff_compute_benchmark
    COMMAND bench_better_pull_review_diff_compute 3 2000
)

bpr_add_executable(
    test_better_pull_review_diff_semantics_core_tests
    diff_semantics_tests.cpp
)

target_link_libraries(
    test_better_pull_review_diff_semantics_core_tests
    PRIVATE
        BetterPullReview::Core
)
bpr_enable_hardening(test_better_pull_review_diff_semantics_core_tests)
bpr_enable_warnings(test_better_pull_review_diff_semantics_core_tests)

bpr_add_network_isolated_test(
    NAME core_diff_semantics
    COMMAND test_better_pull_review_diff_semantics_core_tests
)

bpr_add_executable(
    test_better_pull_review_comparison_preparation_core_tests
    comparison_preparation_tests.cpp
)

target_link_libraries(
    test_better_pull_review_comparison_preparation_core_tests
    PRIVATE
        BetterPullReview::Core
)
bpr_enable_hardening(test_better_pull_review_comparison_preparation_core_tests)
bpr_enable_warnings(test_better_pull_review_comparison_preparation_core_tests)

bpr_add_network_isolated_test(
    NAME core_comparison_preparation
    COMMAND test_better_pull_review_comparison_preparation_core_tests
)

bpr_add_executable(
    test_better_pull_review_diff_transition_core_tests
    diff_transition_tests.cpp
)

target_link_libraries(
    test_better_pull_review_diff_transition_core_tests
    PRIVATE
        BetterPullReview::Core
)
bpr_enable_hardening(test_better_pull_review_diff_transition_core_tests)
bpr_enable_warnings(test_better_pull_review_diff_transition_core_tests)

bpr_add_network_isolated_test(
    NAME core_diff_transition
    COMMAND test_better_pull_review_diff_transition_core_tests
)

bpr_add_executable(
    test_better_pull_review_workbench_interaction_core_tests
    workbench_interaction_tests.cpp
)

target_link_libraries(
    test_better_pull_review_workbench_interaction_core_tests
    PRIVATE
        BetterPullReview::Core
)
bpr_enable_hardening(test_better_pull_review_workbench_interaction_core_tests)
bpr_enable_warnings(test_better_pull_review_workbench_interaction_core_tests)

bpr_add_network_isolated_test(
    NAME core_workbench_interaction
    COMMAND test_better_pull_review_workbench_interaction_core_tests
)

bpr_add_executable(
    test_better_pull_review_appearance_core_tests
    appearance_model_tests.cpp
)

target_link_libraries(
    test_better_pull_review_appearance_core_tests
    PRIVATE
        BetterPullReview::Core
)
bpr_enable_hardening(test_better_pull_review_appearance_core_tests)
bpr_enable_warnings(test_better_pull_review_appearance_core_tests)

bpr_add_network_isolated_test(
    NAME core_appearance_policy
    COMMAND test_better_pull_review_appearance_core_tests
)

bpr_add_executable(
    test_better_pull_review_appearance_contrast_core_tests
    appearance_contrast_tests.cpp
)

target_link_libraries(
    test_better_pull_review_appearance_contrast_core_tests
    PRIVATE
        BetterPullReview::Core
)
bpr_enable_hardening(test_better_pull_review_appearance_contrast_core_tests)
bpr_enable_warnings(test_better_pull_review_appearance_contrast_core_tests)

bpr_add_network_isolated_test(
    NAME core_appearance_contrast
    COMMAND test_better_pull_review_appearance_contrast_core_tests
)

# [[BPR-1583]]. The one avatar rule: slot, initials and the tone table's contrast.
bpr_add_executable(
    test_better_pull_review_identity_avatar_core_tests
    identity_avatar_tests.cpp
)

target_link_libraries(
    test_better_pull_review_identity_avatar_core_tests
    PRIVATE
        BetterPullReview::Core
)
bpr_enable_hardening(test_better_pull_review_identity_avatar_core_tests)
bpr_enable_warnings(test_better_pull_review_identity_avatar_core_tests)

bpr_add_network_isolated_test(
    NAME core_identity_avatar
    COMMAND test_better_pull_review_identity_avatar_core_tests
)
set_tests_properties(core_identity_avatar PROPERTIES PASS_REGULAR_EXPRESSION "identity-avatar-core-tests:pass")

bpr_add_executable(
    test_better_pull_review_theme_exchange_core_tests
    theme_exchange_tests.cpp
)

target_link_libraries(
    test_better_pull_review_theme_exchange_core_tests
    PRIVATE
        BetterPullReview::Core
)
bpr_enable_hardening(test_better_pull_review_theme_exchange_core_tests)
bpr_enable_warnings(test_better_pull_review_theme_exchange_core_tests)

bpr_add_network_isolated_test(
    NAME core_theme_exchange
    COMMAND test_better_pull_review_theme_exchange_core_tests
)

bpr_add_executable(
    test_better_pull_review_review_ledger_core_tests
    review_ledger_tests.cpp
)

target_link_libraries(
    test_better_pull_review_review_ledger_core_tests
    PRIVATE
        BetterPullReview::Core
)
bpr_enable_hardening(test_better_pull_review_review_ledger_core_tests)
bpr_enable_warnings(test_better_pull_review_review_ledger_core_tests)

bpr_add_network_isolated_test(
    NAME core_review_ledger
    COMMAND test_better_pull_review_review_ledger_core_tests
)

bpr_add_executable(
    test_better_pull_review_review_round_trip_core_tests
    review_round_trip_tests.cpp
)

target_link_libraries(
    test_better_pull_review_review_round_trip_core_tests
    PRIVATE
        BetterPullReview::Core
)
bpr_enable_hardening(test_better_pull_review_review_round_trip_core_tests)
bpr_enable_warnings(test_better_pull_review_review_round_trip_core_tests)

bpr_add_network_isolated_test(
    NAME core_review_round_trip
    COMMAND test_better_pull_review_review_round_trip_core_tests
)

bpr_add_executable(
    test_better_pull_review_conversation_reactions_core_tests
    conversation_reactions_tests.cpp
)

target_link_libraries(
    test_better_pull_review_conversation_reactions_core_tests
    PRIVATE
        BetterPullReview::Core
)
bpr_enable_hardening(test_better_pull_review_conversation_reactions_core_tests)
bpr_enable_warnings(test_better_pull_review_conversation_reactions_core_tests)

bpr_add_network_isolated_test(
    NAME core_conversation_reactions
    COMMAND test_better_pull_review_conversation_reactions_core_tests
)

# [[BPR-1781]]. What Overview's Tour tab shows.
bpr_add_executable(
    test_better_pull_review_overview_tour_core_tests
    overview_tour_tests.cpp
)

target_link_libraries(
    test_better_pull_review_overview_tour_core_tests
    PRIVATE
        BetterPullReview::Core
)
bpr_enable_hardening(test_better_pull_review_overview_tour_core_tests)
bpr_enable_warnings(test_better_pull_review_overview_tour_core_tests)

bpr_add_network_isolated_test(
    NAME core_overview_tour
    COMMAND test_better_pull_review_overview_tour_core_tests
)

# RFC-BPR-0133 ([[BPR-2445]]). Who may write a tour, where an entry point
# leads, what the drawer's Tour tab holds and the tour's chats in brief.
bpr_add_executable(
    test_better_pull_review_tour_authoring_core_tests
    tour_authoring_tests.cpp
)

target_link_libraries(
    test_better_pull_review_tour_authoring_core_tests
    PRIVATE
        BetterPullReview::Core
)
bpr_enable_hardening(test_better_pull_review_tour_authoring_core_tests)
bpr_enable_warnings(test_better_pull_review_tour_authoring_core_tests)

bpr_add_network_isolated_test(
    NAME core_tour_authoring
    COMMAND test_better_pull_review_tour_authoring_core_tests
)

# [[BPR-2458]]. The right drawer's tabs follow the document tab in front:
# the context, its tabs, the tab in front and where a tab asked for goes.
bpr_add_executable(
    test_better_pull_review_drawer_tabs_core_tests
    drawer_tabs_tests.cpp
)

target_link_libraries(
    test_better_pull_review_drawer_tabs_core_tests
    PRIVATE
        BetterPullReview::Core
)
bpr_enable_hardening(test_better_pull_review_drawer_tabs_core_tests)
bpr_enable_warnings(test_better_pull_review_drawer_tabs_core_tests)

bpr_add_network_isolated_test(
    NAME core_drawer_tabs
    COMMAND test_better_pull_review_drawer_tabs_core_tests
)

# [[BPR-2505]]. The tabs a pull request opens on: Overview's Status and the
# code's Comments, never the ones the last pull request was left on.
bpr_add_executable(
    test_better_pull_review_review_open_tabs_core_tests
    review_open_tabs_tests.cpp
)

target_link_libraries(
    test_better_pull_review_review_open_tabs_core_tests
    PRIVATE
        BetterPullReview::Core
)
bpr_enable_hardening(test_better_pull_review_review_open_tabs_core_tests)
bpr_enable_warnings(test_better_pull_review_review_open_tabs_core_tests)

bpr_add_network_isolated_test(
    NAME core_review_open_tabs
    COMMAND test_better_pull_review_review_open_tabs_core_tests
)

# [[BPR-1991]]. RFC-BPR-0099's head: where the tour stands and its action.
bpr_add_executable(
    test_better_pull_review_tour_publication_head_core_tests
    tour_publication_head_tests.cpp
)

target_link_libraries(
    test_better_pull_review_tour_publication_head_core_tests
    PRIVATE
        BetterPullReview::Core
)
bpr_enable_hardening(test_better_pull_review_tour_publication_head_core_tests)
bpr_enable_warnings(test_better_pull_review_tour_publication_head_core_tests)

bpr_add_network_isolated_test(
    NAME core_tour_publication_head
    COMMAND test_better_pull_review_tour_publication_head_core_tests
)

# [[BPR-1900]]. The tour session: tools per request, the read-only tool
# check, the transcript and the whole-tour proposal with its anchors.
bpr_add_executable(
    test_better_pull_review_tour_agent_session_core_tests
    tour_agent_session_tests.cpp
)
target_link_libraries(
    test_better_pull_review_tour_agent_session_core_tests
    PRIVATE
        BetterPullReview::Core
)
bpr_enable_hardening(test_better_pull_review_tour_agent_session_core_tests)
bpr_enable_warnings(test_better_pull_review_tour_agent_session_core_tests)
bpr_add_network_isolated_test(
    NAME core_tour_agent_session
    COMMAND test_better_pull_review_tour_agent_session_core_tests
)

# [[BPR-1916]]. `/skill` references: finding, resolving, completing.
bpr_add_executable(
    test_better_pull_review_skill_references_core_tests
    skill_references_tests.cpp
)
target_link_libraries(
    test_better_pull_review_skill_references_core_tests
    PRIVATE
        BetterPullReview::Core
)
bpr_enable_hardening(test_better_pull_review_skill_references_core_tests)
bpr_enable_warnings(test_better_pull_review_skill_references_core_tests)
bpr_add_network_isolated_test(
    NAME core_skill_references
    COMMAND test_better_pull_review_skill_references_core_tests
)

# [[BPR-2463]]. How a named skill reaches a run, and the staged folder.
bpr_add_executable(test_better_pull_review_skill_delivery_core_tests skill_delivery_tests.cpp)
target_link_libraries(test_better_pull_review_skill_delivery_core_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_skill_delivery_core_tests)
bpr_enable_warnings(test_better_pull_review_skill_delivery_core_tests)
bpr_add_network_isolated_test(NAME core_skill_delivery COMMAND test_better_pull_review_skill_delivery_core_tests)
set_tests_properties(core_skill_delivery PROPERTIES PASS_REGULAR_EXPRESSION "skill-delivery-tests:pass")

# [[BPR-1805]]. Whether the open tour stop is read or written.
bpr_add_executable(
    test_better_pull_review_tour_stop_view_core_tests
    tour_stop_view_tests.cpp
)

target_link_libraries(
    test_better_pull_review_tour_stop_view_core_tests
    PRIVATE
        BetterPullReview::Core
)
bpr_enable_hardening(test_better_pull_review_tour_stop_view_core_tests)
bpr_enable_warnings(test_better_pull_review_tour_stop_view_core_tests)

bpr_add_network_isolated_test(
    NAME core_tour_stop_view
    COMMAND test_better_pull_review_tour_stop_view_core_tests
)

# [[BPR-1775]]. Who may edit a published comment and whether a save is written.
bpr_add_executable(
    test_better_pull_review_comment_edit_core_tests
    comment_edit_tests.cpp
)

target_link_libraries(
    test_better_pull_review_comment_edit_core_tests
    PRIVATE
        BetterPullReview::Core
)
bpr_enable_hardening(test_better_pull_review_comment_edit_core_tests)
bpr_enable_warnings(test_better_pull_review_comment_edit_core_tests)

bpr_add_network_isolated_test(
    NAME core_comment_edit
    COMMAND test_better_pull_review_comment_edit_core_tests
)

# [[BPR-1774]]. Who may edit the description and whether a save is written.
bpr_add_executable(
    test_better_pull_review_description_edit_core_tests
    description_edit_tests.cpp
)

target_link_libraries(
    test_better_pull_review_description_edit_core_tests
    PRIVATE
        BetterPullReview::Core
)
bpr_enable_hardening(test_better_pull_review_description_edit_core_tests)
bpr_enable_warnings(test_better_pull_review_description_edit_core_tests)

bpr_add_network_isolated_test(
    NAME core_description_edit
    COMMAND test_better_pull_review_description_edit_core_tests
)

# [[BPR-2286]]. A follow-up's rounds, proposals and apply decisions.
bpr_add_executable(
    test_better_pull_review_agent_follow_up_core_tests
    agent_follow_up_tests.cpp
)

target_link_libraries(
    test_better_pull_review_agent_follow_up_core_tests
    PRIVATE
        BetterPullReview::Core
)
bpr_enable_hardening(test_better_pull_review_agent_follow_up_core_tests)
bpr_enable_warnings(test_better_pull_review_agent_follow_up_core_tests)

bpr_add_network_isolated_test(
    NAME core_agent_follow_up
    COMMAND test_better_pull_review_agent_follow_up_core_tests
)
set_tests_properties(core_agent_follow_up PROPERTIES PASS_REGULAR_EXPRESSION "agent-follow-up-core-tests:pass")

# [[BPR-2465]]. A finding's chat proposes changes to the finding and its
# comment: the block read, the place judged, the proposal planned and
# applied, and the edit kept apart from the agent's own text.
bpr_add_executable(
    test_better_pull_review_finding_edit_core_tests
    finding_edit_tests.cpp
)

target_link_libraries(
    test_better_pull_review_finding_edit_core_tests
    PRIVATE
        BetterPullReview::Core
)
bpr_enable_hardening(test_better_pull_review_finding_edit_core_tests)
bpr_enable_warnings(test_better_pull_review_finding_edit_core_tests)

bpr_add_network_isolated_test(
    NAME core_finding_edit
    COMMAND test_better_pull_review_finding_edit_core_tests
)
set_tests_properties(core_finding_edit PROPERTIES PASS_REGULAR_EXPRESSION "finding-edit-core-tests:pass")

# [[BPR-1864]]. The words a workbench window's title says.
bpr_add_executable(
    test_better_pull_review_window_title_core_tests
    window_title_tests.cpp
)

target_link_libraries(
    test_better_pull_review_window_title_core_tests
    PRIVATE
        BetterPullReview::Core
)
bpr_enable_hardening(test_better_pull_review_window_title_core_tests)
bpr_enable_warnings(test_better_pull_review_window_title_core_tests)

bpr_add_network_isolated_test(
    NAME core_window_title
    COMMAND test_better_pull_review_window_title_core_tests
)

# [[BPR-1852]]. Who may change the draft state, whether a change is written,
# and what the window shows while reads catch up.
bpr_add_executable(
    test_better_pull_review_draft_state_core_tests
    draft_state_tests.cpp
)

target_link_libraries(
    test_better_pull_review_draft_state_core_tests
    PRIVATE
        BetterPullReview::Core
)
bpr_enable_hardening(test_better_pull_review_draft_state_core_tests)
bpr_enable_warnings(test_better_pull_review_draft_state_core_tests)

bpr_add_network_isolated_test(
    NAME core_draft_state
    COMMAND test_better_pull_review_draft_state_core_tests
)

# [[BPR-2329]]. Auto-merge's offer, decisions and overlay.
bpr_add_executable(
    test_better_pull_review_auto_merge_core_tests
    auto_merge_tests.cpp
)

target_link_libraries(
    test_better_pull_review_auto_merge_core_tests
    PRIVATE
        BetterPullReview::Core
)
bpr_enable_hardening(test_better_pull_review_auto_merge_core_tests)
bpr_enable_warnings(test_better_pull_review_auto_merge_core_tests)

bpr_add_network_isolated_test(
    NAME core_auto_merge
    COMMAND test_better_pull_review_auto_merge_core_tests
)

# [[BPR-2327]]. Merge's blockers in order and the heading they decide.
bpr_add_executable(
    test_better_pull_review_merge_blockers_core_tests
    merge_blockers_tests.cpp
)

target_link_libraries(
    test_better_pull_review_merge_blockers_core_tests
    PRIVATE
        BetterPullReview::Core
)
bpr_enable_hardening(test_better_pull_review_merge_blockers_core_tests)
bpr_enable_warnings(test_better_pull_review_merge_blockers_core_tests)

bpr_add_network_isolated_test(
    NAME core_merge_blockers
    COMMAND test_better_pull_review_merge_blockers_core_tests
)

# [[BPR-2328]]. The conflicting files a local merge check reports.
bpr_add_executable(
    test_better_pull_review_merge_conflict_check_core_tests
    merge_conflict_check_tests.cpp
)

target_link_libraries(
    test_better_pull_review_merge_conflict_check_core_tests
    PRIVATE
        BetterPullReview::Core
)
bpr_enable_hardening(test_better_pull_review_merge_conflict_check_core_tests)
bpr_enable_warnings(test_better_pull_review_merge_conflict_check_core_tests)

bpr_add_network_isolated_test(
    NAME core_merge_conflict_check
    COMMAND test_better_pull_review_merge_conflict_check_core_tests
)

# [[BPR-1804]]. The reviewer picker's transitions and decisions.
bpr_add_executable(
    test_better_pull_review_reviewer_request_core_tests
    reviewer_request_tests.cpp
)

target_link_libraries(
    test_better_pull_review_reviewer_request_core_tests
    PRIVATE
        BetterPullReview::Core
)
bpr_enable_hardening(test_better_pull_review_reviewer_request_core_tests)
bpr_enable_warnings(test_better_pull_review_reviewer_request_core_tests)

bpr_add_network_isolated_test(
    NAME core_reviewer_request
    COMMAND test_better_pull_review_reviewer_request_core_tests
)

bpr_add_executable(
    test_better_pull_review_defect_workflow_core_tests
    defect_workflow_tests.cpp
)

target_link_libraries(
    test_better_pull_review_defect_workflow_core_tests
    PRIVATE
        BetterPullReview::Core
)
bpr_enable_hardening(test_better_pull_review_defect_workflow_core_tests)
bpr_enable_warnings(test_better_pull_review_defect_workflow_core_tests)

bpr_add_network_isolated_test(
    NAME core_defect_workflow
    COMMAND test_better_pull_review_defect_workflow_core_tests
)

bpr_add_executable(
    test_better_pull_review_review_queue_core_tests
    review_queue_tests.cpp
)

target_link_libraries(
    test_better_pull_review_review_queue_core_tests
    PRIVATE
        BetterPullReview::Core
)
bpr_enable_hardening(test_better_pull_review_review_queue_core_tests)
bpr_enable_warnings(test_better_pull_review_review_queue_core_tests)

bpr_add_network_isolated_test(
    NAME core_review_queue
    COMMAND test_better_pull_review_review_queue_core_tests
)

bpr_add_executable(
    test_better_pull_review_review_queue_attention_core_tests
    review_queue_attention_tests.cpp
)

target_link_libraries(
    test_better_pull_review_review_queue_attention_core_tests
    PRIVATE
        BetterPullReview::Core
)
bpr_enable_hardening(test_better_pull_review_review_queue_attention_core_tests)
bpr_enable_warnings(test_better_pull_review_review_queue_attention_core_tests)

bpr_add_network_isolated_test(
    NAME core_review_queue_attention
    COMMAND test_better_pull_review_review_queue_attention_core_tests
)

bpr_add_executable(
    test_better_pull_review_home_next_move_core_tests
    home_next_move_tests.cpp
)

target_link_libraries(
    test_better_pull_review_home_next_move_core_tests
    PRIVATE
        BetterPullReview::Core
)
bpr_enable_hardening(test_better_pull_review_home_next_move_core_tests)
bpr_enable_warnings(test_better_pull_review_home_next_move_core_tests)

bpr_add_network_isolated_test(
    NAME core_home_next_move
    COMMAND test_better_pull_review_home_next_move_core_tests
)

bpr_add_executable(
    test_better_pull_review_home_ignore_core_tests
    home_ignore_tests.cpp
)

target_link_libraries(
    test_better_pull_review_home_ignore_core_tests
    PRIVATE
        BetterPullReview::Core
)
bpr_enable_hardening(test_better_pull_review_home_ignore_core_tests)
bpr_enable_warnings(test_better_pull_review_home_ignore_core_tests)

bpr_add_network_isolated_test(
    NAME core_home_ignore
    COMMAND test_better_pull_review_home_ignore_core_tests
)

bpr_add_executable(
    test_better_pull_review_agent_profile_core_tests
    agent_profile_tests.cpp
)
target_link_libraries(
    test_better_pull_review_agent_profile_core_tests
    PRIVATE
        BetterPullReview::Core
)
bpr_enable_hardening(test_better_pull_review_agent_profile_core_tests)
bpr_enable_warnings(test_better_pull_review_agent_profile_core_tests)

bpr_add_network_isolated_test(
    NAME core_agent_profile
    COMMAND test_better_pull_review_agent_profile_core_tests
)
set_tests_properties(
    core_agent_profile
    PROPERTIES
        PASS_REGULAR_EXPRESSION "agent-profile-tests:pass"
)

# [[BPR-1301]]. The Claude process wrapper path's text rules.
bpr_add_executable(test_better_pull_review_agent_wrapper_core_tests agent_wrapper_tests.cpp)
target_link_libraries(test_better_pull_review_agent_wrapper_core_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_agent_wrapper_core_tests)
bpr_enable_warnings(test_better_pull_review_agent_wrapper_core_tests)
bpr_add_network_isolated_test(NAME core_agent_wrapper COMMAND test_better_pull_review_agent_wrapper_core_tests)
set_tests_properties(core_agent_wrapper PROPERTIES PASS_REGULAR_EXPRESSION "agent-wrapper-tests:pass")

# [[BPR-2215]]. Process output shown without its terminal escape sequences.
bpr_add_executable(test_better_pull_review_terminal_text_core_tests terminal_text_tests.cpp)
target_link_libraries(test_better_pull_review_terminal_text_core_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_terminal_text_core_tests)
bpr_enable_warnings(test_better_pull_review_terminal_text_core_tests)
bpr_add_network_isolated_test(NAME core_terminal_text COMMAND test_better_pull_review_terminal_text_core_tests)
set_tests_properties(core_terminal_text PROPERTIES PASS_REGULAR_EXPRESSION "terminal-text-tests:pass")

# [[BPR-1748]]. RFC-BPR-0092's agent setup: rows, choice, checks, steps.
bpr_add_executable(test_better_pull_review_agent_setup_core_tests agent_setup_tests.cpp)
target_link_libraries(test_better_pull_review_agent_setup_core_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_agent_setup_core_tests)
bpr_enable_warnings(test_better_pull_review_agent_setup_core_tests)
bpr_add_network_isolated_test(NAME core_agent_setup COMMAND test_better_pull_review_agent_setup_core_tests)
set_tests_properties(core_agent_setup PROPERTIES PASS_REGULAR_EXPRESSION "agent-setup-tests:pass")

# RFC-BPR-0032 amendment r1. The in-window account setup's steps and transitions.
bpr_add_executable(test_better_pull_review_account_setup_core_tests account_setup_tests.cpp)
target_link_libraries(test_better_pull_review_account_setup_core_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_account_setup_core_tests)
bpr_enable_warnings(test_better_pull_review_account_setup_core_tests)
bpr_add_network_isolated_test(NAME core_account_setup COMMAND test_better_pull_review_account_setup_core_tests)
set_tests_properties(core_account_setup PROPERTIES PASS_REGULAR_EXPRESSION "account-setup-tests:pass")

# [[BPR-1847]]. An ended agent turn's actions, and the suggestions' setup gate.
bpr_add_executable(test_better_pull_review_agent_turn_core_tests agent_turn_tests.cpp)
target_link_libraries(test_better_pull_review_agent_turn_core_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_agent_turn_core_tests)
bpr_enable_warnings(test_better_pull_review_agent_turn_core_tests)
bpr_add_network_isolated_test(NAME core_agent_turn COMMAND test_better_pull_review_agent_turn_core_tests)
set_tests_properties(core_agent_turn PROPERTIES PASS_REGULAR_EXPRESSION "agent-turn-tests:pass")

# [[BPR-1999]]. Agent cost per turn and per session.
bpr_add_executable(test_better_pull_review_agent_cost_core_tests agent_cost_tests.cpp)
target_link_libraries(test_better_pull_review_agent_cost_core_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_agent_cost_core_tests)
bpr_enable_warnings(test_better_pull_review_agent_cost_core_tests)
bpr_add_network_isolated_test(NAME core_agent_cost COMMAND test_better_pull_review_agent_cost_core_tests)
set_tests_properties(core_agent_cost PROPERTIES PASS_REGULAR_EXPRESSION "agent-cost-tests:pass")

bpr_add_executable(test_better_pull_review_agent_steering_core_tests agent_steering_tests.cpp)
target_link_libraries(test_better_pull_review_agent_steering_core_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_agent_steering_core_tests)
bpr_enable_warnings(test_better_pull_review_agent_steering_core_tests)
bpr_add_network_isolated_test(NAME core_agent_steering COMMAND test_better_pull_review_agent_steering_core_tests)
set_tests_properties(core_agent_steering PROPERTIES PASS_REGULAR_EXPRESSION "agent-steering-tests:pass")

# [[BPR-2004]], [[BPR-2005]], RFC-BPR-0103. A turn's activity, helpers and quiet.
bpr_add_executable(test_better_pull_review_agent_activity_core_tests agent_activity_tests.cpp)
target_link_libraries(test_better_pull_review_agent_activity_core_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_agent_activity_core_tests)
bpr_enable_warnings(test_better_pull_review_agent_activity_core_tests)
bpr_add_network_isolated_test(NAME core_agent_activity COMMAND test_better_pull_review_agent_activity_core_tests)
set_tests_properties(core_agent_activity PROPERTIES PASS_REGULAR_EXPRESSION "agent-activity-tests:pass")

# [[BPR-1998]]. The code reference recogniser every agent reply shares.
bpr_add_executable(test_better_pull_review_agent_reference_core_tests agent_reference_tests.cpp)
target_link_libraries(test_better_pull_review_agent_reference_core_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_agent_reference_core_tests)
bpr_enable_warnings(test_better_pull_review_agent_reference_core_tests)
bpr_add_network_isolated_test(NAME core_agent_reference COMMAND test_better_pull_review_agent_reference_core_tests)
set_tests_properties(core_agent_reference PROPERTIES PASS_REGULAR_EXPRESSION "agent-reference-tests:pass")

# [[BPR-1995]], [[BPR-1996]], RFC-BPR-0100. References in a tour's text and
# Enhance on a selection.
bpr_add_executable(test_better_pull_review_tour_references_core_tests tour_references_tests.cpp)
target_link_libraries(test_better_pull_review_tour_references_core_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_tour_references_core_tests)
bpr_enable_warnings(test_better_pull_review_tour_references_core_tests)
bpr_add_network_isolated_test(NAME core_tour_references COMMAND test_better_pull_review_tour_references_core_tests)
set_tests_properties(core_tour_references PROPERTIES PASS_REGULAR_EXPRESSION "tour-references-tests:pass")

# [[BPR-2002]]. A question's subject, decided from what the reviewer did.
bpr_add_executable(test_better_pull_review_agent_question_core_tests agent_question_tests.cpp)
target_link_libraries(test_better_pull_review_agent_question_core_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_agent_question_core_tests)
bpr_enable_warnings(test_better_pull_review_agent_question_core_tests)
bpr_add_network_isolated_test(NAME core_agent_question COMMAND test_better_pull_review_agent_question_core_tests)
set_tests_properties(core_agent_question PROPERTIES PASS_REGULAR_EXPRESSION "agent-question-tests:pass")

bpr_add_executable(
    test_better_pull_review_agent_session_core_tests
    agent_session_tests.cpp
)
target_link_libraries(
    test_better_pull_review_agent_session_core_tests
    PRIVATE
        BetterPullReview::Core
)
bpr_enable_hardening(test_better_pull_review_agent_session_core_tests)
bpr_enable_warnings(test_better_pull_review_agent_session_core_tests)

bpr_add_network_isolated_test(
    NAME core_agent_session
    COMMAND test_better_pull_review_agent_session_core_tests
)
set_tests_properties(
    core_agent_session
    PROPERTIES
        PASS_REGULAR_EXPRESSION "agent-session-tests:pass"
)

bpr_add_executable(
    test_better_pull_review_agent_chat_scope_core_tests
    agent_chat_scope_tests.cpp
)
target_link_libraries(
    test_better_pull_review_agent_chat_scope_core_tests
    PRIVATE
        BetterPullReview::Core
)
bpr_enable_hardening(test_better_pull_review_agent_chat_scope_core_tests)
bpr_enable_warnings(test_better_pull_review_agent_chat_scope_core_tests)

bpr_add_network_isolated_test(
    NAME core_agent_chat_scope
    COMMAND test_better_pull_review_agent_chat_scope_core_tests
)
set_tests_properties(
    core_agent_chat_scope
    PROPERTIES
        PASS_REGULAR_EXPRESSION "agent-chat-scope-tests:pass"
)

bpr_add_executable(
    test_better_pull_review_agent_context_supplement_core_tests
    agent_context_supplement_tests.cpp
)
target_link_libraries(
    test_better_pull_review_agent_context_supplement_core_tests
    PRIVATE
        BetterPullReview::Core
)
bpr_enable_hardening(test_better_pull_review_agent_context_supplement_core_tests)
bpr_enable_warnings(test_better_pull_review_agent_context_supplement_core_tests)

bpr_add_network_isolated_test(
    NAME core_agent_context_supplement
    COMMAND test_better_pull_review_agent_context_supplement_core_tests
)
set_tests_properties(
    core_agent_context_supplement
    PROPERTIES
        PASS_REGULAR_EXPRESSION "agent-context-supplement-tests:pass"
)

bpr_add_executable(
    test_better_pull_review_agent_finding_core_tests
    agent_finding_tests.cpp
)
target_link_libraries(
    test_better_pull_review_agent_finding_core_tests
    PRIVATE
        BetterPullReview::Core
)
bpr_enable_hardening(test_better_pull_review_agent_finding_core_tests)
bpr_enable_warnings(test_better_pull_review_agent_finding_core_tests)

bpr_add_network_isolated_test(
    NAME core_agent_finding
    COMMAND test_better_pull_review_agent_finding_core_tests
)
set_tests_properties(
    core_agent_finding
    PROPERTIES
        PASS_REGULAR_EXPRESSION "agent-finding-tests:pass"
)

bpr_add_executable(
    test_better_pull_review_agent_finding_promotion_core_tests
    agent_finding_promotion_tests.cpp
)
target_link_libraries(
    test_better_pull_review_agent_finding_promotion_core_tests
    PRIVATE
        BetterPullReview::Core
)
bpr_enable_hardening(test_better_pull_review_agent_finding_promotion_core_tests)
bpr_enable_warnings(test_better_pull_review_agent_finding_promotion_core_tests)

bpr_add_network_isolated_test(
    NAME core_agent_finding_promotion
    COMMAND test_better_pull_review_agent_finding_promotion_core_tests
)
set_tests_properties(
    core_agent_finding_promotion
    PROPERTIES
        PASS_REGULAR_EXPRESSION "agent-finding-promotion-tests:pass"
)

bpr_add_executable(
    test_better_pull_review_device_authorization_core_tests
    device_authorization_tests.cpp
)

target_link_libraries(
    test_better_pull_review_device_authorization_core_tests
    PRIVATE
        BetterPullReview::Core
)
bpr_enable_hardening(test_better_pull_review_device_authorization_core_tests)
bpr_enable_warnings(test_better_pull_review_device_authorization_core_tests)

bpr_add_network_isolated_test(
    NAME core_device_authorization
    COMMAND test_better_pull_review_device_authorization_core_tests
)

bpr_add_executable(
    test_better_pull_review_anonymous_read_policy_core_tests
    anonymous_read_policy_tests.cpp
)

target_link_libraries(
    test_better_pull_review_anonymous_read_policy_core_tests
    PRIVATE
        BetterPullReview::Core
)
bpr_enable_hardening(test_better_pull_review_anonymous_read_policy_core_tests)
bpr_enable_warnings(test_better_pull_review_anonymous_read_policy_core_tests)

bpr_add_network_isolated_test(
    NAME core_anonymous_public_read
    COMMAND test_better_pull_review_anonymous_read_policy_core_tests
)

bpr_add_executable(
    test_better_pull_review_review_submission_core_tests
    review_submission_tests.cpp
)
target_link_libraries(
    test_better_pull_review_review_submission_core_tests
    PRIVATE
        BetterPullReview::Core
)
bpr_enable_hardening(test_better_pull_review_review_submission_core_tests)
bpr_enable_warnings(test_better_pull_review_review_submission_core_tests)
bpr_add_network_isolated_test(
    NAME core_review_submission
    COMMAND test_better_pull_review_review_submission_core_tests
)

# [[BPR-1680]]. Home discovery's diagnostics line and request planning.
bpr_add_executable(
    test_better_pull_review_home_discovery_core_tests
    home_discovery_tests.cpp
)
target_link_libraries(
    test_better_pull_review_home_discovery_core_tests
    PRIVATE
        BetterPullReview::Core
)
bpr_enable_hardening(test_better_pull_review_home_discovery_core_tests)
bpr_enable_warnings(test_better_pull_review_home_discovery_core_tests)
bpr_add_network_isolated_test(
    NAME core_home_discovery
    COMMAND test_better_pull_review_home_discovery_core_tests
)

# [[BPR-1828]]. The agent setup, agent workspace and review mutation diagnostics line.
bpr_add_executable(
    test_better_pull_review_operation_diagnosis_core_tests
    operation_diagnosis_tests.cpp
)
target_link_libraries(
    test_better_pull_review_operation_diagnosis_core_tests
    PRIVATE
        BetterPullReview::Core
)
bpr_enable_hardening(test_better_pull_review_operation_diagnosis_core_tests)
bpr_enable_warnings(test_better_pull_review_operation_diagnosis_core_tests)
bpr_add_network_isolated_test(
    NAME core_operation_diagnosis
    COMMAND test_better_pull_review_operation_diagnosis_core_tests
)

# RFC-BPR-0096. The configuration BetterPullReview's Git runs with in an agent workspace.
bpr_add_executable(
    test_better_pull_review_workspace_git_isolation_core_tests
    workspace_git_isolation_tests.cpp
)
target_link_libraries(
    test_better_pull_review_workspace_git_isolation_core_tests
    PRIVATE
        BetterPullReview::Core
)
bpr_enable_hardening(test_better_pull_review_workspace_git_isolation_core_tests)
bpr_enable_warnings(test_better_pull_review_workspace_git_isolation_core_tests)
bpr_add_network_isolated_test(
    NAME core_workspace_git_isolation
    COMMAND test_better_pull_review_workspace_git_isolation_core_tests
)

bpr_add_executable(
    test_better_pull_review_core_setup_destination_tests
    setup_destination_tests.cpp
)
target_link_libraries(test_better_pull_review_core_setup_destination_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_core_setup_destination_tests)
bpr_enable_warnings(test_better_pull_review_core_setup_destination_tests)
bpr_add_network_isolated_test(
    NAME core_setup_destination
    COMMAND test_better_pull_review_core_setup_destination_tests
)

# A clicked link into the open pull request: a published tour's link opens
# the tour, a place the window shows opens there, the rest stays external.
bpr_add_executable(test_better_pull_review_core_pull_request_link_route_tests pull_request_link_route_tests.cpp)
target_link_libraries(test_better_pull_review_core_pull_request_link_route_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_core_pull_request_link_route_tests)
bpr_enable_warnings(test_better_pull_review_core_pull_request_link_route_tests)
bpr_add_network_isolated_test(NAME core_pull_request_link_route COMMAND test_better_pull_review_core_pull_request_link_route_tests)

# [[BPR-1358]]. SHA-256 known answers, padding and block boundaries, and
# every split of one input across update calls.
bpr_add_executable(
    test_better_pull_review_core_sha256_tests
    sha256_tests.cpp
)
target_link_libraries(test_better_pull_review_core_sha256_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_core_sha256_tests)
bpr_enable_warnings(test_better_pull_review_core_sha256_tests)

# [[BPR-2708]]. Every accelerated block function this CPU has, against HACL*.
bpr_add_executable(
    test_better_pull_review_core_sha256_backend_tests
    sha256_backend_tests.cpp
)
target_link_libraries(test_better_pull_review_core_sha256_backend_tests PRIVATE BetterPullReview::Core BetterPullReview::HaclSha2)
if(APPLE AND NOT BPR_CORE_SHA256_PORTABLE)
    target_compile_definitions(test_better_pull_review_core_sha256_backend_tests PRIVATE BPR_TEST_ACCELERATED_SHA256)
endif()
bpr_enable_hardening(test_better_pull_review_core_sha256_backend_tests)
bpr_enable_warnings(test_better_pull_review_core_sha256_backend_tests)
bpr_add_network_isolated_test(
    NAME core_sha256_backend
    COMMAND test_better_pull_review_core_sha256_backend_tests
)
set_tests_properties(core_sha256_backend PROPERTIES PASS_REGULAR_EXPRESSION "core-sha256-backend-tests:pass")

# Compile the exact CNG wrapper with a narrow API stub on every host. Native
# Windows correctness is a separate station observation, never inferred here.
add_library(bpr_test_sha256_cng_stub OBJECT
    sha256_cng_contract_tests.cpp
    "${PROJECT_SOURCE_DIR}/src/core/src/sha256_hacl.cpp"
    "${PROJECT_SOURCE_DIR}/src/core/src/sha256_cng.cpp"
)
target_include_directories(bpr_test_sha256_cng_stub PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/cng_stub"
    "${PROJECT_SOURCE_DIR}/src/core/include"
)
target_link_libraries(bpr_test_sha256_cng_stub PRIVATE BetterPullReview::HaclSha2)
target_compile_features(bpr_test_sha256_cng_stub PRIVATE cxx_std_23)
bpr_enable_hardening(bpr_test_sha256_cng_stub)
bpr_enable_warnings(bpr_test_sha256_cng_stub)
# The injected quiet-CRT unit uses the real Windows SDK. Keep the narrow
# windows.h/bcrypt.h stubs private to the contract and wrapper compilation.
bpr_add_executable(test_better_pull_review_sha256_cng_contract
    $<TARGET_OBJECTS:bpr_test_sha256_cng_stub>
)
target_link_libraries(test_better_pull_review_sha256_cng_contract PRIVATE BetterPullReview::HaclSha2)
target_compile_features(test_better_pull_review_sha256_cng_contract PRIVATE cxx_std_23)
bpr_enable_hardening(test_better_pull_review_sha256_cng_contract)
bpr_enable_warnings(test_better_pull_review_sha256_cng_contract)
foreach(mode IN ITEMS success create duplicate update finish)
    bpr_add_network_isolated_test(NAME core_sha256_cng_${mode}
        COMMAND test_better_pull_review_sha256_cng_contract ${mode})
endforeach()
bpr_add_network_isolated_test(
    NAME core_sha256
    COMMAND test_better_pull_review_core_sha256_tests
)
set_tests_properties(core_sha256 PROPERTIES PASS_REGULAR_EXPRESSION "core-sha256-tests:pass")

bpr_add_executable(
    test_better_pull_review_core_pull_request_refusal_tests
    pull_request_refusal_tests.cpp
)
target_link_libraries(test_better_pull_review_core_pull_request_refusal_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_core_pull_request_refusal_tests)
bpr_enable_warnings(test_better_pull_review_core_pull_request_refusal_tests)
bpr_add_network_isolated_test(
    NAME core_pull_request_refusal
    COMMAND test_better_pull_review_core_pull_request_refusal_tests
)

bpr_add_executable(
    test_better_pull_review_core_profile_window_tests
    profile_window_tests.cpp
)
target_link_libraries(test_better_pull_review_core_profile_window_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_core_profile_window_tests)
bpr_enable_warnings(test_better_pull_review_core_profile_window_tests)
bpr_add_network_isolated_test(
    NAME core_profile_window
    COMMAND test_better_pull_review_core_profile_window_tests
)

bpr_add_executable(test_better_pull_review_github_window_read_tests github_window_read_tests.cpp)
target_link_libraries(test_better_pull_review_github_window_read_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_github_window_read_tests)
bpr_enable_warnings(test_better_pull_review_github_window_read_tests)
bpr_add_network_isolated_test(NAME core_github_window_read COMMAND test_better_pull_review_github_window_read_tests)

bpr_add_executable(test_better_pull_review_revisioned_review_draft_tests revisioned_review_draft_tests.cpp)
target_link_libraries(test_better_pull_review_revisioned_review_draft_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_revisioned_review_draft_tests)
bpr_enable_warnings(test_better_pull_review_revisioned_review_draft_tests)
bpr_add_network_isolated_test(NAME core_revisioned_review_draft COMMAND test_better_pull_review_revisioned_review_draft_tests)

bpr_add_executable(test_better_pull_review_window_review_restoration_core_tests window_review_restoration_tests.cpp)
target_link_libraries(test_better_pull_review_window_review_restoration_core_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_window_review_restoration_core_tests)
bpr_enable_warnings(test_better_pull_review_window_review_restoration_core_tests)
bpr_add_network_isolated_test(NAME core_window_review_restoration COMMAND test_better_pull_review_window_review_restoration_core_tests)
set_tests_properties(core_window_review_restoration PROPERTIES TIMEOUT 60)

bpr_add_executable(test_better_pull_review_document_tabs_core_tests document_tabs_tests.cpp)
target_link_libraries(test_better_pull_review_document_tabs_core_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_document_tabs_core_tests)
bpr_enable_warnings(test_better_pull_review_document_tabs_core_tests)
bpr_add_network_isolated_test(NAME core_document_tabs COMMAND test_better_pull_review_document_tabs_core_tests)
set_tests_properties(core_document_tabs PROPERTIES TIMEOUT 60)

bpr_add_executable(test_better_pull_review_markdown_navigation_tests markdown_navigation_tests.cpp)
target_link_libraries(test_better_pull_review_markdown_navigation_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_markdown_navigation_tests)
bpr_enable_warnings(test_better_pull_review_markdown_navigation_tests)
bpr_add_network_isolated_test(NAME core_markdown_navigation COMMAND test_better_pull_review_markdown_navigation_tests)
bpr_add_executable(test_better_pull_review_markdown_blob_snippet_tests markdown_blob_snippet_tests.cpp)
target_link_libraries(test_better_pull_review_markdown_blob_snippet_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_markdown_blob_snippet_tests)
bpr_enable_warnings(test_better_pull_review_markdown_blob_snippet_tests)
bpr_add_network_isolated_test(NAME core_markdown_blob_snippet COMMAND test_better_pull_review_markdown_blob_snippet_tests)
bpr_add_executable(test_better_pull_review_markdown_image_tests markdown_image_tests.cpp)
target_link_libraries(test_better_pull_review_markdown_image_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_markdown_image_tests)
bpr_enable_warnings(test_better_pull_review_markdown_image_tests)
bpr_add_network_isolated_test(NAME core_markdown_image COMMAND test_better_pull_review_markdown_image_tests)

bpr_add_executable(test_github_read_backoff github_read_backoff_tests.cpp)
target_link_libraries(test_github_read_backoff PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_github_read_backoff)
bpr_enable_warnings(test_github_read_backoff)
bpr_add_network_isolated_test(NAME core_github_read_backoff COMMAND test_github_read_backoff)

bpr_add_executable(test_review_tour_core review_tour_tests.cpp)
target_link_libraries(test_review_tour_core PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_review_tour_core)
bpr_enable_warnings(test_review_tour_core)
bpr_add_network_isolated_test(NAME core_review_tour COMMAND test_review_tour_core)

# [[BPR-2014]], RFC-BPR-0106. A tour stop is accepted the way a file is.
bpr_add_executable(test_tour_stop_acceptance tour_stop_acceptance_tests.cpp)
target_link_libraries(test_tour_stop_acceptance PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_tour_stop_acceptance)
bpr_enable_warnings(test_tour_stop_acceptance)
bpr_add_network_isolated_test(NAME core_tour_stop_acceptance COMMAND test_tour_stop_acceptance)
set_tests_properties(core_tour_stop_acceptance PROPERTIES PASS_REGULAR_EXPRESSION "tour-stop-acceptance:pass")

# [[BPR-2676]]. A tour after its pull request moved: standings, the one
# press, the author's choices and what blocks publication, in words.
bpr_add_executable(test_tour_head_update tour_head_update_tests.cpp)
target_link_libraries(test_tour_head_update PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_tour_head_update)
bpr_enable_warnings(test_tour_head_update)
bpr_add_network_isolated_test(NAME core_tour_head_update COMMAND test_tour_head_update)
set_tests_properties(core_tour_head_update PROPERTIES PASS_REGULAR_EXPRESSION "tour-head-update:pass")

# [[BPR-2680]]. A review left unsent on GitHub that keeps a tour from being
# published: what the banner says to do and offers, what Discard asks first
# and what follows each answer.
bpr_add_executable(test_tour_leftover_review tour_leftover_review_tests.cpp)
target_link_libraries(test_tour_leftover_review PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_tour_leftover_review)
bpr_enable_warnings(test_tour_leftover_review)
bpr_add_network_isolated_test(NAME core_tour_leftover_review COMMAND test_tour_leftover_review)
set_tests_properties(core_tour_leftover_review PROPERTIES PASS_REGULAR_EXPRESSION "tour-leftover-review:pass")

# [[BPR-2679]]. Fixing a moved tour by the agent or by hand: what the agent
# is asked, the proposal its answer makes and the edit an Accept is, the
# question a remove asks, and the words of picking a stop's new lines.
bpr_add_executable(test_tour_fix_up tour_fix_up_tests.cpp)
target_link_libraries(test_tour_fix_up PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_tour_fix_up)
bpr_enable_warnings(test_tour_fix_up)
bpr_add_network_isolated_test(NAME core_tour_fix_up COMMAND test_tour_fix_up)
set_tests_properties(core_tour_fix_up PROPERTIES PASS_REGULAR_EXPRESSION "tour-fix-up:pass")

bpr_add_executable(test_review_tour_markdown review_tour_markdown_tests.cpp)
target_link_libraries(test_review_tour_markdown PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_review_tour_markdown)
bpr_enable_warnings(test_review_tour_markdown)
bpr_add_network_isolated_test(NAME core_review_tour_markdown COMMAND test_review_tour_markdown)

# [[BPR-1076]]. Conventional Comments catalog and bounded prefix recognizer, against the pack's catalog and corpus.
bpr_add_executable(test_feedback_convention feedback_convention_tests.cpp)
target_link_libraries(test_feedback_convention PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_feedback_convention)
bpr_enable_warnings(test_feedback_convention)
bpr_add_network_isolated_test(NAME core_feedback_convention COMMAND test_feedback_convention "${PROJECT_SOURCE_DIR}/docs/rfcs/assets/betterpullreview-conventional-comments-rfc-pack-v1")

# [[BPR-1077]]. Revisioned Conventional Comments header edits, against the pack's header-edit cases.
bpr_add_executable(test_feedback_header_edit feedback_header_edit_tests.cpp)
target_link_libraries(test_feedback_header_edit PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_feedback_header_edit)
bpr_enable_warnings(test_feedback_header_edit)
bpr_add_network_isolated_test(NAME core_feedback_header_edit COMMAND test_feedback_header_edit "${PROJECT_SOURCE_DIR}/docs/rfcs/assets/betterpullreview-conventional-comments-rfc-pack-v1")

# [[BPR-1861]]. An agent's suggested comment read into the editor's Conventional Comments label model.
bpr_add_executable(test_agent_comment_suggestion agent_comment_suggestion_tests.cpp)
target_link_libraries(test_agent_comment_suggestion PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_agent_comment_suggestion)
bpr_enable_warnings(test_agent_comment_suggestion)
bpr_add_network_isolated_test(NAME core_agent_comment_suggestion COMMAND test_agent_comment_suggestion)

# [[BPR-2298]]. The lines an agent's suggested comment anchors to: kept, widened to the lines its suggestion replaces, or flagged.
bpr_add_executable(test_agent_suggestion_range agent_suggestion_range_tests.cpp)
target_link_libraries(test_agent_suggestion_range PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_agent_suggestion_range)
bpr_enable_warnings(test_agent_suggestion_range)
bpr_add_network_isolated_test(NAME core_agent_suggestion_range COMMAND test_agent_suggestion_range)

# [[BPR-2061]]. Draft all: which suggested comments one reply drafts, and why the rest are passed over.
bpr_add_executable(test_agent_draft_all agent_draft_all_tests.cpp)
target_link_libraries(test_agent_draft_all PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_agent_draft_all)
bpr_enable_warnings(test_agent_draft_all)
bpr_add_network_isolated_test(NAME core_agent_draft_all COMMAND test_agent_draft_all)

# [[BPR-1861]]. An agent's answer split into prose and its bpr-findings block, a fenced suggestion included.
bpr_add_executable(test_agent_answer_findings agent_answer_findings_tests.cpp)
target_link_libraries(test_agent_answer_findings PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_agent_answer_findings)
bpr_enable_warnings(test_agent_answer_findings)
bpr_add_network_isolated_test(NAME core_agent_answer_findings COMMAND test_agent_answer_findings)

# Owner report 2026-11-10, after BPR-2052. Finding card dispositions kept by block digest and place.
bpr_add_executable(test_agent_finding_card_memory agent_finding_card_memory_tests.cpp)
target_link_libraries(test_agent_finding_card_memory PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_agent_finding_card_memory)
bpr_enable_warnings(test_agent_finding_card_memory)
bpr_add_network_isolated_test(NAME core_agent_finding_card_memory COMMAND test_agent_finding_card_memory)
set_tests_properties(core_agent_finding_card_memory PROPERTIES PASS_REGULAR_EXPRESSION "agent-finding-card-memory:pass" TIMEOUT 30)

# [[BPR-1082]]. Header edits as commands of the existing revisioned comment draft and tour-stop owners.
bpr_add_executable(test_feedback_draft_edit feedback_draft_edit_tests.cpp)
target_link_libraries(test_feedback_draft_edit PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_feedback_draft_edit)
bpr_enable_warnings(test_feedback_draft_edit)
bpr_add_network_isolated_test(NAME core_feedback_draft_edit COMMAND test_feedback_draft_edit)

# [[BPR-1084]]. Every label and prefix edit keeps a native suggested change byte for byte, through all four entry points.
bpr_add_executable(test_feedback_suggestion_preservation feedback_suggestion_preservation_tests.cpp)
target_link_libraries(test_feedback_suggestion_preservation PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_feedback_suggestion_preservation)
bpr_enable_warnings(test_feedback_suggestion_preservation)
bpr_add_network_isolated_test(NAME core_feedback_suggestion_preservation COMMAND test_feedback_suggestion_preservation "${PROJECT_SOURCE_DIR}/docs/rfcs/assets/betterpullreview-conventional-comments-rfc-pack-v1")

# [[BPR-1084]]. Native or text-only suggested changes, decided before Publish from the publication policy's own facts.
bpr_add_executable(test_suggestion_applicability suggestion_applicability_tests.cpp)
target_link_libraries(test_suggestion_applicability PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_suggestion_applicability)
bpr_enable_warnings(test_suggestion_applicability)
bpr_add_network_isolated_test(NAME core_suggestion_applicability COMMAND test_suggestion_applicability "${PROJECT_SOURCE_DIR}/docs/rfcs/assets/betterpullreview-conventional-comments-rfc-pack-v1")

# [[BPR-1212]]. Suggest change: the first text of a suggestion draft and what its block changes.
bpr_add_executable(test_suggestion_draft suggestion_draft_tests.cpp)
target_link_libraries(test_suggestion_draft PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_suggestion_draft)
bpr_enable_warnings(test_suggestion_draft)
bpr_add_network_isolated_test(NAME core_suggestion_draft COMMAND test_suggestion_draft)

# [[BPR-1077]]. Root-post classification and the scoped derived annotation set, against the pack's counter units.
bpr_add_executable(test_feedback_conversation feedback_conversation_tests.cpp)
target_link_libraries(test_feedback_conversation PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_feedback_conversation)
bpr_enable_warnings(test_feedback_conversation)
bpr_add_network_isolated_test(NAME core_feedback_conversation COMMAND test_feedback_conversation "${PROJECT_SOURCE_DIR}/docs/rfcs/assets/betterpullreview-conventional-comments-rfc-pack-v1")

# [[BPR-1078]]. Conversation partition, resolution states and count coverage, against the pack's counter cases and every label subset.
bpr_add_executable(test_feedback_partition feedback_partition_tests.cpp)
target_link_libraries(test_feedback_partition PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_feedback_partition)
bpr_enable_warnings(test_feedback_partition)
bpr_add_network_isolated_test(NAME core_feedback_partition COMMAND test_feedback_partition "${PROJECT_SOURCE_DIR}/docs/rfcs/assets/betterpullreview-conventional-comments-rfc-pack-v1")

# [[BPR-1088]]. The Overview label columns as a stored preference: all twelve in any order, repeats and unknown IDs refused or left out and counted.
bpr_add_executable(test_feedback_label_columns feedback_label_columns_tests.cpp)
target_link_libraries(test_feedback_label_columns PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_feedback_label_columns)
bpr_enable_warnings(test_feedback_label_columns)
bpr_add_network_isolated_test(NAME core_feedback_label_columns COMMAND test_feedback_label_columns)

# [[BPR-1091]]. What a comment-workshop candidate changes besides wording: label (shared recognizer), question, suggestion bytes.
bpr_add_executable(test_feedback_workshop_candidate feedback_workshop_candidate_tests.cpp)
target_link_libraries(test_feedback_workshop_candidate PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_feedback_workshop_candidate)
bpr_enable_warnings(test_feedback_workshop_candidate)
bpr_add_network_isolated_test(NAME core_feedback_workshop_candidate COMMAND test_feedback_workshop_candidate)
set_tests_properties(core_feedback_workshop_candidate PROPERTIES PASS_REGULAR_EXPRESSION "feedback-workshop-candidate-tests:pass")

# [[BPR-1086]]. Private promotion into the shared draft keeps lineage and leaks no private severity, category or provenance.
bpr_add_executable(test_feedback_private_promotion feedback_private_promotion_tests.cpp)
target_link_libraries(test_feedback_private_promotion PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_feedback_private_promotion)
bpr_enable_warnings(test_feedback_private_promotion)
bpr_add_network_isolated_test(NAME core_feedback_private_promotion COMMAND test_feedback_private_promotion)

# [[BPR-1086]]. A tour's plain and labelled stops, index links and ordinary threads through one segment owner and the shared population.
bpr_add_executable(test_feedback_tour_coexistence feedback_tour_coexistence_tests.cpp)
target_link_libraries(test_feedback_tour_coexistence PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_feedback_tour_coexistence)
bpr_enable_warnings(test_feedback_tour_coexistence)
bpr_add_network_isolated_test(NAME core_feedback_tour_coexistence COMMAND test_feedback_tour_coexistence)

# [[BPR-1085]]. The submitting reviewer's own feedback before a native review decision, and which changes invalidate a prepared decision.
bpr_add_executable(test_review_preflight review_preflight_tests.cpp)
target_link_libraries(test_review_preflight PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_review_preflight)
bpr_enable_warnings(test_review_preflight)
bpr_add_network_isolated_test(NAME core_review_preflight COMMAND test_review_preflight)

bpr_add_executable(test_review_tour_import review_tour_import_tests.cpp)
target_link_libraries(test_review_tour_import PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_review_tour_import)
bpr_enable_warnings(test_review_tour_import)
bpr_add_network_isolated_test(NAME core_review_tour_import COMMAND test_review_tour_import)

bpr_add_executable(test_review_tour_destination review_tour_destination_tests.cpp)
target_link_libraries(test_review_tour_destination PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_review_tour_destination)
bpr_enable_warnings(test_review_tour_destination)
bpr_add_network_isolated_test(NAME core_review_tour_destination COMMAND test_review_tour_destination)

bpr_add_executable(test_review_tour_repair review_tour_repair_tests.cpp)
target_link_libraries(test_review_tour_repair PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_review_tour_repair)
bpr_enable_warnings(test_review_tour_repair)
bpr_add_network_isolated_test(NAME core_review_tour_repair COMMAND test_review_tour_repair)

bpr_add_executable(test_review_tour_update review_tour_update_tests.cpp)
target_link_libraries(test_review_tour_update PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_review_tour_update)
bpr_enable_warnings(test_review_tour_update)
bpr_add_network_isolated_test(NAME core_review_tour_update COMMAND test_review_tour_update)

bpr_add_executable(test_commit_filter commit_filter_tests.cpp)
target_link_libraries(test_commit_filter PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_commit_filter)
bpr_enable_warnings(test_commit_filter)
bpr_add_network_isolated_test(NAME core_commit_filter COMMAND test_commit_filter)

bpr_add_executable(test_generated_files generated_files_tests.cpp)
target_link_libraries(test_generated_files PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_generated_files)
bpr_enable_warnings(test_generated_files)
bpr_add_network_isolated_test(NAME core_generated_files COMMAND test_generated_files)

# RFC-BPR-0089 M4: where a comment on a commit-filtered diff goes, and which
# threads are marked on it (AC07, AC08).
bpr_add_executable(test_filtered_comment filtered_comment_tests.cpp)
target_link_libraries(test_filtered_comment PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_filtered_comment)
bpr_enable_warnings(test_filtered_comment)
bpr_add_network_isolated_test(NAME core_filtered_comment COMMAND test_filtered_comment)

bpr_add_executable(test_unattachable_comment unattachable_comment_tests.cpp)
target_link_libraries(test_unattachable_comment PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_unattachable_comment)
bpr_enable_warnings(test_unattachable_comment)
bpr_add_network_isolated_test(NAME core_unattachable_comment COMMAND test_unattachable_comment)

# [[BPR-2457]]: a file comment in a review in progress, the pending-review
# route that carries it, and how an interrupted attempt settles.
bpr_add_executable(test_review_file_comment review_file_comment_tests.cpp)
target_link_libraries(test_review_file_comment PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_review_file_comment)
bpr_enable_warnings(test_review_file_comment)
bpr_add_network_isolated_test(NAME core_review_file_comment COMMAND test_review_file_comment)

# [[BPR-1736]]: the learned comment-anywhere fact, its lifetime and where a
# comment goes under it.
bpr_add_executable(test_off_hunk_fact off_hunk_fact_tests.cpp)
target_link_libraries(test_off_hunk_fact PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_off_hunk_fact)
bpr_enable_warnings(test_off_hunk_fact)
bpr_add_network_isolated_test(NAME core_off_hunk_fact COMMAND test_off_hunk_fact)

bpr_add_executable(test_review_preparation review_preparation_tests.cpp)
target_link_libraries(test_review_preparation PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_review_preparation)
bpr_enable_warnings(test_review_preparation)
bpr_add_network_isolated_test(NAME core_review_preparation COMMAND test_review_preparation)

bpr_add_executable(test_private_review_core private_review_tests.cpp)
target_link_libraries(test_private_review_core PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_private_review_core)
bpr_enable_warnings(test_private_review_core)
bpr_add_network_isolated_test(NAME core_private_review COMMAND test_private_review_core)

bpr_add_executable(test_review_composition_core review_composition_tests.cpp)
target_link_libraries(test_review_composition_core PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_review_composition_core)
bpr_enable_warnings(test_review_composition_core)
bpr_add_network_isolated_test(NAME core_review_composition COMMAND test_review_composition_core)

bpr_add_executable(test_better_pull_review_review_cycle_tests review_cycle_tests.cpp)
target_link_libraries(test_better_pull_review_review_cycle_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_review_cycle_tests)
bpr_enable_warnings(test_better_pull_review_review_cycle_tests)
bpr_add_network_isolated_test(NAME core_review_cycle COMMAND test_better_pull_review_review_cycle_tests)

bpr_add_executable(test_better_pull_review_review_cycle_policy_tests review_cycle_policy_tests.cpp)
target_link_libraries(test_better_pull_review_review_cycle_policy_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_review_cycle_policy_tests)
bpr_enable_warnings(test_better_pull_review_review_cycle_policy_tests)
bpr_add_network_isolated_test(NAME core_review_cycle_policy COMMAND test_better_pull_review_review_cycle_policy_tests)

bpr_add_executable(test_better_pull_review_review_cycle_workspace_tests review_cycle_workspace_tests.cpp)
target_link_libraries(test_better_pull_review_review_cycle_workspace_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_review_cycle_workspace_tests)
bpr_enable_warnings(test_better_pull_review_review_cycle_workspace_tests)
bpr_add_network_isolated_test(NAME core_review_cycle_workspace COMMAND test_better_pull_review_review_cycle_workspace_tests)

bpr_add_executable(test_better_pull_review_review_cycle_material_tests review_cycle_material_tests.cpp)
target_link_libraries(test_better_pull_review_review_cycle_material_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_review_cycle_material_tests)
bpr_enable_warnings(test_better_pull_review_review_cycle_material_tests)
bpr_add_network_isolated_test(NAME core_review_cycle_material COMMAND test_better_pull_review_review_cycle_material_tests)

bpr_add_executable(test_better_pull_review_review_cycle_manifest_tests review_cycle_manifest_tests.cpp)
target_link_libraries(test_better_pull_review_review_cycle_manifest_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_review_cycle_manifest_tests)
bpr_enable_warnings(test_better_pull_review_review_cycle_manifest_tests)
bpr_add_network_isolated_test(NAME core_review_cycle_manifest COMMAND test_better_pull_review_review_cycle_manifest_tests)

bpr_add_executable(test_better_pull_review_review_cycle_comparison_tests review_cycle_comparison_tests.cpp)
target_link_libraries(test_better_pull_review_review_cycle_comparison_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_review_cycle_comparison_tests)
bpr_enable_warnings(test_better_pull_review_review_cycle_comparison_tests)
bpr_add_network_isolated_test(NAME core_review_cycle_comparison COMMAND test_better_pull_review_review_cycle_comparison_tests)

bpr_add_executable(test_better_pull_review_review_cycle_feedback_tests review_cycle_feedback_tests.cpp)
target_link_libraries(test_better_pull_review_review_cycle_feedback_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_review_cycle_feedback_tests)
bpr_enable_warnings(test_better_pull_review_review_cycle_feedback_tests)
bpr_add_network_isolated_test(NAME core_review_cycle_feedback COMMAND test_better_pull_review_review_cycle_feedback_tests)

bpr_add_executable(test_better_pull_review_review_cycle_suggestion_tests review_cycle_suggestion_tests.cpp)
target_link_libraries(test_better_pull_review_review_cycle_suggestion_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_review_cycle_suggestion_tests)
bpr_enable_warnings(test_better_pull_review_review_cycle_suggestion_tests)
bpr_add_network_isolated_test(NAME core_review_cycle_suggestion COMMAND test_better_pull_review_review_cycle_suggestion_tests)

bpr_add_executable(test_better_pull_review_suggestion_text_editing_tests suggestion_text_editing_tests.cpp)
target_link_libraries(test_better_pull_review_suggestion_text_editing_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_suggestion_text_editing_tests)
bpr_enable_warnings(test_better_pull_review_suggestion_text_editing_tests)
bpr_add_network_isolated_test(NAME core_suggestion_text_editing COMMAND test_better_pull_review_suggestion_text_editing_tests)

# [[BPR-2672]]. Find and replace in the text an editor holds.
bpr_add_executable(test_text_find text_find_tests.cpp)
target_link_libraries(test_text_find PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_text_find)
bpr_enable_warnings(test_text_find)
bpr_add_network_isolated_test(NAME core_text_find COMMAND test_text_find)
set_tests_properties(core_text_find PROPERTIES PASS_REGULAR_EXPRESSION "text-find-tests:pass")

# [[BPR-1163]]. Named comparison views, reviewer checkpoints, pinned tabs and revision chronologies.
bpr_add_executable(test_better_pull_review_review_cycle_views_tests review_cycle_views_tests.cpp)
target_link_libraries(test_better_pull_review_review_cycle_views_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_review_cycle_views_tests)
bpr_enable_warnings(test_better_pull_review_review_cycle_views_tests)
bpr_add_network_isolated_test(NAME core_review_cycle_views COMMAND test_better_pull_review_review_cycle_views_tests)

# [[BPR-1172]]. Canonical Git blob, tree and commit identities in both object formats.
bpr_add_executable(test_better_pull_review_git_objects_tests git_objects_tests.cpp)
target_link_libraries(test_better_pull_review_git_objects_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_git_objects_tests)
bpr_enable_warnings(test_better_pull_review_git_objects_tests)
bpr_add_network_isolated_test(NAME core_git_objects COMMAND test_better_pull_review_git_objects_tests "${PROJECT_SOURCE_DIR}/tests/fixtures/sha1-collisions")

# [[BPR-1172]]. Selected outgoing content over an explicit Git base: R0, Rn, P and T.
bpr_add_executable(test_better_pull_review_review_cycle_outgoing_tests review_cycle_outgoing_tests.cpp)
target_link_libraries(test_better_pull_review_review_cycle_outgoing_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_review_cycle_outgoing_tests)
bpr_enable_warnings(test_better_pull_review_review_cycle_outgoing_tests)
bpr_add_network_isolated_test(NAME core_review_cycle_outgoing COMMAND test_better_pull_review_review_cycle_outgoing_tests)

# [[BPR-1173]]. The squashed candidate: one parent, exact metadata, named normalization and limits.
bpr_add_executable(test_better_pull_review_review_cycle_candidate_tests review_cycle_candidate_tests.cpp)
target_link_libraries(test_better_pull_review_review_cycle_candidate_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_review_cycle_candidate_tests)
bpr_enable_warnings(test_better_pull_review_review_cycle_candidate_tests)
bpr_add_network_isolated_test(NAME core_review_cycle_candidate COMMAND test_better_pull_review_review_cycle_candidate_tests)

# [[BPR-1174]]. The finite publication plan, its authorization and the recovery journal.
bpr_add_executable(test_better_pull_review_review_cycle_publication_tests review_cycle_publication_tests.cpp)
target_link_libraries(test_better_pull_review_review_cycle_publication_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_review_cycle_publication_tests)
bpr_enable_warnings(test_better_pull_review_review_cycle_publication_tests)
bpr_add_network_isolated_test(NAME core_review_cycle_publication COMMAND test_better_pull_review_review_cycle_publication_tests)

# [[BPR-1289]]. The ranked fuzzy matcher for Settings search.
bpr_add_executable(test_better_pull_review_fuzzy_match_tests fuzzy_match_tests.cpp)
target_link_libraries(test_better_pull_review_fuzzy_match_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_fuzzy_match_tests)
bpr_enable_warnings(test_better_pull_review_fuzzy_match_tests)
bpr_add_network_isolated_test(NAME core_fuzzy_match COMMAND test_better_pull_review_fuzzy_match_tests)

# [[BPR-1865]]. Home's filter: number forms, tiers, ties and Unicode titles.
bpr_add_executable(test_better_pull_review_home_filter_tests home_filter_tests.cpp)
target_link_libraries(test_better_pull_review_home_filter_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_home_filter_tests)
bpr_enable_warnings(test_better_pull_review_home_filter_tests)
bpr_add_network_isolated_test(NAME core_home_filter COMMAND test_better_pull_review_home_filter_tests)

# [[BPR-1298]]. A body's line endings kept through the desktop editors.
bpr_add_executable(test_better_pull_review_line_endings_tests line_endings_tests.cpp)
target_link_libraries(test_better_pull_review_line_endings_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_line_endings_tests)
bpr_enable_warnings(test_better_pull_review_line_endings_tests)
bpr_add_network_isolated_test(NAME core_line_endings COMMAND test_better_pull_review_line_endings_tests)

# [[BPR-1212]]. A new comment on one line or several: the range GitHub takes,
# its typed refusals, the draft and proposal that carry it, and the suggestion
# a selection starts.
bpr_add_executable(test_review_comment_range review_comment_range_tests.cpp)
target_link_libraries(test_review_comment_range PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_review_comment_range)
bpr_enable_warnings(test_review_comment_range)
bpr_add_network_isolated_test(NAME core_review_comment_range COMMAND test_review_comment_range)

# [[RFC-BPR-0090]] M1. Suggest change on the selected head lines: the range it
# opens on, the editable span, the plan GitHub receives, the composed body,
# rebuilding a kept draft, Convert's text and carrying to a newer head.
bpr_add_executable(test_pull_request_suggestion pull_request_suggestion_tests.cpp)
target_link_libraries(test_pull_request_suggestion PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_pull_request_suggestion)
bpr_enable_warnings(test_pull_request_suggestion)
bpr_add_network_isolated_test(NAME core_pull_request_suggestion COMMAND test_pull_request_suggestion)

# [[BPR-1345]]. Start a review: the pending mark, the lock a submitted review
# holds, and the review that carries pending drafts as its line comments.
bpr_add_executable(test_review_pending review_pending_tests.cpp)
target_link_libraries(test_review_pending PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_review_pending)
bpr_enable_warnings(test_review_pending)
bpr_add_network_isolated_test(NAME core_review_pending COMMAND test_review_pending)

bpr_add_executable(test_better_pull_review_core_home_open_tests home_open_tests.cpp)
target_link_libraries(test_better_pull_review_core_home_open_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_core_home_open_tests)
bpr_enable_warnings(test_better_pull_review_core_home_open_tests)
bpr_add_network_isolated_test(NAME core_home_open COMMAND test_better_pull_review_core_home_open_tests)

# [[BPR-1576]]. The application's one loading-state pattern.
bpr_add_executable(test_better_pull_review_core_pending_presentation_tests pending_presentation_tests.cpp)
target_link_libraries(test_better_pull_review_core_pending_presentation_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_core_pending_presentation_tests)
bpr_enable_warnings(test_better_pull_review_core_pending_presentation_tests)
bpr_add_network_isolated_test(NAME core_pending_presentation COMMAND test_better_pull_review_core_pending_presentation_tests)

# [[BPR-1575]]. A refresh's lifecycle, changes, age words and announcements.
bpr_add_executable(test_better_pull_review_core_refresh_feedback_tests refresh_feedback_tests.cpp)
target_link_libraries(test_better_pull_review_core_refresh_feedback_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_core_refresh_feedback_tests)
bpr_enable_warnings(test_better_pull_review_core_refresh_feedback_tests)
bpr_add_network_isolated_test(NAME core_refresh_feedback COMMAND test_better_pull_review_core_refresh_feedback_tests)

# [[BPR-1374]]. An unsent reply's standing against the server's threads: kept
# on its thread through a Refresh and a restart, flagged when its thread is
# resolved or deleted elsewhere, never sent to a thread that is gone.
bpr_add_executable(test_reply_draft_standing reply_draft_standing_tests.cpp)
target_link_libraries(test_reply_draft_standing PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_reply_draft_standing)
bpr_enable_warnings(test_reply_draft_standing)
bpr_add_network_isolated_test(NAME core_reply_draft_standing COMMAND test_reply_draft_standing)
set_tests_properties(core_reply_draft_standing PROPERTIES PASS_REGULAR_EXPRESSION "REPLY_DRAFT_STANDING_OK")

# [[BPR-1745]]. An outdated thread takes a reply bound to the thread, as
# GitHub's web interface does; GitHub's thread data decides whether it may.
bpr_add_executable(test_thread_reply thread_reply_tests.cpp)
target_link_libraries(test_thread_reply PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_thread_reply)
bpr_enable_warnings(test_thread_reply)
bpr_add_network_isolated_test(NAME core_thread_reply COMMAND test_thread_reply)
set_tests_properties(core_thread_reply PROPERTIES PASS_REGULAR_EXPRESSION "THREAD_REPLY_OK")

# [[BPR-1591]]. A private note's line keeps or is outdated, never moved.
bpr_add_executable(test_note_placement note_placement_tests.cpp)
target_link_libraries(test_note_placement PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_note_placement)
bpr_enable_warnings(test_note_placement)
bpr_add_network_isolated_test(NAME core_note_placement COMMAND test_note_placement)
set_tests_properties(core_note_placement PROPERTIES PASS_REGULAR_EXPRESSION "NOTE_PLACEMENT_OK")

# Previous and Next comment step through the file shown and stop at its ends.
bpr_add_executable(test_comment_steps comment_steps_tests.cpp)
target_link_libraries(test_comment_steps PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_comment_steps)
bpr_enable_warnings(test_comment_steps)
bpr_add_network_isolated_test(NAME core_comment_steps COMMAND test_comment_steps)
set_tests_properties(core_comment_steps PROPERTIES PASS_REGULAR_EXPRESSION "COMMENT_STEPS_OK")

bpr_add_executable(test_remembered_connection_policy remembered_connection_tests.cpp)
target_link_libraries(test_remembered_connection_policy PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_remembered_connection_policy)
bpr_enable_warnings(test_remembered_connection_policy)
bpr_add_network_isolated_test(NAME core_remembered_connection_policy COMMAND test_remembered_connection_policy)

bpr_add_executable(test_better_pull_review_header_source_navigation_core_tests header_source_navigation_tests.cpp)
target_link_libraries(test_better_pull_review_header_source_navigation_core_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_header_source_navigation_core_tests)
bpr_enable_warnings(test_better_pull_review_header_source_navigation_core_tests)
bpr_add_network_isolated_test(NAME core_header_source_navigation COMMAND test_better_pull_review_header_source_navigation_core_tests)

bpr_add_executable(test_source_search_policy source_search_tests.cpp)
target_link_libraries(test_source_search_policy PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_source_search_policy)
bpr_enable_warnings(test_source_search_policy)
bpr_add_network_isolated_test(NAME core_source_search_policy COMMAND test_source_search_policy)

# [[BPR-1618]]. The production matcher also runs in Qt-free core builds.
bpr_add_executable(test_source_matcher source_matcher_tests.cpp)
target_link_libraries(test_source_matcher PRIVATE BetterPullReview::Core Threads::Threads)
bpr_enable_hardening(test_source_matcher)
bpr_enable_warnings(test_source_matcher)
bpr_add_network_isolated_test(NAME core_source_matcher COMMAND test_source_matcher)
bpr_add_network_isolated_test(
    NAME core_source_matcher_reference
    COMMAND Python3::Interpreter "${PROJECT_SOURCE_DIR}/tests/scripts/source_matcher_reference_tests.py" "$<TARGET_FILE:test_source_matcher>"
)

# [[BPR-1433]]. The one structural JSON check every response decoder shares.
bpr_add_executable(test_json_preflight json_preflight_tests.cpp)
target_link_libraries(test_json_preflight PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_json_preflight)
bpr_enable_warnings(test_json_preflight)
bpr_add_network_isolated_test(NAME core_json_preflight COMMAND test_json_preflight)
# [[BPR-1562]], [[BPR-1563]], [[BPR-1564]]. Fenced code, against GitHub's own rendering.
bpr_add_executable(test_better_pull_review_markdown_code_tests markdown_code_tests.cpp)
target_link_libraries(test_better_pull_review_markdown_code_tests PRIVATE BetterPullReview::Core)
target_compile_definitions(test_better_pull_review_markdown_code_tests PRIVATE
    "BPR_MARKDOWN_CODE_FIXTURES=\"${PROJECT_SOURCE_DIR}/tests/fixtures/markdown/code-blocks-v1\"")
bpr_enable_hardening(test_better_pull_review_markdown_code_tests)
bpr_enable_warnings(test_better_pull_review_markdown_code_tests)
bpr_add_network_isolated_test(NAME core_markdown_code COMMAND test_better_pull_review_markdown_code_tests)

# [[BPR-2351]]. Anchored code borrows its reviewed file's identifier roles.
bpr_add_executable(test_better_pull_review_code_context_roles_tests code_context_roles_tests.cpp)
target_link_libraries(test_better_pull_review_code_context_roles_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_code_context_roles_tests)
bpr_enable_warnings(test_better_pull_review_code_context_roles_tests)
bpr_add_network_isolated_test(NAME core_code_context_roles COMMAND test_better_pull_review_code_context_roles_tests)

# [[BPR-1589]]. My role and the attention list.
bpr_add_executable(
    test_better_pull_review_review_role_core_tests
    review_role_tests.cpp
)
target_link_libraries(
    test_better_pull_review_review_role_core_tests
    PRIVATE
        BetterPullReview::Core
)
bpr_enable_hardening(test_better_pull_review_review_role_core_tests)
bpr_enable_warnings(test_better_pull_review_review_role_core_tests)

bpr_add_network_isolated_test(
    NAME core_review_role
    COMMAND test_better_pull_review_review_role_core_tests
)

bpr_add_executable(test_insights_core insights_tests.cpp)
target_link_libraries(test_insights_core PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_insights_core)
bpr_enable_warnings(test_insights_core)
bpr_add_network_isolated_test(NAME core_insights COMMAND test_insights_core)

bpr_add_executable(test_insights_agents_core insights_agents_tests.cpp)
target_link_libraries(test_insights_agents_core PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_insights_agents_core)
bpr_enable_warnings(test_insights_agents_core)
bpr_add_network_isolated_test(NAME core_insights_agents COMMAND test_insights_agents_core)

# BPR-1619: public computation factories need only core and the xdiff DSO.
bpr_add_executable(test_core_computation_boundaries core_computation_boundaries_tests.cpp)
# Exclude the directory-wide host-backed product-diff helper: this course
# deliberately verifies the core library and DSO without application linkage.
set_property(TARGET test_core_computation_boundaries PROPERTY LINK_LIBRARIES BetterPullReview::Core)
bpr_enable_hardening(test_core_computation_boundaries)
bpr_enable_warnings(test_core_computation_boundaries)
bpr_add_network_isolated_test(NAME core_computation_boundaries COMMAND test_core_computation_boundaries)

# [[BPR-1750]]. RFC-BPR-0092 D2: clone remotes, URLs and matching.
bpr_add_executable(test_better_pull_review_clone_discovery_core_tests clone_discovery_tests.cpp)
target_link_libraries(test_better_pull_review_clone_discovery_core_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_clone_discovery_core_tests)
bpr_enable_warnings(test_better_pull_review_clone_discovery_core_tests)
bpr_add_network_isolated_test(NAME core_clone_discovery COMMAND test_better_pull_review_clone_discovery_core_tests)
set_tests_properties(core_clone_discovery PROPERTIES PASS_REGULAR_EXPRESSION "clone-discovery-tests:pass")

# [[BPR-1752]]. RFC-BPR-0092 D1 and Q9 A: the review skill's front matter,
# the newer-version offer and the review brief's bounds.
bpr_add_executable(test_better_pull_review_review_skill_core_tests review_skill_tests.cpp)
target_link_libraries(test_better_pull_review_review_skill_core_tests PRIVATE BetterPullReview::Core)
target_compile_definitions(test_better_pull_review_review_skill_core_tests PRIVATE
    BPR_TEST_REVIEW_SKILL="${PROJECT_SOURCE_DIR}/packaging/agent-skills/bpr-pr-review/SKILL.md")
bpr_enable_hardening(test_better_pull_review_review_skill_core_tests)
bpr_enable_warnings(test_better_pull_review_review_skill_core_tests)
bpr_add_network_isolated_test(NAME core_review_skill COMMAND test_better_pull_review_review_skill_core_tests)
set_tests_properties(core_review_skill PROPERTIES PASS_REGULAR_EXPRESSION "review-skill-tests:pass")

# [[BPR-1753]]. RFC-BPR-0092 owner amendment 2026-10-23: the agent list,
# its slots, its edits and the move from the single Claude and Codex settings.
bpr_add_executable(test_better_pull_review_agent_entry_core_tests agent_entry_tests.cpp)
target_link_libraries(test_better_pull_review_agent_entry_core_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_agent_entry_core_tests)
bpr_enable_warnings(test_better_pull_review_agent_entry_core_tests)
bpr_add_network_isolated_test(NAME core_agent_entry COMMAND test_better_pull_review_agent_entry_core_tests)
set_tests_properties(core_agent_entry PROPERTIES PASS_REGULAR_EXPRESSION "agent-entry-tests:pass")
# RFC-BPR-0131 ([[BPR-2422]]). Antigravity CLI in the core vocabulary: its
# names, identities, entries and the deferred settings that never apply.
bpr_add_executable(test_better_pull_review_antigravity_agent_core_tests antigravity_agent_tests.cpp)
target_link_libraries(test_better_pull_review_antigravity_agent_core_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_antigravity_agent_core_tests)
bpr_enable_warnings(test_better_pull_review_antigravity_agent_core_tests)
bpr_add_network_isolated_test(NAME core_antigravity_agent COMMAND test_better_pull_review_antigravity_agent_core_tests)
set_tests_properties(core_antigravity_agent PROPERTIES PASS_REGULAR_EXPRESSION "antigravity-agent-tests:pass")
# [[BPR-2303]]. An app bundle's program, from its listing.
bpr_add_executable(test_better_pull_review_agent_program_bundle_core_tests agent_program_bundle_tests.cpp)
target_link_libraries(test_better_pull_review_agent_program_bundle_core_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_agent_program_bundle_core_tests)
bpr_enable_warnings(test_better_pull_review_agent_program_bundle_core_tests)
bpr_add_network_isolated_test(NAME core_agent_program_bundle COMMAND test_better_pull_review_agent_program_bundle_core_tests)
set_tests_properties(core_agent_program_bundle PROPERTIES PASS_REGULAR_EXPRESSION "agent-program-bundle-tests:pass")

# Which replies to me still wait (unread, not resolved, not answered by me),
# their tally, and the Overview's attention entry laid over the accepted read.
bpr_add_executable(test_replies_to_me replies_to_me_tests.cpp)
target_link_libraries(test_replies_to_me PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_replies_to_me)
bpr_enable_warnings(test_replies_to_me)
bpr_add_network_isolated_test(NAME core_replies_to_me COMMAND test_replies_to_me)
set_tests_properties(core_replies_to_me PROPERTIES PASS_REGULAR_EXPRESSION "REPLIES_TO_ME_OK")

# [[BPR-1779]]. The conversation views list comments; a review is the bundle
# they were posted in, and only a verdict that matters adds a row of its own.
bpr_add_executable(test_conversation_timeline conversation_timeline_tests.cpp)
target_link_libraries(test_conversation_timeline PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_conversation_timeline)
bpr_enable_warnings(test_conversation_timeline)
bpr_add_network_isolated_test(NAME core_conversation_timeline COMMAND test_conversation_timeline)
set_tests_properties(core_conversation_timeline PROPERTIES PASS_REGULAR_EXPRESSION "CONVERSATION_TIMELINE_OK")

# [[BPR-2171]]. Who Discuss treats as a bot, and its column's width.
bpr_add_executable(test_discuss_preferences discuss_preferences_tests.cpp)
target_link_libraries(test_discuss_preferences PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_discuss_preferences)
bpr_enable_warnings(test_discuss_preferences)
bpr_add_network_isolated_test(NAME core_discuss_preferences COMMAND test_discuss_preferences)
set_tests_properties(core_discuss_preferences PROPERTIES PASS_REGULAR_EXPRESSION "DISCUSS_PREFERENCES_OK")

# [[BPR-2514]]. Which page the Settings window opens on.
bpr_add_executable(test_settings_navigation settings_navigation_tests.cpp)
target_link_libraries(test_settings_navigation PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_settings_navigation)
bpr_enable_warnings(test_settings_navigation)
bpr_add_network_isolated_test(NAME core_settings_navigation COMMAND test_settings_navigation)
set_tests_properties(core_settings_navigation PROPERTIES PASS_REGULAR_EXPRESSION "SETTINGS_NAVIGATION_OK")

# [[BPR-1844]]. Remembered Discuss, Threads and Review Comments filters.
bpr_add_executable(
    test_better_pull_review_view_filter_memory_core_tests
    view_filter_memory_tests.cpp
)
target_link_libraries(
    test_better_pull_review_view_filter_memory_core_tests
    PRIVATE
        BetterPullReview::Core
)
bpr_enable_hardening(test_better_pull_review_view_filter_memory_core_tests)
bpr_enable_warnings(test_better_pull_review_view_filter_memory_core_tests)
bpr_add_network_isolated_test(
    NAME core_view_filter_memory
    COMMAND test_better_pull_review_view_filter_memory_core_tests
)

# [[BPR-1850]]. Activity notifications on my pull requests: what is new, held and posted.
bpr_add_executable(
    test_better_pull_review_pull_request_activity_core_tests
    pull_request_activity_tests.cpp
)
target_link_libraries(
    test_better_pull_review_pull_request_activity_core_tests
    PRIVATE
        BetterPullReview::Core
)
bpr_enable_hardening(test_better_pull_review_pull_request_activity_core_tests)
bpr_enable_warnings(test_better_pull_review_pull_request_activity_core_tests)
bpr_add_network_isolated_test(
    NAME core_pull_request_activity
    COMMAND test_better_pull_review_pull_request_activity_core_tests
)

bpr_add_executable(test_draft_roster draft_roster_tests.cpp)
target_link_libraries(test_draft_roster PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_draft_roster)
bpr_enable_warnings(test_draft_roster)
bpr_add_network_isolated_test(NAME core_draft_roster COMMAND test_draft_roster)
bpr_add_executable(test_replies_view replies_view_tests.cpp)
target_link_libraries(test_replies_view PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_replies_view)
bpr_enable_warnings(test_replies_view)
bpr_add_network_isolated_test(NAME core_replies_view COMMAND test_replies_view)
set_tests_properties(core_replies_view PROPERTIES PASS_REGULAR_EXPRESSION "replies-view-tests:pass")

# [[BPR-2007]], [[BPR-2008]], RFC-BPR-0104. The grant a turn launches with.
bpr_add_executable(test_better_pull_review_agent_grant_core_tests agent_grant_tests.cpp)
target_link_libraries(test_better_pull_review_agent_grant_core_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_agent_grant_core_tests)
bpr_enable_warnings(test_better_pull_review_agent_grant_core_tests)
bpr_add_network_isolated_test(NAME core_agent_grant COMMAND test_better_pull_review_agent_grant_core_tests)
set_tests_properties(core_agent_grant PROPERTIES PASS_REGULAR_EXPRESSION "agent-grant-tests:pass")
# [[BPR-2304]]. The rules a Claude launch's own arguments keep.
bpr_add_executable(test_better_pull_review_claude_launch_arguments_core_tests claude_launch_arguments_tests.cpp)
target_link_libraries(test_better_pull_review_claude_launch_arguments_core_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_claude_launch_arguments_core_tests)
bpr_enable_warnings(test_better_pull_review_claude_launch_arguments_core_tests)
bpr_add_network_isolated_test(NAME core_claude_launch_arguments COMMAND test_better_pull_review_claude_launch_arguments_core_tests)
set_tests_properties(core_claude_launch_arguments PROPERTIES PASS_REGULAR_EXPRESSION "claude-launch-arguments-tests:pass")
bpr_add_executable(test_better_pull_review_agent_workspace_expiry_core_tests agent_workspace_expiry_tests.cpp)
target_link_libraries(test_better_pull_review_agent_workspace_expiry_core_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_agent_workspace_expiry_core_tests)
bpr_enable_warnings(test_better_pull_review_agent_workspace_expiry_core_tests)
bpr_add_network_isolated_test(NAME core_agent_workspace_expiry COMMAND test_better_pull_review_agent_workspace_expiry_core_tests)
set_tests_properties(core_agent_workspace_expiry PROPERTIES PASS_REGULAR_EXPRESSION "agent-workspace-expiry-tests:pass")

# [[BPR-2016]], RFC-BPR-0107. The portable agent and prompt file.
bpr_add_executable(test_better_pull_review_agent_configuration_core_tests agent_configuration_tests.cpp)
target_link_libraries(test_better_pull_review_agent_configuration_core_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_agent_configuration_core_tests)
bpr_enable_warnings(test_better_pull_review_agent_configuration_core_tests)
bpr_add_network_isolated_test(NAME core_agent_configuration COMMAND test_better_pull_review_agent_configuration_core_tests)
set_tests_properties(core_agent_configuration PROPERTIES PASS_REGULAR_EXPRESSION "agent-configuration-tests:pass")

bpr_add_executable(test_better_pull_review_local_draft_core_tests local_draft_tests.cpp)
target_link_libraries(test_better_pull_review_local_draft_core_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_local_draft_core_tests)
bpr_enable_warnings(test_better_pull_review_local_draft_core_tests)
bpr_add_network_isolated_test(NAME core_local_draft COMMAND test_better_pull_review_local_draft_core_tests)

bpr_add_executable(test_better_pull_review_local_draft_tour_core_tests local_draft_tour_tests.cpp)
target_link_libraries(test_better_pull_review_local_draft_tour_core_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_local_draft_tour_core_tests)
bpr_enable_warnings(test_better_pull_review_local_draft_tour_core_tests)
bpr_add_network_isolated_test(NAME core_local_draft_tour COMMAND test_better_pull_review_local_draft_tour_core_tests)

# RFC-BPR-0120 ([[BPR-2189]]). A check on a local draft: its plan, Run's
# reasons, its report and their stored form.
bpr_add_executable(test_better_pull_review_local_draft_check_core_tests local_draft_check_tests.cpp)
target_link_libraries(test_better_pull_review_local_draft_check_core_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_local_draft_check_core_tests)
bpr_enable_warnings(test_better_pull_review_local_draft_check_core_tests)
bpr_add_network_isolated_test(NAME core_local_draft_check COMMAND test_better_pull_review_local_draft_check_core_tests)

bpr_add_executable(test_better_pull_review_local_draft_change_run_core_tests local_draft_change_run_tests.cpp)
target_link_libraries(test_better_pull_review_local_draft_change_run_core_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_local_draft_change_run_core_tests)
bpr_enable_warnings(test_better_pull_review_local_draft_change_run_core_tests)
bpr_add_network_isolated_test(NAME core_local_draft_change_run COMMAND test_better_pull_review_local_draft_change_run_core_tests)

# RFC-BPR-0115 ([[BPR-2069]]). Self-review: Keep local, Fix's link, Check the fix.
bpr_add_executable(test_better_pull_review_local_draft_self_review_core_tests local_draft_self_review_tests.cpp)
target_link_libraries(test_better_pull_review_local_draft_self_review_core_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_local_draft_self_review_core_tests)
bpr_enable_warnings(test_better_pull_review_local_draft_self_review_core_tests)
bpr_add_network_isolated_test(NAME core_local_draft_self_review COMMAND test_better_pull_review_local_draft_self_review_core_tests)

# RFC-BPR-0111 ([[BPR-2029]], [[BPR-2030]]).
bpr_add_executable(test_better_pull_review_local_draft_publication_core_tests local_draft_publication_tests.cpp)
target_link_libraries(test_better_pull_review_local_draft_publication_core_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_local_draft_publication_core_tests)
bpr_enable_warnings(test_better_pull_review_local_draft_publication_core_tests)
bpr_add_network_isolated_test(NAME core_local_draft_publication COMMAND test_better_pull_review_local_draft_publication_core_tests)

# RFC-BPR-0113 and RFC-BPR-0114 as amended 2026-11-12 ([[BPR-2062]], [[BPR-2065]]).
bpr_add_executable(test_better_pull_review_local_changes_core_tests local_changes_tests.cpp)
target_link_libraries(test_better_pull_review_local_changes_core_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_local_changes_core_tests)
bpr_enable_warnings(test_better_pull_review_local_changes_core_tests)
bpr_add_network_isolated_test(NAME core_local_changes COMMAND test_better_pull_review_local_changes_core_tests)

# RFC-BPR-0116 ([[BPR-2073]], [[BPR-2074]]). A returning pull request's two questions.
bpr_add_executable(test_better_pull_review_returning_review_core_tests returning_review_tests.cpp)
target_link_libraries(test_better_pull_review_returning_review_core_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_returning_review_core_tests)
bpr_enable_warnings(test_better_pull_review_returning_review_core_tests)
bpr_add_network_isolated_test(NAME core_returning_review COMMAND test_better_pull_review_returning_review_core_tests)

# RFC-BPR-0117 ([[BPR-2076]]). Explain this file.
bpr_add_executable(test_better_pull_review_explain_file_core_tests explain_file_tests.cpp)
target_link_libraries(test_better_pull_review_explain_file_core_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_explain_file_core_tests)
bpr_enable_warnings(test_better_pull_review_explain_file_core_tests)
bpr_add_network_isolated_test(NAME core_explain_file COMMAND test_better_pull_review_explain_file_core_tests)

# RFC-BPR-0119 ([[BPR-2080]]). Ask why a check failed.
bpr_add_executable(test_better_pull_review_check_failure_core_tests check_failure_tests.cpp)
target_link_libraries(test_better_pull_review_check_failure_core_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_check_failure_core_tests)
bpr_enable_warnings(test_better_pull_review_check_failure_core_tests)
bpr_add_network_isolated_test(NAME core_check_failure COMMAND test_better_pull_review_check_failure_core_tests)
# RFC-BPR-0125 milestone 1. Suggested prompts as macros: the shipped set,
# the template scan, conditions, order and the merge.
# [[BPR-2179]]: surfaces and placements over the prompt library.
bpr_add_executable(test_better_pull_review_prompt_surfaces_core_tests prompt_surfaces_tests.cpp)
target_link_libraries(test_better_pull_review_prompt_surfaces_core_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_prompt_surfaces_core_tests)
bpr_enable_warnings(test_better_pull_review_prompt_surfaces_core_tests)
bpr_add_network_isolated_test(NAME core_prompt_surfaces COMMAND test_better_pull_review_prompt_surfaces_core_tests)
set_tests_properties(core_prompt_surfaces PROPERTIES PASS_REGULAR_EXPRESSION "prompt surfaces core tests passed")
bpr_add_executable(test_better_pull_review_prompt_macro_core_tests prompt_macro_tests.cpp)
target_link_libraries(test_better_pull_review_prompt_macro_core_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_prompt_macro_core_tests)
bpr_enable_warnings(test_better_pull_review_prompt_macro_core_tests)
bpr_add_network_isolated_test(NAME core_prompt_macro COMMAND test_better_pull_review_prompt_macro_core_tests)
set_tests_properties(core_prompt_macro PROPERTIES PASS_REGULAR_EXPRESSION "prompt-macro-tests:pass")
# [[BPR-2185]]. Settings › Prompts as a core reducer: the save protocol,
# undo over every edit, the library's bound and the full differences.
bpr_add_executable(test_better_pull_review_prompt_editor_core_tests prompt_editor_tests.cpp)
target_link_libraries(test_better_pull_review_prompt_editor_core_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_prompt_editor_core_tests)
bpr_enable_warnings(test_better_pull_review_prompt_editor_core_tests)
bpr_add_network_isolated_test(NAME core_prompt_editor COMMAND test_better_pull_review_prompt_editor_core_tests)
set_tests_properties(core_prompt_editor PROPERTIES PASS_REGULAR_EXPRESSION "prompt-editor-tests:pass")
# RFC-BPR-0125 AC24 and AC26 ([[BPR-2149]]). Prompt packs that merge by UUID:
# the plan of every case, all-or-none apply, export links and the exchange's
# versions.
bpr_add_executable(test_better_pull_review_prompt_pack_core_tests prompt_pack_tests.cpp)
target_link_libraries(test_better_pull_review_prompt_pack_core_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_prompt_pack_core_tests)
bpr_enable_warnings(test_better_pull_review_prompt_pack_core_tests)
bpr_add_network_isolated_test(NAME core_prompt_pack COMMAND test_better_pull_review_prompt_pack_core_tests)
set_tests_properties(core_prompt_pack PROPERTIES PASS_REGULAR_EXPRESSION "prompt-pack-tests:pass")
# RFC-BPR-0107 and RFC-BPR-0125: agent_configuration.hpp and prompt_macro.hpp
# compile together (prompt_kind and prompt_ask stay distinct).
bpr_add_executable(test_better_pull_review_prompt_headers_together_tests prompt_headers_together_tests.cpp)
target_link_libraries(test_better_pull_review_prompt_headers_together_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_prompt_headers_together_tests)
bpr_enable_warnings(test_better_pull_review_prompt_headers_together_tests)
bpr_add_network_isolated_test(NAME core_prompt_headers_together COMMAND test_better_pull_review_prompt_headers_together_tests)
set_tests_properties(core_prompt_headers_together PROPERTIES PASS_REGULAR_EXPRESSION "prompt-headers-together:pass")
# RFC-BPR-0108 as amended (owner, 2026-11-13): a local comparison's identity
# for the pull request window's own diff viewer and search.
bpr_add_executable(test_better_pull_review_local_presentation_core_tests local_presentation_tests.cpp)
target_link_libraries(test_better_pull_review_local_presentation_core_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_local_presentation_core_tests)
bpr_enable_warnings(test_better_pull_review_local_presentation_core_tests)
bpr_add_network_isolated_test(NAME core_local_presentation COMMAND test_better_pull_review_local_presentation_core_tests)
set_tests_properties(core_local_presentation PROPERTIES PASS_REGULAR_EXPRESSION "local-presentation-tests:pass")

# RFC-BPR-0118 ([[BPR-2078]]). Suggest the change: its question rule, the
# material, the structured reply and every check before it is shown.
bpr_add_executable(test_better_pull_review_suggest_change_core_tests suggest_change_tests.cpp)
target_link_libraries(test_better_pull_review_suggest_change_core_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_suggest_change_core_tests)
bpr_enable_warnings(test_better_pull_review_suggest_change_core_tests)
bpr_add_network_isolated_test(NAME core_suggest_change COMMAND test_better_pull_review_suggest_change_core_tests)

# RFC-BPR-0127 ([[BPR-2157]]). Local, Draft and Published; Keep local and Make draft.
bpr_add_executable(test_local_comment local_comment_tests.cpp)
target_link_libraries(test_local_comment PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_local_comment)
bpr_enable_warnings(test_local_comment)
bpr_add_network_isolated_test(NAME core_local_comment COMMAND test_local_comment)
set_tests_properties(core_local_comment PROPERTIES PASS_REGULAR_EXPRESSION "LOCAL_COMMENT_OK")
# RFC-BPR-0128 ([[BPR-2163]]). Quick asks: Quick ask and scopes, their
# legality, the built-in action rows, and each Ask menu's rows.
bpr_add_executable(test_better_pull_review_quick_ask_core_tests quick_ask_tests.cpp)
target_link_libraries(test_better_pull_review_quick_ask_core_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_quick_ask_core_tests)
bpr_enable_warnings(test_better_pull_review_quick_ask_core_tests)
bpr_add_network_isolated_test(NAME core_quick_ask COMMAND test_better_pull_review_quick_ask_core_tests)
set_tests_properties(core_quick_ask PROPERTIES PASS_REGULAR_EXPRESSION "quick-ask-tests:pass")
# RFC-BPR-0128 ([[BPR-2166]], [[BPR-2167]]). A report by its shape, its outline
# and card; a commit listing folding a merge of the base branch to one line.
bpr_add_executable(test_better_pull_review_agent_report_core_tests agent_report_tests.cpp)
target_link_libraries(test_better_pull_review_agent_report_core_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_agent_report_core_tests)
bpr_enable_warnings(test_better_pull_review_agent_report_core_tests)
bpr_add_network_isolated_test(NAME core_agent_report COMMAND test_better_pull_review_agent_report_core_tests)
set_tests_properties(core_agent_report PROPERTIES PASS_REGULAR_EXPRESSION "agent-report-tests:pass")
# RFC-BPR-0126 ([[BPR-2151]], core) for RFC-BPR-0128's Ask: one session's queue.
bpr_add_executable(test_better_pull_review_agent_queue_core_tests agent_queue_tests.cpp)
target_link_libraries(test_better_pull_review_agent_queue_core_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_agent_queue_core_tests)
bpr_enable_warnings(test_better_pull_review_agent_queue_core_tests)
bpr_add_network_isolated_test(NAME core_agent_queue COMMAND test_better_pull_review_agent_queue_core_tests)
set_tests_properties(core_agent_queue PROPERTIES PASS_REGULAR_EXPRESSION "agent-queue-tests:pass")
# RFC-BPR-0112 ([[BPR-2032]], [[BPR-2033]], [[BPR-2034]]): optional workflows,
# the companion contract and the interactive publication handoff.
bpr_add_executable(test_better_pull_review_workflow_core_tests workflow_tests.cpp)
target_link_libraries(test_better_pull_review_workflow_core_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_workflow_core_tests)
bpr_enable_warnings(test_better_pull_review_workflow_core_tests)
bpr_add_network_isolated_test(NAME core_workflow COMMAND test_better_pull_review_workflow_core_tests)
set_tests_properties(core_workflow PROPERTIES PASS_REGULAR_EXPRESSION "workflow-tests:pass")
# [[BPR-2196]]. Author, the author's mode: availability, opening mode,
# handoff and the author's checklist.
bpr_add_executable(test_better_pull_review_author_mode_core_tests author_mode_tests.cpp)
target_link_libraries(test_better_pull_review_author_mode_core_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_author_mode_core_tests)
bpr_enable_warnings(test_better_pull_review_author_mode_core_tests)
bpr_add_network_isolated_test(NAME core_author_mode COMMAND test_better_pull_review_author_mode_core_tests)
set_tests_properties(core_author_mode PROPERTIES PASS_REGULAR_EXPRESSION "author-mode-tests:pass")
# [[BPR-2674]], [[BPR-2677]]. Whether a draft's captured comparison follows its
# worktree, and the one notice over Author's diff when it is not current.
bpr_add_executable(test_better_pull_review_author_source_core_tests author_source_tests.cpp)
target_link_libraries(test_better_pull_review_author_source_core_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_author_source_core_tests)
bpr_enable_warnings(test_better_pull_review_author_source_core_tests)
bpr_add_network_isolated_test(NAME core_author_source COMMAND test_better_pull_review_author_source_core_tests)
set_tests_properties(core_author_source PROPERTIES PASS_REGULAR_EXPRESSION "author-source-tests:pass")
# [[BPR-2673]]. Revealing a worktree file in the file manager: the words,
# the offer, the path and each platform's launch arguments.
bpr_add_executable(test_better_pull_review_file_manager_reveal_core_tests file_manager_reveal_tests.cpp)
target_link_libraries(test_better_pull_review_file_manager_reveal_core_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_file_manager_reveal_core_tests)
bpr_enable_warnings(test_better_pull_review_file_manager_reveal_core_tests)
bpr_add_network_isolated_test(NAME core_file_manager_reveal COMMAND test_better_pull_review_file_manager_reveal_core_tests)
set_tests_properties(core_file_manager_reveal PROPERTIES PASS_REGULAR_EXPRESSION "file-manager-reveal-tests:pass")
# [[BPR-2460]]. Author's worktree for a pull request read from GitHub: the
# row's offer, the verdict on a chosen checkout, and the set-up commands.
bpr_add_executable(test_better_pull_review_author_worktree_core_tests author_worktree_tests.cpp)
target_link_libraries(test_better_pull_review_author_worktree_core_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_author_worktree_core_tests)
bpr_enable_warnings(test_better_pull_review_author_worktree_core_tests)
bpr_add_network_isolated_test(NAME core_author_worktree COMMAND test_better_pull_review_author_worktree_core_tests)
set_tests_properties(core_author_worktree PROPERTIES PASS_REGULAR_EXPRESSION "author-worktree-tests:pass")

# RFC-BPR-0122 ([[BPR-2105]]). Address feedback: where it is offered, what a
# press does, and the worktree's head against the pull request's.
bpr_add_executable(test_better_pull_review_address_feedback_core_tests address_feedback_tests.cpp)
target_link_libraries(test_better_pull_review_address_feedback_core_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_address_feedback_core_tests)
bpr_enable_warnings(test_better_pull_review_address_feedback_core_tests)
bpr_add_network_isolated_test(NAME core_address_feedback COMMAND test_better_pull_review_address_feedback_core_tests)
set_tests_properties(core_address_feedback PROPERTIES PASS_REGULAR_EXPRESSION "address-feedback-tests:pass")

# RFC-BPR-0122 ([[BPR-2106]]). Feedback items: selection, identity across
# refreshes, placement on the candidate and private dispositions.
bpr_add_executable(test_better_pull_review_feedback_items_core_tests feedback_items_tests.cpp)
target_link_libraries(test_better_pull_review_feedback_items_core_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_feedback_items_core_tests)
bpr_enable_warnings(test_better_pull_review_feedback_items_core_tests)
bpr_add_network_isolated_test(NAME core_feedback_items COMMAND test_better_pull_review_feedback_items_core_tests)
set_tests_properties(core_feedback_items PROPERTIES PASS_REGULAR_EXPRESSION "feedback-items-tests:pass")

# RFC-BPR-0123 ([[BPR-2108]]). Evaluate feedback: the brief's quoted data,
# the answer's proposals, the kept evaluation and Accept.
bpr_add_executable(test_better_pull_review_feedback_evaluation_core_tests feedback_evaluation_tests.cpp)
target_link_libraries(test_better_pull_review_feedback_evaluation_core_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_feedback_evaluation_core_tests)
bpr_enable_warnings(test_better_pull_review_feedback_evaluation_core_tests)
bpr_add_network_isolated_test(NAME core_feedback_evaluation COMMAND test_better_pull_review_feedback_evaluation_core_tests)
set_tests_properties(core_feedback_evaluation PROPERTIES PASS_REGULAR_EXPRESSION "feedback-evaluation-tests:pass")

# RFC-BPR-0145 ([[BPR-2571]]). The workflow's stage, the press and Iterate….
bpr_add_executable(test_better_pull_review_feedback_workflow_core_tests feedback_workflow_tests.cpp)
target_link_libraries(test_better_pull_review_feedback_workflow_core_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_feedback_workflow_core_tests)
bpr_enable_warnings(test_better_pull_review_feedback_workflow_core_tests)
bpr_add_network_isolated_test(NAME core_feedback_workflow COMMAND test_better_pull_review_feedback_workflow_core_tests)
set_tests_properties(core_feedback_workflow PROPERTIES PASS_REGULAR_EXPRESSION "feedback-workflow-tests:pass")

# [[BPR-2634]]. Address feedback as a report: a suggestion for one item and
# for all, its request, the merge into the evaluation, and an item's chat.
bpr_add_executable(test_better_pull_review_feedback_report_core_tests feedback_report_tests.cpp)
target_link_libraries(test_better_pull_review_feedback_report_core_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_feedback_report_core_tests)
bpr_enable_warnings(test_better_pull_review_feedback_report_core_tests)
bpr_add_network_isolated_test(NAME core_feedback_report COMMAND test_better_pull_review_feedback_report_core_tests)
set_tests_properties(core_feedback_report PROPERTIES PASS_REGULAR_EXPRESSION "feedback-report-tests:pass")

# [[BPR-2663]]. The local draft's Changes session as a chat beside Feedback's
# report: its turns, its row among the report's chats, and which run that
# starts brings it in front.
bpr_add_executable(test_better_pull_review_change_session_chat_core_tests change_session_chat_tests.cpp)
target_link_libraries(test_better_pull_review_change_session_chat_core_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_change_session_chat_core_tests)
bpr_enable_warnings(test_better_pull_review_change_session_chat_core_tests)
bpr_add_network_isolated_test(NAME core_change_session_chat COMMAND test_better_pull_review_change_session_chat_core_tests)
set_tests_properties(core_change_session_chat PROPERTIES PASS_REGULAR_EXPRESSION "change-session-chat-tests:pass")

# [[BPR-2664]]. What a feedback fix run left, said whole, and what a branch
# its pull request is ahead of can do before a run starts.
bpr_add_executable(test_better_pull_review_feedback_fix_product_core_tests feedback_fix_product_tests.cpp)
target_link_libraries(test_better_pull_review_feedback_fix_product_core_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_feedback_fix_product_core_tests)
bpr_enable_warnings(test_better_pull_review_feedback_fix_product_core_tests)
bpr_add_network_isolated_test(NAME core_feedback_fix_product COMMAND test_better_pull_review_feedback_fix_product_core_tests)
set_tests_properties(core_feedback_fix_product PROPERTIES PASS_REGULAR_EXPRESSION "feedback-fix-product-tests:pass")

# [[BPR-2683]]. Whether Implement may be pressed, what a press does, and the
# reason, the items in the way and the action when it may not be.
bpr_add_executable(test_better_pull_review_feedback_implement_core_tests feedback_implement_tests.cpp)
target_link_libraries(test_better_pull_review_feedback_implement_core_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_feedback_implement_core_tests)
bpr_enable_warnings(test_better_pull_review_feedback_implement_core_tests)
bpr_add_network_isolated_test(NAME core_feedback_implement COMMAND test_better_pull_review_feedback_implement_core_tests)
set_tests_properties(core_feedback_implement PROPERTIES PASS_REGULAR_EXPRESSION "feedback-implement-tests:pass")

# [[BPR-2644]]. An Author document's tab (the tour's, Feedback's report) is
# Author's: it leaves and comes back with the mode, where it stood.
bpr_add_executable(test_better_pull_review_author_tab_core_tests author_tab_tests.cpp)
target_link_libraries(test_better_pull_review_author_tab_core_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_author_tab_core_tests)
bpr_enable_warnings(test_better_pull_review_author_tab_core_tests)
bpr_add_network_isolated_test(NAME core_author_tab COMMAND test_better_pull_review_author_tab_core_tests)
set_tests_properties(core_author_tab PROPERTIES PASS_REGULAR_EXPRESSION "author-tab-tests:pass")

# RFC-BPR-0123 ([[BPR-2109]]): Fix accepted items' brief, report, attribution and Check the fix.
bpr_add_executable(test_better_pull_review_feedback_fix_core_tests feedback_fix_tests.cpp)
target_link_libraries(test_better_pull_review_feedback_fix_core_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_feedback_fix_core_tests)
bpr_enable_warnings(test_better_pull_review_feedback_fix_core_tests)
bpr_add_network_isolated_test(NAME core_feedback_fix COMMAND test_better_pull_review_feedback_fix_core_tests)
set_tests_properties(core_feedback_fix PROPERTIES PASS_REGULAR_EXPRESSION "feedback-fix-tests:pass")

# RFC-BPR-0123 ([[BPR-2110]]): Draft replies' brief and answer, and the commit reference check.
bpr_add_executable(test_better_pull_review_feedback_replies_core_tests feedback_replies_tests.cpp)
target_link_libraries(test_better_pull_review_feedback_replies_core_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_feedback_replies_core_tests)
bpr_enable_warnings(test_better_pull_review_feedback_replies_core_tests)
bpr_add_network_isolated_test(NAME core_feedback_replies COMMAND test_better_pull_review_feedback_replies_core_tests)
set_tests_properties(core_feedback_replies PROPERTIES PASS_REGULAR_EXPRESSION "feedback-replies-tests:pass")

# RFC-BPR-0145 ([[BPR-2572]]): Implement's items, the replies the agent drafted,
# what was not done, Iterate… on the result and the files edited by hand.
bpr_add_executable(test_better_pull_review_feedback_result_core_tests feedback_result_tests.cpp)
target_link_libraries(test_better_pull_review_feedback_result_core_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_feedback_result_core_tests)
bpr_enable_warnings(test_better_pull_review_feedback_result_core_tests)
bpr_add_network_isolated_test(NAME core_feedback_result COMMAND test_better_pull_review_feedback_result_core_tests)
set_tests_properties(core_feedback_result PROPERTIES PASS_REGULAR_EXPRESSION "feedback-result-tests:pass")

# RFC-BPR-0124 ([[BPR-2112]]): Publish the response, in order: the plan, the
# steps of one press, failures, a lost answer, resuming and Done items.
bpr_add_executable(test_better_pull_review_feedback_response_core_tests feedback_response_tests.cpp)
target_link_libraries(test_better_pull_review_feedback_response_core_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_feedback_response_core_tests)
bpr_enable_warnings(test_better_pull_review_feedback_response_core_tests)
bpr_add_network_isolated_test(NAME core_feedback_response COMMAND test_better_pull_review_feedback_response_core_tests)
set_tests_properties(core_feedback_response PROPERTIES PASS_REGULAR_EXPRESSION "feedback-response-tests:pass")

# RFC-BPR-0138 ([[BPR-2551]]). Babysitting's state and its quiet-or-raise
# decision, row by row of the table, with no clock, request or Qt.
bpr_add_executable(test_better_pull_review_babysitting_core_tests babysitting_tests.cpp)
target_link_libraries(test_better_pull_review_babysitting_core_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_babysitting_core_tests)
bpr_enable_warnings(test_better_pull_review_babysitting_core_tests)
bpr_add_network_isolated_test(NAME core_babysitting COMMAND test_better_pull_review_babysitting_core_tests)
set_tests_properties(core_babysitting PROPERTIES PASS_REGULAR_EXPRESSION "babysitting-tests:pass")

# RFC-BPR-0139 ([[BPR-2555]], [[BPR-2556]]): the acts decided by the core.
# RFC-BPR-0140 ([[BPR-2559]]). Babysitting a pull request I reviewed.
bpr_add_executable(test_better_pull_review_babysitting_reviewed_core_tests babysitting_reviewed_tests.cpp)
target_link_libraries(test_better_pull_review_babysitting_reviewed_core_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_babysitting_reviewed_core_tests)
bpr_enable_warnings(test_better_pull_review_babysitting_reviewed_core_tests)
bpr_add_network_isolated_test(NAME core_babysitting_reviewed COMMAND test_better_pull_review_babysitting_reviewed_core_tests)
set_tests_properties(core_babysitting_reviewed PROPERTIES PASS_REGULAR_EXPRESSION "babysitting-reviewed-tests:pass")

bpr_add_executable(test_better_pull_review_babysitting_acts_core_tests babysitting_acts_tests.cpp)
target_link_libraries(test_better_pull_review_babysitting_acts_core_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_babysitting_acts_core_tests)
bpr_enable_warnings(test_better_pull_review_babysitting_acts_core_tests)
bpr_add_network_isolated_test(NAME core_babysitting_acts COMMAND test_better_pull_review_babysitting_acts_core_tests)
set_tests_properties(core_babysitting_acts PROPERTIES PASS_REGULAR_EXPRESSION "babysitting-acts-tests:pass")

# RFC-BPR-0144 ([[BPR-2567]]): a babysat pull request's status and its one
# button, row by row of the table, and the three pressed writes.
bpr_add_executable(test_better_pull_review_babysat_status_core_tests babysat_status_tests.cpp)
target_link_libraries(test_better_pull_review_babysat_status_core_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_babysat_status_core_tests)
bpr_enable_warnings(test_better_pull_review_babysat_status_core_tests)
bpr_add_network_isolated_test(NAME core_babysat_status COMMAND test_better_pull_review_babysat_status_core_tests)
set_tests_properties(core_babysat_status PROPERTIES PASS_REGULAR_EXPRESSION "babysat-status-tests:pass")

# RFC-BPR-0141 ([[BPR-2561]]): preparation runs' admission, budget and
# once-per-subject memory, decided by the core with supplied times.
bpr_add_executable(test_better_pull_review_babysitting_preparation_core_tests babysitting_preparation_tests.cpp)
target_link_libraries(test_better_pull_review_babysitting_preparation_core_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_babysitting_preparation_core_tests)
bpr_enable_warnings(test_better_pull_review_babysitting_preparation_core_tests)
bpr_add_network_isolated_test(NAME core_babysitting_preparation COMMAND test_better_pull_review_babysitting_preparation_core_tests)
set_tests_properties(core_babysitting_preparation PROPERTIES PASS_REGULAR_EXPRESSION "babysitting-preparation-tests:pass")

# RFC-BPR-0140 ([[BPR-2558]]). Which files of an update to a reviewed pull
# request are uninteresting, and the receipts babysitting carries.
bpr_add_executable(test_better_pull_review_uninteresting_updates_core_tests uninteresting_updates_tests.cpp)
target_link_libraries(test_better_pull_review_uninteresting_updates_core_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_uninteresting_updates_core_tests)
bpr_enable_warnings(test_better_pull_review_uninteresting_updates_core_tests)
bpr_add_network_isolated_test(NAME core_uninteresting_updates COMMAND test_better_pull_review_uninteresting_updates_core_tests)
set_tests_properties(core_uninteresting_updates PROPERTIES PASS_REGULAR_EXPRESSION "uninteresting-updates-tests:pass")

# RFC-BPR-0134 ([[BPR-2479]]). The launch profile renderer, its checks and
# Antigravity's check and standing.
bpr_add_executable(test_better_pull_review_launch_profile_core_tests launch_profile_tests.cpp)
target_link_libraries(test_better_pull_review_launch_profile_core_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_launch_profile_core_tests)
bpr_enable_warnings(test_better_pull_review_launch_profile_core_tests)
bpr_add_network_isolated_test(NAME core_launch_profile COMMAND test_better_pull_review_launch_profile_core_tests)
set_tests_properties(core_launch_profile PROPERTIES PASS_REGULAR_EXPRESSION "launch-profile-tests:pass")

# [[BPR-2222]], RFC-BPR-0129. The Result catalog, the five Features,
# placements, migration, request assembly and Feature block trust.
bpr_add_executable(test_better_pull_review_prompt_results_core_tests prompt_results_tests.cpp)
target_link_libraries(test_better_pull_review_prompt_results_core_tests PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_better_pull_review_prompt_results_core_tests)
bpr_enable_warnings(test_better_pull_review_prompt_results_core_tests)
bpr_add_network_isolated_test(NAME core_prompt_results COMMAND test_better_pull_review_prompt_results_core_tests)
set_tests_properties(core_prompt_results PROPERTIES PASS_REGULAR_EXPRESSION "prompt-results-tests:pass")

# RFC-BPR-0146 ([[BPR-2576]]). Discuss's layouts and List's row anchor.
bpr_add_executable(test_discuss_layout discuss_layout_tests.cpp)
target_link_libraries(test_discuss_layout PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_discuss_layout)
bpr_enable_warnings(test_discuss_layout)
bpr_add_network_isolated_test(NAME core_discuss_layout COMMAND test_discuss_layout)
set_tests_properties(core_discuss_layout PROPERTIES PASS_REGULAR_EXPRESSION "DISCUSS_LAYOUT_OK")

# RFC-BPR-0146 ([[BPR-2577]]). Discuss's one bar: quick filters, pills, rows.
bpr_add_executable(test_discuss_bar discuss_bar_tests.cpp)
target_link_libraries(test_discuss_bar PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_discuss_bar)
bpr_enable_warnings(test_discuss_bar)
bpr_add_network_isolated_test(NAME core_discuss_bar COMMAND test_discuss_bar)
set_tests_properties(core_discuss_bar PROPERTIES PASS_REGULAR_EXPRESSION "DISCUSS_BAR_OK")

# RFC-BPR-0146 ([[BPR-2578]]). One rule lists Discuss's conversations in both
# layouts; Cards' notes and Not on a file.
bpr_add_executable(test_discuss_listing discuss_listing_tests.cpp)
target_link_libraries(test_discuss_listing PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_discuss_listing)
bpr_enable_warnings(test_discuss_listing)
bpr_add_network_isolated_test(NAME core_discuss_listing COMMAND test_discuss_listing)
set_tests_properties(core_discuss_listing PROPERTIES PASS_REGULAR_EXPRESSION "DISCUSS_LISTING_OK")

bpr_add_executable(test_discuss_tree discuss_tree_tests.cpp)
target_link_libraries(test_discuss_tree PRIVATE BetterPullReview::Core)
bpr_enable_hardening(test_discuss_tree)
bpr_enable_warnings(test_discuss_tree)
bpr_add_network_isolated_test(NAME core_discuss_tree COMMAND test_discuss_tree)
set_tests_properties(core_discuss_tree PROPERTIES PASS_REGULAR_EXPRESSION "DISCUSS_TREE_OK")
