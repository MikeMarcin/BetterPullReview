if(BPR_BUILD_QT OR BPR_BUILD_TOUR_CLI)
    # [[BPR-1437]]. The one command-line reader, on QCommandLineParser, for
    # the desktop application and `bpr tour`.
    add_library(better_pull_review_command_line STATIC src/command_line.cpp)
    target_include_directories(better_pull_review_command_line PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")
    target_link_libraries(better_pull_review_command_line PUBLIC Qt6::Core)
    target_compile_features(better_pull_review_command_line PUBLIC cxx_std_23)
    bpr_enable_hardening(better_pull_review_command_line)
    bpr_enable_warnings(better_pull_review_command_line)
endif()

if(BPR_BUILD_TOUR_CLI)
    add_library(better_pull_review_tour_runtime STATIC src/tour_publication_plan.cpp src/tour_editor.cpp src/tour_feedback.cpp src/tour_cancellation.cpp src/tour_cli.cpp src/tour_text_input.cpp src/tour_runtime.cpp src/tour_owner_service.cpp src/tour_assist.cpp src/tour_remote.cpp src/github_cli_runtime.cpp src/worker_executor.cpp src/platform_credential_vault.cpp src/profile_admission.cpp src/terminal_text.cpp src/terminal_diagnostic_log.cpp src/local_draft_handoff.cpp src/local_draft_cli.cpp src/prompt_check_cli.cpp)
    add_library(BetterPullReview::TourRuntime ALIAS better_pull_review_tour_runtime)
    if(BUILD_TESTING)
        # [[BPR-1302]]. BPR_NATIVE_HTTPS_TESTING makes the GitHub adapter's
        # loopback proxy and fixture-CA factories visible to the remote reader,
        # as BPR-0515 does for the desktop composition, so the loopback course
        # can drive the real `bpr` through the real provider. Private and
        # BUILD_TESTING-only here as in the adapter.
        target_compile_definitions(better_pull_review_tour_runtime PRIVATE BPR_BUILD_TESTING=1 BPR_NATIVE_HTTPS_TESTING=1)
        # RFC-BPR-0136 ([[BPR-2537]]). The effect lanes' seeded jitter.
        target_sources(better_pull_review_tour_runtime PRIVATE src/test_jitter.cpp)
    endif()
    target_link_libraries(better_pull_review_tour_runtime PUBLIC BetterPullReview::Application
        PRIVATE better_pull_review_command_line BetterPullReview::AdapterGitHub BetterPullReview::AdapterGit BetterPullReview::AdapterSQLite BetterPullReview::AdapterWorkspace BetterPullReview::Platform Qt6::Core Qt6::Network)
    target_include_directories(better_pull_review_tour_runtime PRIVATE
        "${PROJECT_SOURCE_DIR}/src/adapters/github/src" "${PROJECT_SOURCE_DIR}/src/application/src" "${CMAKE_CURRENT_SOURCE_DIR}/include")
    target_compile_features(better_pull_review_tour_runtime PUBLIC cxx_std_23)
    bpr_enable_hardening(better_pull_review_tour_runtime)
    bpr_enable_warnings(better_pull_review_tour_runtime)
    # [[BPR-1830]]. A command that holds its profile's lease writes its
    # tour.operation records to the profile's own diagnostic
    # log, where the graph builds the logging adapter.
    if(TARGET BetterPullReview::AdapterLogging)
        target_link_libraries(better_pull_review_tour_runtime PRIVATE BetterPullReview::AdapterLogging)
        target_compile_definitions(better_pull_review_tour_runtime PRIVATE BPR_TERMINAL_DIAGNOSTICS=1)
    endif()
    if(WIN32)
        # [[BPR-1791]]. The gh child's environment and search locations come
        # from the shell's known folders (SHGetKnownFolderPath, CoTaskMemFree).
        target_link_libraries(better_pull_review_tour_runtime PRIVATE Shell32 Ole32)
    endif()
    bpr_add_executable(app_bpr src/tour_main.cpp src/installed_runtime.cpp)
    target_link_libraries(app_bpr PRIVATE BetterPullReview::TourRuntime Qt6::Core)
    bpr_enable_hardening(app_bpr)
    bpr_enable_warnings(app_bpr)
    install(TARGETS app_bpr RUNTIME DESTINATION bin COMPONENT TourCLI)
    if(TARGET tool_better_pull_review_agent_supervisor)
        # The existing isolated Git engine uses this process supervisor.
        install(TARGETS tool_better_pull_review_agent_supervisor RUNTIME DESTINATION bin COMPONENT TourCLI)
    endif()
    if(WIN32 AND BPR_MIMALLOC_ACTIVE)
        install(FILES "$<TARGET_FILE:mimalloc>" "$<TARGET_FILE_DIR:mimalloc>/mimalloc-redirect.dll"
            DESTINATION bin COMPONENT TourCLI)
    endif()
    if(APPLE)
        install(TARGETS better_pull_review_xdiff LIBRARY DESTINATION lib COMPONENT TourCLI)
        if(BPR_MIMALLOC_ACTIVE)
            install(FILES "$<TARGET_FILE:mimalloc>" DESTINATION lib COMPONENT TourCLI)
        endif()
        set_target_properties(tool_better_pull_review_agent_supervisor PROPERTIES INSTALL_RPATH "@executable_path/../lib")
        set_target_properties(app_bpr PROPERTIES INSTALL_RPATH "@executable_path/../lib")
        get_target_property(bpr_tour_qt_core Qt6::Core IMPORTED_LOCATION_RELEASE)
        get_filename_component(bpr_tour_qt_lib "${bpr_tour_qt_core}/../../../.." ABSOLUTE)
        foreach(bpr_tour_framework IN ITEMS QtCore QtNetwork)
            install(DIRECTORY "${bpr_tour_qt_lib}/${bpr_tour_framework}.framework"
                DESTINATION lib COMPONENT TourCLI
                PATTERN Headers EXCLUDE PATTERN Modules EXCLUDE PATTERN "*.prl" EXCLUDE)
        endforeach()
        install(FILES "${bpr_tour_qt_lib}/../plugins/tls/libqsecuretransportbackend.dylib"
            DESTINATION lib/bpr/plugins/tls COMPONENT TourCLI)
        file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/tour-qt.conf" "[Paths]\nPlugins=../lib/bpr/plugins\n")
        install(FILES "${CMAKE_CURRENT_BINARY_DIR}/tour-qt.conf" DESTINATION bin RENAME qt.conf COMPONENT TourCLI)
    elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        # [[BPR-1267]]. As on macOS, the install carries its own Qt: Core,
        # Network and the ICU they need under lib/, the TLS plugin under
        # lib/bpr/tls and a qt.conf naming lib/bpr as the plugin root, so the
        # installed bpr needs no Qt on the system, as the packaged application
        # does (packaging/package_runtime.py). Each library is the real file
        # under its soname, so no symlink can point outside the prefix. The
        # plugin takes Qt Core and Network from the process that loads it.
        set_target_properties(app_bpr PROPERTIES INSTALL_RPATH "$ORIGIN/../lib")
        if(BPR_MIMALLOC_ACTIVE)
            install(FILES "$<TARGET_FILE:mimalloc>" DESTINATION lib
                RENAME "$<TARGET_SONAME_FILE_NAME:mimalloc>" COMPONENT TourCLI)
            set_target_properties(tool_better_pull_review_agent_supervisor PROPERTIES INSTALL_RPATH "$ORIGIN;$ORIGIN/../lib")
        endif()
        install(TARGETS better_pull_review_xdiff LIBRARY DESTINATION lib COMPONENT TourCLI)
        get_target_property(bpr_tour_qt_core Qt6::Core LOCATION)
        get_filename_component(bpr_tour_qt_lib "${bpr_tour_qt_core}" DIRECTORY)
        foreach(bpr_tour_library IN ITEMS Qt6Core Qt6Network icui18n icuuc icudata)
            file(GLOB bpr_tour_sonames "${bpr_tour_qt_lib}/lib${bpr_tour_library}.so.*")
            list(FILTER bpr_tour_sonames INCLUDE REGEX "/lib${bpr_tour_library}\\.so\\.[0-9]+$")
            list(LENGTH bpr_tour_sonames bpr_tour_soname_count)
            if(NOT bpr_tour_soname_count EQUAL 1)
                message(FATAL_ERROR "TourCLI expects one lib${bpr_tour_library} soname in ${bpr_tour_qt_lib}")
            endif()
            file(REAL_PATH "${bpr_tour_sonames}" bpr_tour_library_file)
            get_filename_component(bpr_tour_soname "${bpr_tour_sonames}" NAME)
            install(FILES "${bpr_tour_library_file}" DESTINATION lib RENAME "${bpr_tour_soname}" COMPONENT TourCLI)
        endforeach()
        install(FILES "${bpr_tour_qt_lib}/../plugins/tls/libqopensslbackend.so"
            DESTINATION lib/bpr/tls COMPONENT TourCLI)
        file(WRITE "${CMAKE_CURRENT_BINARY_DIR}/tour-qt.conf" "[Paths]\nPlugins=../lib/bpr\n")
        install(FILES "${CMAKE_CURRENT_BINARY_DIR}/tour-qt.conf" DESTINATION bin RENAME qt.conf COMPONENT TourCLI)
    elseif(WIN32)
        install(TARGETS better_pull_review_xdiff RUNTIME DESTINATION bin COMPONENT TourCLI)
    else()
        set_target_properties(app_bpr PROPERTIES INSTALL_RPATH_USE_LINK_PATH TRUE)
    endif()
    if(BPR_DISTRIBUTION_BUILD)
        target_compile_definitions(app_bpr PRIVATE BPR_DISTRIBUTION_BUILD=1)
        if(APPLE AND BPR_BUILD_QT)
            # RFC-BPR-0044 bundled-cli-r1: the desktop package uses its own
            # restricted PlugIns directory, shared by the headless executable.
            target_compile_definitions(app_bpr PRIVATE BPR_BUNDLED_TOUR_CLI=1)
            target_compile_definitions(better_pull_review_tour_runtime PRIVATE BPR_BUNDLED_TOUR_CLI=1)
        else()
            target_compile_definitions(app_bpr PRIVATE BPR_INSTALLED_TOUR_CLI=1)
        endif()
        get_filename_component(bpr_tour_qt_root "${Qt6_DIR}/../../.." ABSOLUTE)
        set(bpr_tour_library_directory "lib/")
        if(WIN32)
            set(bpr_tour_library_directory "bin/")
        endif()
        set(bpr_tour_allocator "\"${bpr_tour_library_directory}$<TARGET_FILE_NAME:mimalloc>\":\"$<TARGET_FILE:mimalloc>\"")
        if(WIN32)
            string(APPEND bpr_tour_allocator ",\"bin/mimalloc-redirect.dll\":\"$<TARGET_FILE_DIR:mimalloc>/mimalloc-redirect.dll\"")
        endif()
        file(GENERATE OUTPUT "${CMAKE_BINARY_DIR}/_bpr/tour-package-inputs.json" CONTENT
            "{\"schema\":\"bpr.tour-package-inputs.v1\",\"layout\":\"tour-cli\",\"platform\":\"${CMAKE_SYSTEM_NAME}\",\"version\":\"${PROJECT_VERSION}\",\"releaseCohort\":${BPR_RELEASE_JSON},\"qt_version\":\"${BPR_PRODUCT_QT_VERSION}\",\"qt_root\":\"${bpr_tour_qt_root}\",\"source\":\"${PROJECT_SOURCE_DIR}\",\"cache\":\"${CPM_SOURCE_CACHE}\",\"app\":\"$<TARGET_FILE:app_bpr>\",\"helpers\":[\"$<TARGET_FILE:tool_better_pull_review_agent_supervisor>\"],\"private_libraries\":{\"${bpr_tour_library_directory}$<TARGET_FILE_NAME:better_pull_review_xdiff>\":\"$<TARGET_FILE:better_pull_review_xdiff>\",${bpr_tour_allocator}},\"families\":{\"agent_integrations\":false,\"local_automation\":true}}\n")
    endif()
endif()

if(BPR_BUILD_QT)
    add_library(
        better_pull_review_composition
        STATIC
            src/foundation_application.cpp
            src/github_application.cpp
            src/github_application/agent_composition.cpp
            src/github_application/application_desktop.cpp
            src/github_application/application_startup.cpp
            src/github_application/application_windows.cpp
            src/github_application/babysat_preparation_runner.cpp
            src/github_application/babysat_update_reader.cpp
            src/github_application/blob_sources.cpp
            src/github_application/cli_accounts.cpp
            src/github_application/defect_identity.cpp
            src/github_application/device_authorization_composition.cpp
            src/github_application/first_answer_launch.cpp
            src/github_application/fixture_appearance_course.cpp
            src/github_application/fixture_course_modality.cpp
            src/github_application/fixture_course_support.cpp
            src/github_application/fixture_defect_course.cpp
            src/github_application/fixture_effect_holds_and_agent_evidence.cpp
            src/github_application/fixture_feedback_response_course.cpp
            src/github_application/fixture_label_authoring_course.cpp
            src/github_application/fixture_reply_and_draft_courses.cpp
            src/github_application/fixture_review_ledger_course.cpp
            src/github_application/fixture_review_round_trip_course.cpp
            src/github_application/fixture_start_and_evidence.cpp
            src/github_application/fixture_start_review_course.cpp
            src/github_application/fixture_startup.cpp
            src/github_application/fixture_threaded_reply_course.cpp
            src/github_application/fixture_uiforetw_capture.cpp
            src/github_application/fixture_uiforetw_course.cpp
            src/github_application/fixture_uiforetw_observation.cpp
            src/github_application/fixture_workbench_course.cpp
            src/github_application/github_presentation_projections.cpp
            src/github_application/insights_metrics.cpp
            src/github_application/profile_hosts.cpp
            src/github_application/profile_runtime.cpp
            src/github_application/profile_runtime_construction.cpp
            src/github_application/profile_runtime_release_access.cpp
            src/github_application/profile_runtime_shutdown.cpp
            src/github_application/profile_runtime_sign_in.cpp
            src/github_application/public_preview_wire_self_check.cpp
            src/github_application/public_preview_wire_transport.cpp
            src/github_application/queue_notifications.cpp
            src/github_application/review_agent_stack.cpp
            src/github_application/review_mutation_selection.cpp
            src/github_application/session_settings.cpp
            src/github_application/skill_runs.cpp
            src/github_application/startup_failures.cpp
            src/github_application/theme_document_file.cpp
            src/github_application/tour_owner_replies.cpp
            src/github_application/window_account_setup.cpp
            src/github_application/window_agent_chat.cpp
            src/github_application/window_agent_setup.cpp
            src/github_application/window_commit_asks.cpp
            src/github_application/window_commit_filter.cpp
            src/github_application/window_composition.cpp
            src/github_application/window_construction.cpp
            src/github_application/window_defects.cpp
            src/github_application/window_device_authorization.cpp
            src/github_application/window_explain_file.cpp
            src/github_application/window_quick_ask.cpp
            src/github_application/window_follow_up.cpp
            src/github_application/window_chat_queues.cpp
            src/github_application/window_check_asks.cpp
            src/github_application/window_local_comments.cpp
            src/github_application/window_github_reads.cpp
            src/github_application/window_navigation.cpp
            src/github_application/window_read_state.cpp
            src/github_application/window_returning_review.cpp
            src/github_application/window_feedback_response.cpp
            src/github_application/window_review_drafts.cpp
            src/github_application/window_review_lanes.cpp
            src/github_application/window_review_ledger.cpp
            src/github_application/window_review_mutations.cpp
            src/github_application/window_shutdown.cpp
            src/github_application/window_sign_in.cpp
            src/github_application/window_skills.cpp
            src/github_application/window_suggest_change.cpp
            src/github_application/window_tours.cpp
            src/github_application/window_unattachable_comment.cpp
            src/github_application/window_workbench.cpp
            src/github_application/workbench_composition.cpp
            src/pane_find_controller.cpp
            src/pr_search_controller.cpp
            src/github_cli_runtime.cpp
            src/profile_desktop.cpp
            src/platform_credential_vault.cpp
            src/release_maintenance_controls.cpp
            src/profile_data_reset.cpp
            src/diagnostic_export_directory.cpp
            src/diagnostic_controls.cpp
            src/release_update_desktop.cpp
            src/review_submission_workflow.cpp
            src/tour_publication_plan.cpp
            src/tour_owner_service.cpp
            src/tour_assist.cpp
            src/private_review_workflow.cpp
            src/local_draft_desktop.cpp
            # [[BPR-2673]]. Reveal in Finder, Show in Explorer, Show in File Manager.
            src/file_manager_launcher.cpp
            src/local_draft_search.cpp
            src/local_draft_workflow_exchange.cpp
            src/local_draft_handoff.cpp
            src/profile_admission.cpp
            src/system_browser_opener.cpp
            src/worker_executor.cpp
            src/terminal_diagnostics.cpp
            src/about_desktop.cpp
    )
    # [[BPR-1720]]. Help › About's facts: the version and configuration
    # here, and the commit from a header every build brings up to date.
    include("${PROJECT_SOURCE_DIR}/cmake/BprBuildIdentity.cmake")
    bpr_add_build_identity(better_pull_review_composition)
    set_source_files_properties(
        src/about_desktop.cpp
        PROPERTIES
            COMPILE_DEFINITIONS
                "BPR_ABOUT_VERSION=\"${PROJECT_VERSION}\";BPR_ABOUT_CONFIGURATION=\"$<CONFIG>\""
    )
    if(BUILD_TESTING)
        target_link_libraries(better_pull_review_composition PRIVATE glaze::glaze)
        target_sources(
            better_pull_review_composition
            PRIVATE
                src/github_public_path_fixture.cpp
                src/private_review_fixture_course.cpp
                src/review_submission_fixture.cpp
                # RFC-BPR-0136 ([[BPR-2537]]). The effect lanes' seeded jitter.
                src/test_jitter.cpp
        )
        # [[BPR-2537]]. The profile arms the SQLite adapter's test-only
        # commit observer with that jitter; the declaration is test-build only.
        target_compile_definitions(better_pull_review_composition PRIVATE BPR_SQLITE_TESTING=1)
    endif()
    # [[BPR-2631]]. More than a hundred macOS Debug test drivers would
    # otherwise each carry the same code and Mach-O symbol tables. Reuse
    # the app's compiled objects, including their full debug information.
    if(BPR_SHARE_TEST_COMPOSITION)
        add_library(better_pull_review_test_composition SHARED $<TARGET_OBJECTS:better_pull_review_composition>)
        target_link_libraries(better_pull_review_test_composition PUBLIC better_pull_review_composition)
        add_library(BetterPullReview::Composition ALIAS better_pull_review_test_composition)
    else()
        add_library(BetterPullReview::Composition ALIAS better_pull_review_composition)
    endif()

    target_link_libraries(
        better_pull_review_composition
        PUBLIC
            BetterPullReview::Application
            BetterPullReview::AdapterGitHub
            BetterPullReview::AdapterGit
            BetterPullReview::AdapterSQLite
            BetterPullReview::AdapterWorkspace
            BetterPullReview::AdapterLogging
            BetterPullReview::AdapterSyntax
            BetterPullReview::AdapterQt
            BetterPullReview::AdapterUpdate
            BetterPullReview::ProcessSupport
            Threads::Threads
    )
    # [[BPR-1179]]. The agent launch adapter, the MCP context helper and the
    # agent hosts are composed only in a graph that builds them; an agent-free
    # composition names none of them, so its link closure cannot contain them.
    if(BPR_BUILD_AGENT_INTEGRATIONS)
        target_link_libraries(
            better_pull_review_composition
            PUBLIC
                BetterPullReview::AdapterAI
                BetterPullReview::AdapterAgent
                BetterPullReview::AdapterMcp
        )
        target_compile_definitions(better_pull_review_composition PUBLIC BPR_AGENT_INTEGRATIONS=1)
    endif()
    # Local automation is the owner command channel the bpr command line
    # reaches. Without it the desktop binds no command endpoint.
    if(BPR_BUILD_LOCAL_AUTOMATION)
        target_compile_definitions(better_pull_review_composition PUBLIC BPR_LOCAL_AUTOMATION=1)
    endif()
    target_include_directories(
        better_pull_review_composition
        PUBLIC
            "${CMAKE_CURRENT_SOURCE_DIR}/include"
        PRIVATE
            "${CMAKE_CURRENT_SOURCE_DIR}/src"
            "${PROJECT_SOURCE_DIR}/src/adapters/github/src"
            "${PROJECT_SOURCE_DIR}/src/application/src"
    )
    target_compile_features(better_pull_review_composition PUBLIC cxx_std_23)
    if(BPR_BUILD_AGENT_INTEGRATIONS)
        target_compile_definitions(better_pull_review_composition PRIVATE
            "BPR_MCP_HELPER_FILE_NAME=\"$<TARGET_FILE_NAME:tool_better_pull_review_mcp_context_helper>\"")
    endif()
    # [[BPR-1846]]. The GitHub CLI avatar helper, beside the application in
    # every graph; the tests-enabled one runs it from the build tree.
    target_compile_definitions(better_pull_review_composition PRIVATE
        "BPR_GH_AVATAR_HELPER_FILE_NAME=\"$<TARGET_FILE_NAME:tool_better_pull_review_gh_avatar_helper>\""
        "$<$<BOOL:${BUILD_TESTING}>:BPR_GH_AVATAR_HELPER_EXECUTABLE=\"$<TARGET_FILE:tool_better_pull_review_gh_avatar_helper>\">")
    add_dependencies(better_pull_review_composition tool_better_pull_review_gh_avatar_helper)
    bpr_enable_hardening(better_pull_review_composition)
    bpr_enable_warnings(better_pull_review_composition)
    if(WIN32)
        # [[BPR-1791]]. The gh child's environment and search locations come
        # from the shell's known folders (SHGetKnownFolderPath, CoTaskMemFree).
        target_link_libraries(better_pull_review_composition PRIVATE Shell32 Ole32)
    endif()
    if(MSVC)
        # github_application.cpp exceeds the COFF object's section limit in the
        # windows-dev Debug graph (C1128).
        target_compile_options(better_pull_review_composition PRIVATE /bigobj)
    endif()
    if(WIN32)
        # [[BPR-0653]]. The strip is the Windows title row. Removing the system
        # title bar goes through Qt's Windows native interface, which Qt reaches
        # through private headers: pinned to the Qt the build provides and
        # rechecked on every Qt upgrade. Only the headers are taken, the one
        # versioned directory each module installs, as the macOS native menu
        # course takes QtGui's.
        target_sources(better_pull_review_composition PRIVATE src/windows_title_row_host.cpp)
        set(bpr_qt_private_include_dirs "")
        foreach(bpr_qt_private_module IN ITEMS QtCore QtGui)
            file(GLOB bpr_qt_private_headers LIST_DIRECTORIES true
                "${Qt6Gui_DIR}/../../../include/${bpr_qt_private_module}/[0-9]*.[0-9]*.[0-9]*")
            list(LENGTH bpr_qt_private_headers bpr_qt_private_header_count)
            if(NOT bpr_qt_private_header_count EQUAL 1)
                message(FATAL_ERROR
                    "Expected one versioned ${bpr_qt_private_module} private header directory, found: "
                    "${bpr_qt_private_headers}")
            endif()
            list(APPEND bpr_qt_private_include_dirs
                "${bpr_qt_private_headers}" "${bpr_qt_private_headers}/${bpr_qt_private_module}")
        endforeach()
        target_include_directories(better_pull_review_composition SYSTEM PRIVATE ${bpr_qt_private_include_dirs})
    endif()
    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        # [[BPR-1024]]. On the xcb platform, Qt's focus window follows the
        # window the X server focused, not an activation request the window
        # manager may refuse.
        target_sources(better_pull_review_composition PRIVATE src/xcb_activation_host.cpp)
        target_link_libraries(better_pull_review_composition PRIVATE PkgConfig::BPR_XCB)
    endif()
    if(BUILD_TESTING)
        # [[BPR-2177]] (owner, 2026-11-14). The fixture agent a tests-on build
        # runs in place of a real one: one program, copied as `claude`, as
        # `codex` and ([[BPR-2423]]) as Antigravity's `agy` into the build's
        # `fixture-agent` folder, which the composition names. Looks never
        # spend the owner's agent usage.
        add_executable(bpr_fixture_agent "${PROJECT_SOURCE_DIR}/tests/support/fixture_agent_main.cpp")
        target_compile_features(bpr_fixture_agent PRIVATE cxx_std_23)
        add_custom_command(TARGET bpr_fixture_agent POST_BUILD
            COMMAND "${CMAKE_COMMAND}" -E make_directory "${CMAKE_BINARY_DIR}/fixture-agent"
            COMMAND "${CMAKE_COMMAND}" -E copy_if_different "$<TARGET_FILE:bpr_fixture_agent>" "${CMAKE_BINARY_DIR}/fixture-agent/claude$<$<PLATFORM_ID:Windows>:.exe>"
            COMMAND "${CMAKE_COMMAND}" -E copy_if_different "$<TARGET_FILE:bpr_fixture_agent>" "${CMAKE_BINARY_DIR}/fixture-agent/codex$<$<PLATFORM_ID:Windows>:.exe>"
            COMMAND "${CMAKE_COMMAND}" -E copy_if_different "$<TARGET_FILE:bpr_fixture_agent>" "${CMAKE_BINARY_DIR}/fixture-agent/agy$<$<PLATFORM_ID:Windows>:.exe>"
            VERBATIM)
        add_dependencies(better_pull_review_composition bpr_fixture_agent)
        target_compile_definitions(better_pull_review_composition PRIVATE
            "BPR_FIXTURE_AGENT_DIRECTORY=\"${CMAKE_BINARY_DIR}/fixture-agent\"")
        # [[BPR-1515]]. The ledger course delivers the Accept key where the
        # platform hands it to Qt, including the macOS shortcut offer.
        if(APPLE)
            file(GLOB bpr_ledger_qtgui_headers LIST_DIRECTORIES true
                "${Qt6Gui_DIR}/../../QtGui.framework/Headers/[0-9]*.[0-9]*.[0-9]*")
        else()
            file(GLOB bpr_ledger_qtgui_headers LIST_DIRECTORIES true
                "${Qt6Gui_DIR}/../../../include/QtGui/[0-9]*.[0-9]*.[0-9]*")
        endif()
        list(LENGTH bpr_ledger_qtgui_headers bpr_ledger_qtgui_header_count)
        if(NOT bpr_ledger_qtgui_header_count EQUAL 1)
            message(FATAL_ERROR "Expected one versioned QtGui private header directory, found: ${bpr_ledger_qtgui_headers}")
        endif()
        target_include_directories(better_pull_review_composition SYSTEM PRIVATE
            "${bpr_ledger_qtgui_headers}" "${bpr_ledger_qtgui_headers}/QtGui")
        target_compile_definitions(
            better_pull_review_composition
            PRIVATE
                BPR_BUILD_TESTING=1
                # BPR-0515. Makes the GitHub adapter's fixture transport
                # factories visible to the composition, so a tests-enabled run
                # can compose its device-authorization wire against a closed
                # loopback port and deny its own egress locally. The seam is
                # the adapter's existing one and stays private and
                # BUILD_TESTING-only in both targets; a tests-disabled build
                # cannot see the declarations and does not link the symbols.
                BPR_NATIVE_HTTPS_TESTING=1
                "BPR_GITHUB_CONTRACT_FIXTURE_ROOT=\"${PROJECT_SOURCE_DIR}/tests/fixtures/github/contracts/v1\""
                # RFC-BPR-0084. GitHub's rendering and served images of the
                # markdown-images contract, beside the contract tree.
                "BPR_GITHUB_MARKDOWN_IMAGES_FIXTURE_ROOT=\"${PROJECT_SOURCE_DIR}/tests/fixtures/github/markdown-images/v1\""
                "BPR_GITHUB_CAPABILITY_FIXTURE_ROOT=\"${PROJECT_SOURCE_DIR}/tests/fixtures/github/capabilities/v1\""
                # RFC-BPR-0017. The promoted signed-out bodies. The recorded
                # public-path fixture serves the inline review conversation
                # from the same captures the contract tests read, so the one
                # operation only a signed-out read issues is replayed from a
                # promoted live body rather than from a second invention.
                "BPR_RFC0017_ANONYMOUS_FIXTURE_ROOT=\"${PROJECT_SOURCE_DIR}/tests/fixtures/github/rfc0017-anonymous-v001\""
                "BPR_GITHUB_PULL_REQUEST_FIXTURE_ROOT=\"${PROJECT_SOURCE_DIR}/tests/fixtures/github/pull-requests\""
                "BPR_GITHUB_DEVICE_AUTHORIZATION_FIXTURE_ROOT=\"${PROJECT_SOURCE_DIR}/tests/fixtures/github/device-authorization/v1\""
                # RFC-BPR-0016 renewal. Documented rather than recorded, and a
                # separate root so the refresh course cannot read a documented
                # projection as a captured one.
                "BPR_GITHUB_DEVICE_DOCUMENTED_FIXTURE_ROOT=\"${PROJECT_SOURCE_DIR}/tests/fixtures/github/device-authorization/documented-v1\""
        )
        if(BPR_BUILD_AGENT_INTEGRATIONS)
            target_compile_definitions(
                better_pull_review_composition
                PRIVATE
                    # RFC-BPR-0012. The tests-enabled composition supervises the
                    # shipped helper out of the build tree; the shipped one resolves
                    # it beside its own executable. The construction is the same in
                    # both graphs, and only the path differs.
                    "BPR_MCP_HELPER_EXECUTABLE=\"$<TARGET_FILE:tool_better_pull_review_mcp_context_helper>\""
            )
            add_dependencies(
                better_pull_review_composition
                tool_better_pull_review_mcp_context_helper
            )
        endif()
    endif()

    bpr_add_executable(
        app_better_pull_review
        main.cpp
        src/attended_source_identity.cpp
        src/installed_resources.cpp
        src/installed_runtime.cpp
    )
    bpr_add_windows_version_resource(app_better_pull_review "BetterPullReview")
    if(WIN32)
        # [[BPR-1789]]. A windowed program, so launching it opens no console.
        # The CRT's own entry still calls main(), so startup is unchanged; a
        # parent that redirects stderr (the test courses) still reads it.
        # `bpr`, the command-line tool, stays a console program.
        set_target_properties(app_better_pull_review PROPERTIES WIN32_EXECUTABLE TRUE)
        if(MSVC)
            target_link_options(app_better_pull_review PRIVATE "/ENTRY:mainCRTStartup")
        endif()
    endif()
    if(BPR_DISTRIBUTION_BUILD)
        target_compile_definitions(app_better_pull_review PRIVATE BPR_DISTRIBUTION_BUILD=1)
    endif()
    # [[BPR-1179]]. The MCP context helper sits beside the application only
    # where agent integrations are built; an agent-free image has none to find.
    if(BPR_BUILD_AGENT_INTEGRATIONS)
        add_dependencies(app_better_pull_review tool_better_pull_review_mcp_context_helper)
        set_property(TARGET app_better_pull_review APPEND PROPERTY LINK_DEPENDS
            "$<TARGET_FILE:tool_better_pull_review_mcp_context_helper>")
        add_custom_command(TARGET app_better_pull_review POST_BUILD
            COMMAND "${CMAKE_COMMAND}" -E copy_if_different
                "$<TARGET_FILE:tool_better_pull_review_mcp_context_helper>"
                "$<TARGET_FILE_DIR:app_better_pull_review>/$<TARGET_FILE_NAME:tool_better_pull_review_mcp_context_helper>"
            VERBATIM)
    endif()
    # [[BPR-1846]]. Every package carries the GitHub CLI avatar helper beside
    # the application, as it does the supervisor.
    add_dependencies(app_better_pull_review tool_better_pull_review_gh_avatar_helper)
    set_property(TARGET app_better_pull_review APPEND PROPERTY LINK_DEPENDS
        "$<TARGET_FILE:tool_better_pull_review_gh_avatar_helper>")
    add_custom_command(TARGET app_better_pull_review POST_BUILD
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different
            "$<TARGET_FILE:tool_better_pull_review_gh_avatar_helper>"
            "$<TARGET_FILE_DIR:app_better_pull_review>/$<TARGET_FILE_NAME:tool_better_pull_review_gh_avatar_helper>"
        VERBATIM)
    if(APPLE)
        bpr_add_executable(tool_bpr_update_helper update_helper_main.cpp)
        set_target_properties(tool_bpr_update_helper PROPERTIES OUTPUT_NAME bpr_update_helper)
        target_link_libraries(tool_bpr_update_helper PRIVATE BetterPullReview::AdapterUpdate Qt6::Core)
        bpr_enable_hardening(tool_bpr_update_helper)
        bpr_enable_warnings(tool_bpr_update_helper)
        add_dependencies(app_better_pull_review tool_bpr_update_helper)
        set_property(TARGET app_better_pull_review APPEND PROPERTY LINK_DEPENDS "$<TARGET_FILE:tool_bpr_update_helper>")
        add_custom_command(TARGET app_better_pull_review POST_BUILD
            COMMAND "${CMAKE_COMMAND}" -E copy_if_different "$<TARGET_FILE:tool_bpr_update_helper>"
                "$<TARGET_FILE_DIR:app_better_pull_review>/bpr_update_helper"
            VERBATIM)
    endif()
    # The bundled agent supervisor sits beside the application image on every
    # platform that has one ([[BPR-0622]] added Windows). [[BPR-1179]]. Every
    # graph keeps it, agent-free included: a guarded Git launch runs inside it.
    if(UNIX OR WIN32)
        add_dependencies(app_better_pull_review tool_better_pull_review_agent_supervisor)
        set_property(TARGET app_better_pull_review APPEND PROPERTY LINK_DEPENDS
            "$<TARGET_FILE:tool_better_pull_review_agent_supervisor>")
        add_custom_command(TARGET app_better_pull_review POST_BUILD
            COMMAND "${CMAKE_COMMAND}" -E copy_if_different
                "$<TARGET_FILE:tool_better_pull_review_agent_supervisor>"
                "$<TARGET_FILE_DIR:app_better_pull_review>/$<TARGET_FILE_NAME:tool_better_pull_review_agent_supervisor>"
            VERBATIM)
    endif()

    if(APPLE)
        # BPR-0351. The application authenticates its stage-one supervisor
        # before QApplication exists, so the channel cannot live behind the
        # composition library the way the rest of the application does. It is
        # compiled into both graphs and both executables: the supervisor is the
        # other half of the same handshake, and a contract that links it proves
        # the halves against each other rather than against a copy.
        find_library(BPR_PROVENANCE_SECURITY_FRAMEWORK Security REQUIRED)
        find_library(
            BPR_PROVENANCE_COREFOUNDATION_FRAMEWORK
            CoreFoundation
            REQUIRED
        )
        target_sources(
            app_better_pull_review
            PRIVATE
                src/designated_live_macos_provenance.cpp
                src/designated_live_macos_capsule_identity.cpp
        )
        target_include_directories(
            app_better_pull_review
            PRIVATE
                "${CMAKE_CURRENT_SOURCE_DIR}/src"
        )
        target_link_libraries(
            app_better_pull_review
            PRIVATE
                "${BPR_PROVENANCE_COREFOUNDATION_FRAMEWORK}"
                "${BPR_PROVENANCE_SECURITY_FRAMEWORK}"
                bsm
        )
    endif()

	set(
		bpr_attended_review_source_surface
		src/app/CMakeLists.txt
		src/app/main.cpp
		src/app/src/attended_source_identity.hpp
		src/app/src/attended_source_identity.cpp
		src/app/include/bpr/app/command_line.hpp
		src/app/src/command_line.cpp
		src/app/include/bpr/app/github_application.hpp
		src/app/src/github_application.cpp
		src/app/src/github_application/agent_composition.cpp
		src/app/src/github_application/agent_composition.hpp
		src/app/src/github_application/application_desktop.cpp
		src/app/src/github_application/application_startup.cpp
		src/app/src/github_application/application_startup.hpp
		src/app/src/github_application/application_windows.cpp
		src/app/src/github_application/babysat_preparation_runner.cpp
		src/app/src/github_application/babysat_preparation_runner.hpp
		src/app/src/github_application/babysat_update_reader.cpp
		src/app/src/github_application/babysat_update_reader.hpp
		src/app/src/github_application/blob_sources.cpp
		src/app/src/github_application/blob_sources.hpp
		src/app/src/github_application/cli_accounts.cpp
		src/app/src/github_application/cli_accounts.hpp
		src/app/src/github_application/defect_identity.cpp
		src/app/src/github_application/defect_identity.hpp
		src/app/src/github_application/device_authorization_composition.cpp
		src/app/src/github_application/device_authorization_composition.hpp
		src/app/src/github_application/first_answer_launch.cpp
		src/app/src/github_application/first_answer_launch.hpp
		src/app/src/github_application/fixture_appearance_course.cpp
		src/app/src/github_application/fixture_course_modality.cpp
		src/app/src/github_application/fixture_course_support.cpp
		src/app/src/github_application/fixture_course_support.hpp
		src/app/src/github_application/fixture_defect_course.cpp
		src/app/src/github_application/fixture_effect_holds_and_agent_evidence.cpp
		src/app/src/github_application/fixture_feedback_response_course.cpp
		src/app/src/github_application/fixture_label_authoring_course.cpp
		src/app/src/github_application/fixture_reply_and_draft_courses.cpp
		src/app/src/github_application/fixture_review_ledger_course.cpp
		src/app/src/github_application/fixture_review_round_trip_course.cpp
		src/app/src/github_application/fixture_start_and_evidence.cpp
		src/app/src/github_application/fixture_start_review_course.cpp
		src/app/src/github_application/fixture_startup.cpp
		src/app/src/github_application/fixture_threaded_reply_course.cpp
		src/app/src/github_application/fixture_uiforetw_capture.cpp
		src/app/src/github_application/fixture_uiforetw_course.cpp
		src/app/src/github_application/fixture_uiforetw_observation.cpp
		src/app/src/github_application/fixture_uiforetw_observation.hpp
		src/app/src/github_application/fixture_workbench_course.cpp
		src/app/src/github_application/github_presentation_projections.cpp
		src/app/src/github_application/github_presentation_projections.hpp
		src/app/src/github_application/insights_metrics.cpp
		src/app/src/github_application/insights_metrics.hpp
		src/app/src/github_application/profile_hosts.cpp
		src/app/src/github_application/profile_hosts.hpp
		src/app/src/github_application/profile_runtime.cpp
		src/app/src/github_application/profile_runtime.hpp
		src/app/src/github_application/profile_runtime_construction.cpp
		src/app/src/github_application/profile_runtime_release_access.cpp
		src/app/src/github_application/profile_runtime_shutdown.cpp
		src/app/src/github_application/profile_runtime_sign_in.cpp
		src/app/src/github_application/public_preview_wire_self_check.cpp
		src/app/src/github_application/public_preview_wire_transport.cpp
		src/app/src/github_application/public_preview_wire_transport.hpp
		src/app/src/github_application/queue_notifications.cpp
		src/app/src/github_application/queue_notifications.hpp
		src/app/src/github_application/review_agent_stack.cpp
		src/app/src/github_application/review_agent_stack.hpp
		src/app/src/github_application/review_mutation_selection.cpp
		src/app/src/github_application/review_mutation_selection.hpp
		src/app/src/github_application/session_settings.cpp
		src/app/src/github_application/session_settings.hpp
		src/app/src/github_application/skill_runs.cpp
		src/app/src/github_application/skill_runs.hpp
		src/app/src/github_application/startup_failures.cpp
		src/app/src/github_application/startup_failures.hpp
		src/app/src/github_application/theme_document_file.cpp
		src/app/src/github_application/theme_document_file.hpp
		src/app/src/github_application/tour_owner_replies.cpp
		src/app/src/github_application/tour_owner_replies.hpp
		src/app/src/github_application/window_account_setup.cpp
		src/app/src/github_application/window_agent_chat.cpp
		src/app/src/github_application/window_agent_setup.cpp
		src/app/src/github_application/window_commit_asks.cpp
		src/app/src/github_application/window_commit_filter.cpp
		src/app/src/github_application/window_composition.cpp
		src/app/src/github_application/window_composition.hpp
		src/app/src/github_application/window_construction.cpp
		src/app/src/github_application/window_defects.cpp
		src/app/src/github_application/window_device_authorization.cpp
		src/app/src/github_application/window_explain_file.cpp
		src/app/src/github_application/window_quick_ask.cpp
		src/app/src/github_application/window_follow_up.cpp
		src/app/src/github_application/window_chat_queues.cpp
		src/app/src/github_application/window_check_asks.cpp
		src/app/src/github_application/window_local_comments.cpp
		src/app/src/github_application/window_github_reads.cpp
		src/app/src/github_application/window_navigation.cpp
		src/app/src/github_application/window_probe_states.hpp
		src/app/src/github_application/window_read_state.cpp
		src/app/src/github_application/window_returning_review.cpp
		src/app/src/github_application/window_feedback_response.cpp
		src/app/src/github_application/window_review_drafts.cpp
		src/app/src/github_application/window_review_lanes.cpp
		src/app/src/github_application/window_review_lanes.hpp
		src/app/src/github_application/window_review_ledger.cpp
		src/app/src/github_application/window_review_mutations.cpp
		src/app/src/github_application/window_shutdown.cpp
		src/app/src/github_application/window_sign_in.cpp
		src/app/src/github_application/window_skills.cpp
		src/app/src/github_application/window_suggest_change.cpp
		src/app/src/github_application/window_tours.cpp
		src/app/src/github_application/window_unattachable_comment.cpp
		src/app/src/github_application/window_workbench.cpp
		src/app/src/github_application/workbench_composition.cpp
		src/app/src/github_application/workbench_composition.hpp
		src/app/src/review_submission_workflow.hpp
		src/app/src/review_submission_workflow.cpp
            src/app/src/private_review_workflow.cpp
        src/app/src/private_review_workflow.hpp
		src/application/include/bpr/application/review_submission_application_host.hpp
		src/application/include/bpr/application/review_submission_contract.hpp
		src/application/include/bpr/application/review_submission_port.hpp
		src/application/include/bpr/application/review_submission_recovery_port.hpp
		src/application/src/review_submission_execution_authority.hpp
		src/application/src/review_submission_application_host.cpp
		src/application/src/review_submission_contract.cpp
		src/application/src/review_submission_recovery_contract.cpp
		src/adapters/github/src/live_review_submission_provider.hpp
		src/adapters/github/src/live_review_submission_provider.cpp
		src/adapters/github/src/review_submission_session.hpp
		src/adapters/github/src/review_submission_session.cpp
		src/adapters/sqlite/include/bpr/adapters/sqlite/review_submission_recovery_store.hpp
		src/core/include/bpr/core/review_submission.hpp
		src/core/src/review_submission.cpp
		src/adapters/qt/include/bpr/qt/review_submission_editor.hpp
		src/adapters/qt/src/review_submission_editor.cpp
		src/adapters/qt/include/bpr/qt/workbench_window.hpp
		src/adapters/qt/src/workbench_window.cpp
		src/adapters/qt/src/workbench_window_central_surface.cpp
		src/adapters/qt/src/workbench_window_comments_and_threads.cpp
		src/adapters/qt/src/workbench_window_construction.cpp
		src/adapters/qt/src/workbench_window_defects_and_home_rows.cpp
		src/adapters/qt/src/workbench_window_drafts_and_behaviour.cpp
		src/adapters/qt/src/workbench_window_github_presentation.cpp
		src/adapters/qt/src/workbench_window_header_and_queue_settings.cpp
		src/adapters/qt/src/workbench_window_home_landing.cpp
		src/adapters/qt/src/workbench_window_home_views.cpp
		src/adapters/qt/src/workbench_window_queue_controls_and_menus.cpp
		src/adapters/qt/src/workbench_window_replies_and_review_composition.cpp
		src/adapters/qt/src/workbench_window_repositories_and_files.cpp
		src/adapters/qt/src/workbench_window_settings_and_layout.cpp
		src/adapters/qt/src/workbench_window_support.cpp
		src/adapters/qt/src/workbench_window_support.hpp
		src/application/CMakeLists.txt
		src/application/include/bpr/application/review_mutation_application_host.hpp
		src/application/include/bpr/application/review_mutation_recovery_port.hpp
		src/application/src/designated_review_authority_bootstrap.cpp
		src/application/src/review_mutation_execution_authority.hpp
		src/application/src/review_mutation_application_host.cpp
		src/application/src/review_mutation_coordinator.cpp
		src/application/src/review_mutation_contract.cpp
		src/adapters/github/CMakeLists.txt
		src/adapters/github/src/github_mutation_contract.hpp
		src/adapters/github/src/github_mutation_contract.cpp
		src/adapters/github/src/github_mutation_contract_edit_requests.cpp
		src/adapters/github/src/github_mutation_contract_edits.cpp
		src/adapters/github/src/github_mutation_contract_publication.cpp
		src/adapters/github/src/github_mutation_contract_responses_and_observation.cpp
		src/adapters/github/src/github_mutation_contract_review_and_meta_requests.cpp
		src/adapters/github/src/github_mutation_contract_support.cpp
		src/adapters/github/src/github_mutation_contract_support.hpp
		src/adapters/github/src/designated_review_public_observer.hpp
		src/adapters/github/src/designated_live_public_observer.hpp
		src/adapters/github/src/designated_live_public_observer.cpp
		src/adapters/github/src/live_review_mutation_provider.hpp
		src/adapters/github/src/live_review_mutation_provider.cpp
		src/adapters/github/src/native_https_transport.hpp
		src/adapters/github/src/native_https_transport.cpp
		src/adapters/sqlite/CMakeLists.txt
		src/adapters/sqlite/include/bpr/adapters/sqlite/review_mutation_recovery_store.hpp
		src/adapters/sqlite/src/review_mutation_recovery_store.cpp
		src/app/src/designated_live_macos_supervisor.cpp
		src/app/src/designated_live_macos_provenance.hpp
		src/app/src/designated_live_macos_provenance.cpp
		src/app/src/designated_live_macos_capsule_identity.hpp
		src/app/src/designated_live_macos_capsule_identity.cpp
		src/app/src/designated_live_macos_supervisor_identity.hpp
		src/app/src/designated_live_macos_supervisor_identity.cpp
		src/app/src/designated_live_macos_supervisor_launch.hpp
		src/app/src/designated_live_macos_supervisor_launch.cpp
		cmake/BprDesignatedLiveStageZero.cmake
		cmake/BprTestIsolation.cmake
		scripts/designated_live_macos_capsule.py
	)
	set(bpr_attended_review_source_manifest "")
	set(bpr_attended_review_source_surface_absolute "")
	foreach(relative_path IN LISTS bpr_attended_review_source_surface)
		set(source_path "${PROJECT_SOURCE_DIR}/${relative_path}")
		list(APPEND bpr_attended_review_source_surface_absolute "${source_path}")
		file(SHA256 "${source_path}" source_sha256)
		string(
			APPEND
			bpr_attended_review_source_manifest
			"${relative_path}=${source_sha256}\n"
		)
	endforeach()
	set_property(
		DIRECTORY
		APPEND
		PROPERTY CMAKE_CONFIGURE_DEPENDS
			${bpr_attended_review_source_surface_absolute}
	)
	string(
		SHA256
		BPR_ATTENDED_REVIEW_SOURCE_SHA256
		"${bpr_attended_review_source_manifest}"
	)
    target_link_libraries(
        app_better_pull_review
        PRIVATE
            # Keep the application itself static even in a tests-enabled build.
            better_pull_review_composition
            better_pull_review_command_line
    )
    # [[BPR-1901]]. Keep the volatile source fingerprint out of main.cpp and
    # unrelated application objects; the source surface above stays complete.
    set_property(SOURCE src/attended_source_identity.cpp APPEND PROPERTY COMPILE_DEFINITIONS
        "BPR_ATTENDED_REVIEW_SOURCE_SHA256=\"${BPR_ATTENDED_REVIEW_SOURCE_SHA256}\"")
    target_compile_definitions(
        app_better_pull_review
        PRIVATE
            "BPR_VERSION=\"${PROJECT_VERSION}\""
            "BPR_BUILD_CONFIGURATION=\"$<CONFIG>\""
    )

    set(bpr_app_icon_root "${PROJECT_SOURCE_DIR}/packaging/icons")
    set(
        bpr_app_icon_pngs
        "${bpr_app_icon_root}/png/16x16/better_pull_review.png"
        "${bpr_app_icon_root}/png/24x24/better_pull_review.png"
        "${bpr_app_icon_root}/png/32x32/better_pull_review.png"
        "${bpr_app_icon_root}/png/40x40/better_pull_review.png"
        "${bpr_app_icon_root}/png/48x48/better_pull_review.png"
        "${bpr_app_icon_root}/png/64x64/better_pull_review.png"
        "${bpr_app_icon_root}/png/128x128/better_pull_review.png"
        "${bpr_app_icon_root}/png/256x256/better_pull_review.png"
        "${bpr_app_icon_root}/png/512x512/better_pull_review.png"
    )
    bpr_add_qt_resources(
        app_better_pull_review
        better_pull_review_app_icon
        PREFIX
            "/icons"
        BASE
            "${bpr_app_icon_root}/png"
        FILES
            ${bpr_app_icon_pngs}
    )
    # [[BPR-0974]]. Last of the resource collections: the icon above, the Dif
    # strips and the syntax definitions. A tests-disabled Windows image ships
    # them in this bundle beside it and registers it before any resource is
    # read (src/installed_resources.cpp); a tests-enabled Windows graph builds
    # the same bundle for its contract and embeds as before.
    bpr_add_qt_resource_bundle(app_better_pull_review)

    if(WIN32)
        enable_language(RC)
        set(
            bpr_app_icon_windows_resource
            "${bpr_app_icon_root}/windows/better_pull_review.rc"
        )
        target_sources(
            app_better_pull_review
            PRIVATE
                "${bpr_app_icon_windows_resource}"
        )
        set_source_files_properties(
            "${bpr_app_icon_windows_resource}"
            PROPERTIES
                OBJECT_DEPENDS
                    "${bpr_app_icon_root}/windows/better_pull_review.ico"
        )
    elseif(APPLE)
        set(bpr_archive_notices "${CMAKE_BINARY_DIR}/_bpr/LibArchive-NOTICES.txt")
        set_source_files_properties("${bpr_archive_notices}" PROPERTIES MACOSX_PACKAGE_LOCATION "Resources")
        target_sources(app_better_pull_review PRIVATE "${bpr_archive_notices}")
        # Both macOS graphs are application bundles. macOS Notification Center
        # registers applications by bundle identity, so an unbundled process
        # cannot request authorization, never gains a System Settings entry,
        # and its delivery requests go nowhere: the attended notification
        # course binds the tests-enabled executable, and a bare Mach-O could
        # not have produced a banner for anyone to click (BPR-0392).
        set(
            bpr_app_icon_macos
            "${bpr_app_icon_root}/macos/better_pull_review.icns"
        )
        set_source_files_properties(
            "${bpr_app_icon_macos}"
            PROPERTIES
                MACOSX_PACKAGE_LOCATION "Resources"
        )
        target_sources(
            app_better_pull_review
            PRIVATE
                "${bpr_app_icon_macos}"
        )
        if(BUILD_TESTING)
            # A deliberately distinct identifier and display name. Notification
            # Center keys authorization by bundle identity, so sharing the
            # shipped identifier would let a tests-enabled build grant or
            # consume the shipped application's permission. `OUTPUT_NAME` stays
            # at `bpr_add_executable`'s default, so the executable inside the
            # bundle is still `better_pull_review`: documented paths and the
            # selected-graph boundary verifier keep finding it by name, and
            # every registered test resolves it through `TARGET_FILE`.
            set_target_properties(
                app_better_pull_review
                PROPERTIES
                    MACOSX_BUNDLE TRUE
                    MACOSX_BUNDLE_BUNDLE_NAME "BetterPullReview (tests)"
                    MACOSX_BUNDLE_BUNDLE_VERSION "${BPR_RELEASE_MAC_VERSION}"
                    MACOSX_BUNDLE_GUI_IDENTIFIER
                        "io.github.MikeMarcin.BetterPullReview.tests"
                    MACOSX_BUNDLE_ICON_FILE "better_pull_review.icns"
                    MACOSX_BUNDLE_INFO_PLIST
                        "${PROJECT_SOURCE_DIR}/packaging/macos/Info.plist.in"
                    MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
                    MACOSX_BUNDLE_LONG_VERSION_STRING "${BPR_RELEASE_DISPLAY_VERSION}"
            )
        else()
            set(BPR_MACOS_CODESIGN_IDENTITY "-" CACHE STRING
                "Local Mac application signing identity; - uses ad-hoc signing")
            set_target_properties(
                app_better_pull_review
                PROPERTIES
                    OUTPUT_NAME "BetterPullReview"
                    MACOSX_BUNDLE TRUE
                    MACOSX_BUNDLE_BUNDLE_NAME "BetterPullReview"
                    MACOSX_BUNDLE_BUNDLE_VERSION "${BPR_RELEASE_MAC_VERSION}"
                    MACOSX_BUNDLE_GUI_IDENTIFIER
                        "com.gamecoretech.betterpullreview"
                    MACOSX_BUNDLE_ICON_FILE "better_pull_review.icns"
                    MACOSX_BUNDLE_INFO_PLIST
                        "${PROJECT_SOURCE_DIR}/packaging/macos/Info.plist.in"
                    MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}"
                    MACOSX_BUNDLE_LONG_VERSION_STRING "${BPR_RELEASE_DISPLAY_VERSION}"
            )
            # Seal the completed bundle, not only the linker's Mach-O image.
            # A stable locally configured identity also survives rebuilds for
            # Keychain trust. No timestamp service or notarization is contacted.
            add_custom_command(TARGET app_better_pull_review POST_BUILD
                COMMAND /usr/bin/codesign --force --deep
                    --sign "${BPR_MACOS_CODESIGN_IDENTITY}" --timestamp=none
                    "$<TARGET_BUNDLE_DIR:app_better_pull_review>"
                VERBATIM)
        endif()
    endif()

    if(BUILD_TESTING)
        target_include_directories(
            app_better_pull_review
            PRIVATE
                "${CMAKE_CURRENT_SOURCE_DIR}/src"
                "${PROJECT_SOURCE_DIR}/tests/support"
        )
        target_compile_definitions(
            app_better_pull_review
            PRIVATE
                BPR_BUILD_TESTING=1
        )
        if(APPLE)
            find_library(
                BPR_MACOS_APPEARANCE_COREFOUNDATION_FRAMEWORK
                CoreFoundation
                REQUIRED
            )
            target_link_libraries(
                app_better_pull_review
                PRIVATE
                    "${BPR_MACOS_APPEARANCE_COREFOUNDATION_FRAMEWORK}"
            )
        endif()
    endif()
    bpr_enable_hardening(app_better_pull_review)
    bpr_enable_warnings(app_better_pull_review)

    if(BPR_BUILD_DESIGNATED_LIVE_MACOS_CAPSULE)
        if(NOT APPLE OR BUILD_TESTING)
            message(
                FATAL_ERROR
                "The designated live macOS capsule is a tests-disabled macOS target"
            )
        endif()
        if(NOT TARGET Python3::Interpreter)
            message(
                FATAL_ERROR
                "The designated live macOS capsule requires the configured Python interpreter"
            )
        endif()
        include("${PROJECT_SOURCE_DIR}/cmake/BprDesignatedLiveStageZero.cmake")
        find_library(BPR_DESIGNATED_LIVE_SECURITY_FRAMEWORK Security REQUIRED)
        find_library(
            BPR_DESIGNATED_LIVE_COREFOUNDATION_FRAMEWORK
            CoreFoundation
            REQUIRED
        )
        find_program(
            BPR_DESIGNATED_LIVE_MACDEPLOYQT
            NAMES macdeployqt
            HINTS "${Qt6_DIR}/../../../bin"
            NO_DEFAULT_PATH
            REQUIRED
        )
        file(
            SHA256
            "${PROJECT_SOURCE_DIR}/scripts/designated_live_macos_capsule.py"
            BPR_DESIGNATED_LIVE_VERIFIER_SHA256
        )
        bpr_add_executable(
            tool_better_pull_review_designated_live_supervisor
            src/designated_live_macos_supervisor.cpp
            src/designated_live_macos_provenance.cpp
            src/designated_live_macos_capsule_identity.cpp
            src/designated_live_macos_supervisor_identity.cpp
            src/designated_live_macos_supervisor_launch.cpp
        )
        target_link_libraries(
            tool_better_pull_review_designated_live_supervisor
            PRIVATE
                BetterPullReview::DesignatedLivePublicObserver
                "${BPR_DESIGNATED_LIVE_COREFOUNDATION_FRAMEWORK}"
                "${BPR_DESIGNATED_LIVE_SECURITY_FRAMEWORK}"
                bsm
        )
        target_compile_definitions(
            tool_better_pull_review_designated_live_supervisor
            PRIVATE
                "BPR_ATTENDED_REVIEW_SOURCE_SHA256=\"${BPR_ATTENDED_REVIEW_SOURCE_SHA256}\""
                "BPR_DESIGNATED_LIVE_VERIFIER_SHA256=\"${BPR_DESIGNATED_LIVE_VERIFIER_SHA256}\""
        )
        target_compile_features(
            tool_better_pull_review_designated_live_supervisor
            PRIVATE
                cxx_std_23
        )
        bpr_enable_hardening(tool_better_pull_review_designated_live_supervisor)
        bpr_enable_warnings(tool_better_pull_review_designated_live_supervisor)

        set(
            bpr_designated_live_capsule_parent
            "${CMAKE_BINARY_DIR}/designated-live/${BPR_ATTENDED_REVIEW_SOURCE_SHA256}"
        )
        set(
            bpr_designated_live_capsule_root
            "${bpr_designated_live_capsule_parent}/capsule"
        )
        set(
            bpr_designated_live_capsule_inventory
            "${bpr_designated_live_capsule_parent}/capsule.inventory"
        )
        set(
            bpr_designated_live_capsule_stamp
            "${bpr_designated_live_capsule_parent}/capsule.stamp"
        )
        set(
            bpr_designated_live_capsule_image
            "${bpr_designated_live_capsule_parent}/capsule.dmg"
        )
        set(
            bpr_designated_live_capsule_image_digest
            "${bpr_designated_live_capsule_parent}/capsule.dmg.sha256"
        )
        set(
            bpr_designated_live_source_manifest
            "${bpr_designated_live_capsule_parent}/source-manifest.txt"
        )
        set(
            bpr_designated_live_probe_mount_parent
            "${bpr_designated_live_capsule_parent}/probe-mounts"
        )
        file(
            GENERATE
            OUTPUT "${bpr_designated_live_source_manifest}"
            CONTENT "${bpr_attended_review_source_manifest}"
        )
        set(
            bpr_designated_live_producer_loader_command
            "$<TARGET_FILE:Python3::Interpreter>"
            -I
            -S
            -c
            "${BPR_DESIGNATED_LIVE_STAGE_ZERO_PRELOADER}"
            "${PROJECT_SOURCE_DIR}/scripts/designated_live_macos_capsule.py"
            "${BPR_DESIGNATED_LIVE_VERIFIER_SHA256}"
        )
        bpr_designated_live_stage_zero_command(
            bpr_designated_live_probe_command
            PROBE
            SCRIPT "${PROJECT_SOURCE_DIR}/scripts/designated_live_macos_capsule.py"
            SCRIPT_SHA256 "${BPR_DESIGNATED_LIVE_VERIFIER_SHA256}"
            IMAGE "${bpr_designated_live_capsule_image}"
            EXPECTED_IMAGE_SHA256_FILE "${bpr_designated_live_capsule_image_digest}"
            MOUNT_PARENT "${bpr_designated_live_probe_mount_parent}"
            SOURCE_SHA256 "${BPR_ATTENDED_REVIEW_SOURCE_SHA256}"
        )
        add_custom_command(
            OUTPUT
                "${bpr_designated_live_capsule_stamp}"
                "${bpr_designated_live_capsule_inventory}"
                "${bpr_designated_live_capsule_image}"
                "${bpr_designated_live_capsule_image_digest}"
            COMMAND
                "${CMAKE_COMMAND}" -E remove_directory
                "${bpr_designated_live_capsule_root}"
            COMMAND
                "${CMAKE_COMMAND}" -E rm -f
                "${bpr_designated_live_capsule_image}"
                "${bpr_designated_live_capsule_image_digest}"
            COMMAND
                ${bpr_designated_live_producer_loader_command}
                build
                --application "$<TARGET_BUNDLE_DIR:app_better_pull_review>"
                --supervisor
                "$<TARGET_FILE:tool_better_pull_review_designated_live_supervisor>"
                --verifier
                "${PROJECT_SOURCE_DIR}/scripts/designated_live_macos_capsule.py"
                --output "${bpr_designated_live_capsule_root}"
                --inventory "${bpr_designated_live_capsule_inventory}"
                --source-sha256 "${BPR_ATTENDED_REVIEW_SOURCE_SHA256}"
                --macdeployqt "${BPR_DESIGNATED_LIVE_MACDEPLOYQT}"
            COMMAND
                ${bpr_designated_live_producer_loader_command}
                image
                --capsule "${bpr_designated_live_capsule_root}"
                --inventory "${bpr_designated_live_capsule_inventory}"
                --output "${bpr_designated_live_capsule_image}"
                --image-digest "${bpr_designated_live_capsule_image_digest}"
                --source-sha256 "${BPR_ATTENDED_REVIEW_SOURCE_SHA256}"
            COMMAND
                ${bpr_designated_live_probe_command}
            COMMAND
                "${CMAKE_COMMAND}" -E touch
                "${bpr_designated_live_capsule_stamp}"
            DEPENDS
                app_better_pull_review
                tool_better_pull_review_designated_live_supervisor
                "${PROJECT_SOURCE_DIR}/scripts/designated_live_macos_capsule.py"
                "${PROJECT_SOURCE_DIR}/cmake/BprDesignatedLiveStageZero.cmake"
                "${PROJECT_SOURCE_DIR}/cmake/BprTestIsolation.cmake"
                "${bpr_designated_live_source_manifest}"
            VERBATIM
        )
        add_custom_target(
            designated_live_macos_capsule
            DEPENDS
                "${bpr_designated_live_capsule_stamp}"
                "${bpr_designated_live_capsule_inventory}"
                "${bpr_designated_live_capsule_image}"
                "${bpr_designated_live_capsule_image_digest}"
                "${bpr_designated_live_source_manifest}"
        )
        set_property(
            TARGET designated_live_macos_capsule
            PROPERTY BPR_DESIGNATED_LIVE_CAPSULE_ROOT
                "${bpr_designated_live_capsule_root}"
        )
        set_property(
            TARGET designated_live_macos_capsule
            PROPERTY BPR_DESIGNATED_LIVE_CAPSULE_INVENTORY
                "${bpr_designated_live_capsule_inventory}"
        )
        set_property(
            TARGET designated_live_macos_capsule
            PROPERTY BPR_DESIGNATED_LIVE_CAPSULE_IMAGE
                "${bpr_designated_live_capsule_image}"
        )
        set_property(
            TARGET designated_live_macos_capsule
            PROPERTY BPR_DESIGNATED_LIVE_CAPSULE_IMAGE_DIGEST
                "${bpr_designated_live_capsule_image_digest}"
        )
        set_property(
            TARGET designated_live_macos_capsule
            PROPERTY BPR_DESIGNATED_LIVE_SOURCE_MANIFEST
                "${bpr_designated_live_source_manifest}"
        )
    endif()
else()
    add_library(better_pull_review_composition INTERFACE)
    add_library(
        BetterPullReview::Composition
        ALIAS
        better_pull_review_composition
    )
    target_link_libraries(
        better_pull_review_composition
        INTERFACE
            BetterPullReview::Application
            BetterPullReview::AdapterGitHub
            BetterPullReview::AdapterGit
            BetterPullReview::AdapterSQLite
    )
endif()
