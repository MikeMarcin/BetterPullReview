file(READ "${CMAKE_CURRENT_SOURCE_DIR}/resources/review-preparation/application-contract.md" WRITING_CONTRACT)
# [[BPR-2222]], RFC-BPR-0129: the Writing contract per Result, each told only its own rule.
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/resources/review-preparation/application-contract-rewrite.md" WRITING_CONTRACT_REWRITE)
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/resources/review-preparation/application-contract-outline.md" WRITING_CONTRACT_OUTLINE)
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/resources/review-preparation/tour-outline.md" WRITING_OUTLINE)
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/resources/review-preparation/tour-stop-comment.md" WRITING_COMMENT)
# [[BPR-1090]] The review-feedback guidance, from the RFC-BPR-0051 pack fragment.
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/resources/review-preparation/review-feedback.md" WRITING_FEEDBACK)
# [[BPR-2051]] The Enhance prompts of a tour stop and of every comment, reply and note.
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/resources/review-preparation/enhance-tour-stop.md" WRITING_ENHANCE_STOP)
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/resources/review-preparation/enhance-writing.md" WRITING_ENHANCE_WRITING)
# [[BPR-2059]] How an agent writes the comments it suggests.
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/resources/review-preparation/suggested-comment.md" WRITING_SUGGESTED_COMMENT)
# RFC-BPR-0110 ([[BPR-2026]]) The local-authoring prompts: description writing and whole-change discussion.
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/resources/review-preparation/local-description.md" WRITING_LOCAL_DESCRIPTION)
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/resources/review-preparation/local-discussion.md" WRITING_LOCAL_DISCUSSION)
# RFC-BPR-0114 as amended 2026-11-12: the agent's commit message.
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/resources/review-preparation/local-commit-message.md" WRITING_LOCAL_COMMIT_MESSAGE)
# An edited resource reconfigures, so the built defaults never lag their text.
# RFC-BPR-0116: the returning questions' prompts.
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/resources/review-preparation/review-latest-upload.md" WRITING_REVIEW_LATEST_UPLOAD)
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/resources/review-preparation/review-proposed-fix.md" WRITING_REVIEW_PROPOSED_FIX)
# RFC-BPR-0117: Explain this file's prompt.
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/resources/review-preparation/review-explain-file.md" WRITING_REVIEW_EXPLAIN_FILE)
# RFC-BPR-0118: Suggest the change's prompt.
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/resources/review-preparation/review-suggest-change.md" WRITING_REVIEW_SUGGEST_CHANGE)
# RFC-BPR-0120: a local draft's check prompt.
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/resources/review-preparation/local-run-check.md" WRITING_LOCAL_RUN_CHECK)
# [[BPR-2264]]: the Writing style Feature's shipped text.
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/resources/review-preparation/writing-style.md" WRITING_STYLE)
# [[BPR-2270]]: the Comment labels Feature's shipped text.
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/resources/review-preparation/comment-labels.md" WRITING_COMMENT_LABELS)
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/resources/review-preparation/review-update-from-target.md" WRITING_REVIEW_UPDATE_FROM_TARGET)
# RFC-BPR-0128: the report shape the Agent tab's requests carry.
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/resources/review-preparation/report-templates.md" WRITING_REPORT_TEMPLATES)
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/resources/review-preparation/findings-report.md" WRITING_FINDINGS_REPORT)
# RFC-BPR-0096, owner continue-at-latest amendment: Ask the agent to reconcile.
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/resources/review-preparation/reconcile-move.md" WRITING_RECONCILE_MOVE)
# RFC-BPR-0119: Why a check failed.
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/resources/review-preparation/review-check-failure.md" WRITING_REVIEW_CHECK_FAILURE)
# RFC-BPR-0115 ([[BPR-2069]]): Review my change's Self-review prompt.
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/resources/review-preparation/local-self-review.md" WRITING_LOCAL_SELF_REVIEW)
# RFC-BPR-0123 ([[BPR-2108]]): Evaluate feedback.
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/resources/review-preparation/local-feedback-evaluate.md" WRITING_LOCAL_FEEDBACK_EVALUATE)
# RFC-BPR-0123 ([[BPR-2110]]): Draft replies' prompt.
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/resources/review-preparation/local-feedback-reply.md" WRITING_LOCAL_FEEDBACK_REPLY)
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/resources/review-preparation/result-local-description.md" RESULT_LOCAL_DESCRIPTION)
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/resources/review-preparation/result-local-commit-message.md" RESULT_LOCAL_COMMIT_MESSAGE)
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/resources/review-preparation/result-local-feedback-evaluate.md" RESULT_LOCAL_FEEDBACK_EVALUATE)
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/resources/review-preparation/result-local-self-review.md" RESULT_LOCAL_SELF_REVIEW)
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/resources/review-preparation/result-review-suggest-change.md" RESULT_REVIEW_SUGGEST_CHANGE)
file(READ "${CMAKE_CURRENT_SOURCE_DIR}/resources/review-preparation/result-review-proposed-fix.md" RESULT_REVIEW_PROPOSED_FIX)
foreach(resource IN ITEMS findings-report result-local-description result-local-commit-message result-local-feedback-evaluate result-local-self-review result-review-suggest-change result-review-proposed-fix application-contract application-contract-rewrite application-contract-outline tour-outline tour-stop-comment review-feedback enhance-tour-stop enhance-writing suggested-comment local-description local-discussion local-commit-message review-latest-upload review-proposed-fix review-explain-file review-suggest-change local-run-check report-templates writing-style comment-labels review-update-from-target reconcile-move review-check-failure local-self-review local-feedback-evaluate local-feedback-reply)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/resources/review-preparation/${resource}.md")
endforeach()
configure_file(resources/writing_hooks_data.hpp.in writing_hooks_data.hpp @ONLY)
# [[BPR-1752]]. The built-in review skill, from its Agent Skills package.
file(READ "${PROJECT_SOURCE_DIR}/packaging/agent-skills/bpr-pr-review/SKILL.md" REVIEW_SKILL)
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/packaging/agent-skills/bpr-pr-review/SKILL.md")
configure_file(resources/review_skill_data.hpp.in review_skill_data.hpp @ONLY)
add_library(
    better_pull_review_application
    STATIC
        src/insights_host.cpp
        src/source_search_host.cpp
        src/markdown_image_service.cpp
        src/markdown_image_window.cpp
        src/identity_avatar_window.cpp
        src/source_match_execution.cpp
        src/source_pr_search_execution.cpp
        src/remembered_connection_host.cpp
        src/writing_hooks.cpp
        src/tour_agent_drafting.cpp
        src/tour_agent_context.cpp
        src/tour_agent_conversation.cpp
        src/tour_writing_style.cpp
        src/skill_guidance.cpp
        src/skill_catalog.cpp
        src/review_tour_import.cpp
        src/review_tour_host.cpp
        src/review_cycle_git_metadata.cpp
        src/local_draft_discovery.cpp
        src/local_draft_publishing.cpp
        src/local_changes_host.cpp
        # [[BPR-2673]]. Reveal a worktree file in the file manager.
        src/file_reveal.cpp
        src/local_draft_change_host.cpp
        src/author_worktree.cpp
        src/description_draft_host.cpp
        src/follow_up_host.cpp
        src/local_draft_workbench.cpp
        src/local_presentation.cpp
        src/review_tour_source.cpp
        src/window_review_restoration_host.cpp
        src/document_tab_host.cpp
        src/appearance_application_host.cpp
        src/appearance_preferences_application_host.cpp
        src/syntax_classification_application_host.cpp
        src/markdown_blob_snippet_host.cpp
        src/markdown_code_syntax.cpp
		src/designated_review_authority_bootstrap.cpp
        src/review_ledger_application_host.cpp
        src/observing_review_ledger_store.cpp
        src/shared_draft_application_host.cpp
		src/review_mutation_contract.cpp
        src/review_submission_application_host.cpp
        src/review_submission_contract.cpp
        src/staged_tour_update.cpp
        src/staged_review_publication.cpp
        src/tour_publication_refusal.cpp
        src/review_submission_recovery_contract.cpp
        src/review_mutation_coordinator.cpp
		src/review_mutation_application_host.cpp
        src/defect_correlation.cpp
        src/review_synchronization.cpp
        src/review_queue_refresh.cpp
        src/release_update_application_host.cpp
        src/release_update_service.cpp
        src/release_maintenance_application_host.cpp
        src/release_diagnostic_snapshot.cpp
        src/operation_diagnostics.cpp
        src/review_mutation_diagnostics.cpp
        src/host_operation_diagnostics.cpp
        src/diagnostic_settings.cpp
        src/view_filter_memory_host.cpp
        src/discuss_preferences_host.cpp
        src/pull_request_activity_host.cpp
        src/babysitting_host.cpp
        src/release_profile_cleanup.cpp
        src/personal_discovery_host.cpp
        src/review_queue_facts.cpp
        src/review_queue_enrollment.cpp
        src/setup_destination.cpp
        src/account_setup_host.cpp
        src/profile_registry.cpp
        src/profile_storage_authority.cpp
        src/profile_startup_admission.cpp
        src/profile_management_host.cpp
        src/agent_finding_delivery.cpp
        src/agent_launch.cpp
        src/agent_run_diagnosis.cpp
        src/private_review_application_host.cpp
    src/review_composition_application_host.cpp
    src/private_publication_application_host.cpp
        src/agent_workspace.cpp
        src/agent_workspace_expiry.cpp
        src/agent_session_management.cpp
        src/notification_delivery.cpp
        src/review_queue_notification.cpp
        src/workbench_snapshot_observation.cpp
        src/commit_filter_model.cpp
        src/diff_application_host.cpp
        src/diff_line_matcher.cpp
        src/device_authorization_application_host.cpp
        src/device_binding_store.cpp
        src/device_authorization_schedule.cpp
        src/github_capability_cache.cpp
        src/review_publication_capability_cache.cpp
        src/review_publication_recovery_contract.cpp
        src/off_hunk_fact.cpp
        src/off_hunk_server_fact_host.cpp
        src/epoch_application_host.cpp
        src/epoch_host_blob_authority.cpp
        src/epoch_host_catalog_and_history.cpp
        src/epoch_host_dispatch_and_imports.cpp
        src/epoch_host_implementation.cpp
        src/epoch_host_materialization.cpp
        src/epoch_host_requests_and_recovery.cpp
        src/epoch_host_review_reads.cpp
        src/epoch_host_source_search_and_diffs.cpp
        src/epoch_host_support.cpp
        src/profile_epoch_actor_registry.cpp
        src/epoch_runtime_ports.cpp
        src/github_application_host.cpp
        src/github_host_credential_refresh_and_store.cpp
        src/github_host_dispatch_and_enrollment.cpp
        src/github_host_failure_and_shutdown.cpp
        src/github_host_profile_sessions.cpp
        src/github_host_public_preview_and_projection.cpp
        src/github_host_retained_refresh_and_delete.cpp
        src/github_host_support.cpp
        src/github_host_viewer_and_capabilities.cpp
        src/github_window_read_host.cpp
        src/pull_request_freshness.cpp
        src/reference_page.cpp
        src/home_open_host.cpp
        src/github_read_admission.cpp
        src/github_credential_vault.cpp
        src/credential_vault_diagnostics.cpp
        src/github_projection_mapping.cpp
        src/review_comment_placement.cpp
        src/review_preflight_observation.cpp
        src/reply_thread_observation.cpp
        src/body_digest_port.cpp
        src/feedback_sources.cpp
        src/feedback_counters.cpp
        src/overview_feedback.cpp
        src/pull_request_overview.cpp
        src/git_protocol_v2.cpp
        src/git_smart_transport_port.cpp
        src/host.cpp
        src/manual_executor.cpp
        src/workbench_application_host.cpp
        src/workbench_preferences_host.cpp
        src/launch_options.cpp
)
add_library(BetterPullReview::Application ALIAS better_pull_review_application)
# [[BPR-1179]]. The hosts that run an agent and supervise the MCP context
# helper are agent integrations. An agent-free graph does not compile them, so
# nothing it links can reach them; the types they share with stored reviews
# (agent launch records, workspaces, finding deliveries) stay above.
if(BPR_BUILD_AGENT_INTEGRATIONS)
    # agent_launch.cpp keeps the records a stored review reads (writing
    # prompts and results, private findings, run outcome names) in every graph;
    # the agent launch, its wire framing and the provider protocol decoders
    # compile only here.
    target_compile_definitions(better_pull_review_application PRIVATE BPR_AGENT_INTEGRATIONS=1)
    target_sources(
        better_pull_review_application
        PRIVATE
            src/agent_chat_session_host.cpp
            src/agent_comment_workshop_host.cpp
            src/claude_process_wrapper.cpp
            src/agent_program_resolution.cpp
            src/agent_setup_host.cpp
            src/clone_link_host.cpp
            src/review_brief.cpp
            src/review_skill_host.cpp
            src/agent_configuration_exchange.cpp
            src/agent_conversation_host.cpp
            src/agent_finding_card_host.cpp
            src/finding_edit_host.cpp
            src/prompt_turn_name_host.cpp
            src/prompt_macro_host.cpp
            src/agent_queue_host.cpp
            src/agent_session_runner.cpp
            src/review_agent_runtime.cpp
            src/agent_runtime_steer.cpp
            src/agent_finding_host.cpp
            src/agent_invocation_host.cpp
            src/agent_scratch_folder.cpp
            src/antigravity_settings_folder.cpp
            src/local_check_copies.cpp
            src/agent_realignment.cpp
            src/mcp_context_helper_supervisor.cpp
    )
endif()

target_link_libraries(
    better_pull_review_application
    PUBLIC
        BetterPullReview::Core
)
target_include_directories(
    better_pull_review_application
    PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
)
target_compile_features(better_pull_review_application PUBLIC cxx_std_23)
if(APPLE AND CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    target_compile_definitions(
        better_pull_review_application
        PUBLIC
            _LIBCPP_ENABLE_EXPERIMENTAL
    )
endif()
if(WIN32)
    target_link_libraries(
        better_pull_review_application
        PRIVATE
            Bcrypt
    )
endif()

if(BUILD_TESTING)
    target_compile_definitions(
        better_pull_review_application
        PRIVATE
            BPR_APPLICATION_TESTING=1
    )
endif()

bpr_enable_hardening(better_pull_review_application)
bpr_enable_warnings(better_pull_review_application)
if(MSVC)
    # [[BPR-1814]]. The epoch host exceeds the COFF object's section limit in
    # the standard windows-dev Debug graph (C1128).
    target_compile_options(better_pull_review_application PRIVATE /bigobj)
endif()

target_include_directories(better_pull_review_application PRIVATE "${CMAKE_CURRENT_BINARY_DIR}")
