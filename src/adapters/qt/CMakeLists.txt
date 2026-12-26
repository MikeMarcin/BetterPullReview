add_library(
    better_pull_review_adapter_qt
    STATIC
        src/insights_window.cpp
        src/event_loop_metrics.cpp
        src/insights_chart.cpp
        src/insights_calendar.cpp
        src/review_tour_editor.cpp
        src/tour_agent_panel.cpp
        src/tour_side_chat.cpp
        src/local_check_card.cpp
        src/local_change_card.cpp
        src/local_finding_cards.cpp
        src/waiting_panel.cpp
        src/scoped_prose_editor.cpp
        src/suggestion_editor.cpp
        src/suggestion_composer.cpp
        src/local_draft_publish_words.cpp
        src/local_draft_workflow_area.cpp
        src/author_worktree_dialog.cpp
        src/local_tour_publish_question.cpp
        src/wrapping_row.cpp
        src/name_controls_row.cpp
        src/popup_palette.cpp
        src/line_bounded_label.cpp
        src/report_tally_view.cpp
        src/application_menu_wording.cpp
        src/workbench_window_author_mode.cpp
        src/workbench_window_author_source.cpp
        src/workbench_window_tour_line_pick.cpp
        src/tour_line_pick_band.cpp
        src/workbench_window_address_feedback.cpp
        src/workbench_window_feedback_response.cpp
        src/feedback_parts.cpp
        src/report_page_find.cpp
        src/editor_find.cpp
        src/workbench_window_replies.cpp
        src/replies_sheet.cpp
        src/author_description_editor.cpp
        src/local_draft_parts.cpp
        src/anchored_tooltip.cpp
        src/external_link_confirmation.cpp
        src/feedback_label_marks.cpp
        src/feedback_label_controls.cpp
        src/feedback_label_settings.cpp
        src/keyboard_focus_ring.cpp
        src/button_surface.cpp
        src/quiet_tool_button.cpp
        src/selected_row_ink.cpp
        src/quiet_push_button.cpp
        src/disclosure_button.cpp
        src/drawer_parts.cpp
        src/enhance_control.cpp
        src/suggest_change_control.cpp
        src/overview_status_drawer.cpp
        src/overview_tour_summary.cpp
        src/tour_publication_surfaces.cpp
        src/commit_filter_view.cpp
        src/generated_files_view.cpp
        src/compose_review_sheet.cpp
        src/thread_pick_gestures.cpp
        src/discuss_layout_switch.cpp
        src/expansion_buttons.cpp
        src/keyboard_shortcuts.cpp
        src/keyboard_shortcuts_window.cpp
        src/about_window.cpp
        src/flow_prompt_editor.cpp
        src/skill_completer.cpp
        src/claude_wrapper_panel.cpp
        src/release_maintenance_panel.cpp
        src/profile_data_reset_views.cpp
        src/release_update_panel.cpp
        src/release_update_recovery_dialog.cpp
        src/update_lifetime_refusal_dialog.cpp
        src/agent_launch_panel.cpp
        src/appearance_profile.cpp
        src/bundled_code_font.cpp
        src/appearance_settings_panel.cpp
        src/settings_card.cpp
        src/magnifier_icon.cpp
        src/github_cli_consent.cpp
        src/github_session_panel.cpp
        src/system_tray_notification_sink.cpp
        src/pull_request_activity_notifications.cpp
        src/babysat_count.cpp
        src/review_queue_model.cpp
        src/review_landing_model.cpp
        src/home_row_delegate.cpp
        src/identity_avatar.cpp
        src/home_panel.cpp
        src/home_filter_field.cpp
        src/home_list.cpp
        src/home_status_line.cpp
        src/pending_veil.cpp
        src/refresh_note.cpp
        src/home_refusal.cpp
        src/defect_card_view.cpp
        src/agent_tab_view.cpp
        src/agent_session_menu.cpp
        src/chat_history_menu.cpp
        src/chat_header_view.cpp
        src/chat_transcript_view.cpp
        src/chat_composer.cpp
        src/chat_notice_view.cpp
        src/unattachable_notice_view.cpp
        src/menu_row.cpp
        src/agent_pending_list.cpp
        src/agent_steered_words.cpp
        src/agent_reference_links.cpp
        src/agent_suggestion_list.cpp
        src/agent_run_status.cpp
        src/elapsed_words_label.cpp
        src/explain_file_card.cpp
        src/ask_menu.cpp
        src/agent_report_view.cpp
        src/report_page.cpp
        src/reading_width_dialog.cpp
        src/item_side_chat.cpp
        src/change_session_chat.cpp
        src/report_chats_drawer.cpp
        src/side_chat_parts.cpp
        src/composer_code_layout.cpp
        src/composer_parts.cpp
        src/fenced_code_highlighter.cpp
        src/prompt_words.cpp
        src/prompts_page.cpp
        src/agent_run_settings_picker.cpp
        src/agent_footer.cpp
        src/agent_feature.cpp
        src/agent_setup_view.cpp
        src/account_setup_view.cpp
        src/agent_setup_settings.cpp
        src/agent_entry_dialog.cpp
        src/launch_remedy_words.cpp
        src/agent_configuration_dialogs.cpp
        src/profile_settings_parts.cpp
        src/folder_list_editor.cpp
        src/list_row_handles.cpp
        src/argument_list_editor.cpp
        src/desktop_menu_bar.cpp
        src/device_authorization_panel.cpp
        src/dif_runtime.cpp
        src/motion_observer.cpp
        src/review_draft_editor.cpp
        src/suggestion_mark.cpp
        src/workshop_candidate_line.cpp
        src/review_submission_editor.cpp
        src/destructive_question.cpp
        src/settings_window.cpp
            src/diagnostic_settings_panel.cpp
        src/profiles_settings_panel.cpp
        src/workbench_strip.cpp
        src/view_picker.cpp
        src/local_changes_panel.cpp
        src/author_source_notice_view.cpp
        src/document_tab_strip.cpp
        src/native_window_chrome.cpp
        src/resize_handle_cursor.cpp
        src/window_file_drop.cpp
        src/epoch_line.cpp
        src/workbench_landing.cpp
        src/markdown_body_view.cpp
        src/markdown_image_decoder.cpp
        src/markdown_images.cpp
        src/markdown_github.cpp
        src/markdown_code.cpp
        src/markdown_code_block.cpp
        src/markdown_github_html.cpp
        src/markdown_github_math.cpp
        src/pull_request_overview_page.cpp
        src/pull_request_overview_chips_and_details.cpp
        src/pull_request_overview_delegate_and_rows.cpp
        src/pull_request_overview_file_model.cpp
        src/pull_request_overview_files_interaction.cpp
        src/pull_request_overview_people_and_status.cpp
        src/pull_request_overview_presentation.cpp
        src/pull_request_overview_support.cpp
        src/reviewer_picker.cpp
        src/draft_state_chip.cpp
        src/conversation_cards_view.cpp
        src/conversation_finder.cpp
        src/comment_state_toggle.cpp
        src/conversation_glyphs.cpp
        src/discuss_tree_paint.cpp
        src/discuss_header.cpp
        src/discuss_filters_menu.cpp
        src/discuss_quick_filters_editor.cpp
        src/painted_glyph_icon.cpp
        src/progress_mark.cpp
        src/conversation_open_card.cpp
        src/conversation_preview.cpp
        src/conversation_reactions.cpp
        src/repositories_drawer.cpp
        src/files_tree.cpp
        src/steady_columns.cpp
        src/resident_filter.cpp
        src/theme_preview_strip.cpp
        src/code_sample_painter.cpp
        src/type_preview.cpp
        src/appearance_role_display.cpp
        src/colour_role_list.cpp
        src/info_glyph.cpp
        src/server_card.cpp
        src/comparison_scroll_controller.cpp
        src/nested_scroll_latch.cpp
        src/stick_to_bottom.cpp
        src/transcript_edge.cpp
        src/diff_link_map.cpp
		src/diff_workbench.cpp
		src/diff_workbench_find_and_editing.cpp
		src/diff_workbench_marks_and_navigation.cpp
		src/diff_workbench_presentation.cpp
		src/diff_workbench_support.cpp
		src/zoom_pill.cpp
		src/text_zoom.cpp
        src/source_find_bar.cpp
        src/source_search_panel.cpp
        src/line_details_pane.cpp
        src/finding_queue_view.cpp
        src/event_loop_executor.cpp
        src/event_loop_device_timer.cpp
        src/epoch_comparison_control.cpp
    src/menu_tool_button.cpp
        src/epoch_history_model.cpp
        src/foundation_window.cpp
        src/github_conversation_model.cpp
    src/github_conversation_panel.cpp
    src/github_pull_request_panel.cpp
        src/measured_alignment_axis.cpp
        src/sensitive_text_input.cpp
        src/private_review_panel.cpp
        src/private_composition_editor.cpp
        src/side_chat_panel.cpp
        src/usage_ring.cpp
        src/workbench_drawer.cpp
        src/workbench_window.cpp
        src/workbench_window_central_surface.cpp
        src/workbench_window_comments_and_threads.cpp
        src/workbench_window_construction.cpp
        src/workbench_window_defects_and_home_rows.cpp
        src/workbench_window_discuss_layout.cpp
        src/workbench_window_drafts_and_behaviour.cpp
        src/workbench_window_draft_roster.cpp
        src/workbench_window_github_presentation.cpp
        src/workbench_window_header_and_queue_settings.cpp
        src/workbench_window_babysitting.cpp
        src/home_babysitting_section.cpp
        src/workbench_window_home_landing.cpp
        src/workbench_window_local_draft.cpp
        src/workbench_window_chat_expansion.cpp
        src/workbench_window_drawer_tabs.cpp
        src/workbench_window_line_navigation.cpp
        src/workbench_window_home_views.cpp
        src/workbench_window_queue_controls_and_menus.cpp
        src/workbench_window_replies_and_review_composition.cpp
        src/workbench_window_agent_suggestion.cpp
        src/workbench_window_repositories_and_files.cpp
        src/workbench_window_settings_and_layout.cpp
        src/workbench_window_support.cpp
)
add_library(BetterPullReview::AdapterQt ALIAS better_pull_review_adapter_qt)

target_link_libraries(
    better_pull_review_adapter_qt
    PUBLIC
        BetterPullReview::Application
        Qt6::Core
        Qt6::Gui
        Qt6::Widgets
    PRIVATE
        # RFC-BPR-0084 Q1. Only the image decoder renders SVG.
        Qt6::Svg
)
target_include_directories(
    better_pull_review_adapter_qt
    PUBLIC
        "${CMAKE_CURRENT_SOURCE_DIR}/include"
)
target_compile_features(better_pull_review_adapter_qt PUBLIC cxx_std_23)

bpr_enable_hardening(better_pull_review_adapter_qt)
bpr_enable_warnings(better_pull_review_adapter_qt)
bpr_attach_debug_types(better_pull_review_adapter_qt src/debug_types.cpp)

# [[BPR-0653]]. The Windows title row's caption buttons: a Windows-only
# presenter; the host that answers the platform's hit test is in src/app.
if(WIN32)
    target_sources(better_pull_review_adapter_qt PRIVATE src/windows_caption_buttons.cpp)
endif()
if(APPLE)
    enable_language(OBJCXX)
    target_sources(better_pull_review_adapter_qt PRIVATE src/motion_observer_mac.mm src/release_update_menu_mac.mm src/insights_menu_mac.mm src/resize_handle_cursor_mac.mm src/program_chooser_mac.mm src/menu_bar_status_item.cpp)
    set_source_files_properties(src/motion_observer_mac.mm src/release_update_menu_mac.mm src/insights_menu_mac.mm src/resize_handle_cursor_mac.mm src/program_chooser_mac.mm PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
    find_library(BPR_DIF_APPKIT_FRAMEWORK AppKit REQUIRED)
    target_link_libraries(better_pull_review_adapter_qt PRIVATE "${BPR_DIF_APPKIT_FRAMEWORK}")
    # native_window_chrome.cpp reaches the NSWindow through the Objective-C
    # runtime from C++; the runtime is not linked by the Qt targets.
    target_link_libraries(better_pull_review_adapter_qt PRIVATE objc)
endif()

# Accepted committed production products only; no asset generation in ordinary builds.
# Stored uncompressed, which the runtime requires. [[BPR-0974]]: a tests-disabled
# Windows image carries them in its resource bundle instead (cmake/BprQtResources.cmake).
if(BPR_EXTERNAL_QT_RESOURCES)
    target_compile_definitions(better_pull_review_adapter_qt PRIVATE BPR_EXTERNAL_QT_RESOURCES=1)
endif()
bpr_add_qt_resources(better_pull_review_adapter_qt bpr_dif
    PREFIX "/bpr/dif"
    BASE "assets/dif/generated"
    NO_COMPRESS
    FILES
        assets/dif/generated/dif-rest.png
        assets/dif/generated/dif-calm-idle.png
        assets/dif/generated/dif-greet.png
        assets/dif/generated/dif-blink.png
        assets/dif/generated/dif-compare-glance.png
        assets/dif/generated/dif-consider.png
        assets/dif/generated/dif-comment-ready.png
        assets/dif/generated/dif-attention.png
        assets/dif/generated/dif-acknowledge.png
        assets/dif/generated/dif-blocked.png
)
# [[BPR-1270]]. The bundled default code font: four verified faces from the
# pinned provider (cmake/BprCodeFontProvider.cmake). Always compressed: 845 KB
# of faces embed as 413 KB. A tests-disabled Windows image carries them in its
# bundle.
get_target_property(bpr_code_font_directory BetterPullReview::CodeFont BPR_CODE_FONT_DIRECTORY)
get_target_property(bpr_code_font_files BetterPullReview::CodeFont BPR_CODE_FONT_FILES)
list(TRANSFORM bpr_code_font_files PREPEND "${bpr_code_font_directory}/")
bpr_add_qt_resources(better_pull_review_adapter_qt bpr_code_font
    PREFIX "/bpr/fonts"
    BASE "${bpr_code_font_directory}"
    ALWAYS_COMPRESS
    FILES ${bpr_code_font_files}
)
# [[BPR-1720]]. Help › About's Game Core Tech logo: the owner's own
# mark, copied from their AllTheThings project and downscaled once to 640
# pixels square (assets/about/README.md). First-party, under this project's
# licence; no third-party notice.
bpr_add_qt_resources(better_pull_review_adapter_qt bpr_about
    PREFIX "/bpr/about"
    BASE "assets/about"
    NO_COMPRESS
    FILES
        assets/about/game-core-tech-logo.png
)
# [[BPR-1250]]. The menu bar status item's template image, macOS only. A
# derivative of the accepted neutral master made offline by
# scripts/dif_status_item_template.py; not a Dif clip and not in its catalog.
if(APPLE)
    bpr_add_qt_resources(better_pull_review_adapter_qt bpr_status_item
        PREFIX "/bpr/status-item"
        BASE "assets/status-item"
        FILES
            assets/status-item/dif-template.png
            assets/status-item/dif-template@2x.png
    )
endif()
