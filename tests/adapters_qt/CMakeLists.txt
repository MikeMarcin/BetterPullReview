bpr_add_executable(test_source_find_event_turns source_find_event_turns_tests.cpp)
target_link_libraries(test_source_find_event_turns PRIVATE Qt6::Widgets)
target_compile_features(test_source_find_event_turns PRIVATE cxx_std_23)
bpr_enable_hardening(test_source_find_event_turns)
bpr_enable_warnings(test_source_find_event_turns)
bpr_add_network_isolated_test(NAME qt_source_find_event_turns COMMAND test_source_find_event_turns)
set_tests_properties(qt_source_find_event_turns PROPERTIES
    ENVIRONMENT "QT_QPA_PLATFORM=offscreen" TIMEOUT 60
    PASS_REGULAR_EXPRESSION "SOURCE_FIND_EVENT_TURNS_OK")

bpr_add_executable(
    test_better_pull_review_qt_tests
    foundation_window_tests.cpp
)

target_link_libraries(
    test_better_pull_review_qt_tests
    PRIVATE
        BetterPullReview::AdapterQt
)
bpr_enable_hardening(test_better_pull_review_qt_tests)
bpr_enable_warnings(test_better_pull_review_qt_tests)

bpr_add_network_isolated_test(NAME qt_foundation_window COMMAND test_better_pull_review_qt_tests)
set_tests_properties(
    qt_foundation_window
    PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_SCALE_FACTOR=1.25"
)

bpr_add_executable(
    test_better_pull_review_qt_system_tray_notification_sink_tests
    system_tray_notification_sink_tests.cpp
)
target_link_libraries(
    test_better_pull_review_qt_system_tray_notification_sink_tests
    PRIVATE
        BetterPullReview::AdapterQt
)
bpr_enable_hardening(
    test_better_pull_review_qt_system_tray_notification_sink_tests
)
bpr_enable_warnings(
    test_better_pull_review_qt_system_tray_notification_sink_tests
)
bpr_add_network_isolated_test(
    NAME qt_system_tray_notification_sink
    COMMAND test_better_pull_review_qt_system_tray_notification_sink_tests
)
set_tests_properties(
    qt_system_tray_notification_sink
    PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
        PASS_REGULAR_EXPRESSION "system-tray-notification-sink-tests:pass"
)

# [[BPR-1250]]. The menu bar status item's template image and the item itself,
# macOS only: offscreen has no tray and gets no item; cocoa shows it.
if(APPLE)
    enable_language(OBJCXX)
    bpr_add_executable(test_insights_native_menu insights_native_menu_tests.mm)
    target_link_libraries(test_insights_native_menu PRIVATE BetterPullReview::AdapterQt)
    set_source_files_properties(insights_native_menu_tests.mm PROPERTIES COMPILE_OPTIONS "-fobjc-arc")
    bpr_enable_hardening(test_insights_native_menu)
    bpr_enable_warnings(test_insights_native_menu)
    bpr_add_network_isolated_test(NAME qt_insights_native_menu COMMAND test_insights_native_menu)
    set_tests_properties(qt_insights_native_menu PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=cocoa;QT_MAC_DISABLE_FOREGROUND_APPLICATION_TRANSFORM=1"
        PASS_REGULAR_EXPRESSION "insights-native-menu-tests:pass"
        TIMEOUT 30)
    bpr_add_executable(
        test_better_pull_review_qt_menu_bar_status_item_tests
        menu_bar_status_item_tests.cpp
    )
    target_link_libraries(
        test_better_pull_review_qt_menu_bar_status_item_tests
        PRIVATE
            BetterPullReview::AdapterQt
    )
    bpr_enable_hardening(test_better_pull_review_qt_menu_bar_status_item_tests)
    bpr_enable_warnings(test_better_pull_review_qt_menu_bar_status_item_tests)
    bpr_add_network_isolated_test(
        NAME qt_menu_bar_status_item
        COMMAND test_better_pull_review_qt_menu_bar_status_item_tests
    )
    set_tests_properties(
        qt_menu_bar_status_item
        PROPERTIES
            ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
            PASS_REGULAR_EXPRESSION "no tray on offscreen.*menu-bar-status-item-tests:pass"
    )
    bpr_add_network_isolated_test(
        NAME qt_menu_bar_status_item_cocoa
        COMMAND test_better_pull_review_qt_menu_bar_status_item_tests
    )
    set_tests_properties(
        qt_menu_bar_status_item_cocoa
        PROPERTIES
            ENVIRONMENT "QT_QPA_PLATFORM=cocoa"
            PASS_REGULAR_EXPRESSION "shown on cocoa.*menu-bar-status-item-tests:pass"
    )
endif()

bpr_add_executable(
    test_better_pull_review_qt_github_tests
    composed_github_tests.cpp
)

target_link_libraries(
    test_better_pull_review_qt_github_tests
    PRIVATE
        BetterPullReview::AdapterQt
)
bpr_enable_hardening(test_better_pull_review_qt_github_tests)
bpr_enable_warnings(test_better_pull_review_qt_github_tests)

set(bpr_qt_github_common_environment "QT_QPA_PLATFORM=offscreen")
if(UNIX AND NOT APPLE)
    # Qt's basic style avoids a Fusion cached-painter fault in fractional-scale
    # offscreen rendering. Native-style UX validation remains a separate gate.
    list(APPEND bpr_qt_github_common_environment "QT_STYLE_OVERRIDE=Windows")
endif()

bpr_add_executable(test_release_maintenance_panel release_maintenance_panel_tests.cpp)
target_link_libraries(test_release_maintenance_panel PRIVATE BetterPullReview::AdapterQt)
bpr_enable_hardening(test_release_maintenance_panel)
bpr_enable_warnings(test_release_maintenance_panel)
foreach(bpr_maintenance_scale IN ITEMS 100 125 200)
    math(EXPR bpr_maintenance_whole "${bpr_maintenance_scale} / 100")
    math(EXPR bpr_maintenance_fraction "${bpr_maintenance_scale} % 100")
    bpr_add_network_isolated_test(NAME qt_release_maintenance_scale_${bpr_maintenance_scale}
        COMMAND test_release_maintenance_panel)
    set_tests_properties(qt_release_maintenance_scale_${bpr_maintenance_scale} PROPERTIES
        ENVIRONMENT "${bpr_qt_github_common_environment};QT_SCALE_FACTOR=${bpr_maintenance_whole}.${bpr_maintenance_fraction};BPR_MAINTENANCE_RENDER_PREFIX=${CMAKE_CURRENT_BINARY_DIR}/maintenance-${bpr_maintenance_scale}"
        RUN_SERIAL TRUE TIMEOUT 90 PASS_REGULAR_EXPRESSION "release-maintenance-panel:pass")
endforeach()

bpr_add_network_isolated_test(
    NAME qt_composed_github_scale_100
    COMMAND test_better_pull_review_qt_github_tests
)
set_tests_properties(
    qt_composed_github_scale_100
    PROPERTIES
        ENVIRONMENT
            "${bpr_qt_github_common_environment};QT_SCALE_FACTOR=1.0;BPR_EXPECTED_QT_SCALE=1.0;BPR_QT_MIN_RENDER_PATH=${CMAKE_CURRENT_BINARY_DIR}/composed-github-minimum-100.png;BPR_QT_MIN_LOWER_RENDER_PATH=${CMAKE_CURRENT_BINARY_DIR}/composed-github-minimum-lower-100.png;BPR_QT_RENDER_PATH=${CMAKE_CURRENT_BINARY_DIR}/composed-github-100.png"
        # [[BPR-2707]]. Windows Debug (builds 190 to 193) needs about 112 to
        # 120 s for this course, and scales 125 and 200 were cut off at 120 s.
        # Under the standing Debug timing policy a bounded Debug-only watchdog
        # lets it finish; every other configuration keeps 120 s.
        TIMEOUT "$<IF:$<CONFIG:Debug>,600,120>"
)

bpr_add_network_isolated_test(
    NAME qt_composed_loading_scale_100
    COMMAND test_better_pull_review_qt_github_tests --loading-only
)
set_tests_properties(
    qt_composed_loading_scale_100
    PROPERTIES
        ENVIRONMENT "${bpr_qt_github_common_environment};QT_SCALE_FACTOR=1.0"
        PASS_REGULAR_EXPRESSION "GitHub Qt loading and refusal tests passed"
        TIMEOUT 30
)

# [[BPR-1137]]. Home's first-launch sentence names this platform's machine:
# "this Mac" on macOS, "this computer" on Windows and Linux.
bpr_add_network_isolated_test(
    NAME qt_composed_home_sign_in
    COMMAND test_better_pull_review_qt_github_tests --home-sign-in
)
set_tests_properties(
    qt_composed_home_sign_in
    PROPERTIES
        ENVIRONMENT "${bpr_qt_github_common_environment};QT_SCALE_FACTOR=1.0"
        PASS_REGULAR_EXPRESSION "home-sign-in:pass"
        TIMEOUT 30
)

# [[BPR-1200]]. A refused first read stays on Home and says why in a card,
# rendered at each of the three scales the card names.
foreach(bpr_refusal_scale IN ITEMS 100 125 200)
    math(EXPR bpr_refusal_whole "${bpr_refusal_scale} / 100")
    math(EXPR bpr_refusal_fraction "${bpr_refusal_scale} % 100")
    if(bpr_refusal_fraction LESS 10)
        set(bpr_refusal_fraction "0${bpr_refusal_fraction}")
    endif()
    bpr_add_network_isolated_test(
        NAME qt_composed_home_refusal_scale_${bpr_refusal_scale}
        COMMAND test_better_pull_review_qt_github_tests --home-refusal
    )
    set_tests_properties(
        qt_composed_home_refusal_scale_${bpr_refusal_scale}
        PROPERTIES
            ENVIRONMENT "${bpr_qt_github_common_environment};QT_SCALE_FACTOR=${bpr_refusal_whole}.${bpr_refusal_fraction};BPR_EXPECTED_QT_SCALE=${bpr_refusal_whole}.${bpr_refusal_fraction};BPR_QT_REFUSAL_RENDER_PREFIX=${CMAKE_CURRENT_BINARY_DIR}/composed-home-refusal-${bpr_refusal_scale}"
            PASS_REGULAR_EXPRESSION "home-refusal:pass"
            RUN_SERIAL TRUE
            TIMEOUT 60
    )
endforeach()

# [[BPR-1140]]. The GitHub CLI read consent names this platform's machine:
# "this Mac's gh executable" on macOS, "this computer's" on Windows and Linux.
bpr_add_network_isolated_test(
    NAME qt_composed_cli_read_consent
    COMMAND test_better_pull_review_qt_github_tests --cli-read-consent
)
set_tests_properties(
    qt_composed_cli_read_consent
    PROPERTIES
        ENVIRONMENT "${bpr_qt_github_common_environment};QT_SCALE_FACTOR=1.0;BPR_QT_RENDER_PATH=${CMAKE_CURRENT_BINARY_DIR}/strict-cli-consent.png"
        PASS_REGULAR_EXPRESSION "cli-read-consent:pass"
        TIMEOUT 30
)

# [[BPR-1290]]. The inline drawer on a long file through the composed window:
# notes at their lines, a thread opened in place, the gutter's markers and the
# scroll bar's ticks, chips, keys, filters and the drawer's range, rendered at
# each of the three scales.
foreach(bpr_inline_scale IN ITEMS 100 125 200)
    math(EXPR bpr_inline_whole "${bpr_inline_scale} / 100")
    math(EXPR bpr_inline_fraction "${bpr_inline_scale} % 100")
    if(bpr_inline_fraction LESS 10)
        set(bpr_inline_fraction "0${bpr_inline_fraction}")
    endif()
    bpr_add_network_isolated_test(
        NAME qt_composed_inline_drawer_scale_${bpr_inline_scale}
        COMMAND test_better_pull_review_qt_github_tests --inline-drawer
    )
    set_tests_properties(
        qt_composed_inline_drawer_scale_${bpr_inline_scale}
        PROPERTIES
            ENVIRONMENT "${bpr_qt_github_common_environment};QT_SCALE_FACTOR=${bpr_inline_whole}.${bpr_inline_fraction};BPR_EXPECTED_QT_SCALE=${bpr_inline_whole}.${bpr_inline_fraction};BPR_QT_RENDER_PATH=${CMAKE_CURRENT_BINARY_DIR}/composed-inline-drawer-${bpr_inline_scale}.png"
            PASS_REGULAR_EXPRESSION "inline-drawer:pass"
            RUN_SERIAL TRUE
            TIMEOUT 60
    )
endforeach()

# [[BPR-1542]]. A thread far taller than the Comments drawer, opened from
# Threads, reads to its last post by wheel, Threads' pick and Tab, at the
# drawer's narrowest and widest, at two code zooms and after it grows, at each
# of the three scales.
foreach(bpr_long_thread_scale IN ITEMS 100 125 200)
    math(EXPR bpr_long_thread_whole "${bpr_long_thread_scale} / 100")
    math(EXPR bpr_long_thread_fraction "${bpr_long_thread_scale} % 100")
    if(bpr_long_thread_fraction LESS 10)
        set(bpr_long_thread_fraction "0${bpr_long_thread_fraction}")
    endif()
    bpr_add_network_isolated_test(
        NAME qt_composed_long_thread_scale_${bpr_long_thread_scale}
        COMMAND test_better_pull_review_qt_github_tests --long-thread
    )
    set_tests_properties(
        qt_composed_long_thread_scale_${bpr_long_thread_scale}
        PROPERTIES
            ENVIRONMENT "${bpr_qt_github_common_environment};QT_SCALE_FACTOR=${bpr_long_thread_whole}.${bpr_long_thread_fraction};BPR_EXPECTED_QT_SCALE=${bpr_long_thread_whole}.${bpr_long_thread_fraction};BPR_QT_RENDER_PATH=${CMAKE_CURRENT_BINARY_DIR}/composed-long-thread-${bpr_long_thread_scale}.png"
            PASS_REGULAR_EXPRESSION "long-thread:pass"
            RUN_SERIAL TRUE
            TIMEOUT 120
    )
endforeach()

# [[BPR-0981]]. RFC-BPR-0025 AC-02 through the composed window, alone.
bpr_add_network_isolated_test(
    NAME qt_composed_resident_drawer_filters
    COMMAND test_better_pull_review_qt_github_tests --resident-drawer-filters
)
set_tests_properties(
    qt_composed_resident_drawer_filters
    PROPERTIES
        ENVIRONMENT "${bpr_qt_github_common_environment};QT_SCALE_FACTOR=1.0;BPR_EXPECTED_QT_SCALE=1.0;BPR_QT_FILTER_RENDER_PATH=${CMAKE_CURRENT_BINARY_DIR}/composed-resident-drawer-filters-100.png"
        PASS_REGULAR_EXPRESSION "resident-drawer-filters:pass"
        TIMEOUT 30
)

bpr_add_network_isolated_test(
    NAME qt_composed_github_scale_125
    COMMAND test_better_pull_review_qt_github_tests
)
set_tests_properties(
    qt_composed_github_scale_125
    PROPERTIES
        ENVIRONMENT
            "${bpr_qt_github_common_environment};QT_SCALE_FACTOR=1.25;BPR_EXPECTED_QT_SCALE=1.25;BPR_QT_MIN_RENDER_PATH=${CMAKE_CURRENT_BINARY_DIR}/composed-github-minimum-125.png;BPR_QT_MIN_LOWER_RENDER_PATH=${CMAKE_CURRENT_BINARY_DIR}/composed-github-minimum-lower-125.png;BPR_QT_RENDER_PATH=${CMAKE_CURRENT_BINARY_DIR}/composed-github-125.png"
        # [[BPR-2707]]. A Debug-only watchdog, as for scale 100 above.
        TIMEOUT "$<IF:$<CONFIG:Debug>,600,120>"
)

bpr_add_network_isolated_test(
    NAME qt_composed_github_scale_200
    COMMAND test_better_pull_review_qt_github_tests
)
set_tests_properties(
    qt_composed_github_scale_200
    PROPERTIES
        ENVIRONMENT
            "${bpr_qt_github_common_environment};QT_SCALE_FACTOR=2.0;BPR_EXPECTED_QT_SCALE=2.0;BPR_QT_MIN_RENDER_PATH=${CMAKE_CURRENT_BINARY_DIR}/composed-github-minimum-200.png;BPR_QT_MIN_LOWER_RENDER_PATH=${CMAKE_CURRENT_BINARY_DIR}/composed-github-minimum-lower-200.png;BPR_QT_RENDER_PATH=${CMAKE_CURRENT_BINARY_DIR}/composed-github-200.png"
        # [[BPR-2707]]. A Debug-only watchdog, as for scale 100 above.
        TIMEOUT "$<IF:$<CONFIG:Debug>,600,120>"
)

bpr_add_executable(
    test_better_pull_review_qt_device_authorization_panel_tests
    device_authorization_panel_tests.cpp
)

target_link_libraries(
    test_better_pull_review_qt_device_authorization_panel_tests
    PRIVATE
        BetterPullReview::AdapterQt
)
bpr_enable_hardening(test_better_pull_review_qt_device_authorization_panel_tests)
bpr_enable_warnings(test_better_pull_review_qt_device_authorization_panel_tests)

foreach(bpr_device_authorization_scale IN ITEMS 100 125 200)
    if(bpr_device_authorization_scale STREQUAL "100")
        set(bpr_device_authorization_scale_factor "1.0")
    elseif(bpr_device_authorization_scale STREQUAL "125")
        set(bpr_device_authorization_scale_factor "1.25")
    else()
        set(bpr_device_authorization_scale_factor "2.0")
    endif()
    bpr_add_network_isolated_test(
        NAME qt_device_authorization_scale_${bpr_device_authorization_scale}
        COMMAND test_better_pull_review_qt_device_authorization_panel_tests
    )
    set_tests_properties(
        qt_device_authorization_scale_${bpr_device_authorization_scale}
        PROPERTIES
            ENVIRONMENT
                "${bpr_qt_github_common_environment};QT_SCALE_FACTOR=${bpr_device_authorization_scale_factor};BPR_EXPECTED_QT_SCALE=${bpr_device_authorization_scale_factor}"
            PASS_REGULAR_EXPRESSION "device-authorization-panel-tests:pass"
            TIMEOUT 120
    )
endforeach()

bpr_add_executable(
    test_better_pull_review_qt_anonymous_public_preview_tests
    anonymous_public_preview_tests.cpp
)

target_link_libraries(
    test_better_pull_review_qt_anonymous_public_preview_tests
    PRIVATE
        BetterPullReview::AdapterQt
)
bpr_enable_hardening(test_better_pull_review_qt_anonymous_public_preview_tests)
bpr_enable_warnings(test_better_pull_review_qt_anonymous_public_preview_tests)

foreach(bpr_public_preview_scale IN ITEMS 100 125 200)
    if(bpr_public_preview_scale STREQUAL "100")
        set(bpr_public_preview_scale_factor "1.0")
    elseif(bpr_public_preview_scale STREQUAL "125")
        set(bpr_public_preview_scale_factor "1.25")
    else()
        set(bpr_public_preview_scale_factor "2.0")
    endif()
    bpr_add_network_isolated_test(
        NAME qt_anonymous_public_preview_scale_${bpr_public_preview_scale}
        COMMAND test_better_pull_review_qt_anonymous_public_preview_tests
    )
    set_tests_properties(
        qt_anonymous_public_preview_scale_${bpr_public_preview_scale}
        PROPERTIES
            ENVIRONMENT
                "${bpr_qt_github_common_environment};QT_SCALE_FACTOR=${bpr_public_preview_scale_factor};BPR_EXPECTED_QT_SCALE=${bpr_public_preview_scale_factor}"
            PASS_REGULAR_EXPRESSION "anonymous-public-preview-tests:pass"
            TIMEOUT 120
    )
endforeach()

bpr_add_executable(
    test_better_pull_review_qt_github_conversation_panel_tests
    github_conversation_panel_tests.cpp
)

target_link_libraries(
    test_better_pull_review_qt_github_conversation_panel_tests
    PRIVATE
        BetterPullReview::AdapterQt
)
bpr_enable_hardening(
    test_better_pull_review_qt_github_conversation_panel_tests
)
bpr_enable_warnings(
    test_better_pull_review_qt_github_conversation_panel_tests
)

bpr_add_network_isolated_test(
    NAME qt_github_conversation_panel
    COMMAND test_better_pull_review_qt_github_conversation_panel_tests
)
set_tests_properties(
    qt_github_conversation_panel
    PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
        PASS_REGULAR_EXPRESSION "conversation-panel-tests:pass"
)

bpr_add_executable(
    test_better_pull_review_qt_conversation_cards_view_tests
    conversation_cards_view_tests.cpp
)
target_link_libraries(
    test_better_pull_review_qt_conversation_cards_view_tests
    PRIVATE
        glaze::glaze
        BetterPullReview::AdapterQt
)
target_compile_definitions(
    test_better_pull_review_qt_conversation_cards_view_tests
    PRIVATE
        "BPR_BRANCHING_THREAD_FIXTURE=\"${PROJECT_SOURCE_DIR}/tests/fixtures/github/conversations/branching-thread-v1/projection.json\""
)
bpr_enable_hardening(test_better_pull_review_qt_conversation_cards_view_tests)
bpr_enable_warnings(test_better_pull_review_qt_conversation_cards_view_tests)

bpr_add_network_isolated_test(
    NAME qt_conversation_cards_view
    COMMAND test_better_pull_review_qt_conversation_cards_view_tests
)
set_tests_properties(
    qt_conversation_cards_view
    PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
        PASS_REGULAR_EXPRESSION "conversation-cards-view-tests:pass"
        TIMEOUT 60
)

bpr_add_executable(
    test_better_pull_review_qt_files_tree_tests
    files_tree_tests.cpp
)
target_link_libraries(
    test_better_pull_review_qt_files_tree_tests
    PRIVATE
        BetterPullReview::AdapterQt
)
bpr_enable_hardening(test_better_pull_review_qt_files_tree_tests)
bpr_enable_warnings(test_better_pull_review_qt_files_tree_tests)

bpr_add_network_isolated_test(
    NAME qt_files_tree
    COMMAND test_better_pull_review_qt_files_tree_tests
)
set_tests_properties(
    qt_files_tree
    PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
        PASS_REGULAR_EXPRESSION "files-tree-tests:pass"
        TIMEOUT 60
)
# [[BPR-1363]]. The Files drawer's folder rows at 125% and 200%: opening and
# closing folders moves no column, and the disclosure mark is the leftmost
# thing on the row. The row above runs the same tests at 100%.
foreach(bpr_folder_rows_scale IN ITEMS 125 200)
    if(bpr_folder_rows_scale STREQUAL "125")
        set(bpr_folder_rows_factor "1.25")
    else()
        set(bpr_folder_rows_factor "2.0")
    endif()
    bpr_add_network_isolated_test(
        NAME qt_files_tree_folder_rows_${bpr_folder_rows_scale}
        COMMAND test_better_pull_review_qt_files_tree_tests --folder-rows
    )
    set_tests_properties(
        qt_files_tree_folder_rows_${bpr_folder_rows_scale}
        PROPERTIES
            ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_SCALE_FACTOR=${bpr_folder_rows_factor}"
            PASS_REGULAR_EXPRESSION "files-tree-folder-rows:pass"
            TIMEOUT 60
    )
endforeach()

bpr_add_executable(
    test_better_pull_review_qt_repositories_drawer_tests
    repositories_drawer_tests.cpp
)
target_link_libraries(
    test_better_pull_review_qt_repositories_drawer_tests
    PRIVATE
        BetterPullReview::AdapterQt
)
bpr_enable_hardening(test_better_pull_review_qt_repositories_drawer_tests)
bpr_enable_warnings(test_better_pull_review_qt_repositories_drawer_tests)

bpr_add_network_isolated_test(
    NAME qt_repositories_drawer
    COMMAND test_better_pull_review_qt_repositories_drawer_tests
)
set_tests_properties(
    qt_repositories_drawer
    PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
        PASS_REGULAR_EXPRESSION "repositories-drawer-tests:pass"
        TIMEOUT 60
)

# [[BPR-1293]]. Conversations, the pull request's finder: rows, branches,
# folding, search, the three filters, the keys and the pick, with its renders
# in light and dark at each of the three scales.
bpr_add_executable(
    test_better_pull_review_qt_conversation_finder_tests
    conversation_finder_tests.cpp
)

target_link_libraries(
    test_better_pull_review_qt_conversation_finder_tests
    PRIVATE
        glaze::glaze
        BetterPullReview::AdapterQt
)
target_compile_definitions(
    test_better_pull_review_qt_conversation_finder_tests
    PRIVATE
        "BPR_BRANCHING_THREAD_FIXTURE=\"${PROJECT_SOURCE_DIR}/tests/fixtures/github/conversations/branching-thread-v1/projection.json\""
)
bpr_enable_hardening(
    test_better_pull_review_qt_conversation_finder_tests
)
bpr_enable_warnings(
    test_better_pull_review_qt_conversation_finder_tests
)

foreach(bpr_finder_scale 100 125 200)
    if(bpr_finder_scale STREQUAL "100")
        set(bpr_finder_factor 1.0)
    elseif(bpr_finder_scale STREQUAL "125")
        set(bpr_finder_factor 1.25)
    else()
        set(bpr_finder_factor 2.0)
    endif()
    bpr_add_network_isolated_test(
        NAME "qt_conversation_finder_scale_${bpr_finder_scale}"
        COMMAND test_better_pull_review_qt_conversation_finder_tests
    )
    set_tests_properties(
        "qt_conversation_finder_scale_${bpr_finder_scale}"
        PROPERTIES
            ENVIRONMENT
                "${bpr_qt_github_common_environment};QT_SCALE_FACTOR=${bpr_finder_factor};BPR_EXPECTED_QT_SCALE=${bpr_finder_factor};BPR_QT_FINDER_RENDER_PATH=${CMAKE_CURRENT_BINARY_DIR}/conversation-finder-${bpr_finder_scale}"
            PASS_REGULAR_EXPRESSION "conversation-finder-tests:pass"
            TIMEOUT 120
    )
endforeach()

bpr_add_executable(
    test_better_pull_review_qt_github_conversation_model_property_tests
    github_conversation_model_property_tests.cpp
)

target_link_libraries(
    test_better_pull_review_qt_github_conversation_model_property_tests
    PRIVATE
        BetterPullReview::AdapterQt
)
bpr_enable_hardening(
    test_better_pull_review_qt_github_conversation_model_property_tests
)
bpr_enable_warnings(
    test_better_pull_review_qt_github_conversation_model_property_tests
)

bpr_add_network_isolated_test(
    NAME qt_github_conversation_model_property
    COMMAND test_better_pull_review_qt_github_conversation_model_property_tests
)
set_tests_properties(
    qt_github_conversation_model_property
    PROPERTIES
        PASS_REGULAR_EXPRESSION
            "github-conversation-model-property-tests:pass"
        TIMEOUT 180
)

bpr_add_executable(
    test_better_pull_review_qt_sensitive_text_input_tests
    sensitive_text_input_tests.cpp
)

target_link_libraries(
    test_better_pull_review_qt_sensitive_text_input_tests
    PRIVATE
        BetterPullReview::AdapterQt
)
bpr_enable_hardening(test_better_pull_review_qt_sensitive_text_input_tests)
bpr_enable_warnings(test_better_pull_review_qt_sensitive_text_input_tests)

bpr_add_network_isolated_test(
    NAME qt_sensitive_text_input
    COMMAND test_better_pull_review_qt_sensitive_text_input_tests
)
set_tests_properties(
    qt_sensitive_text_input
    PROPERTIES
        ENVIRONMENT "${bpr_qt_github_common_environment}"
        PASS_REGULAR_EXPRESSION "sensitive-text-input-tests:pass"
        TIMEOUT 15
)

bpr_add_executable(
    test_better_pull_review_qt_epoch_comparison_tests
    epoch_comparison_control_tests.cpp
)

target_link_libraries(
    test_better_pull_review_qt_epoch_comparison_tests
    PRIVATE
        BetterPullReview::AdapterQt
)
bpr_enable_hardening(test_better_pull_review_qt_epoch_comparison_tests)
bpr_enable_warnings(test_better_pull_review_qt_epoch_comparison_tests)

foreach(bpr_epoch_scale IN ITEMS 100 125 200)
    if(bpr_epoch_scale STREQUAL "100")
        set(bpr_epoch_scale_factor "1.0")
    elseif(bpr_epoch_scale STREQUAL "125")
        set(bpr_epoch_scale_factor "1.25")
    else()
        set(bpr_epoch_scale_factor "2.0")
    endif()
    bpr_add_network_isolated_test(
        NAME qt_epoch_comparison_scale_${bpr_epoch_scale}
        COMMAND test_better_pull_review_qt_epoch_comparison_tests
    )
    set_tests_properties(
        qt_epoch_comparison_scale_${bpr_epoch_scale}
        PROPERTIES
            ENVIRONMENT
                "${bpr_qt_github_common_environment};QT_SCALE_FACTOR=${bpr_epoch_scale_factor};BPR_QT_EPOCH_RENDER_PATH=${CMAKE_CURRENT_BINARY_DIR}/epoch-comparison-${bpr_epoch_scale}.png"
            PASS_REGULAR_EXPRESSION "epoch-comparison-control-tests:pass"
            TIMEOUT 120
    )
endforeach()

bpr_add_executable(
    test_better_pull_review_qt_pull_request_overview_page_tests
    pull_request_overview_page_tests.cpp
)

target_link_libraries(
    test_better_pull_review_qt_pull_request_overview_page_tests
    PRIVATE
        BetterPullReview::AdapterQt
)
bpr_enable_hardening(test_better_pull_review_qt_pull_request_overview_page_tests)
bpr_enable_warnings(test_better_pull_review_qt_pull_request_overview_page_tests)

bpr_add_network_isolated_test(
    NAME qt_pull_request_overview_page
    COMMAND test_better_pull_review_qt_pull_request_overview_page_tests
)
set_tests_properties(
    qt_pull_request_overview_page
    PROPERTIES
        ENVIRONMENT
            "${bpr_qt_github_common_environment};QT_SCALE_FACTOR=1.0"
        PASS_REGULAR_EXPRESSION "pull-request-overview-page-tests:pass"
        TIMEOUT 120
)
# [[BPR-2280]]. The pull request's description in Author's Workflow tab.
bpr_add_executable(test_better_pull_review_qt_author_description_editor_tests author_description_editor_tests.cpp)
target_link_libraries(test_better_pull_review_qt_author_description_editor_tests PRIVATE BetterPullReview::AdapterQt)
bpr_enable_hardening(test_better_pull_review_qt_author_description_editor_tests)
bpr_enable_warnings(test_better_pull_review_qt_author_description_editor_tests)
bpr_add_network_isolated_test(NAME qt_author_description_editor COMMAND test_better_pull_review_qt_author_description_editor_tests)
set_tests_properties(qt_author_description_editor PROPERTIES
    ENVIRONMENT "${bpr_qt_github_common_environment};QT_SCALE_FACTOR=1.0"
    PASS_REGULAR_EXPRESSION "author-description-editor-tests:pass" TIMEOUT 120)
# [[BPR-2322]]. The side chat about one review item (which replaced
# BPR-2286's follow-up window), a report finding's Ask follow-up and a
# thread's Ask about this.
bpr_add_executable(test_better_pull_review_qt_item_side_chat_tests item_side_chat_tests.cpp)
target_link_libraries(test_better_pull_review_qt_item_side_chat_tests PRIVATE BetterPullReview::AdapterQt)
bpr_enable_hardening(test_better_pull_review_qt_item_side_chat_tests)
bpr_enable_warnings(test_better_pull_review_qt_item_side_chat_tests)
bpr_add_network_isolated_test(NAME qt_item_side_chat COMMAND test_better_pull_review_qt_item_side_chat_tests)
set_tests_properties(qt_item_side_chat PROPERTIES
    ENVIRONMENT "${bpr_qt_github_common_environment};QT_SCALE_FACTOR=1.0"
    PASS_REGULAR_EXPRESSION "item-side-chat-tests:pass" TIMEOUT 120)
# [[BPR-1094]]. The Overview's chips at 125% and 200%: every built-in theme,
# Icons and Letters, identity, ?, Open and All, whole counts, +n, the keyboard
# route and scrolling. The 100% row above runs the same test.
foreach(bpr_chips_scale IN ITEMS 125 200)
    if(bpr_chips_scale STREQUAL "125")
        set(bpr_chips_factor "1.25")
    else()
        set(bpr_chips_factor "2.0")
    endif()
    bpr_add_network_isolated_test(
        NAME qt_pull_request_overview_chips_scale_${bpr_chips_scale}
        COMMAND test_better_pull_review_qt_pull_request_overview_page_tests --chips
    )
    set_tests_properties(
        qt_pull_request_overview_chips_scale_${bpr_chips_scale}
        PROPERTIES
            ENVIRONMENT
                "${bpr_qt_github_common_environment};QT_SCALE_FACTOR=${bpr_chips_factor}"
            PASS_REGULAR_EXPRESSION "pull-request-overview-chips:pass"
            TIMEOUT 120
    )
endforeach()

# [[BPR-1363]]. The Overview's folder rows at 125% and 200%: opening and
# closing folders moves no column, and the disclosure mark is the leftmost
# thing on the row. The 100% row above runs the same tests.
foreach(bpr_folder_rows_scale IN ITEMS 125 200)
    if(bpr_folder_rows_scale STREQUAL "125")
        set(bpr_folder_rows_factor "1.25")
    else()
        set(bpr_folder_rows_factor "2.0")
    endif()
    bpr_add_network_isolated_test(
        NAME qt_pull_request_overview_folder_rows_${bpr_folder_rows_scale}
        COMMAND test_better_pull_review_qt_pull_request_overview_page_tests --folder-rows
    )
    set_tests_properties(
        qt_pull_request_overview_folder_rows_${bpr_folder_rows_scale}
        PROPERTIES
            ENVIRONMENT
                "${bpr_qt_github_common_environment};QT_SCALE_FACTOR=${bpr_folder_rows_factor}"
            PASS_REGULAR_EXPRESSION "pull-request-overview-folder-rows:pass"
            TIMEOUT 120
    )
endforeach()

# [[BPR-1331]] v003. The read column's marks, the review bar's family, on
# their own: one picture of a file's progress, each state in its own colour.
bpr_add_network_isolated_test(
    NAME qt_overview_read_marks
    COMMAND test_better_pull_review_qt_pull_request_overview_page_tests --read-marks
)
set_tests_properties(
    qt_overview_read_marks
    PROPERTIES
        ENVIRONMENT "${bpr_qt_github_common_environment}"
        PASS_REGULAR_EXPRESSION "pull-request-overview-read-marks:pass"
        TIMEOUT 120
)

bpr_add_executable(
    test_better_pull_review_qt_comparison_scroll_controller_tests
    comparison_scroll_controller_tests.cpp
)

target_link_libraries(
    test_better_pull_review_qt_comparison_scroll_controller_tests
    PRIVATE
        BetterPullReview::AdapterQt
)
bpr_enable_hardening(
    test_better_pull_review_qt_comparison_scroll_controller_tests
)
bpr_enable_warnings(
    test_better_pull_review_qt_comparison_scroll_controller_tests
)

foreach(bpr_scroll_controller_scale IN ITEMS 100 125 200)
    if(bpr_scroll_controller_scale STREQUAL "100")
        set(bpr_scroll_controller_scale_factor "1.0")
    elseif(bpr_scroll_controller_scale STREQUAL "125")
        set(bpr_scroll_controller_scale_factor "1.25")
    else()
        set(bpr_scroll_controller_scale_factor "2.0")
    endif()
    bpr_add_network_isolated_test(
        NAME qt_comparison_scroll_controller_scale_${bpr_scroll_controller_scale}
        COMMAND test_better_pull_review_qt_comparison_scroll_controller_tests
    )
    set_tests_properties(
        qt_comparison_scroll_controller_scale_${bpr_scroll_controller_scale}
        PROPERTIES
            ENVIRONMENT
                "${bpr_qt_github_common_environment};QT_SCALE_FACTOR=${bpr_scroll_controller_scale_factor};BPR_EXPECTED_QT_SCALE=${bpr_scroll_controller_scale_factor}"
            PASS_REGULAR_EXPRESSION "comparison-scroll-controller-tests:pass"
            TIMEOUT 120
    )
endforeach()

bpr_add_executable(
    test_better_pull_review_qt_diff_link_map_tests
    diff_link_map_tests.cpp
)

target_link_libraries(
    test_better_pull_review_qt_diff_link_map_tests
    PRIVATE
        BetterPullReview::AdapterQt
)
bpr_enable_hardening(test_better_pull_review_qt_diff_link_map_tests)
bpr_enable_warnings(test_better_pull_review_qt_diff_link_map_tests)

foreach(bpr_diff_link_map_scale IN ITEMS 100 125 200)
    if(bpr_diff_link_map_scale STREQUAL "100")
        set(bpr_diff_link_map_scale_factor "1.0")
    elseif(bpr_diff_link_map_scale STREQUAL "125")
        set(bpr_diff_link_map_scale_factor "1.25")
    else()
        set(bpr_diff_link_map_scale_factor "2.0")
    endif()
    bpr_add_network_isolated_test(
        NAME qt_diff_link_map_scale_${bpr_diff_link_map_scale}
        COMMAND test_better_pull_review_qt_diff_link_map_tests
    )
    set_tests_properties(
        qt_diff_link_map_scale_${bpr_diff_link_map_scale}
        PROPERTIES
            ENVIRONMENT
                "${bpr_qt_github_common_environment};QT_SCALE_FACTOR=${bpr_diff_link_map_scale_factor};BPR_EXPECTED_QT_SCALE=${bpr_diff_link_map_scale_factor};BPR_QT_DIFF_LINK_MAP_RENDER_PATH=${CMAKE_CURRENT_BINARY_DIR}/diff-link-map-${bpr_diff_link_map_scale}.png"
            PASS_REGULAR_EXPRESSION "diff-link-map-tests:pass"
            TIMEOUT 120
    )
endforeach()

bpr_add_executable(
    test_better_pull_review_qt_appearance_settings_panel_tests
    appearance_settings_panel_tests.cpp
)
target_link_libraries(
    test_better_pull_review_qt_appearance_settings_panel_tests
    PRIVATE
        BetterPullReview::AdapterQt
)
bpr_enable_hardening(test_better_pull_review_qt_appearance_settings_panel_tests)
bpr_enable_warnings(test_better_pull_review_qt_appearance_settings_panel_tests)

bpr_add_network_isolated_test(
    NAME qt_appearance_settings_panel
    COMMAND test_better_pull_review_qt_appearance_settings_panel_tests
)
set_tests_properties(
    qt_appearance_settings_panel
    PROPERTIES
        ENVIRONMENT "${bpr_qt_github_common_environment}"
        PASS_REGULAR_EXPRESSION "appearance-settings-panel-tests:pass"
        TIMEOUT 120
)

# [[BPR-0790]]. The shared code sample painter, which is what makes the theme
# tiles and the type preview consumers of the comparison panes' painter rather
# than a second renderer of their own.
bpr_add_executable(
    test_better_pull_review_qt_code_sample_painter_tests
    code_sample_painter_tests.cpp
)
target_link_libraries(
    test_better_pull_review_qt_code_sample_painter_tests
    PRIVATE
        BetterPullReview::AdapterQt
)
bpr_enable_hardening(test_better_pull_review_qt_code_sample_painter_tests)
bpr_enable_warnings(test_better_pull_review_qt_code_sample_painter_tests)

bpr_add_network_isolated_test(
    NAME qt_code_sample_painter
    COMMAND test_better_pull_review_qt_code_sample_painter_tests
)
set_tests_properties(
    qt_code_sample_painter
    PROPERTIES
        ENVIRONMENT "${bpr_qt_github_common_environment}"
        PASS_REGULAR_EXPRESSION "code-sample-painter-tests:pass"
        TIMEOUT 120
)

# The strip's pixel assertions compare both halves of both System tiles against
# the built-in palettes, which is what RFC-BPR-0034's C2 asks for by name.
bpr_add_executable(
    test_better_pull_review_qt_theme_preview_strip_tests
    theme_preview_strip_tests.cpp
)
target_link_libraries(
    test_better_pull_review_qt_theme_preview_strip_tests
    PRIVATE
        BetterPullReview::AdapterQt
)
bpr_enable_hardening(test_better_pull_review_qt_theme_preview_strip_tests)
bpr_enable_warnings(test_better_pull_review_qt_theme_preview_strip_tests)

bpr_add_network_isolated_test(
    NAME qt_theme_preview_strip
    COMMAND test_better_pull_review_qt_theme_preview_strip_tests
)
set_tests_properties(
    qt_theme_preview_strip
    PROPERTIES
        ENVIRONMENT "${bpr_qt_github_common_environment}"
        PASS_REGULAR_EXPRESSION "theme-preview-strip-tests:pass"
        TIMEOUT 120
)

# [[BPR-0790]]. The Colours card's vocabulary and its list. The vocabulary is
# presentation's own: the core's stable names are durable exchange identifiers and
# must never be displayed, so the course checks that none of them is.
bpr_add_executable(
    test_better_pull_review_qt_appearance_role_display_tests
    appearance_role_display_tests.cpp
)
target_link_libraries(
    test_better_pull_review_qt_appearance_role_display_tests
    PRIVATE
        BetterPullReview::AdapterQt
)
bpr_enable_hardening(test_better_pull_review_qt_appearance_role_display_tests)
bpr_enable_warnings(test_better_pull_review_qt_appearance_role_display_tests)

bpr_add_network_isolated_test(
    NAME qt_appearance_role_display
    COMMAND test_better_pull_review_qt_appearance_role_display_tests
)
set_tests_properties(
    qt_appearance_role_display
    PROPERTIES
        ENVIRONMENT "${bpr_qt_github_common_environment}"
        PASS_REGULAR_EXPRESSION "appearance-role-display-tests:pass"
        TIMEOUT 120
)

bpr_add_executable(
    test_better_pull_review_qt_colour_role_list_tests
    colour_role_list_tests.cpp
)
target_link_libraries(
    test_better_pull_review_qt_colour_role_list_tests
    PRIVATE
        BetterPullReview::AdapterQt
)
bpr_enable_hardening(test_better_pull_review_qt_colour_role_list_tests)
bpr_enable_warnings(test_better_pull_review_qt_colour_role_list_tests)

bpr_add_network_isolated_test(
    NAME qt_colour_role_list
    COMMAND test_better_pull_review_qt_colour_role_list_tests
)
set_tests_properties(
    qt_colour_role_list
    PROPERTIES
        ENVIRONMENT "${bpr_qt_github_common_environment}"
        PASS_REGULAR_EXPRESSION "colour-role-list-tests:pass"
        TIMEOUT 120
)

bpr_add_executable(
    test_better_pull_review_qt_type_preview_tests
    type_preview_tests.cpp
)
target_link_libraries(
    test_better_pull_review_qt_type_preview_tests
    PRIVATE
        BetterPullReview::AdapterQt
)
bpr_enable_hardening(test_better_pull_review_qt_type_preview_tests)
bpr_enable_warnings(test_better_pull_review_qt_type_preview_tests)

bpr_add_network_isolated_test(
    NAME qt_type_preview
    COMMAND test_better_pull_review_qt_type_preview_tests
)
set_tests_properties(
    qt_type_preview
    PROPERTIES
        ENVIRONMENT "${bpr_qt_github_common_environment}"
        PASS_REGULAR_EXPRESSION "type-preview-tests:pass"
        TIMEOUT 120
)

# [[BPR-2197]]. The shared fold of the tray tabs, Overview's drawer tabs and
# the mode switcher: the tray tabs' faces are unchanged by the sharing.
bpr_add_executable(
    test_better_pull_review_qt_fold_faces_tests
    fold_faces_tests.cpp
)
target_link_libraries(
    test_better_pull_review_qt_fold_faces_tests
    PRIVATE
        BetterPullReview::AdapterQt
)
bpr_enable_hardening(test_better_pull_review_qt_fold_faces_tests)
bpr_enable_warnings(test_better_pull_review_qt_fold_faces_tests)

bpr_add_network_isolated_test(
    NAME qt_fold_faces
    COMMAND test_better_pull_review_qt_fold_faces_tests
)
set_tests_properties(
    qt_fold_faces
    PROPERTIES
        PASS_REGULAR_EXPRESSION "fold-faces-tests:pass"
        TIMEOUT 60
)

bpr_add_executable(
    test_better_pull_review_qt_settings_window_tests
    settings_window_tests.cpp
)
target_link_libraries(
    test_better_pull_review_qt_settings_window_tests
    PRIVATE
        BetterPullReview::AdapterQt
)
bpr_enable_hardening(test_better_pull_review_qt_settings_window_tests)
bpr_enable_warnings(test_better_pull_review_qt_settings_window_tests)

bpr_add_network_isolated_test(
    NAME qt_settings_window
    COMMAND test_better_pull_review_qt_settings_window_tests
)
set_tests_properties(
    qt_settings_window
    PROPERTIES
        ENVIRONMENT "${bpr_qt_github_common_environment}"
        PASS_REGULAR_EXPRESSION "settings-window-tests:pass"
        TIMEOUT 120
)

foreach(bpr_settings_scale IN ITEMS 125 150 200)
    math(EXPR bpr_settings_scale_whole "${bpr_settings_scale} / 100")
    math(EXPR bpr_settings_scale_fraction "${bpr_settings_scale} % 100")
    bpr_add_network_isolated_test(
        NAME qt_settings_window_scale_${bpr_settings_scale}
        COMMAND test_better_pull_review_qt_settings_window_tests
    )
    set_tests_properties(
        qt_settings_window_scale_${bpr_settings_scale}
        PROPERTIES
            ENVIRONMENT "${bpr_qt_github_common_environment};QT_SCALE_FACTOR=${bpr_settings_scale_whole}.${bpr_settings_scale_fraction}"
            PASS_REGULAR_EXPRESSION "settings-window-tests:pass"
            TIMEOUT 120
    )
    # RFC-BPR-0136 ([[BPR-2540]]). With the platform font stretched to 125%.
    # [[BPR-2547]]: the Settings rows, cards and selectors wrap or stack at a
    # wide font rather than widen the page past the minimum window.
    bpr_add_network_isolated_test(
        NAME qt_settings_window_scale_${bpr_settings_scale}_wide
        COMMAND test_better_pull_review_qt_settings_window_tests
    )
    set_tests_properties(
        qt_settings_window_scale_${bpr_settings_scale}_wide
        PROPERTIES
            ENVIRONMENT "${bpr_qt_github_common_environment};QT_SCALE_FACTOR=${bpr_settings_scale_whole}.${bpr_settings_scale_fraction};BPR_TEST_FONT_STRETCH=125"
            PASS_REGULAR_EXPRESSION "settings-window-tests:pass"
            TIMEOUT 120
    )
endforeach()

bpr_add_executable(
    test_better_pull_review_qt_agent_launch_panel_tests
    agent_launch_panel_tests.cpp
)
target_link_libraries(
    test_better_pull_review_qt_agent_launch_panel_tests
    PRIVATE
        BetterPullReview::AdapterQt
)
bpr_enable_hardening(test_better_pull_review_qt_agent_launch_panel_tests)
bpr_enable_warnings(test_better_pull_review_qt_agent_launch_panel_tests)

bpr_add_network_isolated_test(
    NAME qt_agent_launch_panel
    COMMAND test_better_pull_review_qt_agent_launch_panel_tests
)
set_tests_properties(
    qt_agent_launch_panel
    PROPERTIES
        ENVIRONMENT "${bpr_qt_github_common_environment}"
        PASS_REGULAR_EXPRESSION "agent-launch-panel-tests:pass"
        TIMEOUT 120
)

# [[BPR-1753]]. RFC-BPR-0092: the Agent tab's setup and its Settings rows.
bpr_add_executable(
    test_better_pull_review_qt_agent_setup_view_tests
    agent_setup_view_tests.cpp
)
target_link_libraries(
    test_better_pull_review_qt_agent_setup_view_tests
    PRIVATE
        BetterPullReview::AdapterQt
        # [[BPR-2303]]. Fixture app bundles are read as the app reads them.
        BetterPullReview::AdapterWorkspace
)
bpr_enable_hardening(test_better_pull_review_qt_agent_setup_view_tests)
bpr_enable_warnings(test_better_pull_review_qt_agent_setup_view_tests)
bpr_add_network_isolated_test(
    NAME qt_agent_setup_view
    COMMAND test_better_pull_review_qt_agent_setup_view_tests
)
set_tests_properties(
    qt_agent_setup_view
    PROPERTIES
        ENVIRONMENT "${bpr_qt_github_common_environment}"
        PASS_REGULAR_EXPRESSION "agent-setup-view-tests:pass"
        TIMEOUT 120
)

# RFC-BPR-0032 amendment r1. Home's account setup with a stubbed gh and device flow.
bpr_add_executable(
    test_better_pull_review_qt_account_setup_view_tests
    account_setup_view_tests.cpp
)
target_link_libraries(
    test_better_pull_review_qt_account_setup_view_tests
    PRIVATE
        BetterPullReview::AdapterQt
)
bpr_enable_hardening(test_better_pull_review_qt_account_setup_view_tests)
bpr_enable_warnings(test_better_pull_review_qt_account_setup_view_tests)
bpr_add_network_isolated_test(
    NAME qt_account_setup_view
    COMMAND test_better_pull_review_qt_account_setup_view_tests
)
set_tests_properties(
    qt_account_setup_view
    PROPERTIES
        ENVIRONMENT "${bpr_qt_github_common_environment}"
        PASS_REGULAR_EXPRESSION "account-setup-view-tests:pass"
        TIMEOUT 120
)

# The side chat sits beside the launch panel and is proven the same way: it
# holds no launcher and no process, so an intent is the only thing that can
# leave it.
bpr_add_executable(
    test_better_pull_review_qt_side_chat_panel_tests
    side_chat_panel_tests.cpp
)
target_link_libraries(
    test_better_pull_review_qt_side_chat_panel_tests
    PRIVATE
        BetterPullReview::AdapterQt
)
bpr_enable_hardening(test_better_pull_review_qt_side_chat_panel_tests)
bpr_enable_warnings(test_better_pull_review_qt_side_chat_panel_tests)

bpr_add_network_isolated_test(
    NAME qt_side_chat_panel
    COMMAND test_better_pull_review_qt_side_chat_panel_tests
)
set_tests_properties(
    qt_side_chat_panel
    PROPERTIES
        ENVIRONMENT "${bpr_qt_github_common_environment}"
        PASS_REGULAR_EXPRESSION "side-chat-panel-tests:pass"
        TIMEOUT 120
)

# The canary is a real process, so the launcher's guarantee is measured
# against what a child actually receives rather than against the request.
bpr_add_executable(
    test_better_pull_review_agent_canary
    "${PROJECT_SOURCE_DIR}/tests/fixtures/agent/agent_canary_main.cpp"
)
# This fixture uses no product code. The directory's inherited product-diff
# link adds CoreFoundation on macOS, whose startup inserts an environment
# variable before the canary can report the launcher's exact environment.
set_property(TARGET test_better_pull_review_agent_canary PROPERTY LINK_LIBRARIES "")
target_compile_features(test_better_pull_review_agent_canary PRIVATE cxx_std_23)
if(WIN32)
    # timeBeginPeriod, so the fixture's millisecond pacing is millisecond
    # pacing rather than a 15.6 ms timer tick per chunk (BPR-0240).
    target_link_libraries(test_better_pull_review_agent_canary PRIVATE winmm)
    # [[BPR-0622]]. The child-side handle probe reads its own handles' object
    # types through ntdll; fixture code only.
    target_link_libraries(test_better_pull_review_agent_canary PRIVATE ntdll)
endif()
bpr_enable_hardening(test_better_pull_review_agent_canary)
bpr_enable_warnings(test_better_pull_review_agent_canary)

if(BPR_BUILD_AGENT_INTEGRATIONS) # [[BPR-1179]]
bpr_add_executable(
    test_better_pull_review_qt_agent_launch_canary_tests
    agent_launch_canary_tests.cpp
)
target_link_libraries(
    test_better_pull_review_qt_agent_launch_canary_tests
    PRIVATE
        BetterPullReview::AdapterAgent
        BetterPullReview::AdapterSQLite
        BetterPullReview::Platform
        Qt6::Core
        $<$<PLATFORM_ID:Windows>:Advapi32>
)
target_compile_definitions(
    test_better_pull_review_qt_agent_launch_canary_tests
    PRIVATE
        "BPR_AGENT_CANARY_EXECUTABLE=\"$<TARGET_FILE:test_better_pull_review_agent_canary>\""
        BPR_BUILD_TESTING=1
)
add_dependencies(
    test_better_pull_review_qt_agent_launch_canary_tests
    test_better_pull_review_agent_canary
)
bpr_enable_hardening(test_better_pull_review_qt_agent_launch_canary_tests)
bpr_enable_warnings(test_better_pull_review_qt_agent_launch_canary_tests)

bpr_add_network_isolated_test(
    NAME qt_agent_launch_canary
    COMMAND test_better_pull_review_qt_agent_launch_canary_tests
)
set_tests_properties(
    qt_agent_launch_canary
    PROPERTIES
        ENVIRONMENT "${bpr_qt_github_common_environment}"
        PASS_REGULAR_EXPRESSION "agent-launch-canary-tests:pass"
        TIMEOUT 120
)
# [[BPR-2153]], RFC-BPR-0126 AC05/AC07. Native steering through the real
# launcher against the fixture agent run as Claude Code. No inference.
if(TARGET bpr_fixture_agent)
    bpr_add_executable(test_better_pull_review_qt_agent_steering_fixture_tests agent_steering_fixture_tests.cpp)
    target_link_libraries(test_better_pull_review_qt_agent_steering_fixture_tests PRIVATE BetterPullReview::AdapterAgent BetterPullReview::Platform Qt6::Core $<$<PLATFORM_ID:Windows>:Advapi32>)
    add_dependencies(test_better_pull_review_qt_agent_steering_fixture_tests bpr_fixture_agent)
    bpr_enable_hardening(test_better_pull_review_qt_agent_steering_fixture_tests)
    bpr_enable_warnings(test_better_pull_review_qt_agent_steering_fixture_tests)
    bpr_add_network_isolated_test(NAME qt_agent_steering_fixture
        COMMAND test_better_pull_review_qt_agent_steering_fixture_tests "${CMAKE_BINARY_DIR}/fixture-agent")
    set_tests_properties(qt_agent_steering_fixture PROPERTIES
        ENVIRONMENT "${bpr_qt_github_common_environment}"
        PASS_REGULAR_EXPRESSION "agent-steering-fixture-tests:pass"
        TIMEOUT 120)
    # RFC-BPR-0131 ([[BPR-2424]], [[BPR-2425]]). The Antigravity ACP driver
    # through the real launcher against the fixture agent run as `agy acp`.
    bpr_add_executable(test_better_pull_review_qt_agent_antigravity_fixture_tests agent_antigravity_fixture_tests.cpp)
    target_link_libraries(test_better_pull_review_qt_agent_antigravity_fixture_tests PRIVATE BetterPullReview::AdapterAgent BetterPullReview::Platform Qt6::Core $<$<PLATFORM_ID:Windows>:Advapi32>)
    add_dependencies(test_better_pull_review_qt_agent_antigravity_fixture_tests bpr_fixture_agent)
    bpr_enable_hardening(test_better_pull_review_qt_agent_antigravity_fixture_tests)
    bpr_enable_warnings(test_better_pull_review_qt_agent_antigravity_fixture_tests)
    bpr_add_network_isolated_test(NAME qt_agent_antigravity_fixture
        COMMAND test_better_pull_review_qt_agent_antigravity_fixture_tests "${CMAKE_BINARY_DIR}/fixture-agent")
    set_tests_properties(qt_agent_antigravity_fixture PROPERTIES
        ENVIRONMENT "${bpr_qt_github_common_environment}"
        PASS_REGULAR_EXPRESSION "agent-antigravity-fixture-tests:pass"
        TIMEOUT 180)
    # RFC-BPR-0134 ([[BPR-2482]], AC08). A course per Shape card: an added
    # agent running the fixture agent with a launcher quirk, through the
    # entry process and the real launcher.
    bpr_add_executable(test_better_pull_review_qt_launch_quirk_courses launch_quirk_courses.cpp)
    target_link_libraries(test_better_pull_review_qt_launch_quirk_courses PRIVATE BetterPullReview::AdapterAgent BetterPullReview::Platform Qt6::Core $<$<PLATFORM_ID:Windows>:Advapi32>)
    add_dependencies(test_better_pull_review_qt_launch_quirk_courses bpr_fixture_agent)
    bpr_enable_hardening(test_better_pull_review_qt_launch_quirk_courses)
    bpr_enable_warnings(test_better_pull_review_qt_launch_quirk_courses)
    bpr_add_network_isolated_test(NAME qt_launch_quirk_courses
        COMMAND test_better_pull_review_qt_launch_quirk_courses "${CMAKE_BINARY_DIR}/fixture-agent")
    set_tests_properties(qt_launch_quirk_courses PROPERTIES
        ENVIRONMENT "${bpr_qt_github_common_environment}"
        PASS_REGULAR_EXPRESSION "launch-quirk-courses:pass"
        TIMEOUT 180)
endif()

# [[BPR-1301]]. The Claude process wrapper through the real launcher: path
# checks on real files, and a recording copy of the canary that must receive
# exactly what today's Claude launch does.
bpr_add_executable(test_better_pull_review_qt_claude_process_wrapper_tests claude_process_wrapper_tests.cpp)
target_link_libraries(test_better_pull_review_qt_claude_process_wrapper_tests PRIVATE BetterPullReview::AdapterAgent BetterPullReview::Platform Qt6::Core $<$<PLATFORM_ID:Windows>:Advapi32>)
target_compile_definitions(test_better_pull_review_qt_claude_process_wrapper_tests PRIVATE
    "BPR_AGENT_CANARY_EXECUTABLE=\"$<TARGET_FILE:test_better_pull_review_agent_canary>\"")
add_dependencies(test_better_pull_review_qt_claude_process_wrapper_tests test_better_pull_review_agent_canary)
bpr_enable_hardening(test_better_pull_review_qt_claude_process_wrapper_tests)
bpr_enable_warnings(test_better_pull_review_qt_claude_process_wrapper_tests)
bpr_add_network_isolated_test(NAME qt_claude_process_wrapper COMMAND test_better_pull_review_qt_claude_process_wrapper_tests)
set_tests_properties(qt_claude_process_wrapper PROPERTIES
    ENVIRONMENT "${bpr_qt_github_common_environment}"
    PASS_REGULAR_EXPRESSION "claude-process-wrapper-tests:pass"
    TIMEOUT 120)

# [[BPR-2320]]. A custom agent's Check through the real process launcher and
# the canary as its program: the Codex instructions probe runs in a removed
# empty folder, a custom Claude agent must answer in stream JSON, and the
# result's words name the checked entry.
bpr_add_executable(test_better_pull_review_qt_custom_agent_check_tests custom_agent_check_tests.cpp)
target_link_libraries(test_better_pull_review_qt_custom_agent_check_tests PRIVATE BetterPullReview::AdapterAgent BetterPullReview::AdapterQt BetterPullReview::Platform Qt6::Core $<$<PLATFORM_ID:Windows>:Advapi32>)
target_compile_definitions(test_better_pull_review_qt_custom_agent_check_tests PRIVATE
    "BPR_AGENT_CANARY_EXECUTABLE=\"$<TARGET_FILE:test_better_pull_review_agent_canary>\"")
add_dependencies(test_better_pull_review_qt_custom_agent_check_tests test_better_pull_review_agent_canary)
bpr_enable_hardening(test_better_pull_review_qt_custom_agent_check_tests)
bpr_enable_warnings(test_better_pull_review_qt_custom_agent_check_tests)
bpr_add_network_isolated_test(NAME qt_custom_agent_check COMMAND test_better_pull_review_qt_custom_agent_check_tests)
set_tests_properties(qt_custom_agent_check PROPERTIES
    ENVIRONMENT "${bpr_qt_github_common_environment}"
    PASS_REGULAR_EXPRESSION "custom-agent-check-tests:pass"
    TIMEOUT 120)

# [[BPR-2178]]. Claude runs and Check through a stand-in for the owner's
# sandbox launcher: it refuses any order but -p first and fails --version and
# --help as a launcher that always adds -p does. No product code, no model.
bpr_add_executable(
    test_better_pull_review_sandbox_wrapper_stub
    "${PROJECT_SOURCE_DIR}/tests/fixtures/agent/sandbox_wrapper_stub_main.cpp"
)
set_property(TARGET test_better_pull_review_sandbox_wrapper_stub PROPERTY LINK_LIBRARIES "")
target_compile_features(test_better_pull_review_sandbox_wrapper_stub PRIVATE cxx_std_23)
bpr_enable_hardening(test_better_pull_review_sandbox_wrapper_stub)
bpr_enable_warnings(test_better_pull_review_sandbox_wrapper_stub)
bpr_add_executable(test_better_pull_review_qt_sandbox_wrapper_tests sandbox_wrapper_tests.cpp)
target_link_libraries(test_better_pull_review_qt_sandbox_wrapper_tests PRIVATE BetterPullReview::AdapterAgent BetterPullReview::Platform Qt6::Core $<$<PLATFORM_ID:Windows>:Advapi32>)
target_compile_definitions(test_better_pull_review_qt_sandbox_wrapper_tests PRIVATE
    "BPR_SANDBOX_WRAPPER_STUB_EXECUTABLE=\"$<TARGET_FILE:test_better_pull_review_sandbox_wrapper_stub>\"")
add_dependencies(test_better_pull_review_qt_sandbox_wrapper_tests test_better_pull_review_sandbox_wrapper_stub)
bpr_enable_hardening(test_better_pull_review_qt_sandbox_wrapper_tests)
bpr_enable_warnings(test_better_pull_review_qt_sandbox_wrapper_tests)
bpr_add_network_isolated_test(NAME qt_sandbox_wrapper COMMAND test_better_pull_review_qt_sandbox_wrapper_tests)
set_tests_properties(qt_sandbox_wrapper PROPERTIES
    ENVIRONMENT "${bpr_qt_github_common_environment}"
    PASS_REGULAR_EXPRESSION "sandbox-wrapper-tests:pass"
    TIMEOUT 120)

# [[BPR-1229]]. The durable private-input course, split from the canary on
# every platform: it opens a private SQLite store under a scratch root, which
# the Windows AppContainer refuses, while the launch courses above stay
# contained.
bpr_add_network_isolated_test(
    NAME qt_agent_launch_canary_durable_course
    WINDOWS_UNCONTAINED
    COMMAND test_better_pull_review_qt_agent_launch_canary_tests --durable-course
)
set_tests_properties(
    qt_agent_launch_canary_durable_course
    PROPERTIES
        ENVIRONMENT "${bpr_qt_github_common_environment}"
        PASS_REGULAR_EXPRESSION "agent-launch-durable-course-tests:pass"
        TIMEOUT 120
)

# [[BPR-0622]]. Windows runs the same course: suspend the supervisor, kill
# the owner, and require the guard to stay held until the job is empty.
if(UNIX OR WIN32)
    bpr_add_network_isolated_test(
        NAME agent_parent_death
        WINDOWS_UNCONTAINED
        COMMAND
            Python3::Interpreter
            "${PROJECT_SOURCE_DIR}/tests/scripts/agent_parent_death_tests.py"
            --executable "$<TARGET_FILE:test_better_pull_review_qt_agent_launch_canary_tests>"
            --supervisor "$<TARGET_FILE:tool_better_pull_review_agent_supervisor>"
            --canary "$<TARGET_FILE:test_better_pull_review_agent_canary>"
    )
    # Two separately bounded owner-PID and owner-process-group kill courses.
    set_tests_properties(agent_parent_death PROPERTIES TIMEOUT 120)
endif()
endif()

# Linked against both adapters on purpose. Each is proven on its own elsewhere;
# only a target that carries the two together can show the classifier's answer
# arriving in the pane's rendered formats.
bpr_add_executable(
    test_better_pull_review_qt_syntax_pane_composition_tests
    syntax_pane_composition_tests.cpp
)
target_link_libraries(
    test_better_pull_review_qt_syntax_pane_composition_tests
    PRIVATE
        BetterPullReview::AdapterQt
        BetterPullReview::AdapterSyntax
)
bpr_enable_hardening(test_better_pull_review_qt_syntax_pane_composition_tests)
bpr_enable_warnings(test_better_pull_review_qt_syntax_pane_composition_tests)

bpr_add_network_isolated_test(
    NAME qt_syntax_pane_composition
    COMMAND test_better_pull_review_qt_syntax_pane_composition_tests
)
set_tests_properties(
    qt_syntax_pane_composition
    PROPERTIES
        ENVIRONMENT "${bpr_qt_github_common_environment}"
        PASS_REGULAR_EXPRESSION "syntax-pane-composition-tests:pass"
        TIMEOUT 120
)

bpr_add_executable(
    test_better_pull_review_qt_diff_workbench_tests
    diff_workbench_tests.cpp
)

target_link_libraries(
    test_better_pull_review_qt_diff_workbench_tests
    PRIVATE
        BetterPullReview::AdapterQt
)
bpr_enable_hardening(test_better_pull_review_qt_diff_workbench_tests)
bpr_enable_warnings(test_better_pull_review_qt_diff_workbench_tests)

foreach(bpr_diff_workbench_scale IN ITEMS 100 125 200)
    if(bpr_diff_workbench_scale STREQUAL "100")
        set(bpr_diff_workbench_scale_factor "1.0")
    elseif(bpr_diff_workbench_scale STREQUAL "125")
        set(bpr_diff_workbench_scale_factor "1.25")
    else()
        set(bpr_diff_workbench_scale_factor "2.0")
    endif()
    bpr_add_network_isolated_test(
        NAME qt_diff_workbench_scale_${bpr_diff_workbench_scale}
        COMMAND test_better_pull_review_qt_diff_workbench_tests
    )
    set_tests_properties(
        qt_diff_workbench_scale_${bpr_diff_workbench_scale}
        PROPERTIES
            ENVIRONMENT
                "${bpr_qt_github_common_environment};QT_SCALE_FACTOR=${bpr_diff_workbench_scale_factor};BPR_EXPECTED_QT_SCALE=${bpr_diff_workbench_scale_factor};BPR_QT_DIFF_WORKBENCH_RENDER_PATH=${CMAKE_CURRENT_BINARY_DIR}/diff-workbench-${bpr_diff_workbench_scale}.png"
            PASS_REGULAR_EXPRESSION "diff-workbench-tests:pass"
            TIMEOUT 120
    )
endforeach()

bpr_add_executable(
    test_better_pull_review_qt_workbench_window_tests
    workbench_window_tests.cpp
)

target_link_libraries(
    test_better_pull_review_qt_workbench_window_tests
    PRIVATE
        BetterPullReview::AdapterQt
)
bpr_enable_hardening(test_better_pull_review_qt_workbench_window_tests)
bpr_enable_warnings(test_better_pull_review_qt_workbench_window_tests)
if(MSVC)
    # The complete workbench course exceeds the ordinary COFF section bound.
    target_compile_options(test_better_pull_review_qt_workbench_window_tests PRIVATE /bigobj)
endif()
bpr_add_network_isolated_test(
    NAME qt_dif_workshop_placement
    COMMAND test_better_pull_review_qt_workbench_window_tests --dif-workshop-placement
)
set_tests_properties(qt_dif_workshop_placement PROPERTIES
    ENVIRONMENT "${bpr_qt_github_common_environment};QT_SCALE_FACTOR=1.0;BPR_EXPECTED_QT_SCALE=1.0"
    PASS_REGULAR_EXPRESSION "dif-workshop-placement:pass"
    TIMEOUT 60
)
# [[BPR-1022]]. The strip menu's keyboard course delivers keys and clicks
# through QWindowSystemInterface, where the Windows platform plugin hands
# input to Qt, so the shortcut map and the window see them as they would
# from the keyboard. [[BPR-1129]]: the review bar's Option-R, Option-C and
# Esc are delivered the same way on every platform. Only QtGui's one
# versioned header directory is taken, as the composition's title-row host
# and the macOS native menu course do.
if(APPLE)
    file(GLOB bpr_qtgui_private_headers LIST_DIRECTORIES true
        "${Qt6Gui_DIR}/../../QtGui.framework/Headers/[0-9]*.[0-9]*.[0-9]*")
else()
    file(GLOB bpr_qtgui_private_headers LIST_DIRECTORIES true
        "${Qt6Gui_DIR}/../../../include/QtGui/[0-9]*.[0-9]*.[0-9]*")
endif()
list(LENGTH bpr_qtgui_private_headers bpr_qtgui_private_header_count)
if(NOT bpr_qtgui_private_header_count EQUAL 1)
    message(FATAL_ERROR "Expected one versioned QtGui private header directory, found: ${bpr_qtgui_private_headers}")
endif()
target_include_directories(test_better_pull_review_qt_workbench_window_tests SYSTEM PRIVATE
    "${bpr_qtgui_private_headers}" "${bpr_qtgui_private_headers}/QtGui")
# [[BPR-2279]]. The drawer's course hands in a trackpad's phased wheels the
# same way.
target_include_directories(test_better_pull_review_qt_conversation_cards_view_tests SYSTEM PRIVATE
    "${bpr_qtgui_private_headers}" "${bpr_qtgui_private_headers}/QtGui")
target_include_directories(test_better_pull_review_qt_github_tests SYSTEM PRIVATE
    "${bpr_qtgui_private_headers}" "${bpr_qtgui_private_headers}/QtGui")

foreach(bpr_ribbon_scale IN ITEMS 1.0 1.25 2.0)
    bpr_add_network_isolated_test(
        NAME qt_center_ribbon_width_scale_${bpr_ribbon_scale}
        COMMAND test_better_pull_review_qt_workbench_window_tests --center-ribbon-width)
    set_tests_properties(qt_center_ribbon_width_scale_${bpr_ribbon_scale} PROPERTIES
        ENVIRONMENT "${bpr_qt_github_common_environment};QT_SCALE_FACTOR=${bpr_ribbon_scale}"
        PASS_REGULAR_EXPRESSION "center-ribbon-width:pass"
        TIMEOUT 90)
endforeach()

bpr_add_network_isolated_test(
    NAME qt_shared_snapshot_navigation
    COMMAND test_better_pull_review_qt_workbench_window_tests --shared-snapshot-navigation
)
set_tests_properties(qt_shared_snapshot_navigation PROPERTIES
    ENVIRONMENT "${bpr_qt_github_common_environment};QT_SCALE_FACTOR=1.0;BPR_EXPECTED_QT_SCALE=1.0"
    PASS_REGULAR_EXPRESSION "shared-snapshot-navigation:pass"
    TIMEOUT 30
)

# [[BPR-1532]]. First and Last change: View menu items, Option-Shift-Up and
# Option-Shift-Down, the disabled state, and the keys' yield to text inputs,
# the suggestion editor and the tour outline's own reorder keys.
bpr_add_network_isolated_test(
    NAME qt_change_end_keys
    COMMAND test_better_pull_review_qt_workbench_window_tests --change-end-keys
)
set_tests_properties(qt_change_end_keys PROPERTIES
    ENVIRONMENT "${bpr_qt_github_common_environment};QT_SCALE_FACTOR=1.0;BPR_EXPECTED_QT_SCALE=1.0"
    PASS_REGULAR_EXPRESSION "change-end-keys:pass"
    TIMEOUT 60
)

# [[BPR-1567]]. Help → Keyboard Shortcuts: the catalogue against every key
# the assembled window and the resident menu bar bind (with a negative
# control), and the page's listing, search, keyboard, Esc,
# themes and layout at each scale.
foreach(bpr_shortcuts_scale IN ITEMS 100 125 200)
    math(EXPR bpr_shortcuts_whole "${bpr_shortcuts_scale} / 100")
    math(EXPR bpr_shortcuts_fraction "${bpr_shortcuts_scale} % 100")
    bpr_add_network_isolated_test(NAME qt_keyboard_shortcuts_scale_${bpr_shortcuts_scale}
        COMMAND test_better_pull_review_qt_workbench_window_tests --keyboard-shortcuts)
    set_tests_properties(qt_keyboard_shortcuts_scale_${bpr_shortcuts_scale} PROPERTIES
        ENVIRONMENT "${bpr_qt_github_common_environment};QT_SCALE_FACTOR=${bpr_shortcuts_whole}.${bpr_shortcuts_fraction};BPR_EXPECTED_QT_SCALE=${bpr_shortcuts_whole}.${bpr_shortcuts_fraction};BPR_QT_RENDER_PATH=${CMAKE_CURRENT_BINARY_DIR}/keyboard-shortcuts-${bpr_shortcuts_scale}.png"
        PASS_REGULAR_EXPRESSION "keyboard-shortcuts:pass" TIMEOUT 120)
endforeach()

# [[BPR-1581]] [[BPR-1582]] [[BPR-1584]]. A thread moves between Review and
# Discuss through one core route (menus, keys, outdated, pull request comment,
# focus, arrival, negative controls), frames of the jump in Light and Dark,
# and the reading width, which never touches the code comparison.
foreach(bpr_moves_scale IN ITEMS 100 125 200)
    math(EXPR bpr_moves_whole "${bpr_moves_scale} / 100")
    math(EXPR bpr_moves_fraction "${bpr_moves_scale} % 100")
    bpr_add_network_isolated_test(NAME qt_thread_moves_scale_${bpr_moves_scale}
        COMMAND test_better_pull_review_qt_workbench_window_tests --thread-moves)
    set_tests_properties(qt_thread_moves_scale_${bpr_moves_scale} PROPERTIES
        ENVIRONMENT "${bpr_qt_github_common_environment};QT_SCALE_FACTOR=${bpr_moves_whole}.${bpr_moves_fraction};BPR_EXPECTED_QT_SCALE=${bpr_moves_whole}.${bpr_moves_fraction};BPR_QT_RENDER_PATH=${CMAKE_CURRENT_BINARY_DIR}/thread-moves-${bpr_moves_scale}.png"
        PASS_REGULAR_EXPRESSION "thread-moves:pass" TIMEOUT 180)
endforeach()

# [[BPR-1666]]. Overview's unread-thread route keeps long-comment reading
# stable after wheel input and settles native source viewport geometry.
foreach(bpr_thread_scroll_scale IN ITEMS 100 125 200)
    math(EXPR bpr_thread_scroll_whole "${bpr_thread_scroll_scale} / 100")
    math(EXPR bpr_thread_scroll_fraction "${bpr_thread_scroll_scale} % 100")
    bpr_add_network_isolated_test(NAME qt_thread_scroll_stability_scale_${bpr_thread_scroll_scale}
        COMMAND test_better_pull_review_qt_workbench_window_tests --thread-scroll-stability)
    set_tests_properties(qt_thread_scroll_stability_scale_${bpr_thread_scroll_scale} PROPERTIES
        ENVIRONMENT "${bpr_qt_github_common_environment};QT_SCALE_FACTOR=${bpr_thread_scroll_whole}.${bpr_thread_scroll_fraction};BPR_EXPECTED_QT_SCALE=${bpr_thread_scroll_whole}.${bpr_thread_scroll_fraction};BPR_QT_RENDER_PATH=${CMAKE_CURRENT_BINARY_DIR}/thread-scroll-${bpr_thread_scroll_scale}.png"
        PASS_REGULAR_EXPRESSION "thread-scroll-stability:pass" RUN_SERIAL TRUE TIMEOUT 60)
endforeach()

# [[BPR-1331]]. The review bar's progress button shows the selected file's
# decided mark: glyph, name and tooltip, through a change, a file switch and a
# palette refresh.
bpr_add_network_isolated_test(
    NAME qt_review_state_icon
    COMMAND test_better_pull_review_qt_workbench_window_tests --review-state-icon
)
set_tests_properties(qt_review_state_icon PROPERTIES
    ENVIRONMENT "${bpr_qt_github_common_environment};QT_SCALE_FACTOR=1.0;BPR_EXPECTED_QT_SCALE=1.0"
    PASS_REGULAR_EXPRESSION "review-state-icon:pass"
    TIMEOUT 60
)

# [[BPR-1700]]. With no review in progress Compose review reads
# "Approve or comment…" on the accent's edge; while one is in progress it is
# its icon again; a narrow window drops the words and nothing folds. At 1x
# and 2x, since the words and the floor are measured.
foreach(bpr_compose_percent IN ITEMS 100 200)
    if(bpr_compose_percent EQUAL 100)
        set(bpr_compose_scale 1.0)
    else()
        set(bpr_compose_scale 2.0)
    endif()
    bpr_add_network_isolated_test(
        NAME qt_compose_review_entry_scale_${bpr_compose_percent}
        COMMAND test_better_pull_review_qt_workbench_window_tests --compose-review-entry
    )
    set_tests_properties(qt_compose_review_entry_scale_${bpr_compose_percent} PROPERTIES
        ENVIRONMENT "${bpr_qt_github_common_environment};QT_SCALE_FACTOR=${bpr_compose_scale};BPR_EXPECTED_QT_SCALE=${bpr_compose_scale}"
        PASS_REGULAR_EXPRESSION "compose-review-entry:pass"
        TIMEOUT 60
    )
endforeach()

# [[BPR-1536]]. Option+character window, button and menu-bar keys step aside
# in every widget that takes typed text on macOS, and work elsewhere.
bpr_add_network_isolated_test(
    NAME qt_option_keys_typing
    COMMAND test_better_pull_review_qt_workbench_window_tests --option-keys
)
set_tests_properties(qt_option_keys_typing PROPERTIES
    ENVIRONMENT "${bpr_qt_github_common_environment};QT_SCALE_FACTOR=1.0;BPR_EXPECTED_QT_SCALE=1.0"
    PASS_REGULAR_EXPRESSION "option-keys:pass"
    TIMEOUT 60
)

# [[BPR-1132]]. Rendered document header, tab keys, file gestures and older-pair notice.
foreach(bpr_tab_scale IN ITEMS 100 125 200)
    math(EXPR bpr_tab_whole "${bpr_tab_scale} / 100")
    math(EXPR bpr_tab_fraction "${bpr_tab_scale} % 100")
    bpr_add_network_isolated_test(NAME qt_document_tabs_scale_${bpr_tab_scale}
        COMMAND test_better_pull_review_qt_workbench_window_tests --document-tabs)
    set_tests_properties(qt_document_tabs_scale_${bpr_tab_scale} PROPERTIES
        ENVIRONMENT "${bpr_qt_github_common_environment};QT_SCALE_FACTOR=${bpr_tab_whole}.${bpr_tab_fraction};BPR_EXPECTED_QT_SCALE=${bpr_tab_whole}.${bpr_tab_fraction};BPR_QT_RENDER_PATH=${CMAKE_CURRENT_BINARY_DIR}/document-tabs-${bpr_tab_scale}.png"
        PASS_REGULAR_EXPRESSION "document-tabs:pass" TIMEOUT 120)
endforeach()

# [[BPR-0981]]. RFC-BPR-0025 AC-09: the declared focus order with both drawer
# filters and the files order selector, at each scale the window rows use.
foreach(bpr_focus_order_scale IN ITEMS 100 125 200)
    math(EXPR bpr_focus_order_whole "${bpr_focus_order_scale} / 100")
    math(EXPR bpr_focus_order_fraction "${bpr_focus_order_scale} % 100")
    bpr_add_network_isolated_test(
        NAME qt_workbench_focus_order_scale_${bpr_focus_order_scale}
        COMMAND test_better_pull_review_qt_workbench_window_tests --focus-order
    )
    set_tests_properties(qt_workbench_focus_order_scale_${bpr_focus_order_scale} PROPERTIES
        ENVIRONMENT "${bpr_qt_github_common_environment};QT_SCALE_FACTOR=${bpr_focus_order_whole}.${bpr_focus_order_fraction};BPR_EXPECTED_QT_SCALE=${bpr_focus_order_whole}.${bpr_focus_order_fraction}"
        PASS_REGULAR_EXPRESSION "workbench-focus-order:pass"
        TIMEOUT 30
    )
endforeach()

# [[BPR-0653]]. RFC-BPR-0028 AC-01: the strip as the title row -- its order,
# the width sweep down to the platform's floor with no control folded into an
# overflow menu, and its bare-surface gestures -- at each scale, reached
# directly past the epoch-row assertion [[BPR-0940]] owns.
foreach(bpr_title_row_scale IN ITEMS 100 125 200)
    math(EXPR bpr_title_row_whole "${bpr_title_row_scale} / 100")
    math(EXPR bpr_title_row_fraction "${bpr_title_row_scale} % 100")
    bpr_add_network_isolated_test(
        NAME qt_workbench_title_row_scale_${bpr_title_row_scale}
        COMMAND test_better_pull_review_qt_workbench_window_tests --title-row
    )
    set_tests_properties(qt_workbench_title_row_scale_${bpr_title_row_scale} PROPERTIES
        ENVIRONMENT "${bpr_qt_github_common_environment};QT_SCALE_FACTOR=${bpr_title_row_whole}.${bpr_title_row_fraction};BPR_EXPECTED_QT_SCALE=${bpr_title_row_whole}.${bpr_title_row_fraction}"
        PASS_REGULAR_EXPRESSION "workbench-title-row:pass"
        TIMEOUT 120
    )
    # RFC-BPR-0136 ([[BPR-2540]]). The same row with the platform font
    # stretched to 125% (wide_font_startup.cpp): wider than any platform's.
    # [[BPR-2546]]: the design's window widths widen with the font
    # (font_width in the tests); the title row and review bar yield in order.
    bpr_add_network_isolated_test(
        NAME qt_workbench_title_row_scale_${bpr_title_row_scale}_wide
        COMMAND test_better_pull_review_qt_workbench_window_tests --title-row
    )
    set_tests_properties(qt_workbench_title_row_scale_${bpr_title_row_scale}_wide PROPERTIES
        ENVIRONMENT "${bpr_qt_github_common_environment};QT_SCALE_FACTOR=${bpr_title_row_whole}.${bpr_title_row_fraction};BPR_EXPECTED_QT_SCALE=${bpr_title_row_whole}.${bpr_title_row_fraction};BPR_TEST_FONT_STRETCH=125"
        PASS_REGULAR_EXPRESSION "workbench-title-row:pass"
        TIMEOUT 120
    )
endforeach()

# [[BPR-1817]]. A send the agent composer cannot make, or the host refuses,
# says why beside the composer; a run that fails after it started is an error
# entry in the thread.
bpr_add_network_isolated_test(
    NAME qt_workbench_agent_send_refusal
    COMMAND test_better_pull_review_qt_workbench_window_tests --agent-send-refusal
)
set_tests_properties(qt_workbench_agent_send_refusal PROPERTIES
    ENVIRONMENT "${bpr_qt_github_common_environment};QT_SCALE_FACTOR=1.0;BPR_EXPECTED_QT_SCALE=1.0"
    RUN_SERIAL TRUE
    PASS_REGULAR_EXPRESSION "workbench-agent-send-refusal:pass"
    TIMEOUT 120
)
set_property(
    TEST qt_workbench_agent_send_refusal
    APPEND
    PROPERTY ENVIRONMENT_MODIFICATION
        "BPR_SHEET_RENDER_ROOT=unset:;BPR_TOUR_RENDER_ROOT=unset:;BPR_AGENT_RENDER_ROOT=unset:;BPR_OPEN_ON_GITHUB_RENDER_DIR=unset:;BPR_OPEN_REVIEW_RENDER_DIR=unset:;BPR_HOME_CAPTURE_DIR=unset:;BPR_QT_RENDER_PATH=unset:"
)

# [[BPR-1028]]. The strip's application menu against its window's lifetime:
# closed, it deletes itself; open under an accessible File > Quit, it goes with
# the window. [[BPR-1022]]: Alt alone and F10 open it with its first menu
# highlighted, and Alt as a modifier opens nothing. Windows only, because only
# the Windows strip has the menu control.
if(WIN32)
    bpr_add_network_isolated_test(
        NAME qt_workbench_strip_menu
        COMMAND test_better_pull_review_qt_workbench_window_tests --strip-menu
    )
    set_tests_properties(qt_workbench_strip_menu PROPERTIES
        ENVIRONMENT "${bpr_qt_github_common_environment};QT_SCALE_FACTOR=1.0;BPR_EXPECTED_QT_SCALE=1.0"
        PASS_REGULAR_EXPRESSION "workbench-strip-menu:pass"
        TIMEOUT 60
    )
endif()

# [[BPR-0990]]. RFC-BPR-0026 AC-10: Home's discovery glyph, its sentence and the
# Pull Request menu, at each scale, reached directly past the epoch-row
# assertion [[BPR-0940]] owns.
foreach(bpr_home_discovery_scale IN ITEMS 100 125 200)
    math(EXPR bpr_home_discovery_whole "${bpr_home_discovery_scale} / 100")
    math(EXPR bpr_home_discovery_fraction "${bpr_home_discovery_scale} % 100")
    bpr_add_network_isolated_test(
        NAME qt_workbench_home_discovery_scale_${bpr_home_discovery_scale}
        COMMAND test_better_pull_review_qt_workbench_window_tests --home-discovery
    )
    set_tests_properties(qt_workbench_home_discovery_scale_${bpr_home_discovery_scale} PROPERTIES
        ENVIRONMENT "${bpr_qt_github_common_environment};QT_SCALE_FACTOR=${bpr_home_discovery_whole}.${bpr_home_discovery_fraction};BPR_EXPECTED_QT_SCALE=${bpr_home_discovery_whole}.${bpr_home_discovery_fraction}"
        PASS_REGULAR_EXPRESSION "workbench-home-discovery:pass"
        TIMEOUT 60
    )
endforeach()

# [[BPR-1338]]. Open on GitHub: the title row's button beside the name, the
# window action, its key and menu, and Home's rows (hover icon, row menu, key),
# at each scale, reached directly.
foreach(bpr_open_on_github_scale IN ITEMS 100 125 200)
    math(EXPR bpr_open_on_github_whole "${bpr_open_on_github_scale} / 100")
    math(EXPR bpr_open_on_github_fraction "${bpr_open_on_github_scale} % 100")
    bpr_add_network_isolated_test(
        NAME qt_workbench_open_on_github_scale_${bpr_open_on_github_scale}
        COMMAND test_better_pull_review_qt_workbench_window_tests --open-on-github
    )
    set_tests_properties(qt_workbench_open_on_github_scale_${bpr_open_on_github_scale} PROPERTIES
        ENVIRONMENT "${bpr_qt_github_common_environment};QT_SCALE_FACTOR=${bpr_open_on_github_whole}.${bpr_open_on_github_fraction};BPR_EXPECTED_QT_SCALE=${bpr_open_on_github_whole}.${bpr_open_on_github_fraction}"
        PASS_REGULAR_EXPRESSION "workbench-open-on-github:pass"
        TIMEOUT 60
    )
endforeach()

# [[BPR-1342]]. Open Review and Open Review in New Window from Home's rows:
# the row menu with its keys, Return and Command-Return, Command-click and
# middle-click, on queue and Recently viewed rows, at each scale.
foreach(bpr_open_review_scale IN ITEMS 100 125 200)
    math(EXPR bpr_open_review_whole "${bpr_open_review_scale} / 100")
    math(EXPR bpr_open_review_fraction "${bpr_open_review_scale} % 100")
    bpr_add_network_isolated_test(
        NAME qt_workbench_open_review_from_home_scale_${bpr_open_review_scale}
        COMMAND test_better_pull_review_qt_workbench_window_tests --open-review-from-home
    )
    set_tests_properties(qt_workbench_open_review_from_home_scale_${bpr_open_review_scale} PROPERTIES
        ENVIRONMENT "${bpr_qt_github_common_environment};QT_SCALE_FACTOR=${bpr_open_review_whole}.${bpr_open_review_fraction};BPR_EXPECTED_QT_SCALE=${bpr_open_review_whole}.${bpr_open_review_fraction}"
        PASS_REGULAR_EXPRESSION "workbench-open-review-from-home:pass"
        TIMEOUT 60
    )
endforeach()

# The owner, 2026-12-08: "I have no idea how to exit prepare tour in author
# mode". The tour's tab's Close tour and the Pull Request menu's Close review
# tour, reached directly.
bpr_add_network_isolated_test(
    NAME qt_workbench_tour_way_out
    COMMAND test_better_pull_review_qt_workbench_window_tests --tour-way-out
)
set_tests_properties(qt_workbench_tour_way_out PROPERTIES
    ENVIRONMENT "${bpr_qt_github_common_environment};QT_SCALE_FACTOR=1.0;BPR_EXPECTED_QT_SCALE=1.0"
    PASS_REGULAR_EXPRESSION "tour-way-out:pass"
    TIMEOUT 60
)

# [[BPR-0985]]. Which conversation moves code, reached directly: the full
# window run stops earlier at the epoch-row assertion [[BPR-0940]] owns.
bpr_add_network_isolated_test(
    NAME qt_workbench_conversation_reveal
    COMMAND test_better_pull_review_qt_workbench_window_tests --conversation-reveal
)
set_tests_properties(qt_workbench_conversation_reveal PROPERTIES
    ENVIRONMENT "${bpr_qt_github_common_environment};QT_SCALE_FACTOR=1.0;BPR_EXPECTED_QT_SCALE=1.0"
    PASS_REGULAR_EXPRESSION "workbench-conversation-reveal:pass"
    # [[BPR-2707]]. Windows Debug (builds 190 and 193) reached 60 s; alone,
    # build 193 finished every check in 58.5 to 59.8 s. Under the standing
    # Debug timing policy a bounded Debug-only watchdog lets them finish;
    # every other configuration keeps 60 s.
    TIMEOUT "$<IF:$<CONFIG:Debug>,600,60>"
)

# [[BPR-1212]]. Return and Shift+Return in the code: the status-line
# reasons, the range handed to the composition, and the keys staying in a
# text field or the drawer.
bpr_add_network_isolated_test(
    NAME qt_workbench_line_draft
    COMMAND test_better_pull_review_qt_workbench_window_tests --line-draft
)
set_tests_properties(qt_workbench_line_draft PROPERTIES
    ENVIRONMENT "${bpr_qt_github_common_environment};QT_SCALE_FACTOR=1.0;BPR_EXPECTED_QT_SCALE=1.0"
    PASS_REGULAR_EXPRESSION "workbench-line-draft:pass"
    # [[BPR-2527]]. Windows Debug (build 151) reached 60 s, solo included,
    # before its semantic checks finished. Under the standing Debug timing
    # policy a bounded Debug-only watchdog lets them finish; every other
    # configuration keeps 60 s.
    TIMEOUT "$<IF:$<CONFIG:Debug>,600,60>"
)

# [[BPR-0934]]. The window's Overview courses, reached directly past the
# epoch-row assertion [[BPR-0940]] owns.
bpr_add_network_isolated_test(
    NAME qt_workbench_overview
    COMMAND test_better_pull_review_qt_workbench_window_tests --overview
)
set_tests_properties(qt_workbench_overview PROPERTIES
    ENVIRONMENT "${bpr_qt_github_common_environment};QT_SCALE_FACTOR=1.0;BPR_EXPECTED_QT_SCALE=1.0"
    PASS_REGULAR_EXPRESSION "workbench-overview:pass"
    TIMEOUT 60
)

bpr_add_network_isolated_test(
    NAME qt_native_window_geometry
    COMMAND test_better_pull_review_qt_workbench_window_tests --native-window-geometry
)
set_tests_properties(qt_native_window_geometry PROPERTIES
    ENVIRONMENT "${bpr_qt_github_common_environment};QT_SCALE_FACTOR=1.0;BPR_EXPECTED_QT_SCALE=1.0"
    PASS_REGULAR_EXPRESSION "native-window-geometry:pass"
    TIMEOUT 30
)

foreach(bpr_workbench_window_scale IN ITEMS 100 125 200)
    if(bpr_workbench_window_scale STREQUAL "100")
        set(bpr_workbench_window_scale_factor "1.0")
    elseif(bpr_workbench_window_scale STREQUAL "125")
        set(bpr_workbench_window_scale_factor "1.25")
    else()
        set(bpr_workbench_window_scale_factor "2.0")
    endif()
    bpr_add_network_isolated_test(
        NAME qt_workbench_window_scale_${bpr_workbench_window_scale}
        COMMAND test_better_pull_review_qt_workbench_window_tests
    )
    set_tests_properties(
        qt_workbench_window_scale_${bpr_workbench_window_scale}
        PROPERTIES
            ENVIRONMENT
                "${bpr_qt_github_common_environment};QT_SCALE_FACTOR=${bpr_workbench_window_scale_factor};BPR_EXPECTED_QT_SCALE=${bpr_workbench_window_scale_factor};BPR_QT_RENDER_PATH=${CMAKE_CURRENT_BINARY_DIR}/workbench-window-${bpr_workbench_window_scale}.png"
            PASS_REGULAR_EXPRESSION "workbench-window-tests:pass"
            # [[BPR-0653]]. Raised from 120 s at the Windows station's request.
            # This row sweeps the strip width by width, so its cost grows with
            # the strip's contents: the Windows title row took it from about
            # 83 s to about 105 s there, and in a sequential sweep the 100%
            # scale hit the old bound at 120.03 s and then passed alone. A
            # bound with 15% of headroom reports load as a defect. macOS runs
            # it in about 18 s and Linux in about 24-30 s, so 300 s is far
            # above every platform's real cost while still catching a hang.
            # [[BPR-2527]]. Windows Debug (build 151) reached 300 s at every
            # scale, solo included, before its semantic checks finished. Under
            # the standing Debug timing policy a bounded Debug-only watchdog
            # lets them finish; every other configuration keeps 300 s.
            TIMEOUT "$<IF:$<CONFIG:Debug>,1200,300>"
    )
    # RFC-BPR-0136 ([[BPR-2540]]). With the platform font stretched to 125%:
    # the title row and review bar ([[BPR-2546]]), compact Home
    # ([[BPR-2548]]), Compose review's words and the drawer ([[BPR-2549]]).
    bpr_add_network_isolated_test(
        NAME qt_workbench_window_scale_${bpr_workbench_window_scale}_wide
        COMMAND test_better_pull_review_qt_workbench_window_tests
    )
    set_tests_properties(
        qt_workbench_window_scale_${bpr_workbench_window_scale}_wide
        PROPERTIES
            ENVIRONMENT
                "${bpr_qt_github_common_environment};QT_SCALE_FACTOR=${bpr_workbench_window_scale_factor};BPR_EXPECTED_QT_SCALE=${bpr_workbench_window_scale_factor};BPR_TEST_FONT_STRETCH=125;BPR_QT_RENDER_PATH=${CMAKE_CURRENT_BINARY_DIR}/workbench-window-${bpr_workbench_window_scale}-wide.png"
            PASS_REGULAR_EXPRESSION "workbench-window-tests:pass"
            TIMEOUT "$<IF:$<CONFIG:Debug>,1200,300>"
    )
endforeach()

bpr_add_executable(
    test_better_pull_review_qt_appearance_profile_tests
    appearance_profile_tests.cpp
)

target_link_libraries(
    test_better_pull_review_qt_appearance_profile_tests
    PRIVATE
        BetterPullReview::AdapterQt
)
bpr_enable_hardening(test_better_pull_review_qt_appearance_profile_tests)
bpr_enable_warnings(test_better_pull_review_qt_appearance_profile_tests)

bpr_add_network_isolated_test(
    NAME qt_appearance_profile
    COMMAND test_better_pull_review_qt_appearance_profile_tests
)
set_tests_properties(
    qt_appearance_profile
    PROPERTIES
        ENVIRONMENT "${bpr_qt_github_common_environment}"
        PASS_REGULAR_EXPRESSION "appearance-profile-tests:pass"
        TIMEOUT 60
)

bpr_add_executable(
    test_better_pull_review_qt_bundled_code_font_tests
    bundled_code_font_tests.cpp
)
target_link_libraries(
    test_better_pull_review_qt_bundled_code_font_tests
    PRIVATE
        BetterPullReview::AdapterQt
)
bpr_enable_hardening(test_better_pull_review_qt_bundled_code_font_tests)
bpr_enable_warnings(test_better_pull_review_qt_bundled_code_font_tests)

# [[BPR-1270]]. The bundled default code font.
bpr_add_network_isolated_test(
    NAME qt_bundled_code_font
    COMMAND test_better_pull_review_qt_bundled_code_font_tests
)
set_tests_properties(
    qt_bundled_code_font
    PROPERTIES
        ENVIRONMENT "${bpr_qt_github_common_environment}"
        PASS_REGULAR_EXPRESSION "bundled-code-font-tests:pass"
        TIMEOUT 60
)

bpr_add_executable(
    test_better_pull_review_qt_dif_runtime_tests
    dif_runtime_tests.cpp
)
target_link_libraries(
    test_better_pull_review_qt_dif_runtime_tests
    PRIVATE BetterPullReview::AdapterQt
)
bpr_enable_hardening(test_better_pull_review_qt_dif_runtime_tests)
bpr_enable_warnings(test_better_pull_review_qt_dif_runtime_tests)
bpr_add_network_isolated_test(
    NAME qt_dif_runtime
    COMMAND test_better_pull_review_qt_dif_runtime_tests
)
set_tests_properties(qt_dif_runtime PROPERTIES
    ENVIRONMENT "${bpr_qt_github_common_environment}"
    PASS_REGULAR_EXPRESSION "dif-runtime-tests:pass"
    TIMEOUT 120
)

bpr_add_executable(
    test_better_pull_review_qt_motion_observer_tests
    motion_observer_tests.cpp
)
target_link_libraries(
    test_better_pull_review_qt_motion_observer_tests
    PRIVATE BetterPullReview::AdapterQt
)
bpr_enable_hardening(test_better_pull_review_qt_motion_observer_tests)
bpr_enable_warnings(test_better_pull_review_qt_motion_observer_tests)
bpr_add_network_isolated_test(
    NAME qt_motion_observer
    COMMAND test_better_pull_review_qt_motion_observer_tests
)
set_tests_properties(qt_motion_observer PROPERTIES
    ENVIRONMENT "${bpr_qt_github_common_environment}"
    PASS_REGULAR_EXPRESSION "motion-observer-tests:pass"
    TIMEOUT 60
)

bpr_add_executable(
    test_better_pull_review_qt_diff_axis_tests
    measured_alignment_axis_tests.cpp
)

target_link_libraries(
    test_better_pull_review_qt_diff_axis_tests
    PRIVATE
        BetterPullReview::AdapterQt
)
bpr_enable_hardening(test_better_pull_review_qt_diff_axis_tests)
bpr_enable_warnings(test_better_pull_review_qt_diff_axis_tests)

# 150 is [[BPR-1142]]'s: the recorded block heights hold exactly at a
# fractional scale between the other two.
foreach(bpr_diff_axis_scale IN ITEMS 100 125 150 200)
    if(bpr_diff_axis_scale STREQUAL "100")
        set(bpr_diff_axis_scale_factor "1.0")
    elseif(bpr_diff_axis_scale STREQUAL "125")
        set(bpr_diff_axis_scale_factor "1.25")
    elseif(bpr_diff_axis_scale STREQUAL "150")
        set(bpr_diff_axis_scale_factor "1.5")
    else()
        set(bpr_diff_axis_scale_factor "2.0")
    endif()
    bpr_add_network_isolated_test(
        NAME qt_diff_axis_scale_${bpr_diff_axis_scale}
        COMMAND test_better_pull_review_qt_diff_axis_tests
    )
    set_tests_properties(
        qt_diff_axis_scale_${bpr_diff_axis_scale}
        PROPERTIES
            ENVIRONMENT
                "${bpr_qt_github_common_environment};QT_SCALE_FACTOR=${bpr_diff_axis_scale_factor};BPR_EXPECTED_QT_SCALE=${bpr_diff_axis_scale_factor};BPR_QT_DIFF_AXIS_RENDER_PATH=${CMAKE_CURRENT_BINARY_DIR}/diff-axis-pane-${bpr_diff_axis_scale}.png"
            PASS_REGULAR_EXPRESSION "measured-alignment-axis-tests:pass"
            TIMEOUT 120
    )
endforeach()

# [[BPR-2317]]. One block too long to lay out whole within the input target.
bpr_add_executable(
    test_better_pull_review_qt_diff_long_block_measurement_tests
    diff_long_block_measurement_tests.cpp
)
target_link_libraries(
    test_better_pull_review_qt_diff_long_block_measurement_tests
    PRIVATE
        BetterPullReview::AdapterQt
)
bpr_enable_hardening(test_better_pull_review_qt_diff_long_block_measurement_tests)
bpr_enable_warnings(test_better_pull_review_qt_diff_long_block_measurement_tests)
bpr_add_network_isolated_test(
    NAME qt_diff_long_block_measurement
    COMMAND test_better_pull_review_qt_diff_long_block_measurement_tests
)
set_tests_properties(
    qt_diff_long_block_measurement
    PROPERTIES
        ENVIRONMENT "${bpr_qt_github_common_environment}"
        PASS_REGULAR_EXPRESSION "diff-long-block-measurement:pass"
        RUN_SERIAL TRUE
        TIMEOUT 240
)

bpr_add_executable(
    test_better_pull_review_qt_review_queue_tests
    review_queue_tests.cpp
)

target_link_libraries(
    test_better_pull_review_qt_review_queue_tests
    PRIVATE
        BetterPullReview::AdapterQt
)
bpr_enable_hardening(test_better_pull_review_qt_review_queue_tests)
bpr_enable_warnings(test_better_pull_review_qt_review_queue_tests)

bpr_add_network_isolated_test(
    NAME qt_review_queue
    COMMAND test_better_pull_review_qt_review_queue_tests
)
set_tests_properties(
    qt_review_queue
    PROPERTIES
        ENVIRONMENT "${bpr_qt_github_common_environment}"
)

if(BPR_BUILD_AGENT_INTEGRATIONS) # [[BPR-1179]]
bpr_add_executable(
    test_better_pull_review_qt_review_draft_editor_tests
    review_draft_editor_tests.cpp
)

target_link_libraries(
    test_better_pull_review_qt_review_draft_editor_tests
    PRIVATE
        BetterPullReview::AdapterQt
)
bpr_enable_hardening(test_better_pull_review_qt_review_draft_editor_tests)
bpr_enable_warnings(test_better_pull_review_qt_review_draft_editor_tests)

bpr_add_network_isolated_test(
    NAME qt_review_draft_editor
    COMMAND test_better_pull_review_qt_review_draft_editor_tests
)
set_tests_properties(
    qt_review_draft_editor
    PROPERTIES
        ENVIRONMENT "${bpr_qt_github_common_environment}"
        PASS_REGULAR_EXPRESSION "review-draft-editor-tests:pass"
)
endif()

# The finding queue sits beside the draft editor and is proven the same way:
# it holds no provider, no endpoint, and no store, so an intent naming one
# exact finding is the only thing that can leave it.
bpr_add_executable(
    test_better_pull_review_qt_finding_queue_view_tests
    finding_queue_view_tests.cpp
)

target_link_libraries(
    test_better_pull_review_qt_finding_queue_view_tests
    PRIVATE
        BetterPullReview::AdapterQt
)
bpr_enable_hardening(test_better_pull_review_qt_finding_queue_view_tests)
bpr_enable_warnings(test_better_pull_review_qt_finding_queue_view_tests)

bpr_add_network_isolated_test(
    NAME qt_finding_queue_view
    COMMAND test_better_pull_review_qt_finding_queue_view_tests
)
set_tests_properties(
    qt_finding_queue_view
    PROPERTIES
        ENVIRONMENT "${bpr_qt_github_common_environment}"
        PASS_REGULAR_EXPRESSION "finding-queue-view-tests:pass"
        TIMEOUT 120
)

bpr_add_executable(
    test_better_pull_review_qt_defect_card_tests
    defect_card_tests.cpp
)

target_link_libraries(
    test_better_pull_review_qt_defect_card_tests
    PRIVATE
        BetterPullReview::AdapterQt
)
bpr_enable_hardening(test_better_pull_review_qt_defect_card_tests)
bpr_enable_warnings(test_better_pull_review_qt_defect_card_tests)

bpr_add_network_isolated_test(
    NAME qt_defect_card
    COMMAND test_better_pull_review_qt_defect_card_tests
)
set_tests_properties(
    qt_defect_card
    PROPERTIES
        ENVIRONMENT "${bpr_qt_github_common_environment}"
)

bpr_add_executable(
    test_better_pull_review_qt_review_landing_model_tests
    review_landing_model_tests.cpp
)

target_link_libraries(
    test_better_pull_review_qt_review_landing_model_tests
    PRIVATE
        BetterPullReview::AdapterQt
)
bpr_enable_hardening(test_better_pull_review_qt_review_landing_model_tests)
bpr_enable_warnings(test_better_pull_review_qt_review_landing_model_tests)

bpr_add_network_isolated_test(
    NAME qt_review_landing_model
    COMMAND test_better_pull_review_qt_review_landing_model_tests
)
set_tests_properties(
    qt_review_landing_model
    PROPERTIES
        ENVIRONMENT "${bpr_qt_github_common_environment}"
)

# [[BPR-0776]]. Home's state panels, one row anatomy, sticky headers, empty
# states and the Resume row action, at the three registered scales.
bpr_add_executable(test_better_pull_review_qt_home_list_tests home_list_tests.cpp)
target_link_libraries(test_better_pull_review_qt_home_list_tests PRIVATE BetterPullReview::AdapterQt)
bpr_enable_hardening(test_better_pull_review_qt_home_list_tests)
bpr_enable_warnings(test_better_pull_review_qt_home_list_tests)
foreach(bpr_home_list_scale IN ITEMS 100 125 200)
    if(bpr_home_list_scale STREQUAL "100")
        set(bpr_home_list_scale_factor "1.0")
    elseif(bpr_home_list_scale STREQUAL "125")
        set(bpr_home_list_scale_factor "1.25")
    else()
        set(bpr_home_list_scale_factor "2.0")
    endif()
    bpr_add_network_isolated_test(
        NAME qt_home_list_scale_${bpr_home_list_scale}
        COMMAND test_better_pull_review_qt_home_list_tests "${CMAKE_CURRENT_BINARY_DIR}/home-list-${bpr_home_list_scale}.png"
    )
    set_tests_properties(
        qt_home_list_scale_${bpr_home_list_scale}
        PROPERTIES
            ENVIRONMENT
                "${bpr_qt_github_common_environment};QT_SCALE_FACTOR=${bpr_home_list_scale_factor};BPR_EXPECTED_QT_SCALE=${bpr_home_list_scale_factor}"
            PASS_REGULAR_EXPRESSION "home-list-tests:pass"
            TIMEOUT 120
    )
endforeach()

# [[BPR-1345]] v003. The shared question before a deletion in the compose
# flow: structure, keys, the comment's box, and its red in the four themes.
bpr_add_executable(test_better_pull_review_qt_destructive_question_tests destructive_question_tests.cpp)
target_link_libraries(test_better_pull_review_qt_destructive_question_tests PRIVATE BetterPullReview::AdapterQt)
bpr_enable_hardening(test_better_pull_review_qt_destructive_question_tests)
bpr_enable_warnings(test_better_pull_review_qt_destructive_question_tests)
foreach(scale IN ITEMS 100 200)
    math(EXPR scale_factor "${scale} / 100")
    bpr_add_network_isolated_test(NAME qt_destructive_question_scale_${scale}
        COMMAND test_better_pull_review_qt_destructive_question_tests)
    set_tests_properties(qt_destructive_question_scale_${scale} PROPERTIES
        ENVIRONMENT "${bpr_qt_github_common_environment};QT_SCALE_FACTOR=${scale_factor}"
        PASS_REGULAR_EXPRESSION "destructive-question:pass")
endforeach()

# PR-scoped editor mechanics, independent of provider effects.
bpr_add_executable(test_better_pull_review_qt_review_submission_editor_tests review_submission_editor_tests.cpp)
target_link_libraries(test_better_pull_review_qt_review_submission_editor_tests PRIVATE BetterPullReview::AdapterQt)
bpr_enable_hardening(test_better_pull_review_qt_review_submission_editor_tests)
bpr_enable_warnings(test_better_pull_review_qt_review_submission_editor_tests)
foreach(scale IN ITEMS 100 125 200)
    math(EXPR scale_integer "${scale} / 100")
    if(scale EQUAL 125)
        set(scale_factor "1.25")
    else()
        set(scale_factor "${scale_integer}")
    endif()
    bpr_add_network_isolated_test(NAME qt_review_submission_editor_scale_${scale}
        COMMAND test_better_pull_review_qt_review_submission_editor_tests "${CMAKE_CURRENT_BINARY_DIR}/review-submission-editor-${scale}.png")
    set_tests_properties(qt_review_submission_editor_scale_${scale} PROPERTIES
        ENVIRONMENT "${bpr_qt_github_common_environment};QT_SCALE_FACTOR=${scale_factor}"
        PASS_REGULAR_EXPRESSION "review-submission-editor:pass")
endforeach()

bpr_add_executable(
    test_better_pull_review_qt_settings_effect_boundary_tests
    settings_effect_boundary_tests.cpp
)
target_link_libraries(
    test_better_pull_review_qt_settings_effect_boundary_tests
    PRIVATE BetterPullReview::AdapterQt
)
bpr_enable_hardening(test_better_pull_review_qt_settings_effect_boundary_tests)
bpr_enable_warnings(test_better_pull_review_qt_settings_effect_boundary_tests)
bpr_add_network_isolated_test(
    NAME qt_settings_effect_boundary
    COMMAND test_better_pull_review_qt_settings_effect_boundary_tests
)
set_tests_properties(
    qt_settings_effect_boundary
    PROPERTIES
        ENVIRONMENT "${bpr_qt_github_common_environment}"
        PASS_REGULAR_EXPRESSION "settings-effect-boundary-tests:pass"
        TIMEOUT 120
)

bpr_add_executable(test_better_pull_review_qt_profiles_settings_panel_tests profiles_settings_panel_tests.cpp)
target_link_libraries(test_better_pull_review_qt_profiles_settings_panel_tests PRIVATE BetterPullReview::AdapterQt)
bpr_enable_hardening(test_better_pull_review_qt_profiles_settings_panel_tests)
bpr_enable_warnings(test_better_pull_review_qt_profiles_settings_panel_tests)
bpr_add_network_isolated_test(NAME qt_profiles_settings_panel COMMAND test_better_pull_review_qt_profiles_settings_panel_tests)
set_tests_properties(qt_profiles_settings_panel PROPERTIES ENVIRONMENT "${bpr_qt_github_common_environment}" TIMEOUT 60)

# [[BPR-0779]]. RFC-BPR-0032 A8, RFC-BPR-0033 B5 and RFC-BPR-0034 C6's
# four-appearance, four-scale rendered and reachable course for the Accounts
# page, Home, the Profiles sheet and the Appearance page.
#
# Built rather than extended. The three criteria each speak of extending "the
# existing four-appearance, four-scale capture course"; there was none. The four
# appearances were iterated inside individual translation units, and the
# registered scale variants were 100, 125 and 200 everywhere except
# qt_settings_window, which alone carried 150. This is the first registration at
# all four scales for these surfaces.
#
# Captures are written only when BPR_SURFACE_CAPTURE_DIR names a directory, which
# is the gating convention BPR_SETTINGS_RENDER_ROOT and BPR_HOME_CAPTURE_DIR
# already use: an ordinary run writes nothing and stays fast, while every
# composition assertion still runs.
bpr_add_executable(
    test_better_pull_review_qt_surface_capture_course_tests
    surface_capture_course_tests.cpp
)
target_link_libraries(
    test_better_pull_review_qt_surface_capture_course_tests
    PRIVATE
        BetterPullReview::AdapterQt
)
bpr_enable_hardening(test_better_pull_review_qt_surface_capture_course_tests)
bpr_enable_warnings(test_better_pull_review_qt_surface_capture_course_tests)

foreach(bpr_surface_capture_scale IN ITEMS 100 125 150 200)
    math(EXPR bpr_surface_capture_whole "${bpr_surface_capture_scale} / 100")
    math(EXPR bpr_surface_capture_fraction "${bpr_surface_capture_scale} % 100")
    set(bpr_surface_capture_factor
        "${bpr_surface_capture_whole}.${bpr_surface_capture_fraction}"
    )
    bpr_add_network_isolated_test(
        NAME qt_surface_capture_course_scale_${bpr_surface_capture_scale}
        COMMAND test_better_pull_review_qt_surface_capture_course_tests
    )
    set_tests_properties(
        qt_surface_capture_course_scale_${bpr_surface_capture_scale}
        PROPERTIES
            ENVIRONMENT
                "${bpr_qt_github_common_environment};QT_SCALE_FACTOR=${bpr_surface_capture_factor};BPR_EXPECTED_QT_SCALE=${bpr_surface_capture_factor}"
            PASS_REGULAR_EXPRESSION "surface-capture-course-tests:pass"
            TIMEOUT 600
    )
endforeach()

bpr_add_executable(test_better_pull_review_markdown_body_view_tests markdown_body_view_tests.cpp)
target_link_libraries(test_better_pull_review_markdown_body_view_tests PRIVATE BetterPullReview::AdapterQt)
bpr_enable_hardening(test_better_pull_review_markdown_body_view_tests)
bpr_enable_warnings(test_better_pull_review_markdown_body_view_tests)
foreach(markdown_scale IN ITEMS 1.0 1.25 2.0)
    string(REPLACE "." "_" markdown_suffix "${markdown_scale}")
    bpr_add_network_isolated_test(
        NAME "qt_markdown_body_${markdown_suffix}"
        COMMAND test_better_pull_review_markdown_body_view_tests
    )
    set_tests_properties("qt_markdown_body_${markdown_suffix}" PROPERTIES
        ENVIRONMENT "${bpr_qt_github_common_environment};QT_SCALE_FACTOR=${markdown_scale};BPR_MARKDOWN_RENDER_DIR=${CMAKE_CURRENT_BINARY_DIR}/markdown-${markdown_suffix}"
        TIMEOUT 30
    )
endforeach()

# The Markdown readers mark the keyboard's link with the window's focus ring,
# never a text selection, and one click follows a link whatever is selected:
# a comment's body, a report drawn as its Markdown and a code box's header,
# at 1.0, 1.25 and 2.0 scale.
bpr_add_executable(test_better_pull_review_markdown_link_mark_tests markdown_link_mark_tests.cpp)
target_link_libraries(test_better_pull_review_markdown_link_mark_tests PRIVATE BetterPullReview::AdapterQt BetterPullReview::Application)
bpr_enable_hardening(test_better_pull_review_markdown_link_mark_tests)
bpr_enable_warnings(test_better_pull_review_markdown_link_mark_tests)
foreach(bpr_markdown_link_mark_scale IN ITEMS 100 125 200)
    math(EXPR bpr_markdown_link_mark_whole "${bpr_markdown_link_mark_scale} / 100")
    math(EXPR bpr_markdown_link_mark_fraction "${bpr_markdown_link_mark_scale} % 100")
    bpr_add_network_isolated_test(NAME qt_markdown_link_mark_scale_${bpr_markdown_link_mark_scale} COMMAND test_better_pull_review_markdown_link_mark_tests)
    set_tests_properties(
        qt_markdown_link_mark_scale_${bpr_markdown_link_mark_scale}
        PROPERTIES
            ENVIRONMENT "${bpr_qt_github_common_environment};QT_SCALE_FACTOR=${bpr_markdown_link_mark_whole}.${bpr_markdown_link_mark_fraction}"
            PASS_REGULAR_EXPRESSION "markdown-link-mark-tests:pass"
            TIMEOUT 60
    )
endforeach()

# RFC-BPR-0128 (review, 2026-11-14). A report's page loads no resource.
bpr_add_executable(test_better_pull_review_agent_report_view_tests agent_report_view_tests.cpp)
target_link_libraries(test_better_pull_review_agent_report_view_tests PRIVATE BetterPullReview::AdapterQt)
bpr_enable_hardening(test_better_pull_review_agent_report_view_tests)
bpr_enable_warnings(test_better_pull_review_agent_report_view_tests)
bpr_add_network_isolated_test(NAME qt_agent_report_view COMMAND test_better_pull_review_agent_report_view_tests)
set_tests_properties(qt_agent_report_view PROPERTIES
    ENVIRONMENT "${bpr_qt_github_common_environment}"
    PASS_REGULAR_EXPRESSION "AGENT_REPORT_VIEW_OK"
    TIMEOUT 60
)

# [[BPR-2171]]. A closed note's preview: words, block tokens, ellipsis.
bpr_add_executable(test_better_pull_review_conversation_preview_tests conversation_preview_tests.cpp)
target_link_libraries(test_better_pull_review_conversation_preview_tests PRIVATE BetterPullReview::AdapterQt)
bpr_enable_hardening(test_better_pull_review_conversation_preview_tests)
bpr_enable_warnings(test_better_pull_review_conversation_preview_tests)
bpr_add_network_isolated_test(NAME qt_conversation_preview COMMAND test_better_pull_review_conversation_preview_tests)
set_tests_properties(qt_conversation_preview PROPERTIES
    ENVIRONMENT "${bpr_qt_github_common_environment}"
    PASS_REGULAR_EXPRESSION "CONVERSATION_PREVIEW_OK"
    TIMEOUT 60
)

# [[BPR-1543]]. GitHub parity: comments, line breaks, alerts and footnotes,
# compared with GitHub's own rendering of each fixture.
bpr_add_executable(test_better_pull_review_markdown_github_tests markdown_github_tests.cpp)
target_link_libraries(test_better_pull_review_markdown_github_tests PRIVATE BetterPullReview::AdapterQt)
target_compile_definitions(test_better_pull_review_markdown_github_tests PRIVATE
    "BPR_MARKDOWN_PARITY_FIXTURES=\"${PROJECT_SOURCE_DIR}/tests/fixtures/markdown/github-parity-v1\"")
bpr_enable_hardening(test_better_pull_review_markdown_github_tests)
bpr_enable_warnings(test_better_pull_review_markdown_github_tests)
foreach(markdown_scale IN ITEMS 1.0 1.25 2.0)
    string(REPLACE "." "_" markdown_suffix "${markdown_scale}")
    bpr_add_network_isolated_test(
        NAME "qt_markdown_github_${markdown_suffix}"
        COMMAND test_better_pull_review_markdown_github_tests
    )
    set_tests_properties("qt_markdown_github_${markdown_suffix}" PROPERTIES
        ENVIRONMENT "${bpr_qt_github_common_environment};QT_SCALE_FACTOR=${markdown_scale};BPR_MARKDOWN_RENDER_DIR=${CMAKE_CURRENT_BINARY_DIR}/markdown-github-${markdown_suffix}"
        PASS_REGULAR_EXPRESSION "markdown-github-tests:pass"
        TIMEOUT 60
    )
endforeach()

# [[BPR-1793]]. cmark-gfm's GFM spec, extensions and regression examples,
# compared with the reader as a ratchet over the listed known differences.
bpr_add_executable(test_better_pull_review_markdown_cmark_spec_tests markdown_cmark_spec_tests.cpp)
target_link_libraries(test_better_pull_review_markdown_cmark_spec_tests PRIVATE BetterPullReview::AdapterQt)
target_compile_definitions(test_better_pull_review_markdown_cmark_spec_tests PRIVATE
    "BPR_CMARK_SPEC_FIXTURES=\"${PROJECT_SOURCE_DIR}/tests/fixtures/markdown/cmark-gfm-spec-v1\"")
bpr_enable_hardening(test_better_pull_review_markdown_cmark_spec_tests)
bpr_enable_warnings(test_better_pull_review_markdown_cmark_spec_tests)
bpr_add_network_isolated_test(
    NAME "qt_markdown_cmark_spec"
    COMMAND test_better_pull_review_markdown_cmark_spec_tests
)
set_tests_properties("qt_markdown_cmark_spec" PROPERTIES
    ENVIRONMENT "${bpr_qt_github_common_environment}"
    PASS_REGULAR_EXPRESSION "markdown-cmark-spec-tests:pass"
    TIMEOUT 120
)

# [[BPR-1544]]. GitHub parity: details, the sanitised HTML subset (with
# hostile-HTML courses) and emoji shortcodes, compared with GitHub's rendering.
bpr_add_executable(test_better_pull_review_markdown_github_html_tests markdown_github_html_tests.cpp)
target_link_libraries(test_better_pull_review_markdown_github_html_tests PRIVATE BetterPullReview::AdapterQt)
target_compile_definitions(test_better_pull_review_markdown_github_html_tests PRIVATE
    "BPR_MARKDOWN_PARITY_FIXTURES=\"${PROJECT_SOURCE_DIR}/tests/fixtures/markdown/github-parity-v1\"")
bpr_enable_hardening(test_better_pull_review_markdown_github_html_tests)
bpr_enable_warnings(test_better_pull_review_markdown_github_html_tests)
foreach(markdown_scale IN ITEMS 1.0 1.25 2.0)
    string(REPLACE "." "_" markdown_suffix "${markdown_scale}")
    bpr_add_network_isolated_test(
        NAME "qt_markdown_github_html_${markdown_suffix}"
        COMMAND test_better_pull_review_markdown_github_html_tests
    )
    set_tests_properties("qt_markdown_github_html_${markdown_suffix}" PROPERTIES
        ENVIRONMENT "${bpr_qt_github_common_environment};QT_SCALE_FACTOR=${markdown_scale};BPR_MARKDOWN_RENDER_DIR=${CMAKE_CURRENT_BINARY_DIR}/markdown-github-html-${markdown_suffix}"
        PASS_REGULAR_EXPRESSION "markdown-github-html-tests:pass"
        TIMEOUT 120
    )
endforeach()

bpr_add_executable(test_better_pull_review_composed_markdown_tests composed_markdown_tests.cpp)
target_link_libraries(test_better_pull_review_composed_markdown_tests PRIVATE BetterPullReview::AdapterQt)
bpr_enable_hardening(test_better_pull_review_composed_markdown_tests)
bpr_enable_warnings(test_better_pull_review_composed_markdown_tests)
foreach(scale IN ITEMS 1.0 1.25 2.0)
    string(REPLACE "." "_" scale_id "${scale}")
    bpr_add_network_isolated_test(NAME qt_composed_markdown_${scale_id} COMMAND test_better_pull_review_composed_markdown_tests)
    set_tests_properties(qt_composed_markdown_${scale_id} PROPERTIES ENVIRONMENT "${bpr_qt_github_common_environment};QT_SCALE_FACTOR=${scale};BPR_MARKDOWN_RENDER_DIR=${CMAKE_CURRENT_BINARY_DIR}/composed-markdown-${scale_id}" TIMEOUT 60)
endforeach()

bpr_add_network_isolated_test(NAME qt_discuss_comment_bodies COMMAND test_better_pull_review_composed_markdown_tests --discuss-bodies)
set_tests_properties(qt_discuss_comment_bodies PROPERTIES
    ENVIRONMENT "${bpr_qt_github_common_environment};QT_SCALE_FACTOR=1.0;BPR_MARKDOWN_RENDER_DIR=${CMAKE_CURRENT_BINARY_DIR}/discuss-comment-bodies"
    PASS_REGULAR_EXPRESSION "discuss-bodies:pass"
    TIMEOUT 60
)

bpr_add_network_isolated_test(NAME qt_public_preview_conversation COMMAND test_better_pull_review_qt_anonymous_public_preview_tests --conversation-only)
set_tests_properties(qt_public_preview_conversation PROPERTIES ENVIRONMENT "${bpr_qt_github_common_environment};QT_SCALE_FACTOR=1.0;BPR_EXPECTED_QT_SCALE=1.0" TIMEOUT 30)

# [[BPR-2051]]. Enhance on a draft comment and a note.
bpr_add_executable(test_enhance_control enhance_control_tests.cpp)
target_link_libraries(test_enhance_control PRIVATE BetterPullReview::AdapterQt)
bpr_enable_hardening(test_enhance_control)
bpr_enable_warnings(test_enhance_control)
bpr_add_network_isolated_test(NAME qt_enhance_control COMMAND test_enhance_control)
set_tests_properties(qt_enhance_control PROPERTIES ENVIRONMENT "${bpr_qt_github_common_environment}" TIMEOUT 30)

bpr_add_executable(test_scoped_prose_editor scoped_prose_editor_tests.cpp)
target_link_libraries(test_scoped_prose_editor PRIVATE BetterPullReview::AdapterQt)
bpr_enable_hardening(test_scoped_prose_editor)
bpr_enable_warnings(test_scoped_prose_editor)
bpr_add_network_isolated_test(NAME qt_scoped_prose_editor COMMAND test_scoped_prose_editor)
set_tests_properties(qt_scoped_prose_editor PROPERTIES ENVIRONMENT "${bpr_qt_github_common_environment}" TIMEOUT 30)

bpr_add_executable(test_review_tour_publication_working review_tour_publication_working_tests.cpp) # [[BPR-1782]]
target_link_libraries(test_review_tour_publication_working PRIVATE BetterPullReview::AdapterQt)
bpr_enable_hardening(test_review_tour_publication_working)
bpr_enable_warnings(test_review_tour_publication_working)
bpr_add_network_isolated_test(NAME qt_review_tour_publication_working COMMAND test_review_tour_publication_working)
set_tests_properties(qt_review_tour_publication_working PROPERTIES ENVIRONMENT "${bpr_qt_github_common_environment}" PASS_REGULAR_EXPRESSION "review-tour-publication-working:pass" TIMEOUT 30)

bpr_add_executable(test_review_tour_agent_help review_tour_agent_help_tests.cpp) # [[BPR-1878]]
target_link_libraries(test_review_tour_agent_help PRIVATE BetterPullReview::AdapterQt)
bpr_enable_hardening(test_review_tour_agent_help)
bpr_enable_warnings(test_review_tour_agent_help)
bpr_add_network_isolated_test(NAME qt_review_tour_agent_help COMMAND test_review_tour_agent_help)
set_tests_properties(qt_review_tour_agent_help PROPERTIES ENVIRONMENT "${bpr_qt_github_common_environment}" PASS_REGULAR_EXPRESSION "review-tour-agent-help:pass" TIMEOUT 30)
bpr_add_executable(test_agent_footer agent_footer_tests.cpp) # [[BPR-2051]]: the picker left the drawers for the window's footer
target_link_libraries(test_agent_footer PRIVATE BetterPullReview::AdapterQt)
bpr_enable_hardening(test_agent_footer)
bpr_enable_warnings(test_agent_footer)
bpr_add_network_isolated_test(NAME qt_agent_footer COMMAND test_agent_footer)
set_tests_properties(qt_agent_footer PROPERTIES ENVIRONMENT "${bpr_qt_github_common_environment}" PASS_REGULAR_EXPRESSION "agent-footer:pass" TIMEOUT 60)
# Owner request 2026-11-12: Tab inserts the highlighted `/skill` completion.
bpr_add_executable(test_skill_completion_keys skill_completion_keys_tests.cpp)
target_link_libraries(test_skill_completion_keys PRIVATE BetterPullReview::AdapterQt)
# Keys go in through QWindowSystemInterface, as the workbench course's do.
target_include_directories(test_skill_completion_keys SYSTEM PRIVATE
    "${bpr_qtgui_private_headers}" "${bpr_qtgui_private_headers}/QtGui")
bpr_enable_hardening(test_skill_completion_keys)
bpr_enable_warnings(test_skill_completion_keys)
bpr_add_network_isolated_test(NAME qt_skill_completion_keys COMMAND test_skill_completion_keys)
set_tests_properties(qt_skill_completion_keys PROPERTIES ENVIRONMENT "${bpr_qt_github_common_environment}" PASS_REGULAR_EXPRESSION "skill-completion-keys:pass" TIMEOUT 60)
bpr_add_executable(test_agent_finding_cards_retained agent_finding_cards_retained_tests.cpp)
target_link_libraries(test_agent_finding_cards_retained PRIVATE BetterPullReview::AdapterQt)
bpr_enable_hardening(test_agent_finding_cards_retained)
bpr_enable_warnings(test_agent_finding_cards_retained)
bpr_add_network_isolated_test(NAME qt_agent_finding_cards_retained COMMAND test_agent_finding_cards_retained)
set_tests_properties(qt_agent_finding_cards_retained PROPERTIES ENVIRONMENT "${bpr_qt_github_common_environment}" PASS_REGULAR_EXPRESSION "agent-finding-cards-retained:pass" TIMEOUT 60)
# [[BPR-2236]]. A finding, verdict or label wears one theme role in the Agent
# tab and on the report page.
bpr_add_executable(test_agent_tone_colours agent_tone_colours_tests.cpp)
target_link_libraries(test_agent_tone_colours PRIVATE BetterPullReview::AdapterQt)
bpr_enable_hardening(test_agent_tone_colours)
bpr_enable_warnings(test_agent_tone_colours)
bpr_add_network_isolated_test(NAME qt_agent_tone_colours COMMAND test_agent_tone_colours)
set_tests_properties(qt_agent_tone_colours PROPERTIES ENVIRONMENT "${bpr_qt_github_common_environment}" PASS_REGULAR_EXPRESSION "agent-tone-colours:pass" TIMEOUT 60)
# Owner report 2026-11-10, after BPR-2052: a stored answer's finding cards and
# their states come back after a restart. The restore decoder is an agent
# integration.
if(BPR_BUILD_AGENT_INTEGRATIONS)
    bpr_add_executable(test_agent_finding_cards_restart agent_finding_cards_restart_tests.cpp)
    # [[BPR-2205]]. An owner-private scratch root (tests/support/scratch_directory.hpp).
    target_link_libraries(test_agent_finding_cards_restart PRIVATE BetterPullReview::AdapterQt BetterPullReview::Application BetterPullReview::AdapterSQLite BetterPullReview::Platform $<$<PLATFORM_ID:Windows>:Advapi32>)
    bpr_enable_hardening(test_agent_finding_cards_restart)
    bpr_enable_warnings(test_agent_finding_cards_restart)
    # [[BPR-2215]]. The agent setup store opens outside an AppContainer, as
    # sqlite_agent_setup_storage does; contained on Windows its restart reads
    # nothing back (measured at cb200dfa9).
    bpr_add_network_isolated_test(NAME qt_agent_finding_cards_restart WINDOWS_UNCONTAINED COMMAND test_agent_finding_cards_restart)
    set_tests_properties(qt_agent_finding_cards_restart PROPERTIES ENVIRONMENT "${bpr_qt_github_common_environment}" PASS_REGULAR_EXPRESSION "agent-finding-cards-restart:pass" TIMEOUT 60)
    # [[BPR-2305]]. A Codex turn through a sandbox launcher in the Agent tab.
    bpr_add_executable(test_agent_codex_launcher_turn agent_codex_launcher_turn_tests.cpp)
    target_link_libraries(test_agent_codex_launcher_turn PRIVATE BetterPullReview::AdapterQt BetterPullReview::Application)
    bpr_enable_hardening(test_agent_codex_launcher_turn)
    bpr_enable_warnings(test_agent_codex_launcher_turn)
    bpr_add_network_isolated_test(NAME qt_agent_codex_launcher_turn COMMAND test_agent_codex_launcher_turn)
    set_tests_properties(qt_agent_codex_launcher_turn PROPERTIES ENVIRONMENT "${bpr_qt_github_common_environment}" PASS_REGULAR_EXPRESSION "agent-codex-launcher-turn:pass" TIMEOUT 60)
    # RFC-BPR-0134 ([[BPR-2485]]). The failure card's Fix row, Try this fix and Keep this fix.
    bpr_add_executable(test_agent_turn_fix agent_turn_fix_tests.cpp)
    target_link_libraries(test_agent_turn_fix PRIVATE BetterPullReview::AdapterQt BetterPullReview::Application)
    bpr_enable_hardening(test_agent_turn_fix)
    bpr_enable_warnings(test_agent_turn_fix)
    bpr_add_network_isolated_test(NAME qt_agent_turn_fix COMMAND test_agent_turn_fix)
    set_tests_properties(qt_agent_turn_fix PROPERTIES ENVIRONMENT "${bpr_qt_github_common_environment}" PASS_REGULAR_EXPRESSION "agent-turn-fix:pass" TIMEOUT 60)
    # [[BPR-2498]]. Fetch the full head on the card of a question over the per-file limit.
    bpr_add_executable(test_agent_full_head_fetch agent_full_head_fetch_tests.cpp)
    target_link_libraries(test_agent_full_head_fetch PRIVATE BetterPullReview::AdapterQt BetterPullReview::Application)
    bpr_enable_hardening(test_agent_full_head_fetch)
    bpr_enable_warnings(test_agent_full_head_fetch)
    bpr_add_network_isolated_test(NAME qt_agent_full_head_fetch COMMAND test_agent_full_head_fetch)
    set_tests_properties(qt_agent_full_head_fetch PROPERTIES ENVIRONMENT "${bpr_qt_github_common_environment}" PASS_REGULAR_EXPRESSION "agent-full-head-fetch:pass" TIMEOUT 60)
    # [[BPR-2241]]. A restored report's byline says how its turn ended.
    bpr_add_executable(test_agent_restored_byline agent_restored_byline_tests.cpp)
    target_link_libraries(test_agent_restored_byline PRIVATE BetterPullReview::AdapterQt BetterPullReview::Application)
    bpr_enable_hardening(test_agent_restored_byline)
    bpr_enable_warnings(test_agent_restored_byline)
    bpr_add_network_isolated_test(NAME qt_agent_restored_byline COMMAND test_agent_restored_byline)
    set_tests_properties(qt_agent_restored_byline PROPERTIES ENVIRONMENT "${bpr_qt_github_common_environment}" PASS_REGULAR_EXPRESSION "agent-restored-byline:pass" TIMEOUT 60)
    # [[BPR-2297]]. A report attachment's title is whole or shortened on
    # whole lines, at 1.0, 1.25 and 2.0 scale.
    bpr_add_executable(test_report_attachment_title report_attachment_title_tests.cpp)
    target_link_libraries(test_report_attachment_title PRIVATE BetterPullReview::AdapterQt BetterPullReview::Application)
    bpr_enable_hardening(test_report_attachment_title)
    bpr_enable_warnings(test_report_attachment_title)
    foreach(bpr_report_title_scale IN ITEMS 100 125 200)
        math(EXPR bpr_report_title_whole "${bpr_report_title_scale} / 100")
        math(EXPR bpr_report_title_fraction "${bpr_report_title_scale} % 100")
        bpr_add_network_isolated_test(NAME qt_report_attachment_title_scale_${bpr_report_title_scale} COMMAND test_report_attachment_title)
        set_tests_properties(
            qt_report_attachment_title_scale_${bpr_report_title_scale}
            PROPERTIES
                ENVIRONMENT "${bpr_qt_github_common_environment};QT_SCALE_FACTOR=${bpr_report_title_whole}.${bpr_report_title_fraction}"
                PASS_REGULAR_EXPRESSION "report-attachment-title:pass"
                TIMEOUT 60
        )
    endforeach()
    # [[BPR-2331]]. A report turn shows its summary, not its finding cards;
    # the summary is whole at 1.0, 1.25 and 2.0 scale.
    bpr_add_executable(test_agent_report_summary agent_report_summary_tests.cpp)
    target_link_libraries(test_agent_report_summary PRIVATE BetterPullReview::AdapterQt BetterPullReview::Application)
    bpr_enable_hardening(test_agent_report_summary)
    bpr_enable_warnings(test_agent_report_summary)
    foreach(bpr_report_summary_scale IN ITEMS 100 125 200)
        math(EXPR bpr_report_summary_whole "${bpr_report_summary_scale} / 100")
        math(EXPR bpr_report_summary_fraction "${bpr_report_summary_scale} % 100")
        bpr_add_network_isolated_test(NAME qt_agent_report_summary_scale_${bpr_report_summary_scale} COMMAND test_agent_report_summary)
        set_tests_properties(
            qt_agent_report_summary_scale_${bpr_report_summary_scale}
            PROPERTIES
                ENVIRONMENT "${bpr_qt_github_common_environment};QT_SCALE_FACTOR=${bpr_report_summary_whole}.${bpr_report_summary_fraction}"
                PASS_REGULAR_EXPRESSION "agent-report-summary:pass"
                TIMEOUT 60
        )
    endforeach()
    if(APPLE)
        # The same course as the owner's window draws it: Cocoa, the macOS
        # style, the system font, at the display's own scale, every window
        # kept off screen (native_look_startup.cpp). The macOS style gives a
        # push button a layout rect smaller than the button, and the legend's
        # rows, laid out by it, each stood over the next; the rows above run
        # offscreen under Fusion, which has no such rect, and passed.
        bpr_add_network_isolated_test(NAME qt_agent_report_summary_native_look COMMAND test_agent_report_summary)
        set_tests_properties(
            qt_agent_report_summary_native_look
            PROPERTIES
                ENVIRONMENT "QT_QPA_PLATFORM=cocoa;QT_MAC_DISABLE_FOREGROUND_APPLICATION_TRANSFORM=1;BPR_NATIVE_LOOK=1"
                PASS_REGULAR_EXPRESSION "agent-report-summary:pass"
                TIMEOUT 120
        )
    endif()
    # [[BPR-2337]]. The item side chat belongs to its document tab; in it and
    # the tour's side chat Send stands as the Agent tab's, at 1.0 and 2.0.
    bpr_add_executable(test_side_chat_tab_and_send side_chat_tab_and_send_tests.cpp)
    target_link_libraries(test_side_chat_tab_and_send PRIVATE BetterPullReview::AdapterQt BetterPullReview::Application)
    bpr_enable_hardening(test_side_chat_tab_and_send)
    bpr_enable_warnings(test_side_chat_tab_and_send)
    foreach(bpr_side_chat_send_scale IN ITEMS 100 200)
        math(EXPR bpr_side_chat_send_whole "${bpr_side_chat_send_scale} / 100")
        math(EXPR bpr_side_chat_send_fraction "${bpr_side_chat_send_scale} % 100")
        bpr_add_network_isolated_test(NAME qt_side_chat_tab_and_send_scale_${bpr_side_chat_send_scale} COMMAND test_side_chat_tab_and_send)
        set_tests_properties(
            qt_side_chat_tab_and_send_scale_${bpr_side_chat_send_scale}
            PROPERTIES
                ENVIRONMENT "${bpr_qt_github_common_environment};QT_SCALE_FACTOR=${bpr_side_chat_send_whole}.${bpr_side_chat_send_fraction}"
                PASS_REGULAR_EXPRESSION "side-chat-tab-and-send:pass"
                TIMEOUT 60
        )
    endforeach()
    # Expand and Restore of a chat with an agent: over the code, up to the
    # drawers on the left, and back exactly.
    bpr_add_executable(test_chat_expansion chat_expansion_tests.cpp)
    target_link_libraries(test_chat_expansion PRIVATE BetterPullReview::AdapterQt BetterPullReview::Application)
    bpr_enable_hardening(test_chat_expansion)
    bpr_enable_warnings(test_chat_expansion)
    foreach(bpr_chat_expansion_scale IN ITEMS 100 200)
        math(EXPR bpr_chat_expansion_whole "${bpr_chat_expansion_scale} / 100")
        math(EXPR bpr_chat_expansion_fraction "${bpr_chat_expansion_scale} % 100")
        bpr_add_network_isolated_test(NAME qt_chat_expansion_scale_${bpr_chat_expansion_scale} COMMAND test_chat_expansion)
        set_tests_properties(
            qt_chat_expansion_scale_${bpr_chat_expansion_scale}
            PROPERTIES
                ENVIRONMENT "${bpr_qt_github_common_environment};QT_SCALE_FACTOR=${bpr_chat_expansion_whole}.${bpr_chat_expansion_fraction}"
                PASS_REGULAR_EXPRESSION "chat-expansion-tests:pass"
                TIMEOUT 120
        )
    endforeach()
    # [[BPR-2458]]. The right drawer's tabs follow the document tab in front:
    # a file's tab, a report's and the tour's, each as it was left.
    bpr_add_executable(test_drawer_tabs drawer_tabs_tests.cpp)
    target_link_libraries(test_drawer_tabs PRIVATE BetterPullReview::AdapterQt BetterPullReview::Application)
    bpr_enable_hardening(test_drawer_tabs)
    bpr_enable_warnings(test_drawer_tabs)
    foreach(bpr_drawer_tabs_scale IN ITEMS 100 200)
        math(EXPR bpr_drawer_tabs_whole "${bpr_drawer_tabs_scale} / 100")
        math(EXPR bpr_drawer_tabs_fraction "${bpr_drawer_tabs_scale} % 100")
        bpr_add_network_isolated_test(NAME qt_drawer_tabs_scale_${bpr_drawer_tabs_scale} COMMAND test_drawer_tabs)
        set_tests_properties(
            qt_drawer_tabs_scale_${bpr_drawer_tabs_scale}
            PROPERTIES
                ENVIRONMENT "${bpr_qt_github_common_environment};QT_SCALE_FACTOR=${bpr_drawer_tabs_whole}.${bpr_drawer_tabs_fraction}"
                PASS_REGULAR_EXPRESSION "drawer-tabs-tests:pass"
                TIMEOUT 120
        )
    endforeach()
    # RFC-BPR-0125 milestone 2 ([[BPR-2145]]). The Agent tab's chips are the core's offers.
    bpr_add_executable(test_prompt_macro_chips prompt_macro_chips_tests.cpp)
    # [[BPR-2205]]. An owner-private scratch root (tests/support/scratch_directory.hpp).
    target_link_libraries(test_prompt_macro_chips PRIVATE BetterPullReview::AdapterQt BetterPullReview::Application BetterPullReview::AdapterSQLite BetterPullReview::Platform $<$<PLATFORM_ID:Windows>:Advapi32>)
    bpr_enable_hardening(test_prompt_macro_chips)
    bpr_enable_warnings(test_prompt_macro_chips)
    # [[BPR-2215]]. The agent setup store opens outside an AppContainer, as
    # sqlite_agent_setup_storage does; contained on Windows its restart reads
    # nothing back (measured at cb200dfa9).
    bpr_add_network_isolated_test(NAME qt_prompt_macro_chips WINDOWS_UNCONTAINED COMMAND test_prompt_macro_chips)
    set_tests_properties(qt_prompt_macro_chips PROPERTIES ENVIRONMENT "${bpr_qt_github_common_environment}" PASS_REGULAR_EXPRESSION "prompt-macro-chips:pass" TIMEOUT 60)
    # [[BPR-2179]]. Settings › Prompts: Surfaces above the Prompt library.
    bpr_add_executable(test_prompts_page prompts_page_tests.cpp)
    target_link_libraries(test_prompts_page PRIVATE BetterPullReview::AdapterQt BetterPullReview::Application)
    bpr_enable_hardening(test_prompts_page)
    bpr_enable_warnings(test_prompts_page)
    bpr_add_network_isolated_test(NAME qt_prompts_page COMMAND test_prompts_page)
    set_tests_properties(qt_prompts_page PROPERTIES ENVIRONMENT "${bpr_qt_github_common_environment}" PASS_REGULAR_EXPRESSION "prompts-page:pass" TIMEOUT 60)
    # [[BPR-2296]]. A transcript at its end follows what is added below; one
    # scrolled up stays; tool rows growing and shrinking never move it back up.
    bpr_add_executable(test_stick_to_bottom stick_to_bottom_tests.cpp)
    target_link_libraries(test_stick_to_bottom PRIVATE BetterPullReview::AdapterQt BetterPullReview::Application)
    bpr_enable_hardening(test_stick_to_bottom)
    bpr_enable_warnings(test_stick_to_bottom)
    bpr_add_network_isolated_test(NAME qt_stick_to_bottom COMMAND test_stick_to_bottom)
    set_tests_properties(qt_stick_to_bottom PROPERTIES ENVIRONMENT "${bpr_qt_github_common_environment}" PASS_REGULAR_EXPRESSION "stick-to-bottom:pass" TIMEOUT 60)
    # The text zoom scales every font a reading surface draws, in every step
    # and at Actual Size, and nothing outside one; the Agent tab's
    # conversation and question field are reading surfaces.
    bpr_add_executable(test_text_zoom text_zoom_tests.cpp)
    target_link_libraries(test_text_zoom PRIVATE BetterPullReview::AdapterQt BetterPullReview::Application)
    bpr_enable_hardening(test_text_zoom)
    bpr_enable_warnings(test_text_zoom)
    bpr_add_network_isolated_test(NAME qt_text_zoom COMMAND test_text_zoom)
    set_tests_properties(qt_text_zoom PROPERTIES ENVIRONMENT "${bpr_qt_github_common_environment}" PASS_REGULAR_EXPRESSION "text-zoom:pass" TIMEOUT 60)
    # A transcript draws its top edge exactly while turns are scrolled under
    # it: the Agent tab's conversation and the tour's side chat.
    bpr_add_executable(test_transcript_edge transcript_edge_tests.cpp)
    target_link_libraries(test_transcript_edge PRIVATE BetterPullReview::AdapterQt BetterPullReview::Application)
    bpr_enable_hardening(test_transcript_edge)
    bpr_enable_warnings(test_transcript_edge)
    bpr_add_network_isolated_test(NAME qt_transcript_edge COMMAND test_transcript_edge)
    set_tests_properties(qt_transcript_edge PROPERTIES ENVIRONMENT "${bpr_qt_github_common_environment}" PASS_REGULAR_EXPRESSION "transcript-edge:pass" TIMEOUT 60)
endif()
bpr_add_executable(test_review_tour_agent_setup_call review_tour_agent_setup_call_tests.cpp) # [[BPR-1881]]
target_link_libraries(test_review_tour_agent_setup_call PRIVATE BetterPullReview::AdapterQt)
bpr_enable_hardening(test_review_tour_agent_setup_call)
bpr_enable_warnings(test_review_tour_agent_setup_call)
bpr_add_network_isolated_test(NAME qt_review_tour_agent_setup_call COMMAND test_review_tour_agent_setup_call)
set_tests_properties(qt_review_tour_agent_setup_call PROPERTIES ENVIRONMENT "${bpr_qt_github_common_environment}" PASS_REGULAR_EXPRESSION "review-tour-agent-setup-call:pass" TIMEOUT 30)
bpr_add_executable(test_review_tour_agent_failure review_tour_agent_failure_tests.cpp) # [[BPR-1892]]
target_link_libraries(test_review_tour_agent_failure PRIVATE BetterPullReview::AdapterQt)
bpr_enable_hardening(test_review_tour_agent_failure)
bpr_enable_warnings(test_review_tour_agent_failure)
bpr_add_network_isolated_test(NAME qt_review_tour_agent_failure COMMAND test_review_tour_agent_failure)
set_tests_properties(qt_review_tour_agent_failure PROPERTIES ENVIRONMENT "${bpr_qt_github_common_environment}" PASS_REGULAR_EXPRESSION "review-tour-agent-failure:pass" TIMEOUT 30)
bpr_add_executable(test_tour_agent_session_view tour_agent_session_view_tests.cpp) # [[BPR-1900]]
target_link_libraries(test_tour_agent_session_view PRIVATE BetterPullReview::AdapterQt)
bpr_enable_hardening(test_tour_agent_session_view)
bpr_enable_warnings(test_tour_agent_session_view)
bpr_add_network_isolated_test(NAME qt_tour_agent_session_view COMMAND test_tour_agent_session_view)
set_tests_properties(qt_tour_agent_session_view PROPERTIES ENVIRONMENT "${bpr_qt_github_common_environment}" PASS_REGULAR_EXPRESSION "tour-agent-session-view:pass" TIMEOUT 30)
bpr_add_executable(test_review_tour_stop_view review_tour_stop_view_tests.cpp) # [[BPR-1805]]
target_link_libraries(test_review_tour_stop_view PRIVATE BetterPullReview::AdapterQt BetterPullReview::AdapterSyntax)
bpr_enable_hardening(test_review_tour_stop_view)
bpr_enable_warnings(test_review_tour_stop_view)
bpr_add_network_isolated_test(NAME qt_review_tour_stop_view COMMAND test_review_tour_stop_view)
set_tests_properties(qt_review_tour_stop_view PROPERTIES ENVIRONMENT "${bpr_qt_github_common_environment}" PASS_REGULAR_EXPRESSION "review-tour-stop-view:pass" TIMEOUT 30)
# [[BPR-2013]], [[BPR-2014]], RFC-BPR-0106. The stop at rest and edited, its
# ring and Accept, and every way of arriving at it. Replaces the Head changed
# chip's test (BPR-1900 follow-up), whose chip this retires.
# RFC-BPR-0141 ([[BPR-2561]]). Agent preparation's surfaces; `--render
# PREFIX` saves each one, light and dark, for an attended look.
bpr_add_executable(test_babysitting_preparation_widgets babysitting_preparation_widgets_tests.cpp)
target_link_libraries(test_babysitting_preparation_widgets PRIVATE BetterPullReview::AdapterQt)
bpr_enable_hardening(test_babysitting_preparation_widgets)
bpr_enable_warnings(test_babysitting_preparation_widgets)
bpr_add_network_isolated_test(NAME qt_babysitting_preparation_widgets COMMAND test_babysitting_preparation_widgets)
set_tests_properties(qt_babysitting_preparation_widgets PROPERTIES ENVIRONMENT "${bpr_qt_github_common_environment}" PASS_REGULAR_EXPRESSION "babysitting-preparation-widgets:pass" TIMEOUT 60)
if(APPLE)
    # The same course as the owner's window draws it: Cocoa and the macOS
    # style, every window kept off screen (native_look_startup.cpp). That
    # style lays a push button, check box and radio button out by less than it
    # paints, and their containers cut the rest; offscreen never does.
    bpr_add_network_isolated_test(NAME qt_babysitting_preparation_widgets_native_look COMMAND test_babysitting_preparation_widgets)
    set_tests_properties(qt_babysitting_preparation_widgets_native_look PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=cocoa;QT_MAC_DISABLE_FOREGROUND_APPLICATION_TRANSFORM=1;BPR_NATIVE_LOOK=1"
        PASS_REGULAR_EXPRESSION "babysitting-preparation-widgets:pass" TIMEOUT 120)
endif()
# RFC-BPR-0144 ([[BPR-2567]]). The status dialog and the raised line's
# button; `--render PREFIX` saves each, light and dark, for an attended look.
bpr_add_executable(test_babysitting_status_widgets babysitting_status_widgets_tests.cpp)
target_link_libraries(test_babysitting_status_widgets PRIVATE BetterPullReview::AdapterQt)
bpr_enable_hardening(test_babysitting_status_widgets)
bpr_enable_warnings(test_babysitting_status_widgets)
bpr_add_network_isolated_test(NAME qt_babysitting_status_widgets COMMAND test_babysitting_status_widgets)
set_tests_properties(qt_babysitting_status_widgets PROPERTIES ENVIRONMENT "${bpr_qt_github_common_environment}" PASS_REGULAR_EXPRESSION "babysitting-status-widgets:pass" TIMEOUT 60)
if(APPLE)
    # As the owner's window draws it, every window kept off screen.
    bpr_add_network_isolated_test(NAME qt_babysitting_status_widgets_native_look COMMAND test_babysitting_status_widgets)
    set_tests_properties(qt_babysitting_status_widgets_native_look PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=cocoa;QT_MAC_DISABLE_FOREGROUND_APPLICATION_TRANSFORM=1;BPR_NATIVE_LOOK=1"
        PASS_REGULAR_EXPRESSION "babysitting-status-widgets:pass" TIMEOUT 120)
endif()

bpr_add_executable(test_tour_stop_acceptance_card tour_stop_acceptance_card_tests.cpp)
target_link_libraries(test_tour_stop_acceptance_card PRIVATE BetterPullReview::AdapterQt)
bpr_enable_hardening(test_tour_stop_acceptance_card)
bpr_enable_warnings(test_tour_stop_acceptance_card)
bpr_add_network_isolated_test(NAME qt_tour_stop_acceptance_card COMMAND test_tour_stop_acceptance_card)
set_tests_properties(qt_tour_stop_acceptance_card PROPERTIES ENVIRONMENT "${bpr_qt_github_common_environment}" PASS_REGULAR_EXPRESSION "tour-stop-card:pass" TIMEOUT 60)

# [[BPR-2676]]. The tour's tab after its pull request moved: the notice, the
# stops that need the author, one group of actions at 1100 and 2560 pixels,
# the trash at rest with Undo, and the head's blocked update.
bpr_add_executable(test_tour_head_update_view tour_head_update_view_tests.cpp)
target_link_libraries(test_tour_head_update_view PRIVATE BetterPullReview::AdapterQt)
bpr_enable_hardening(test_tour_head_update_view)
bpr_enable_warnings(test_tour_head_update_view)
bpr_add_network_isolated_test(NAME qt_tour_head_update_view COMMAND test_tour_head_update_view)
set_tests_properties(qt_tour_head_update_view PROPERTIES ENVIRONMENT "${bpr_qt_github_common_environment}" PASS_REGULAR_EXPRESSION "tour-head-update-view:pass" TIMEOUT 60)

bpr_add_executable(test_private_review_panel private_review_panel_tests.cpp)
target_link_libraries(test_private_review_panel PRIVATE BetterPullReview::AdapterQt)
bpr_enable_hardening(test_private_review_panel)
bpr_enable_warnings(test_private_review_panel)
bpr_add_network_isolated_test(NAME qt_private_review_panel COMMAND test_private_review_panel)
set_tests_properties(qt_private_review_panel PROPERTIES ENVIRONMENT "${bpr_qt_github_common_environment}" RUN_SERIAL TRUE)

# [[BPR-1156]]. The focused suggestion editor and composer, driven through real Qt events.
bpr_add_executable(test_better_pull_review_suggestion_editor_tests suggestion_editor_tests.cpp)
target_link_libraries(test_better_pull_review_suggestion_editor_tests PRIVATE BetterPullReview::AdapterQt)
bpr_enable_hardening(test_better_pull_review_suggestion_editor_tests)
bpr_enable_warnings(test_better_pull_review_suggestion_editor_tests)
foreach(suggestion_scale IN ITEMS 1.0 2.0)
    string(REPLACE "." "_" suggestion_suffix "${suggestion_scale}")
    bpr_add_network_isolated_test(
        NAME "qt_suggestion_editor_${suggestion_suffix}"
        COMMAND test_better_pull_review_suggestion_editor_tests
    )
    set_tests_properties("qt_suggestion_editor_${suggestion_suffix}" PROPERTIES
        ENVIRONMENT "${bpr_qt_github_common_environment};QT_SCALE_FACTOR=${suggestion_scale};BPR_SUGGESTION_RENDER_DIR=${CMAKE_CURRENT_BINARY_DIR}/suggestion-${suggestion_suffix}"
        PASS_REGULAR_EXPRESSION "suggestion-editor-tests:pass"
        TIMEOUT 60
    )
endforeach()

# [[BPR-1083]]. The twelve label marks: compiled glyphs against the accepted
# path data, tints, letters and names.
bpr_add_executable(
    test_better_pull_review_qt_feedback_label_marks_tests
    feedback_label_marks_tests.cpp
)
target_link_libraries(
    test_better_pull_review_qt_feedback_label_marks_tests
    PRIVATE
        BetterPullReview::AdapterQt
)
target_compile_definitions(
    test_better_pull_review_qt_feedback_label_marks_tests
    PRIVATE
        "BPR_FEEDBACK_GLYPHS=\"${PROJECT_SOURCE_DIR}/tests/fixtures/feedback/bpr-1080-selected-glyphs.txt\""
        "BPR_FEEDBACK_SELECTED_PAGE=\"${PROJECT_SOURCE_DIR}/docs/design/BPR-1080-label-icons-selected.html\""
)
bpr_enable_hardening(test_better_pull_review_qt_feedback_label_marks_tests)
bpr_enable_warnings(test_better_pull_review_qt_feedback_label_marks_tests)
bpr_add_network_isolated_test(
    NAME qt_feedback_label_marks
    COMMAND test_better_pull_review_qt_feedback_label_marks_tests
)
set_tests_properties(
    qt_feedback_label_marks
    PROPERTIES
        ENVIRONMENT "${bpr_qt_github_common_environment}"
        PASS_REGULAR_EXPRESSION "feedback-label-marks-tests:pass"
)

# [[BPR-1083]]. The label chip, menu, toggles and ⌘L/⌘0 in the
# composed review draft editor.
bpr_add_executable(
    test_better_pull_review_qt_feedback_label_controls_tests
    feedback_label_controls_tests.cpp
)
target_link_libraries(
    test_better_pull_review_qt_feedback_label_controls_tests
    PRIVATE
        BetterPullReview::AdapterQt
)
bpr_enable_hardening(test_better_pull_review_qt_feedback_label_controls_tests)
bpr_enable_warnings(test_better_pull_review_qt_feedback_label_controls_tests)
bpr_add_network_isolated_test(
    NAME qt_feedback_label_controls
    COMMAND test_better_pull_review_qt_feedback_label_controls_tests
)
set_tests_properties(
    qt_feedback_label_controls
    PROPERTIES
        ENVIRONMENT "${bpr_qt_github_common_environment}"
        PASS_REGULAR_EXPRESSION "feedback-label-controls-tests:pass"
)

# [[BPR-1088]]. Reviews & queue > Comment labels: the label helper, Overview counts, Overview chips, Mark colours and the section's Reset.
bpr_add_executable(
    test_better_pull_review_qt_feedback_label_settings_tests
    feedback_label_settings_tests.cpp
)
target_link_libraries(
    test_better_pull_review_qt_feedback_label_settings_tests
    PRIVATE
        BetterPullReview::AdapterQt
)
bpr_enable_hardening(test_better_pull_review_qt_feedback_label_settings_tests)
bpr_enable_warnings(test_better_pull_review_qt_feedback_label_settings_tests)
bpr_add_network_isolated_test(
    NAME qt_feedback_label_settings
    COMMAND test_better_pull_review_qt_feedback_label_settings_tests
)
set_tests_properties(
    qt_feedback_label_settings
    PROPERTIES
        ENVIRONMENT "${bpr_qt_github_common_environment}"
        PASS_REGULAR_EXPRESSION "feedback-label-settings-tests:pass"
)

# [[BPR-1083]]. Thread marks, rails and the reading body in both mark styles.
bpr_add_executable(
    test_better_pull_review_qt_feedback_label_threads_tests
    feedback_label_threads_tests.cpp
)
target_link_libraries(
    test_better_pull_review_qt_feedback_label_threads_tests
    PRIVATE
        BetterPullReview::AdapterQt
)
bpr_enable_hardening(test_better_pull_review_qt_feedback_label_threads_tests)
bpr_enable_warnings(test_better_pull_review_qt_feedback_label_threads_tests)
bpr_add_network_isolated_test(
    NAME qt_feedback_label_threads
    COMMAND test_better_pull_review_qt_feedback_label_threads_tests
)
set_tests_properties(
    qt_feedback_label_threads
    PROPERTIES
        ENVIRONMENT "${bpr_qt_github_common_environment}"
        PASS_REGULAR_EXPRESSION "feedback-label-threads-tests:pass"
)

# [[BPR-1806]]. A published tour stop reads as one: its note's badge and
# title, its plate over its narrative alone, Open in tour, in all four themes.
bpr_add_executable(
    test_better_pull_review_qt_tour_stop_card_tests
    tour_stop_card_tests.cpp
)
target_link_libraries(
    test_better_pull_review_qt_tour_stop_card_tests
    PRIVATE
        BetterPullReview::AdapterQt
)
bpr_enable_hardening(test_better_pull_review_qt_tour_stop_card_tests)
bpr_enable_warnings(test_better_pull_review_qt_tour_stop_card_tests)
bpr_add_network_isolated_test(
    NAME qt_tour_stop_card
    COMMAND test_better_pull_review_qt_tour_stop_card_tests
)
set_tests_properties(
    qt_tour_stop_card
    PROPERTIES
        ENVIRONMENT "${bpr_qt_github_common_environment};BPR_TOUR_STOP_RENDER_DIR=${CMAKE_CURRENT_BINARY_DIR}/tour-stop-card"
        PASS_REGULAR_EXPRESSION "tour-stop-card-tests:pass"
)

# [[BPR-1583]]. One avatar and one colour per person: the same login is the
# same fill on Threads, Overview, Home and Settings in all four themes.
bpr_add_executable(
    test_better_pull_review_qt_identity_avatar_tests
    identity_avatar_tests.cpp
)
target_link_libraries(
    test_better_pull_review_qt_identity_avatar_tests
    PRIVATE
        BetterPullReview::AdapterQt
)
bpr_enable_hardening(test_better_pull_review_qt_identity_avatar_tests)
bpr_enable_warnings(test_better_pull_review_qt_identity_avatar_tests)
bpr_add_network_isolated_test(
    NAME qt_identity_avatar
    COMMAND test_better_pull_review_qt_identity_avatar_tests
)
set_tests_properties(
    qt_identity_avatar
    PROPERTIES
        ENVIRONMENT "${bpr_qt_github_common_environment}"
        PASS_REGULAR_EXPRESSION "identity-avatar-tests:pass"
)

# [[BPR-1354]]. Every tooltip sits next to its control: a button, a list item,
# a tab, a header section, a menu action, and a button at the screen's edge.
bpr_add_executable(
    test_better_pull_review_qt_anchored_tooltip_tests
    anchored_tooltip_tests.cpp
)
target_link_libraries(
    test_better_pull_review_qt_anchored_tooltip_tests
    PRIVATE
        BetterPullReview::AdapterQt
)
bpr_enable_hardening(test_better_pull_review_qt_anchored_tooltip_tests)
bpr_enable_warnings(test_better_pull_review_qt_anchored_tooltip_tests)
bpr_add_network_isolated_test(
    NAME qt_anchored_tooltips
    COMMAND test_better_pull_review_qt_anchored_tooltip_tests
)
set_tests_properties(
    qt_anchored_tooltips
    PROPERTIES
        ENVIRONMENT "${bpr_qt_github_common_environment}"
        PASS_REGULAR_EXPRESSION "anchored-tooltip-tests:pass"
)

# [[BPR-1504]]. Find in Files' result view: side filter, file and match rows,
# the painted match wash and fixed match columns, at 1x and 2x.
bpr_add_executable(
    test_better_pull_review_qt_source_search_panel_tests
    source_search_panel_tests.cpp
)

target_link_libraries(
    test_better_pull_review_qt_source_search_panel_tests
    PRIVATE
        BetterPullReview::AdapterQt
)
bpr_enable_hardening(test_better_pull_review_qt_source_search_panel_tests)
bpr_enable_warnings(test_better_pull_review_qt_source_search_panel_tests)

foreach(bpr_source_search_panel_scale IN ITEMS 1 2)
    bpr_add_network_isolated_test(
        NAME qt_source_search_panel_scale_${bpr_source_search_panel_scale}
        COMMAND test_better_pull_review_qt_source_search_panel_tests
    )
    set_tests_properties(
        qt_source_search_panel_scale_${bpr_source_search_panel_scale}
        PROPERTIES
            ENVIRONMENT "QT_QPA_PLATFORM=offscreen;QT_SCALE_FACTOR=${bpr_source_search_panel_scale}"
            PASS_REGULAR_EXPRESSION "source-search-panel-tests:pass"
            TIMEOUT 120
    )
endforeach()

# [[BPR-1511]]. File selection, unread updates and authority replacement on the composed window.
bpr_add_network_isolated_test(
    NAME qt_current_file_unread_badge
    COMMAND test_better_pull_review_qt_workbench_window_tests --current-file-unread-badge
)
set_tests_properties(qt_current_file_unread_badge PROPERTIES
    ENVIRONMENT "${bpr_qt_github_common_environment};QT_SCALE_FACTOR=1.0;BPR_EXPECTED_QT_SCALE=1.0;BPR_QT_RENDER_PATH=${CMAKE_CURRENT_BINARY_DIR}/current-file-unread-badge.png"
    PASS_REGULAR_EXPRESSION "current-file-unread-badge:pass"
    RUN_SERIAL TRUE
    TIMEOUT 90
)

# RFC-BPR-0084. The body-image decoder.
bpr_add_executable(test_better_pull_review_markdown_image_decoder_tests markdown_image_decoder_tests.cpp)
target_link_libraries(test_better_pull_review_markdown_image_decoder_tests PRIVATE BetterPullReview::AdapterQt)
bpr_enable_hardening(test_better_pull_review_markdown_image_decoder_tests)
bpr_enable_warnings(test_better_pull_review_markdown_image_decoder_tests)
bpr_add_network_isolated_test(NAME qt_markdown_image_decoder COMMAND test_better_pull_review_markdown_image_decoder_tests)
set_tests_properties(qt_markdown_image_decoder PROPERTIES ENVIRONMENT "${bpr_qt_github_common_environment}" TIMEOUT 60)

# RFC-BPR-0084. Images in the Markdown reader at the supported scales.
bpr_add_executable(test_better_pull_review_markdown_image_view_tests markdown_image_view_tests.cpp)
target_link_libraries(test_better_pull_review_markdown_image_view_tests PRIVATE BetterPullReview::AdapterQt)
bpr_enable_hardening(test_better_pull_review_markdown_image_view_tests)
bpr_enable_warnings(test_better_pull_review_markdown_image_view_tests)
foreach(image_scale IN ITEMS 1.0 1.25 2.0)
    string(REPLACE "." "_" image_suffix "${image_scale}")
    bpr_add_network_isolated_test(
        NAME "qt_markdown_images_${image_suffix}"
        COMMAND test_better_pull_review_markdown_image_view_tests
    )
    set_tests_properties("qt_markdown_images_${image_suffix}" PROPERTIES
        ENVIRONMENT "${bpr_qt_github_common_environment};QT_SCALE_FACTOR=${image_scale};BPR_MARKDOWN_RENDER_DIR=${CMAKE_CURRENT_BINARY_DIR}/markdown-images-${image_suffix}"
        TIMEOUT 60
    )
endforeach()

# [[BPR-1562]], [[BPR-1563]], [[BPR-1564]]. Fenced code as GitHub draws it,
# through the composed classifier, against GitHub's own rendering. Linked
# with the syntax adapter so the packaged definitions answer.
bpr_add_executable(test_better_pull_review_qt_markdown_code_tests markdown_code_tests.cpp)
target_link_libraries(test_better_pull_review_qt_markdown_code_tests PRIVATE BetterPullReview::AdapterQt BetterPullReview::AdapterSyntax)
target_compile_definitions(test_better_pull_review_qt_markdown_code_tests PRIVATE
    "BPR_MARKDOWN_CODE_FIXTURES=\"${PROJECT_SOURCE_DIR}/tests/fixtures/markdown/code-blocks-v1\"")
bpr_enable_hardening(test_better_pull_review_qt_markdown_code_tests)
bpr_enable_warnings(test_better_pull_review_qt_markdown_code_tests)
foreach(markdown_scale IN ITEMS 1.0 1.25 2.0)
    string(REPLACE "." "_" markdown_suffix "${markdown_scale}")
    bpr_add_network_isolated_test(
        NAME "qt_markdown_code_${markdown_suffix}"
        COMMAND test_better_pull_review_qt_markdown_code_tests
    )
    set_tests_properties("qt_markdown_code_${markdown_suffix}" PROPERTIES
        ENVIRONMENT "${bpr_qt_github_common_environment};QT_SCALE_FACTOR=${markdown_scale};BPR_MARKDOWN_RENDER_DIR=${CMAKE_CURRENT_BINARY_DIR}/markdown-code-${markdown_suffix}"
        PASS_REGULAR_EXPRESSION "markdown-code-tests:pass"
        TIMEOUT 120
    )
endforeach()

# [[BPR-1576]]. The application's one loading-state pattern and the panes that
# use it, driven by real facts and an injected clock.
bpr_add_executable(test_better_pull_review_qt_pending_veil_tests pending_veil_tests.cpp)
target_link_libraries(test_better_pull_review_qt_pending_veil_tests PRIVATE BetterPullReview::AdapterQt)
bpr_enable_hardening(test_better_pull_review_qt_pending_veil_tests)
bpr_enable_warnings(test_better_pull_review_qt_pending_veil_tests)
bpr_add_network_isolated_test(NAME qt_pending_veil COMMAND test_better_pull_review_qt_pending_veil_tests --render-directory "${CMAKE_CURRENT_BINARY_DIR}/pending-veil")
set_tests_properties(qt_pending_veil PROPERTIES
    ENVIRONMENT "${bpr_qt_github_common_environment}"
    PASS_REGULAR_EXPRESSION "pending-veil-tests:pass"
    TIMEOUT 120)

# [[BPR-1575]]. Refresh made visible on the pull request and on Home, from the
# core's read stages, with a negative control that has none.
bpr_add_executable(test_better_pull_review_qt_refresh_feedback_window_tests refresh_feedback_window_tests.cpp)
target_link_libraries(test_better_pull_review_qt_refresh_feedback_window_tests PRIVATE BetterPullReview::AdapterQt)
bpr_enable_hardening(test_better_pull_review_qt_refresh_feedback_window_tests)
bpr_enable_warnings(test_better_pull_review_qt_refresh_feedback_window_tests)
bpr_add_network_isolated_test(NAME qt_refresh_feedback_window COMMAND test_better_pull_review_qt_refresh_feedback_window_tests --render-directory "${CMAKE_CURRENT_BINARY_DIR}/refresh-feedback")
set_tests_properties(qt_refresh_feedback_window PROPERTIES
    ENVIRONMENT "${bpr_qt_github_common_environment}"
    PASS_REGULAR_EXPRESSION "refresh-feedback-window-tests:pass"
    TIMEOUT 120)

# [[BPR-1720]]. Help › About: content, Copy version info, links and
# documents through the host's actions, the menu item, keyboard access, the
# logo at the device's own pixel size and contrast in the built-in themes, at
# 1x and 2x, each saving its Light and Dark renders.
bpr_add_executable(test_better_pull_review_qt_about_window_tests about_window_tests.cpp)
target_link_libraries(test_better_pull_review_qt_about_window_tests PRIVATE BetterPullReview::AdapterQt)
bpr_enable_hardening(test_better_pull_review_qt_about_window_tests)
bpr_enable_warnings(test_better_pull_review_qt_about_window_tests)
foreach(bpr_about_scale IN ITEMS 100 200)
    math(EXPR bpr_about_whole "${bpr_about_scale} / 100")
    math(EXPR bpr_about_fraction "${bpr_about_scale} % 100")
    bpr_add_network_isolated_test(
        NAME qt_about_window_scale_${bpr_about_scale}
        COMMAND test_better_pull_review_qt_about_window_tests
            --render-directory "${CMAKE_CURRENT_BINARY_DIR}/about-window"
    )
    set_tests_properties(
        qt_about_window_scale_${bpr_about_scale}
        PROPERTIES
            ENVIRONMENT
                "${bpr_qt_github_common_environment};QT_SCALE_FACTOR=${bpr_about_whole}.${bpr_about_fraction}"
            PASS_REGULAR_EXPRESSION "about-window-tests:pass"
            TIMEOUT 120
    )
endforeach()

# [[BPR-1579]]. Every disclosure bar in the four built-in themes: the title at
# 4.5:1 or more on BPR-1513's raised surface, the chevron in the text colour,
# and the old platform-drawn bar refused (on macOS, the native bezel).
bpr_add_executable(test_better_pull_review_qt_disclosure_button_tests disclosure_button_tests.cpp)
target_link_libraries(test_better_pull_review_qt_disclosure_button_tests PRIVATE BetterPullReview::AdapterQt)
bpr_enable_hardening(test_better_pull_review_qt_disclosure_button_tests)
bpr_enable_warnings(test_better_pull_review_qt_disclosure_button_tests)
foreach(bpr_disclosure_scale IN ITEMS 100 200)
    math(EXPR bpr_disclosure_whole "${bpr_disclosure_scale} / 100")
    math(EXPR bpr_disclosure_fraction "${bpr_disclosure_scale} % 100")
    bpr_add_network_isolated_test(
        NAME qt_disclosure_button_scale_${bpr_disclosure_scale}
        COMMAND test_better_pull_review_qt_disclosure_button_tests
    )
    set_tests_properties(
        qt_disclosure_button_scale_${bpr_disclosure_scale}
        PROPERTIES
            ENVIRONMENT
                "${bpr_qt_github_common_environment};QT_SCALE_FACTOR=${bpr_disclosure_whole}.${bpr_disclosure_fraction}"
            PASS_REGULAR_EXPRESSION "disclosure-button-tests:pass"
            TIMEOUT 120
    )
endforeach()

# [[BPR-1587]] [[BPR-1588]]. RFC-BPR-0085's shared drawer parts in the four
# built-in themes with the principles audit's negative controls, and the
# Overview's Status drawer: resize bounds, collapse and adopt.
bpr_add_executable(test_better_pull_review_qt_drawer_parts_tests drawer_parts_tests.cpp)
target_link_libraries(test_better_pull_review_qt_drawer_parts_tests PRIVATE BetterPullReview::AdapterQt)
bpr_enable_hardening(test_better_pull_review_qt_drawer_parts_tests)
bpr_enable_warnings(test_better_pull_review_qt_drawer_parts_tests)
foreach(bpr_drawer_parts_scale IN ITEMS 100 125 200)
    math(EXPR bpr_drawer_parts_whole "${bpr_drawer_parts_scale} / 100")
    math(EXPR bpr_drawer_parts_fraction "${bpr_drawer_parts_scale} % 100")
    bpr_add_network_isolated_test(
        NAME qt_drawer_parts_scale_${bpr_drawer_parts_scale}
        COMMAND test_better_pull_review_qt_drawer_parts_tests
    )
    set_tests_properties(
        qt_drawer_parts_scale_${bpr_drawer_parts_scale}
        PROPERTIES
            ENVIRONMENT
                "${bpr_qt_github_common_environment};QT_SCALE_FACTOR=${bpr_drawer_parts_whole}.${bpr_drawer_parts_fraction}"
            PASS_REGULAR_EXPRESSION "drawer-parts-tests:pass"
            TIMEOUT 120
    )
endforeach()

# [[BPR-1595]]. RFC-BPR-0085 AC08: every rebuilt drawer surface in the four
# themes at its narrowest and widest width, at each scale. Since look
# workflow-v002 it is also the rule that no drawer pans sideways: every tab of
# every drawer (Overview, Review, Author, a local draft) is checked for a
# horizontal bar, sideways range and content wider than its viewport.
bpr_add_executable(test_better_pull_review_qt_drawer_surfaces_fit_tests drawer_surfaces_fit_tests.cpp)
target_link_libraries(test_better_pull_review_qt_drawer_surfaces_fit_tests PRIVATE BetterPullReview::AdapterQt)
bpr_enable_hardening(test_better_pull_review_qt_drawer_surfaces_fit_tests)
bpr_enable_warnings(test_better_pull_review_qt_drawer_surfaces_fit_tests)
foreach(bpr_drawer_fit_scale IN ITEMS 100 125 200)
    math(EXPR bpr_drawer_fit_whole "${bpr_drawer_fit_scale} / 100")
    math(EXPR bpr_drawer_fit_fraction "${bpr_drawer_fit_scale} % 100")
    bpr_add_network_isolated_test(
        NAME qt_drawer_surfaces_fit_scale_${bpr_drawer_fit_scale}
        COMMAND test_better_pull_review_qt_drawer_surfaces_fit_tests
    )
    set_tests_properties(
        qt_drawer_surfaces_fit_scale_${bpr_drawer_fit_scale}
        PROPERTIES
            ENVIRONMENT
                "${bpr_qt_github_common_environment};QT_SCALE_FACTOR=${bpr_drawer_fit_whole}.${bpr_drawer_fit_fraction}"
            PASS_REGULAR_EXPRESSION "drawer-surfaces-fit:pass"
            # [[BPR-2705]]. Windows Debug (builds 183 to 192) reached 300 s,
            # solo included; unbounded, every section finished and each scale
            # passed, in about 460 s alone. Under the standing Debug timing
            # policy a bounded Debug-only watchdog lets the sweep finish; every
            # other configuration keeps 300 s.
            TIMEOUT "$<IF:$<CONFIG:Debug>,1200,300>"
    )
endforeach()

# RFC-BPR-0089 M1. The Commits tab and the commit filter chip.
bpr_add_executable(test_better_pull_review_qt_commit_filter_view_tests commit_filter_view_tests.cpp)
target_link_libraries(test_better_pull_review_qt_commit_filter_view_tests PRIVATE BetterPullReview::AdapterQt)
bpr_enable_hardening(test_better_pull_review_qt_commit_filter_view_tests)
bpr_enable_warnings(test_better_pull_review_qt_commit_filter_view_tests)
foreach(bpr_commit_filter_scale IN ITEMS 100 200)
    math(EXPR bpr_commit_filter_whole "${bpr_commit_filter_scale} / 100")
    math(EXPR bpr_commit_filter_fraction "${bpr_commit_filter_scale} % 100")
    bpr_add_network_isolated_test(
        NAME qt_commit_filter_view_scale_${bpr_commit_filter_scale}
        COMMAND test_better_pull_review_qt_commit_filter_view_tests
    )
    set_tests_properties(
        qt_commit_filter_view_scale_${bpr_commit_filter_scale}
        PROPERTIES
            ENVIRONMENT
                "${bpr_qt_github_common_environment};QT_SCALE_FACTOR=${bpr_commit_filter_whole}.${bpr_commit_filter_fraction}"
            PASS_REGULAR_EXPRESSION "commit-filter-view-tests:pass"
            TIMEOUT 120
    )
endforeach()

# [[BPR-1602]]. Settings › Storage & privacy › Troubleshooting, its confirmations and the recovery dialog.
bpr_add_executable(
    test_better_pull_review_qt_profile_data_reset_views_tests
    profile_data_reset_views_tests.cpp
)
target_link_libraries(
    test_better_pull_review_qt_profile_data_reset_views_tests
    PRIVATE
        BetterPullReview::AdapterQt
)
bpr_enable_hardening(test_better_pull_review_qt_profile_data_reset_views_tests)
bpr_enable_warnings(test_better_pull_review_qt_profile_data_reset_views_tests)
bpr_add_network_isolated_test(
    NAME qt_profile_data_reset_views
    COMMAND test_better_pull_review_qt_profile_data_reset_views_tests
)
set_tests_properties(
    qt_profile_data_reset_views
    PROPERTIES
        ENVIRONMENT "${bpr_qt_github_common_environment}"
        PASS_REGULAR_EXPRESSION "profile-data-reset-views-tests:pass"
)
# The Clear list is a table of one line per category: the same course at
# 125% and 200%, where a row that wrapped or a cut line would show.
foreach(bpr_profile_reset_scale IN ITEMS 125 200)
    math(EXPR bpr_profile_reset_whole "${bpr_profile_reset_scale} / 100")
    math(EXPR bpr_profile_reset_fraction "${bpr_profile_reset_scale} % 100")
    bpr_add_network_isolated_test(
        NAME qt_profile_data_reset_views_scale_${bpr_profile_reset_scale}
        COMMAND test_better_pull_review_qt_profile_data_reset_views_tests
    )
    set_tests_properties(
        qt_profile_data_reset_views_scale_${bpr_profile_reset_scale}
        PROPERTIES
            ENVIRONMENT "${bpr_qt_github_common_environment};QT_SCALE_FACTOR=${bpr_profile_reset_whole}.${bpr_profile_reset_fraction}"
            PASS_REGULAR_EXPRESSION "profile-data-reset-views-tests:pass"
    )
endforeach()

# [[BPR-2377]]. The session rows of the Agent tab and tour chat History menus.
bpr_add_executable(test_better_pull_review_qt_agent_session_menu_tests agent_session_menu_tests.cpp)
target_link_libraries(test_better_pull_review_qt_agent_session_menu_tests PRIVATE BetterPullReview::AdapterQt)
bpr_enable_hardening(test_better_pull_review_qt_agent_session_menu_tests)
bpr_enable_warnings(test_better_pull_review_qt_agent_session_menu_tests)
bpr_add_network_isolated_test(NAME qt_agent_session_menu COMMAND test_better_pull_review_qt_agent_session_menu_tests)
set_tests_properties(
    qt_agent_session_menu
    PROPERTIES
        ENVIRONMENT "${bpr_qt_github_common_environment}"
        PASS_REGULAR_EXPRESSION "agent-session-menu-tests:pass"
)
# RFC-BPR-0130. The History menu the Agent tab and the tour's side chat share.
bpr_add_executable(test_better_pull_review_qt_chat_history_menu_tests chat_history_menu_tests.cpp)
target_link_libraries(test_better_pull_review_qt_chat_history_menu_tests PRIVATE BetterPullReview::AdapterQt)
bpr_enable_hardening(test_better_pull_review_qt_chat_history_menu_tests)
bpr_enable_warnings(test_better_pull_review_qt_chat_history_menu_tests)
bpr_add_network_isolated_test(NAME qt_chat_history_menu COMMAND test_better_pull_review_qt_chat_history_menu_tests)
set_tests_properties(
    qt_chat_history_menu
    PROPERTIES
        ENVIRONMENT "${bpr_qt_github_common_environment}"
        PASS_REGULAR_EXPRESSION "chat-history-menu-tests:pass"
)

# RFC-BPR-0130. The one header row every chat with an agent wears.
bpr_add_executable(test_better_pull_review_qt_chat_header_view_tests chat_header_view_tests.cpp)
target_link_libraries(test_better_pull_review_qt_chat_header_view_tests PRIVATE BetterPullReview::AdapterQt)
bpr_enable_hardening(test_better_pull_review_qt_chat_header_view_tests)
bpr_enable_warnings(test_better_pull_review_qt_chat_header_view_tests)
bpr_add_network_isolated_test(NAME qt_chat_header_view COMMAND test_better_pull_review_qt_chat_header_view_tests)
set_tests_properties(
    qt_chat_header_view
    PROPERTIES
        ENVIRONMENT "${bpr_qt_github_common_environment}"
        PASS_REGULAR_EXPRESSION "chat-header-view-tests:pass"
)

# RFC-BPR-0130 stage 3. The one transcript keeps every turn a delta does not name.
bpr_add_executable(test_better_pull_review_qt_chat_transcript_view_tests chat_transcript_view_tests.cpp)
target_link_libraries(test_better_pull_review_qt_chat_transcript_view_tests PRIVATE BetterPullReview::AdapterQt)
bpr_enable_hardening(test_better_pull_review_qt_chat_transcript_view_tests)
bpr_enable_warnings(test_better_pull_review_qt_chat_transcript_view_tests)
bpr_add_network_isolated_test(NAME qt_chat_transcript_view COMMAND test_better_pull_review_qt_chat_transcript_view_tests)
set_tests_properties(
    qt_chat_transcript_view
    PROPERTIES
        ENVIRONMENT "${bpr_qt_github_common_environment}"
        PASS_REGULAR_EXPRESSION "chat-transcript-view-tests:pass"
)

# RFC-BPR-0087: push semantics and production secondary/choice surfaces.
bpr_add_executable(test_better_pull_review_qt_quiet_buttons_tests quiet_buttons_tests.cpp)
target_link_libraries(test_better_pull_review_qt_quiet_buttons_tests PRIVATE BetterPullReview::AdapterQt)
bpr_enable_hardening(test_better_pull_review_qt_quiet_buttons_tests)
bpr_enable_warnings(test_better_pull_review_qt_quiet_buttons_tests)
bpr_add_network_isolated_test(NAME qt_quiet_buttons COMMAND test_better_pull_review_qt_quiet_buttons_tests)
set_tests_properties(qt_quiet_buttons PROPERTIES
    ENVIRONMENT "${bpr_qt_github_common_environment}"
    PASS_REGULAR_EXPRESSION "quiet-buttons-tests:pass"
    RUN_SERIAL TRUE TIMEOUT 120)

# Every quiet button on the code block, label menu, agent tab, Overview and
# the smaller panels reads on the face it is painted on, in every theme and
# state, under the default style and the macOS style in both system
# appearances. Under cocoa it sees the native bezels; see the file.
bpr_add_executable(test_better_pull_review_qt_button_faces_tests button_faces_tests.cpp)
target_link_libraries(test_better_pull_review_qt_button_faces_tests PRIVATE BetterPullReview::AdapterQt)
bpr_enable_hardening(test_better_pull_review_qt_button_faces_tests)
bpr_enable_warnings(test_better_pull_review_qt_button_faces_tests)
bpr_add_network_isolated_test(NAME qt_button_faces COMMAND test_better_pull_review_qt_button_faces_tests)
set_tests_properties(qt_button_faces PROPERTIES
    ENVIRONMENT "${bpr_qt_github_common_environment}"
    PASS_REGULAR_EXPRESSION "button-faces-tests:pass"
    TIMEOUT 600)
if(APPLE)
    # The macOS style paints its native bezels only under cocoa. Every
    # surface is drawn with WA_DontShowOnScreen; nothing reaches the desktop.
    bpr_add_network_isolated_test(NAME qt_button_faces_cocoa COMMAND test_better_pull_review_qt_button_faces_tests)
    set_tests_properties(qt_button_faces_cocoa PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=cocoa;QT_MAC_DISABLE_FOREGROUND_APPLICATION_TRANSFORM=1"
        PASS_REGULAR_EXPRESSION "button-faces-tests:pass"
        TIMEOUT 600)
endif()

# [[BPR-2210]]. A local check report card's outcome word is drawn in its
# outcome's colour, read from the drawn pixels, in Light and Dark, under the
# default style and the macOS style in both system appearances.
bpr_add_executable(test_better_pull_review_qt_local_check_outcome_colour_tests local_check_outcome_colour_tests.cpp)
target_link_libraries(test_better_pull_review_qt_local_check_outcome_colour_tests PRIVATE BetterPullReview::AdapterQt)
bpr_enable_hardening(test_better_pull_review_qt_local_check_outcome_colour_tests)
bpr_enable_warnings(test_better_pull_review_qt_local_check_outcome_colour_tests)
bpr_add_network_isolated_test(NAME qt_local_check_outcome_colour COMMAND test_better_pull_review_qt_local_check_outcome_colour_tests)
set_tests_properties(qt_local_check_outcome_colour PROPERTIES
    ENVIRONMENT "${bpr_qt_github_common_environment}"
    PASS_REGULAR_EXPRESSION "local-check-outcome-colour:pass"
    TIMEOUT 120)
if(APPLE)
    # The native style draws only under cocoa. Every card is drawn with
    # WA_DontShowOnScreen; nothing reaches the desktop.
    bpr_add_network_isolated_test(NAME qt_local_check_outcome_colour_cocoa COMMAND test_better_pull_review_qt_local_check_outcome_colour_tests)
    set_tests_properties(qt_local_check_outcome_colour_cocoa PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=cocoa;QT_MAC_DISABLE_FOREGROUND_APPLICATION_TRANSFORM=1"
        PASS_REGULAR_EXPRESSION "local-check-outcome-colour:pass"
        TIMEOUT 120)
endif()

# [[BPR-1855]]. The signed-out Home card's buttons fit their words and its
# sentence wraps with a wide typeface at 100, 125, 150 and 200% display scale.
# [[BPR-1865]]. Home's filter: typing filters, marks, keyboard, Escape and
# the panels that collapse away.
bpr_add_executable(test_better_pull_review_qt_home_filter_tests home_filter_tests.cpp)
target_link_libraries(test_better_pull_review_qt_home_filter_tests PRIVATE BetterPullReview::AdapterQt)
bpr_enable_hardening(test_better_pull_review_qt_home_filter_tests)
bpr_enable_warnings(test_better_pull_review_qt_home_filter_tests)
bpr_add_network_isolated_test(NAME qt_home_filter
    COMMAND test_better_pull_review_qt_home_filter_tests "${CMAKE_CURRENT_BINARY_DIR}/home-filter.png")
set_tests_properties(qt_home_filter PROPERTIES
    ENVIRONMENT "${bpr_qt_github_common_environment}"
    PASS_REGULAR_EXPRESSION "home-filter-tests:pass")

bpr_add_executable(test_better_pull_review_qt_home_card_fit_tests home_card_fit_tests.cpp)
target_link_libraries(test_better_pull_review_qt_home_card_fit_tests PRIVATE BetterPullReview::AdapterQt)
bpr_enable_hardening(test_better_pull_review_qt_home_card_fit_tests)
bpr_enable_warnings(test_better_pull_review_qt_home_card_fit_tests)
foreach(bpr_home_card_scale IN ITEMS 100 125 150 200)
    math(EXPR bpr_home_card_whole "${bpr_home_card_scale} / 100")
    math(EXPR bpr_home_card_fraction "${bpr_home_card_scale} % 100")
    bpr_add_network_isolated_test(NAME qt_home_card_fit_scale_${bpr_home_card_scale}
        COMMAND test_better_pull_review_qt_home_card_fit_tests)
    set_tests_properties(qt_home_card_fit_scale_${bpr_home_card_scale} PROPERTIES
        ENVIRONMENT "${bpr_qt_github_common_environment};QT_SCALE_FACTOR=${bpr_home_card_whole}.${bpr_home_card_fraction};BPR_HOME_CARD_RENDER_DIR=${CMAKE_CURRENT_BINARY_DIR}/home-card-fit"
        RUN_SERIAL TRUE TIMEOUT 90 PASS_REGULAR_EXPRESSION "home-card-fit-tests:pass")
endforeach()

# [[BPR-1802]]. Blob line permalinks in the pull request's repository as
# GitHub's snippet box, through the snippet host and the composed classifier.
bpr_add_executable(test_better_pull_review_qt_markdown_blob_snippet_view_tests markdown_blob_snippet_view_tests.cpp)
target_link_libraries(test_better_pull_review_qt_markdown_blob_snippet_view_tests PRIVATE BetterPullReview::AdapterQt BetterPullReview::AdapterSyntax)
bpr_enable_hardening(test_better_pull_review_qt_markdown_blob_snippet_view_tests)
bpr_enable_warnings(test_better_pull_review_qt_markdown_blob_snippet_view_tests)
bpr_add_network_isolated_test(NAME qt_markdown_blob_snippet_view COMMAND test_better_pull_review_qt_markdown_blob_snippet_view_tests)
set_tests_properties(qt_markdown_blob_snippet_view PROPERTIES
    ENVIRONMENT "${bpr_qt_github_common_environment};BPR_PERMALINK_SNIPPET_RENDER_DIR=${CMAKE_CURRENT_BINARY_DIR}/markdown-blob-snippet"
    PASS_REGULAR_EXPRESSION "markdown-blob-snippet-view-tests:pass"
    TIMEOUT 120
)

# [[BPR-1844]]. Two windows over one remembered view-filter memory.
bpr_add_executable(test_view_filter_memory_window view_filter_memory_window_tests.cpp)
target_link_libraries(test_view_filter_memory_window PRIVATE BetterPullReview::AdapterQt)
bpr_enable_hardening(test_view_filter_memory_window)
bpr_enable_warnings(test_view_filter_memory_window)
bpr_add_network_isolated_test(NAME qt_view_filter_memory_window COMMAND test_view_filter_memory_window)
set_tests_properties(qt_view_filter_memory_window PROPERTIES
    ENVIRONMENT "${bpr_qt_github_common_environment};QT_SCALE_FACTOR=1.0"
    PASS_REGULAR_EXPRESSION "view-filter-memory-window:pass"
    TIMEOUT 60
)

# [[BPR-1850]]. Activity notifications: posted through the tray, a click opens the pull request.
bpr_add_executable(test_pull_request_activity_notifications pull_request_activity_notifications_tests.cpp)
target_link_libraries(test_pull_request_activity_notifications PRIVATE BetterPullReview::AdapterQt)
bpr_enable_hardening(test_pull_request_activity_notifications)
bpr_enable_warnings(test_pull_request_activity_notifications)
bpr_add_network_isolated_test(NAME qt_pull_request_activity_notifications COMMAND test_pull_request_activity_notifications)
set_tests_properties(qt_pull_request_activity_notifications PROPERTIES
    ENVIRONMENT "${bpr_qt_github_common_environment};QT_SCALE_FACTOR=1.0"
    PASS_REGULAR_EXPRESSION "pull-request-activity-notifications:pass"
    TIMEOUT 60
)
# [[BPR-2005]], RFC-BPR-0103. The running block, its helpers, the quiet notice and the folded line.
bpr_add_executable(test_agent_activity_view agent_activity_view_tests.cpp)
target_link_libraries(test_agent_activity_view PRIVATE BetterPullReview::AdapterQt)
bpr_enable_hardening(test_agent_activity_view)
bpr_enable_warnings(test_agent_activity_view)
bpr_add_network_isolated_test(NAME qt_agent_activity_view COMMAND test_agent_activity_view)
set_tests_properties(qt_agent_activity_view PROPERTIES ENVIRONMENT "${bpr_qt_github_common_environment}" PASS_REGULAR_EXPRESSION "agent-activity-view:pass" TIMEOUT 30)
# [[BPR-1914]] v003, [[BPR-1919]]. Side chats on the tour's parts, and the agent's code highlighted.
bpr_add_executable(test_tour_side_chat tour_side_chat_tests.cpp)
target_link_libraries(test_tour_side_chat PRIVATE BetterPullReview::AdapterQt BetterPullReview::AdapterSyntax)
bpr_enable_hardening(test_tour_side_chat)
bpr_enable_warnings(test_tour_side_chat)
bpr_add_network_isolated_test(NAME qt_tour_side_chat COMMAND test_tour_side_chat)
set_tests_properties(qt_tour_side_chat PROPERTIES ENVIRONMENT "${bpr_qt_github_common_environment}" PASS_REGULAR_EXPRESSION "tour-side-chat:pass" TIMEOUT 30)
# The tour's side chat at its narrowest and two wider widths: every button and
# label inside the column, none clipped, none over another, at each scale.
# RFC-BPR-0115 ([[BPR-2068]]). A local draft's change run in the side chat:
# Ask for a change… and Edits this worktree only on a local draft, the accent
# only on the control that starts the run, and the changes card's Keep,
# Revert, refusal and report.
bpr_add_executable(test_better_pull_review_qt_local_change_card_tests local_change_card_tests.cpp)
target_link_libraries(test_better_pull_review_qt_local_change_card_tests PRIVATE BetterPullReview::AdapterQt)
bpr_enable_hardening(test_better_pull_review_qt_local_change_card_tests)
bpr_enable_warnings(test_better_pull_review_qt_local_change_card_tests)
bpr_add_network_isolated_test(NAME qt_local_change_card COMMAND test_better_pull_review_qt_local_change_card_tests)
set_tests_properties(qt_local_change_card PROPERTIES
    ENVIRONMENT "${bpr_qt_github_common_environment}"
    PASS_REGULAR_EXPRESSION "local-change-card:pass"
    TIMEOUT 120)

# RFC-BPR-0115 ([[BPR-2069]]). Review my change and its finding cards.
bpr_add_executable(test_better_pull_review_qt_local_finding_cards_tests local_finding_cards_tests.cpp)
target_link_libraries(test_better_pull_review_qt_local_finding_cards_tests PRIVATE BetterPullReview::AdapterQt)
bpr_enable_hardening(test_better_pull_review_qt_local_finding_cards_tests)
bpr_enable_warnings(test_better_pull_review_qt_local_finding_cards_tests)
bpr_add_network_isolated_test(NAME qt_local_finding_cards COMMAND test_better_pull_review_qt_local_finding_cards_tests)
set_tests_properties(qt_local_finding_cards PROPERTIES
    ENVIRONMENT "${bpr_qt_github_common_environment}"
    PASS_REGULAR_EXPRESSION "local-finding-cards:pass"
    TIMEOUT 120)

bpr_add_executable(test_tour_side_chat_width tour_side_chat_width_tests.cpp)
target_link_libraries(test_tour_side_chat_width PRIVATE BetterPullReview::AdapterQt)
bpr_enable_hardening(test_tour_side_chat_width)
bpr_enable_warnings(test_tour_side_chat_width)
foreach(bpr_tour_chat_width_scale IN ITEMS 100 125 200)
    math(EXPR bpr_tour_chat_width_whole "${bpr_tour_chat_width_scale} / 100")
    math(EXPR bpr_tour_chat_width_fraction "${bpr_tour_chat_width_scale} % 100")
    bpr_add_network_isolated_test(NAME qt_tour_side_chat_width_scale_${bpr_tour_chat_width_scale} COMMAND test_tour_side_chat_width)
    set_tests_properties(qt_tour_side_chat_width_scale_${bpr_tour_chat_width_scale} PROPERTIES
        ENVIRONMENT "${bpr_qt_github_common_environment};QT_SCALE_FACTOR=${bpr_tour_chat_width_whole}.${bpr_tour_chat_width_fraction}"
        PASS_REGULAR_EXPRESSION "tour-side-chat-width:pass"
        TIMEOUT 60)
endforeach()
# RFC-BPR-0126 AC04. A queued message edited in place keeps what was typed
# when another window's publication presents the list again.
bpr_add_executable(test_agent_pending_list_edit agent_pending_list_edit_tests.cpp)
target_link_libraries(test_agent_pending_list_edit PRIVATE BetterPullReview::AdapterQt)
bpr_enable_hardening(test_agent_pending_list_edit)
bpr_enable_warnings(test_agent_pending_list_edit)
bpr_add_network_isolated_test(NAME qt_agent_pending_list_edit COMMAND test_agent_pending_list_edit)
set_tests_properties(qt_agent_pending_list_edit PROPERTIES ENVIRONMENT "${bpr_qt_github_common_environment}" PASS_REGULAR_EXPRESSION "agent-pending-list-edit:pass" TIMEOUT 30)
# [[BPR-1914]] v004. A click in the Tour tab keeps its scroll position.
bpr_add_executable(test_tour_click_scroll tour_click_scroll_tests.cpp)
target_link_libraries(test_tour_click_scroll PRIVATE BetterPullReview::AdapterQt)
bpr_enable_hardening(test_tour_click_scroll)
bpr_enable_warnings(test_tour_click_scroll)
bpr_add_network_isolated_test(NAME qt_tour_click_scroll COMMAND test_tour_click_scroll)
set_tests_properties(qt_tour_click_scroll PROPERTIES ENVIRONMENT "${bpr_qt_github_common_environment}" PASS_REGULAR_EXPRESSION "tour-click-scroll:pass" TIMEOUT 30)
# [[BPR-1925]]. The tour's chat is inside the Tour tab, in a real window.
bpr_add_executable(test_tour_chat_in_tab tour_chat_in_tab_tests.cpp)
target_link_libraries(test_tour_chat_in_tab PRIVATE BetterPullReview::AdapterQt BetterPullReview::AdapterSyntax)
bpr_enable_hardening(test_tour_chat_in_tab)
bpr_enable_warnings(test_tour_chat_in_tab)
bpr_add_network_isolated_test(NAME qt_tour_chat_in_tab COMMAND test_tour_chat_in_tab)
set_tests_properties(qt_tour_chat_in_tab PROPERTIES ENVIRONMENT "${bpr_qt_github_common_environment}" PASS_REGULAR_EXPRESSION "tour-chat-in-tab:pass" TIMEOUT 60)
bpr_add_executable(test_tour_stop_card_cleanup tour_stop_card_cleanup_tests.cpp) # [[BPR-1936]]
target_link_libraries(test_tour_stop_card_cleanup PRIVATE BetterPullReview::AdapterQt)
bpr_enable_hardening(test_tour_stop_card_cleanup)
bpr_enable_warnings(test_tour_stop_card_cleanup)
bpr_add_network_isolated_test(NAME qt_tour_stop_card_cleanup COMMAND test_tour_stop_card_cleanup)
set_tests_properties(qt_tour_stop_card_cleanup PROPERTIES ENVIRONMENT "${bpr_qt_github_common_environment}" PASS_REGULAR_EXPRESSION "tour-stop-card-cleanup:pass" TIMEOUT 60)
# [[BPR-2279]]. A trackpad gesture moves only the scroller it began in,
# momentum included; phased wheels go in through QWindowSystemInterface.
bpr_add_executable(test_nested_scroll_latch nested_scroll_latch_tests.cpp)
target_link_libraries(test_nested_scroll_latch PRIVATE BetterPullReview::AdapterQt)
target_include_directories(test_nested_scroll_latch SYSTEM PRIVATE
    "${bpr_qtgui_private_headers}" "${bpr_qtgui_private_headers}/QtGui")
bpr_enable_hardening(test_nested_scroll_latch)
bpr_enable_warnings(test_nested_scroll_latch)
bpr_add_network_isolated_test(NAME qt_nested_scroll_latch COMMAND test_nested_scroll_latch)
set_tests_properties(qt_nested_scroll_latch PROPERTIES ENVIRONMENT "${bpr_qt_github_common_environment}" PASS_REGULAR_EXPRESSION "nested-scroll-latch:pass" TIMEOUT 60)
# [[BPR-2282]]. A file dropped onto a window: one file is handed on, two are
# refused with a word, a drag with no file is left to the widget, a modal
# dialog refuses it, and the highlight shows only while a file hovers.
bpr_add_executable(test_window_file_drop window_file_drop_tests.cpp)
target_link_libraries(test_window_file_drop PRIVATE BetterPullReview::AdapterQt)
bpr_enable_hardening(test_window_file_drop)
bpr_enable_warnings(test_window_file_drop)
bpr_add_network_isolated_test(NAME qt_window_file_drop COMMAND test_window_file_drop)
set_tests_properties(qt_window_file_drop PROPERTIES ENVIRONMENT "${bpr_qt_github_common_environment}" PASS_REGULAR_EXPRESSION "window-file-drop:pass" TIMEOUT 60)
# [[BPR-2017]], RFC-BPR-0107. Import configuration… and Export configuration….
bpr_add_executable(test_agent_configuration_dialogs agent_configuration_dialogs_tests.cpp)
target_link_libraries(test_agent_configuration_dialogs PRIVATE BetterPullReview::AdapterQt)
bpr_enable_hardening(test_agent_configuration_dialogs)
bpr_enable_warnings(test_agent_configuration_dialogs)
# [[BPR-2487]]. The launch profile file the owner's look imports.
target_compile_definitions(test_agent_configuration_dialogs PRIVATE
    "BPR_TEAM_LAUNCH_PROFILE_FIXTURE=\"${PROJECT_SOURCE_DIR}/tests/fixtures/agent-configuration/team-launch-profile.bprsettings\"")
bpr_add_network_isolated_test(NAME qt_agent_configuration_dialogs COMMAND test_agent_configuration_dialogs)
set_tests_properties(qt_agent_configuration_dialogs PROPERTIES ENVIRONMENT "${bpr_qt_github_common_environment}" PASS_REGULAR_EXPRESSION "agent-configuration-dialogs:pass" TIMEOUT 60)

# A draft comment GitHub cannot attach to its line (owner, 2026-12-01): the
# warning block's words, actions and accent, at the drawer's narrowest width.
bpr_add_executable(test_unattachable_notice_view unattachable_notice_view_tests.cpp)
target_link_libraries(test_unattachable_notice_view PRIVATE BetterPullReview::AdapterQt)
bpr_enable_hardening(test_unattachable_notice_view)
bpr_enable_warnings(test_unattachable_notice_view)
bpr_add_network_isolated_test(NAME qt_unattachable_notice_view COMMAND test_unattachable_notice_view)
set_tests_properties(qt_unattachable_notice_view PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" PASS_REGULAR_EXPRESSION "unattachable-notice-view:pass" TIMEOUT 60)

# The owner's look in a render (owner, 2026-11-10: "some kind of theme
# disparity ... between what I see and your offscreen renders"). On macOS every
# Qt test executable of this directory carries native_look_startup.cpp, so a
# render made under BPR_NATIVE_LOOK=1 on Cocoa is painted by QMacStyle in the
# asked appearance with no window on screen. Without the variable it does
# nothing.
if(APPLE)
    bpr_add_executable(test_native_look native_look_tests.cpp)
    target_link_libraries(test_native_look PRIVATE Qt6::Widgets)
    bpr_enable_hardening(test_native_look)
    bpr_enable_warnings(test_native_look)
    foreach(scheme IN ITEMS light dark)
        bpr_add_network_isolated_test(NAME qt_native_look_${scheme} COMMAND test_native_look)
        set_tests_properties(qt_native_look_${scheme} PROPERTIES
            ENVIRONMENT "QT_QPA_PLATFORM=cocoa;QT_MAC_DISABLE_FOREGROUND_APPLICATION_TRANSFORM=1;BPR_NATIVE_LOOK=1;BPR_NATIVE_LOOK_SCHEME=${scheme}"
            PASS_REGULAR_EXPRESSION "native-look:pass"
            TIMEOUT 30)
    endforeach()
    get_property(bpr_qt_test_targets DIRECTORY PROPERTY BUILDSYSTEM_TARGETS)
    foreach(bpr_qt_test_target IN LISTS bpr_qt_test_targets)
        get_target_property(bpr_qt_test_type "${bpr_qt_test_target}" TYPE)
        get_target_property(bpr_qt_test_links "${bpr_qt_test_target}" LINK_LIBRARIES)
        # Only an executable that already links Qt Widgets, directly or
        # through the Qt adapter: a helper such as the agent canary links
        # nothing on purpose, and the launch and process-wrapper courses link
        # Qt Core alone, which has no QApplication to start.
        if(bpr_qt_test_target MATCHES "^test_" AND bpr_qt_test_type STREQUAL "EXECUTABLE" AND "${bpr_qt_test_links}" MATCHES "Qt6::Widgets|AdapterQt")
            target_sources("${bpr_qt_test_target}" PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/native_look_startup.cpp")
        endif()
    endforeach()
endif()

# RFC-BPR-0117 ([[BPR-2076]]). Explain this file's card, at the supported scales.
bpr_add_executable(test_explain_file_card explain_file_card_tests.cpp)
target_link_libraries(test_explain_file_card PRIVATE BetterPullReview::AdapterQt)
bpr_enable_hardening(test_explain_file_card)
bpr_enable_warnings(test_explain_file_card)
foreach(bpr_explain_scale IN ITEMS 100 150 200)
    math(EXPR bpr_explain_whole "${bpr_explain_scale} / 100")
    math(EXPR bpr_explain_fraction "(${bpr_explain_scale} % 100) / 10")
    bpr_add_network_isolated_test(NAME qt_explain_file_card_scale_${bpr_explain_scale} COMMAND test_explain_file_card)
    set_tests_properties(qt_explain_file_card_scale_${bpr_explain_scale} PROPERTIES
        ENVIRONMENT "${bpr_qt_github_common_environment};QT_SCALE_FACTOR=${bpr_explain_whole}.${bpr_explain_fraction}"
        PASS_REGULAR_EXPRESSION "explain-file-card:pass" TIMEOUT 60)
endforeach()
# RFC-BPR-0108, 0113 and 0114 as amended (owner, 2026-11-13): the agent's
# commit-message nib beside Commit in the agent accent (an accent inventory of
# Local Changes), short tooltips on the draft's additions, the additions in the
# pull request window's own slots, and Home's one selection with Escape.
# [[BPR-2507]], [[BPR-2508]]: a draft associated with a pull request opened
# from GitHub is offered no publication, and the push state is one Workflow
# row with its command behind Show command. [[BPR-2629]]: an unpublished
# draft's publish steps are one checklist, each state through the window.
bpr_add_executable(test_local_draft_window local_draft_window_tests.cpp native_look_startup.cpp)
target_link_libraries(test_local_draft_window PRIVATE BetterPullReview::AdapterQt)
bpr_enable_hardening(test_local_draft_window)
bpr_enable_warnings(test_local_draft_window)
bpr_add_network_isolated_test(NAME qt_local_draft_window COMMAND test_local_draft_window)
set_tests_properties(qt_local_draft_window PROPERTIES
    ENVIRONMENT "${bpr_qt_github_common_environment}"
    PASS_REGULAR_EXPRESSION "local-draft-window:pass" TIMEOUT 120)
# [[BPR-2673]]. Author's reveal through the real window: Files, This update,
# a draft file's tab and the branch menu offer it under each platform's name
# and send the worktree path to a stand-in host; nothing is launched.
bpr_add_executable(test_file_reveal_menu file_reveal_menu_tests.cpp)
target_link_libraries(test_file_reveal_menu PRIVATE BetterPullReview::AdapterQt)
bpr_enable_hardening(test_file_reveal_menu)
bpr_enable_warnings(test_file_reveal_menu)
bpr_add_network_isolated_test(NAME qt_file_reveal_menu COMMAND test_file_reveal_menu)
set_tests_properties(qt_file_reveal_menu PROPERTIES
    ENVIRONMENT "${bpr_qt_github_common_environment}"
    PASS_REGULAR_EXPRESSION "file-reveal-menu:pass" TIMEOUT 120)
if(APPLE)
    # [[BPR-2629]]. The publish steps in every state as the owner's window
    # draws them, every window kept off screen: each control is drawn whole.
    bpr_add_network_isolated_test(NAME qt_local_draft_window_native_look COMMAND test_local_draft_window --publish-steps)
    set_tests_properties(qt_local_draft_window_native_look PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=cocoa;QT_MAC_DISABLE_FOREGROUND_APPLICATION_TRANSFORM=1;BPR_NATIVE_LOOK=1"
        PASS_REGULAR_EXPRESSION "local-draft-window:pass" TIMEOUT 120)
    # [[BPR-2677]]. The notice over Author's diff under the platform's own
    # style, where its push button is laid out by less than it paints.
    bpr_add_network_isolated_test(NAME qt_local_draft_window_source_notice_native_look COMMAND test_local_draft_window --source-notice)
    set_tests_properties(qt_local_draft_window_source_notice_native_look PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=cocoa;QT_MAC_DISABLE_FOREGROUND_APPLICATION_TRANSFORM=1;BPR_NATIVE_LOOK=1"
        PASS_REGULAR_EXPRESSION "source-notice:pass" TIMEOUT 120)
endif()
# [[BPR-2672]]. Author's Edit view numbers its lines and finds and replaces in
# its file: the gutter's place, measure, font and colours, Find's count, marks
# and stepping, Replace and Replace All through the editor's undo, and whose
# Find the window's key is, at 100, 125 and 200%.
bpr_add_executable(test_local_edit_find local_edit_find_tests.cpp)
target_link_libraries(test_local_edit_find PRIVATE BetterPullReview::AdapterQt)
# Keys go in through QWindowSystemInterface, as the workbench course's do.
target_include_directories(test_local_edit_find SYSTEM PRIVATE
    "${bpr_qtgui_private_headers}" "${bpr_qtgui_private_headers}/QtGui")
bpr_enable_hardening(test_local_edit_find)
bpr_enable_warnings(test_local_edit_find)
foreach(bpr_local_edit_find_scale IN ITEMS 100 125 200)
    math(EXPR bpr_local_edit_find_whole "${bpr_local_edit_find_scale} / 100")
    math(EXPR bpr_local_edit_find_fraction "${bpr_local_edit_find_scale} % 100")
    bpr_add_network_isolated_test(NAME qt_local_edit_find_scale_${bpr_local_edit_find_scale} COMMAND test_local_edit_find)
    set_tests_properties(
        qt_local_edit_find_scale_${bpr_local_edit_find_scale}
        PROPERTIES
            ENVIRONMENT "${bpr_qt_github_common_environment};QT_SCALE_FACTOR=${bpr_local_edit_find_whole}.${bpr_local_edit_find_fraction}"
            PASS_REGULAR_EXPRESSION "local-edit-find:pass"
            TIMEOUT 180
    )
endforeach()
# [[BPR-2645]]. Command-B hides and shows the drawers on the real core in
# Review and Author, of a pull request and of a local draft, with the code, an
# agent's report or Feedback's report in front and the keyboard in it.
bpr_add_executable(test_hide_drawers_every_mode hide_drawers_every_mode_tests.cpp)
target_link_libraries(test_hide_drawers_every_mode PRIVATE BetterPullReview::AdapterQt)
bpr_enable_hardening(test_hide_drawers_every_mode)
bpr_enable_warnings(test_hide_drawers_every_mode)
bpr_add_network_isolated_test(NAME qt_hide_drawers_every_mode COMMAND test_hide_drawers_every_mode)
set_tests_properties(qt_hide_drawers_every_mode PROPERTIES
    ENVIRONMENT "${bpr_qt_github_common_environment}"
    PASS_REGULAR_EXPRESSION "hide-drawers-every-mode:pass" TIMEOUT 120)
# [[BPR-2652]]. Command-3 and Discuss's segment enter Discuss from every mode,
# keys delivered through the window system, on a pull request and on Address
# feedback's local draft with Feedback's report in front; where Discuss means
# nothing both are disabled and say why.
bpr_add_executable(test_discuss_every_mode discuss_every_mode_tests.cpp)
target_link_libraries(test_discuss_every_mode PRIVATE BetterPullReview::AdapterQt)
bpr_enable_hardening(test_discuss_every_mode)
bpr_enable_warnings(test_discuss_every_mode)
bpr_add_network_isolated_test(NAME qt_discuss_every_mode COMMAND test_discuss_every_mode)
set_tests_properties(qt_discuss_every_mode PROPERTIES
    ENVIRONMENT "${bpr_qt_github_common_environment}"
    PASS_REGULAR_EXPRESSION "discuss-every-mode:pass" TIMEOUT 120)
# [[BPR-2684]]. A pull request on GitHub with its author's worktree is named as
# the pull request, keeps its files' Seen, Read and Accepted marks and the
# bar's controls for the file in front; a local draft with no pull request
# wears the chip Local and keeps no progress.
bpr_add_executable(test_published_worktree published_worktree_tests.cpp)
target_link_libraries(test_published_worktree PRIVATE BetterPullReview::AdapterQt)
bpr_enable_hardening(test_published_worktree)
bpr_enable_warnings(test_published_worktree)
bpr_add_network_isolated_test(NAME qt_published_worktree COMMAND test_published_worktree)
set_tests_properties(qt_published_worktree PROPERTIES
    ENVIRONMENT "${bpr_qt_github_common_environment}"
    PASS_REGULAR_EXPRESSION "published-worktree:pass" TIMEOUT 120)
# Owner, 2026-11-15: the Settings item reads Settings… in every menu, the
# macOS application menu (Qt's MAC_APPLICATION_MENU "Preferences...") included.
bpr_add_executable(test_better_pull_review_qt_application_menu_wording_tests application_menu_wording_tests.cpp)
target_link_libraries(test_better_pull_review_qt_application_menu_wording_tests PRIVATE BetterPullReview::AdapterQt)
bpr_enable_hardening(test_better_pull_review_qt_application_menu_wording_tests)
bpr_enable_warnings(test_better_pull_review_qt_application_menu_wording_tests)
bpr_add_network_isolated_test(NAME qt_application_menu_wording COMMAND test_better_pull_review_qt_application_menu_wording_tests)
set_tests_properties(qt_application_menu_wording PROPERTIES
    ENVIRONMENT "${bpr_qt_github_common_environment}"
    PASS_REGULAR_EXPRESSION "application-menu-wording:pass" TIMEOUT 120)
# RFC-BPR-0128, owner look ask-v001. An Ask row: plain click asks (queued),
# Shift+click drafts, right click opens the row's own menu.
bpr_add_executable(test_better_pull_review_qt_ask_menu_tests ask_menu_tests.cpp)
target_link_libraries(test_better_pull_review_qt_ask_menu_tests PRIVATE BetterPullReview::AdapterQt)
bpr_enable_hardening(test_better_pull_review_qt_ask_menu_tests)
bpr_enable_warnings(test_better_pull_review_qt_ask_menu_tests)
bpr_add_network_isolated_test(NAME qt_ask_menu COMMAND test_better_pull_review_qt_ask_menu_tests)
set_tests_properties(qt_ask_menu PROPERTIES PASS_REGULAR_EXPRESSION "ask-menu-tests:pass")

# [[BPR-2200]]. On Windows every Qt test executable of this directory carries
# windows_fonts_startup.cpp: the offscreen platform finds the Windows fonts
# (QT_QPA_FONTDIR, from %WINDIR% unless already set) and the application font
# is Segoe UI 9 pt, as a desktop gives, not an unnamed fallback twice as wide.
# Last in the file, so every executable above is in the list.
if(WIN32)
    get_property(bpr_qt_test_targets DIRECTORY PROPERTY BUILDSYSTEM_TARGETS)
    foreach(bpr_qt_test_target IN LISTS bpr_qt_test_targets)
        get_target_property(bpr_qt_test_type "${bpr_qt_test_target}" TYPE)
        get_target_property(bpr_qt_test_links "${bpr_qt_test_target}" LINK_LIBRARIES)
        # As the native look's: only an executable with a Qt GUI application.
        if(bpr_qt_test_target MATCHES "^test_" AND bpr_qt_test_type STREQUAL "EXECUTABLE" AND "${bpr_qt_test_links}" MATCHES "Qt6::Widgets|Qt6::Gui|AdapterQt")
            target_sources("${bpr_qt_test_target}" PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/windows_fonts_startup.cpp")
        endif()
    endforeach()
endif()

# RFC-BPR-0136 ([[BPR-2540]]). Every Qt test executable of this directory
# carries wide_font_startup.cpp (off Windows; windows_fonts_startup.cpp does it
# there): a `_wide` row's BPR_TEST_FONT_STRETCH stretches the platform's own
# application font, so a layout budget that only fits the platform's metrics
# fails on the Mac. Last in the file with the Windows fonts, for the same reason.
if(NOT WIN32)
    get_property(bpr_qt_test_targets DIRECTORY PROPERTY BUILDSYSTEM_TARGETS)
    foreach(bpr_qt_test_target IN LISTS bpr_qt_test_targets)
        get_target_property(bpr_qt_test_type "${bpr_qt_test_target}" TYPE)
        get_target_property(bpr_qt_test_links "${bpr_qt_test_target}" LINK_LIBRARIES)
        if(bpr_qt_test_target MATCHES "^test_" AND bpr_qt_test_type STREQUAL "EXECUTABLE" AND "${bpr_qt_test_links}" MATCHES "Qt6::Widgets|Qt6::Gui|AdapterQt")
            target_sources("${bpr_qt_test_target}" PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/wide_font_startup.cpp")
        endif()
    endforeach()
endif()

# Owner, look report-keeps-v001: a document tab's glyph follows the theme.
bpr_add_executable(test_better_pull_review_document_tab_glyph_tests document_tab_glyph_tests.cpp)
target_link_libraries(test_better_pull_review_document_tab_glyph_tests PRIVATE BetterPullReview::AdapterQt)
bpr_enable_hardening(test_better_pull_review_document_tab_glyph_tests)
bpr_enable_warnings(test_better_pull_review_document_tab_glyph_tests)
bpr_add_network_isolated_test(NAME qt_document_tab_glyph COMMAND test_better_pull_review_document_tab_glyph_tests)
set_tests_properties(qt_document_tab_glyph PROPERTIES
    ENVIRONMENT "${bpr_qt_github_common_environment}"
    PASS_REGULAR_EXPRESSION "DOCUMENT_TAB_GLYPH_OK"
    TIMEOUT 60)

# [[BPR-2211]]. A report's tab has the face and words of the file tabs
# beside it, read from the drawn pixels in Light and Dark, before and after
# the profile switches, under the default style and the macOS style.
bpr_add_executable(test_better_pull_review_qt_document_tab_face_tests document_tab_face_tests.cpp)
target_link_libraries(test_better_pull_review_qt_document_tab_face_tests PRIVATE BetterPullReview::AdapterQt)
bpr_enable_hardening(test_better_pull_review_qt_document_tab_face_tests)
bpr_enable_warnings(test_better_pull_review_qt_document_tab_face_tests)
bpr_add_network_isolated_test(NAME qt_document_tab_face COMMAND test_better_pull_review_qt_document_tab_face_tests)
set_tests_properties(qt_document_tab_face PROPERTIES
    ENVIRONMENT "${bpr_qt_github_common_environment}"
    PASS_REGULAR_EXPRESSION "document-tab-face:pass"
    TIMEOUT 120)
if(APPLE)
    bpr_add_network_isolated_test(NAME qt_document_tab_face_cocoa COMMAND test_better_pull_review_qt_document_tab_face_tests)
    set_tests_properties(qt_document_tab_face_cocoa PROPERTIES
        ENVIRONMENT "QT_QPA_PLATFORM=cocoa;QT_MAC_DISABLE_FOREGROUND_APPLICATION_TRANSFORM=1"
        PASS_REGULAR_EXPRESSION "document-tab-face:pass"
        TIMEOUT 120)
endif()

# [[BPR-2356]]. The Review workbench's Ask and Comparing menus, opened for
# real, wear the app's chosen appearance on the opposite desktop palette, and
# System follows the desktop and its switch.
bpr_add_executable(test_better_pull_review_qt_popup_palette_tests popup_palette_tests.cpp)
target_link_libraries(test_better_pull_review_qt_popup_palette_tests PRIVATE BetterPullReview::AdapterQt)
bpr_enable_hardening(test_better_pull_review_qt_popup_palette_tests)
bpr_enable_warnings(test_better_pull_review_qt_popup_palette_tests)
bpr_add_network_isolated_test(
    NAME qt_popup_palette
    COMMAND test_better_pull_review_qt_popup_palette_tests
)
set_tests_properties(
    qt_popup_palette
    PROPERTIES
        ENVIRONMENT "${bpr_qt_github_common_environment}"
        PASS_REGULAR_EXPRESSION "popup-palette-tests:pass"
        TIMEOUT 120
)

# RFC-BPR-0130 stage 2. The one composer every chat with an agent places.
bpr_add_executable(test_better_pull_review_qt_chat_composer_tests chat_composer_tests.cpp)
target_link_libraries(test_better_pull_review_qt_chat_composer_tests PRIVATE BetterPullReview::AdapterQt)
bpr_enable_hardening(test_better_pull_review_qt_chat_composer_tests)
bpr_enable_warnings(test_better_pull_review_qt_chat_composer_tests)
bpr_add_network_isolated_test(NAME qt_chat_composer COMMAND test_better_pull_review_qt_chat_composer_tests)
set_tests_properties(
    qt_chat_composer
    PROPERTIES
        ENVIRONMENT "${bpr_qt_github_common_environment}"
        PASS_REGULAR_EXPRESSION "chat-composer-tests:pass"
)

# RFC-BPR-0121 ([[BPR-2084]]). Insights' Agents section: a row per agent feature.
bpr_add_executable(test_better_pull_review_qt_insights_agents_section_tests insights_agents_section_tests.cpp)
target_link_libraries(test_better_pull_review_qt_insights_agents_section_tests PRIVATE BetterPullReview::AdapterQt)
bpr_enable_hardening(test_better_pull_review_qt_insights_agents_section_tests)
bpr_enable_warnings(test_better_pull_review_qt_insights_agents_section_tests)
bpr_add_network_isolated_test(NAME qt_insights_agents_section COMMAND test_better_pull_review_qt_insights_agents_section_tests)
set_tests_properties(qt_insights_agents_section PROPERTIES ENVIRONMENT "${bpr_qt_github_common_environment}" PASS_REGULAR_EXPRESSION "insights-agents-section:pass")

# [[BPR-2591]]. A pull request opened into its local worktree publishes its
# tour: the local head's Publish… and the warning before it.
bpr_add_executable(test_local_tour_publish local_tour_publish_tests.cpp)
target_link_libraries(test_local_tour_publish PRIVATE BetterPullReview::AdapterQt)
bpr_enable_hardening(test_local_tour_publish)
bpr_enable_warnings(test_local_tour_publish)
bpr_add_network_isolated_test(NAME qt_local_tour_publish COMMAND test_local_tour_publish)
set_tests_properties(qt_local_tour_publish PROPERTIES ENVIRONMENT "${bpr_qt_github_common_environment}" PASS_REGULAR_EXPRESSION "local-tour-publish:pass" TIMEOUT 30)
