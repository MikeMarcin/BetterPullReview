if(BPR_BUILD_QT OR BPR_BUILD_TOUR_CLI)
    if(APPLE AND (BUILD_TESTING OR BPR_BUILD_DESIGNATED_LIVE_MACOS_CAPSULE))
        find_library(
            BPR_DESIGNATED_LIVE_OBSERVER_SECURITY_FRAMEWORK
            Security
            REQUIRED
        )
        find_library(
            BPR_DESIGNATED_LIVE_OBSERVER_COREFOUNDATION_FRAMEWORK
            CoreFoundation
            REQUIRED
        )
        add_library(
            better_pull_review_designated_live_public_observer
            STATIC
                src/designated_live_public_observer.cpp
        )
        add_library(
            BetterPullReview::DesignatedLivePublicObserver
            ALIAS
            better_pull_review_designated_live_public_observer
        )
        target_link_libraries(
            better_pull_review_designated_live_public_observer
            PUBLIC
                BetterPullReview::Application
            PRIVATE
                glaze::glaze
                Threads::Threads
                "${BPR_DESIGNATED_LIVE_OBSERVER_COREFOUNDATION_FRAMEWORK}"
                "${BPR_DESIGNATED_LIVE_OBSERVER_SECURITY_FRAMEWORK}"
        )
        target_include_directories(
            better_pull_review_designated_live_public_observer
            PUBLIC
                "${CMAKE_CURRENT_SOURCE_DIR}/src"
        )
        target_compile_features(
            better_pull_review_designated_live_public_observer
            PUBLIC
                cxx_std_23
        )
        if(BUILD_TESTING)
            target_compile_definitions(
                better_pull_review_designated_live_public_observer
                PRIVATE
                    BPR_DESIGNATED_LIVE_PUBLIC_OBSERVER_TESTING=1
            )
        endif()
        bpr_enable_hardening(
            better_pull_review_designated_live_public_observer
        )
        bpr_enable_warnings(
            better_pull_review_designated_live_public_observer
        )
    endif()

    add_library(
        better_pull_review_adapter_github
        STATIC
            src/gh_cli_transport.cpp
            src/gh_cli_git_smart_transport.cpp
            src/github_capability_probe.cpp
            src/github_cli_process_runner.cpp
            src/github_host_profile.cpp
            src/github_http_helpers.cpp
			src/github_mutation_contract.cpp
			src/github_mutation_contract_edit_requests.cpp
			src/github_mutation_contract_edits.cpp
			src/github_mutation_contract_pending_review.cpp
			src/github_mutation_contract_publication.cpp
			src/github_mutation_contract_responses_and_observation.cpp
			src/github_mutation_contract_review_and_meta_requests.cpp
			src/github_mutation_contract_support.cpp
            src/github_publication_contract.cpp
            src/github_publication_session.cpp
            src/review_comment_permalink.cpp
            src/github_paged_read.cpp
            src/github_paged_read_metadata_and_timeline.cpp
            src/github_paged_read_page_wire.cpp
            src/github_paged_read_personal_discovery.cpp
            src/github_paged_read_point_reads.cpp
            src/github_paged_read_pull_request.cpp
            src/github_paged_read_record_parsing.cpp
            src/github_notifications_read.cpp
            src/github_babysat_read.cpp
            src/github_device_authorization_contract.cpp
        src/github_device_authorization_transport.cpp
            src/github_provider.cpp
            src/github_insights.cpp
            src/platform_body_digest.cpp
            src/github_read_contract.cpp
            src/github_read_normalizer.cpp
            src/github_wire_request_validation.cpp
			src/live_review_mutation_provider.cpp
            src/live_review_submission_provider.cpp
            src/review_submission_session.cpp
            src/staged_review_session.cpp
			src/review_mutation_provider_admission.cpp
            src/native_https_transport.cpp
            src/github_release_update.cpp
    )
    add_library(
        BetterPullReview::AdapterGitHub
        ALIAS
        better_pull_review_adapter_github
    )

    target_link_libraries(
        better_pull_review_adapter_github
        PUBLIC
            BetterPullReview::Application
        PRIVATE
            BetterPullReview::Fmt
            BetterPullReview::ProcessSupport
            Qt6::Core
            Qt6::Network
            glaze::glaze
            Threads::Threads
    )
    target_include_directories(
        better_pull_review_adapter_github
        PRIVATE
            "${CMAKE_CURRENT_SOURCE_DIR}/src"
            "${PROJECT_SOURCE_DIR}/src/application/src"
    )
    target_compile_features(
        better_pull_review_adapter_github
        PUBLIC
            cxx_std_23
    )
    if(BUILD_TESTING)
        target_compile_definitions(
            better_pull_review_adapter_github
            PRIVATE
                BPR_NATIVE_HTTPS_TESTING=1
        )
    endif()
    if(APPLE AND CMAKE_CXX_COMPILER_ID MATCHES "Clang")
        target_compile_definitions(
            better_pull_review_adapter_github
            PUBLIC
                _LIBCPP_ENABLE_EXPERIMENTAL
        )
    endif()

    if(APPLE)
        find_library(
            BPR_MACOS_SECURITY_FRAMEWORK
            Security
            REQUIRED
        )
        find_library(
            BPR_MACOS_COREFOUNDATION_FRAMEWORK
            CoreFoundation
            REQUIRED
        )
        target_sources(
            better_pull_review_adapter_github
            PRIVATE
                src/macos_keychain.cpp
        )
        target_link_libraries(
            better_pull_review_adapter_github
            PRIVATE
                "${BPR_MACOS_SECURITY_FRAMEWORK}"
                "${BPR_MACOS_COREFOUNDATION_FRAMEWORK}"
        )
    endif()

    if(UNIX)
        # [[BPR-1252]]. Each gh launch bounds its child's descriptor sweep.
        target_link_libraries(better_pull_review_adapter_github PRIVATE BetterPullReview::Platform)
    endif()

    if(WIN32)
        target_sources(
            better_pull_review_adapter_github
            PRIVATE
                src/windows_credential_manager.cpp
        )
        # [[BPR-1114]]. The gh CLI runner takes the platform target's launch
        # restriction, the same one the Git adapter's unguarded Git takes.
        target_link_libraries(
            better_pull_review_adapter_github
            PRIVATE
                Advapi32
                BetterPullReview::Platform
        )
    endif()

    if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
        target_sources(
            better_pull_review_adapter_github
            PRIVATE
                src/linux_secret_service.cpp
        )
        target_link_libraries(
            better_pull_review_adapter_github
            PRIVATE
                LibSecret::LibSecret
                OpenSSL::Crypto
        )
    endif()

    bpr_enable_hardening(better_pull_review_adapter_github)
    bpr_enable_warnings(better_pull_review_adapter_github)

    # [[BPR-1846]]. The GitHub CLI avatar helper: its own program, so the token
    # `gh auth token` gives it never enters the application. It links the core
    # (admission and framing), Qt Core (its gh launch) and Qt Network (its
    # HTTPS), and nothing else: no application host, no adapter.
    if(BPR_BUILD_QT)
        function(bpr_add_gh_avatar_helper target)
            bpr_add_executable(${target} src/gh_avatar_helper.cpp)
            target_link_libraries(
                ${target}
                PRIVATE
                    BetterPullReview::Core
                    BetterPullReview::Platform
                    Qt6::Core
                    Qt6::Network
            )
            bpr_enable_hardening(${target})
            bpr_enable_warnings(${target})
        endfunction()
        bpr_add_gh_avatar_helper(tool_better_pull_review_gh_avatar_helper)
        bpr_add_windows_version_resource(tool_better_pull_review_gh_avatar_helper "BetterPullReview GitHub CLI avatar helper")
        if(BUILD_TESTING)
            # The same source, with its loopback proxy and disposable
            # authority read from a file beside it; never shipped.
            bpr_add_gh_avatar_helper(test_better_pull_review_gh_avatar_helper)
            target_compile_definitions(test_better_pull_review_gh_avatar_helper PRIVATE BPR_GH_AVATAR_HELPER_TESTING=1)
            set_target_properties(test_better_pull_review_gh_avatar_helper PROPERTIES OUTPUT_NAME better_pull_review_gh_avatar_helper_fixture)
        endif()
    endif()
else()
    add_library(better_pull_review_adapter_github INTERFACE)
    add_library(
        BetterPullReview::AdapterGitHub
        ALIAS
        better_pull_review_adapter_github
    )
    target_link_libraries(
        better_pull_review_adapter_github
        INTERFACE
            BetterPullReview::Application
    )
endif()
