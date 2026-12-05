bpr_add_network_isolated_test(
    NAME epoch_history_fixture_contract
    WINDOWS_UNCONTAINED
    COMMAND
        Python3::Interpreter
        "${PROJECT_SOURCE_DIR}/tests/scripts/verify_epoch_history_fixture.py"
        --git
        "$<TARGET_FILE:Git::Git>"
        --manifest
        "${PROJECT_SOURCE_DIR}/tests/fixtures/git/epoch-history/v1/manifest.json"
        --source
        "${PROJECT_SOURCE_DIR}/src/app/src/github_public_path_fixture.cpp"
)
set_tests_properties(
    epoch_history_fixture_contract
    PROPERTIES
        PASS_REGULAR_EXPRESSION "EPOCH_HISTORY_FIXTURE_OK"
        TIMEOUT 30
)

bpr_add_network_isolated_test(
    NAME profile_window_restoration_fixture_contract
    WINDOWS_UNCONTAINED
    COMMAND Python3::Interpreter
        "${PROJECT_SOURCE_DIR}/tests/scripts/verify_profile_window_restoration_fixture.py"
        --git "$<TARGET_FILE:Git::Git>"
)
set_tests_properties(profile_window_restoration_fixture_contract PROPERTIES
    PASS_REGULAR_EXPRESSION "PROFILE_WINDOW_RESTORATION_FIXTURE_OK" TIMEOUT 30)

bpr_add_network_isolated_test(
    NAME modified_endpoint_fixture_contract
    WINDOWS_UNCONTAINED
    COMMAND Python3::Interpreter
        "${PROJECT_SOURCE_DIR}/tests/scripts/verify_modified_endpoint_fixture.py"
        --git "$<TARGET_FILE:Git::Git>"
)
set_tests_properties(modified_endpoint_fixture_contract PROPERTIES
    PASS_REGULAR_EXPRESSION "MODIFIED_ENDPOINT_FIXTURE_OK" TIMEOUT 30)

# [[BPR-0880]] Rebuilds the fsck-severity packs from their recipe, checks the
# frozen bytes against it, and proves the installed Git accepts every fsck
# message identifier the adapter ships. A Git that refuses one would fail every
# import, so this row fails on the station whose Git is too old instead.
bpr_add_network_isolated_test(
    NAME fsck_severity_fixture_contract
    WINDOWS_UNCONTAINED
    COMMAND
        Python3::Interpreter
        "${PROJECT_SOURCE_DIR}/tests/scripts/fsck_severity_fixture.py"
        --fixture
        "${PROJECT_SOURCE_DIR}/tests/fixtures/git/fsck-severity/v1"
        --git
        "$<TARGET_FILE:Git::Git>"
        --source
        "${PROJECT_SOURCE_DIR}/src/adapters/git/src/installed_git_process.cpp"
)
set_tests_properties(
    fsck_severity_fixture_contract
    PROPERTIES
        PASS_REGULAR_EXPRESSION "FSCK_SEVERITY_FIXTURE_OK"
        TIMEOUT 60
)

bpr_add_executable(
    test_better_pull_review_git_process_contract_tests
    git_process_contract_tests.cpp
    ../../src/adapters/git/src/installed_git_process.cpp
)
target_include_directories(
    test_better_pull_review_git_process_contract_tests
    PRIVATE
        ../../src/adapters/git/include
)
target_link_libraries(
    test_better_pull_review_git_process_contract_tests
    PRIVATE
        BetterPullReview::Application
        glaze::glaze
        Qt6::Core
        Threads::Threads
)
target_compile_definitions(
    test_better_pull_review_git_process_contract_tests
    PRIVATE
        BPR_INSTALLED_GIT_PROCESS_FAULT_INJECTION=1
        # RFC-BPR-0096, owner continue-at-latest amendment, 2026-11-24: the
        # workspace move's crash course stops at the ownership checkpoints.
        BPR_WORKSPACE_OWNERSHIP_FAULT_INJECTION=1
        BPR_TEST_GIT_EXECUTABLE="$<TARGET_FILE:Git::Git>"
        BPR_FSCK_SEVERITY_FIXTURE_ROOT="${PROJECT_SOURCE_DIR}/tests/fixtures/git/fsck-severity/v1"
)
if(TARGET tool_better_pull_review_agent_supervisor)
    add_dependencies(test_better_pull_review_git_process_contract_tests tool_better_pull_review_agent_supervisor)
    target_compile_definitions(test_better_pull_review_git_process_contract_tests PRIVATE
        "BPR_AGENT_SUPERVISOR_EXECUTABLE=\"$<TARGET_FILE:tool_better_pull_review_agent_supervisor>\"")
endif()
if(APPLE AND CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    target_compile_definitions(
        test_better_pull_review_git_process_contract_tests
        PRIVATE
            _LIBCPP_ENABLE_EXPERIMENTAL
    )
endif()
bpr_enable_hardening(
    test_better_pull_review_git_process_contract_tests
)
bpr_enable_warnings(
    test_better_pull_review_git_process_contract_tests
)

bpr_add_network_isolated_test(
    NAME git_process_contract
    WINDOWS_UNCONTAINED
    COMMAND test_better_pull_review_git_process_contract_tests
)
# RFC-BPR-0096's continue-at-latest amendment adds the partial-history move
# and the ownership record's compaction, with a crash at each step: the whole
# contract took 143 s on macOS arm64 Debug, and timed out at 180 s beside other
# builds. Twice that bounds a hang.
set_tests_properties(
    git_process_contract
    PROPERTIES
        TIMEOUT 300
)
# [[BPR-2215]]. [[BPR-2294]]'s 20,003-file linked-clone course writes that
# fixture and checks it out three times; NTFS takes longer than 180 s for it
# (timed out at 69e55ae10 and 5c0a5c902 after reaching it). The whole contract
# took 214.65 s in Release at 6d2ceba96; twice that bounds a hang.
if(WIN32)
    # The clone fixture's Git child was still running after repeated failures
    # with co-runners in Release. The build 145 serial control passed.
    set_tests_properties(git_process_contract PROPERTIES
        TIMEOUT 430
        RUN_SERIAL "$<CONFIG:Release>")
endif()

bpr_add_executable(
    test_better_pull_review_git_cache_contract_tests
    git_cache_contract_tests.cpp
    ../../src/adapters/git/src/installed_git_cache.cpp
    ../../src/adapters/git/src/installed_git_process.cpp
)
target_include_directories(
    test_better_pull_review_git_cache_contract_tests
    PRIVATE
        ../../src/adapters/git/include
)
target_link_libraries(
    test_better_pull_review_git_cache_contract_tests
    PRIVATE
        BetterPullReview::Application
        glaze::glaze
        Qt6::Core
        Threads::Threads
)
target_compile_definitions(
    test_better_pull_review_git_cache_contract_tests
    PRIVATE
        BPR_INSTALLED_GIT_CACHE_FAULT_INJECTION=1
        BPR_TEST_GIT_EXECUTABLE="$<TARGET_FILE:Git::Git>"
)
if(APPLE AND CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    target_compile_definitions(
        test_better_pull_review_git_cache_contract_tests
        PRIVATE
            _LIBCPP_ENABLE_EXPERIMENTAL
    )
endif()
bpr_enable_hardening(
    test_better_pull_review_git_cache_contract_tests
)
bpr_enable_warnings(
    test_better_pull_review_git_cache_contract_tests
)

bpr_add_network_isolated_test(
    NAME git_cache_contract
    WINDOWS_UNCONTAINED
    COMMAND test_better_pull_review_git_cache_contract_tests
)
set_tests_properties(
    git_cache_contract
    PROPERTIES
        TIMEOUT 600
)

bpr_add_network_isolated_test(
    NAME git_sparse_cache_contract
    WINDOWS_UNCONTAINED
    COMMAND test_better_pull_review_git_cache_contract_tests --sparse
)
set_tests_properties(git_sparse_cache_contract PROPERTIES TIMEOUT 180)

if(APPLE)
    bpr_add_network_isolated_test(
        NAME git_pristine_remount_recovery
        COMMAND test_better_pull_review_git_cache_contract_tests --pristine-remount
    )
    set_tests_properties(git_pristine_remount_recovery PROPERTIES TIMEOUT 180)
endif()

if(BPR_BUILD_AGENT_INTEGRATIONS) # [[BPR-1179]]
bpr_add_executable(test_better_pull_review_migrated_binding_agent migrated_binding_agent_fixture.cpp)
target_link_libraries(test_better_pull_review_migrated_binding_agent PRIVATE BetterPullReview::AdapterMcp)
bpr_enable_hardening(test_better_pull_review_migrated_binding_agent)
bpr_enable_warnings(test_better_pull_review_migrated_binding_agent)

bpr_add_executable(
    test_better_pull_review_epoch_maintenance_integration_tests
    epoch_maintenance_integration_tests.cpp
)
target_link_libraries(
    test_better_pull_review_epoch_maintenance_integration_tests
    PRIVATE
        BetterPullReview::AdapterGit
        BetterPullReview::AdapterSQLite
        BetterPullReview::SQLite3
        BetterPullReview::AdapterMcp
        BetterPullReview::AdapterAgent
        Qt6::Core
        Threads::Threads
)
target_compile_definitions(
    test_better_pull_review_epoch_maintenance_integration_tests
    PRIVATE
        BPR_SQLITE_TESTING=1
        BPR_MIGRATED_BINDING_AGENT_EXECUTABLE="$<TARGET_FILE:test_better_pull_review_migrated_binding_agent>"
        BPR_TEST_GIT_EXECUTABLE="$<TARGET_FILE:Git::Git>"
)
add_dependencies(test_better_pull_review_epoch_maintenance_integration_tests test_better_pull_review_migrated_binding_agent)
if(APPLE AND CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    target_compile_definitions(
        test_better_pull_review_epoch_maintenance_integration_tests
        PRIVATE
            _LIBCPP_ENABLE_EXPERIMENTAL
    )
endif()
bpr_enable_hardening(
    test_better_pull_review_epoch_maintenance_integration_tests
)
bpr_enable_warnings(
    test_better_pull_review_epoch_maintenance_integration_tests
)

bpr_add_network_isolated_test(
    NAME epoch_maintenance_integration
    WINDOWS_UNCONTAINED
    COMMAND test_better_pull_review_epoch_maintenance_integration_tests
)
set_tests_properties(
    epoch_maintenance_integration
    PROPERTIES
        TIMEOUT 90
)
endif()

# [[BPR-0846]]. The live path's update fetch over a local upload-pack that
# honours haves, through the real host, protocol, cache and catalog, plus the
# two refusals. Uncontained on Windows for the same canonical storage-root
# reason as epoch_maintenance_integration, whose composition it shares.
bpr_add_executable(
    test_better_pull_review_haves_trimmed_pack_integration_tests
    haves_trimmed_pack_integration_tests.cpp
)
target_link_libraries(
    test_better_pull_review_haves_trimmed_pack_integration_tests
    PRIVATE
        BetterPullReview::AdapterGit
        BetterPullReview::AdapterSQLite
        Qt6::Core
        Threads::Threads
)
target_compile_definitions(
    test_better_pull_review_haves_trimmed_pack_integration_tests
    PRIVATE
        BPR_TEST_GIT_EXECUTABLE="$<TARGET_FILE:Git::Git>"
)
if(APPLE AND CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    target_compile_definitions(
        test_better_pull_review_haves_trimmed_pack_integration_tests
        PRIVATE
            _LIBCPP_ENABLE_EXPERIMENTAL
    )
endif()
bpr_enable_hardening(test_better_pull_review_haves_trimmed_pack_integration_tests)
if(WIN32)
    # [[BPR-1138]]. tests/support/scratch_directory.hpp makes a Windows root
    # with the platform target's owner-private descriptor.
    target_link_libraries(test_better_pull_review_haves_trimmed_pack_integration_tests PRIVATE advapi32 BetterPullReview::Platform)
endif()
bpr_enable_warnings(test_better_pull_review_haves_trimmed_pack_integration_tests)

foreach(bpr_haves_course IN ITEMS update missing-object unconnected tour-source historical historical-wall)
    bpr_add_network_isolated_test(
        NAME "git_haves_trimmed_pack_${bpr_haves_course}"
        WINDOWS_UNCONTAINED
        COMMAND test_better_pull_review_haves_trimmed_pack_integration_tests "--${bpr_haves_course}"
    )
    set_tests_properties("git_haves_trimmed_pack_${bpr_haves_course}" PROPERTIES TIMEOUT 120)
endforeach()

if(BPR_BUILD_AGENT_INTEGRATIONS) # [[BPR-1179]]
bpr_add_network_isolated_test(
    NAME epoch_kill_recovery
    WINDOWS_UNCONTAINED
    COMMAND
        Python3::Interpreter
        "${PROJECT_SOURCE_DIR}/tests/scripts/epoch_kill_recovery_tests.py"
        --executable "$<TARGET_FILE:test_better_pull_review_epoch_maintenance_integration_tests>"
        --git "$<TARGET_FILE:Git::Git>"
)
set_tests_properties(epoch_kill_recovery PROPERTIES TIMEOUT 180)

bpr_add_network_isolated_test(
    NAME epoch_transaction_kill_recovery
    WINDOWS_UNCONTAINED
    COMMAND
        Python3::Interpreter
        "${PROJECT_SOURCE_DIR}/tests/scripts/epoch_transaction_kill_recovery_tests.py"
        --executable "$<TARGET_FILE:test_better_pull_review_epoch_maintenance_integration_tests>"
        --git "$<TARGET_FILE:Git::Git>"
)
set_tests_properties(epoch_transaction_kill_recovery PROPERTIES TIMEOUT 300)
endif()


if(WIN32)
    # Both contracts launch this executable again as their fake Git, through
    # the adapter's own environment, whose PATH is the executable's directory
    # and nothing else: the shared Qt it links must sit beside it
    # (BPR-0437).
    foreach(bpr_fake_git_target IN ITEMS
        test_better_pull_review_git_process_contract_tests
        test_better_pull_review_git_cache_contract_tests
    )
        add_custom_command(
            TARGET "${bpr_fake_git_target}"
            POST_BUILD
            COMMAND
                "${CMAKE_COMMAND}" -E copy_if_different
                $<TARGET_RUNTIME_DLLS:${bpr_fake_git_target}>
                $<TARGET_FILE_DIR:${bpr_fake_git_target}>
            COMMAND_EXPAND_LISTS
            VERBATIM
        )
    endforeach()
endif()

bpr_add_executable(
    test_better_pull_review_git_anonymous_public_read_tests
    anonymous_public_read_tests.cpp
    ../../src/adapters/git/src/installed_git_cache.cpp
    ../../src/adapters/git/src/installed_git_process.cpp
)
target_include_directories(
    test_better_pull_review_git_anonymous_public_read_tests
    PRIVATE
        ../../src/adapters/git/include
)
target_link_libraries(
    test_better_pull_review_git_anonymous_public_read_tests
    PRIVATE
        BetterPullReview::Application
        glaze::glaze
        Qt6::Core
        Threads::Threads
)
target_compile_definitions(
    test_better_pull_review_git_anonymous_public_read_tests
    PRIVATE
        BPR_TEST_GIT_EXECUTABLE="$<TARGET_FILE:Git::Git>"
)
if(APPLE AND CMAKE_CXX_COMPILER_ID MATCHES "Clang")
    target_compile_definitions(
        test_better_pull_review_git_anonymous_public_read_tests
        PRIVATE
            _LIBCPP_ENABLE_EXPERIMENTAL
    )
endif()
bpr_enable_hardening(
    test_better_pull_review_git_anonymous_public_read_tests
)
bpr_enable_warnings(
    test_better_pull_review_git_anonymous_public_read_tests
)

bpr_add_network_isolated_test(
    NAME git_anonymous_public_read
    WINDOWS_UNCONTAINED
    COMMAND test_better_pull_review_git_anonymous_public_read_tests
)
set_tests_properties(
    git_anonymous_public_read
    PROPERTIES
        PASS_REGULAR_EXPRESSION "git-anonymous-public-read-tests:pass"
        TIMEOUT 180
)

# [[BPR-0622]]. Windows runs the same journal course through its native
# identity, private-object and LockFileEx primitives.
if(UNIX OR WIN32)
    bpr_add_executable(
        test_better_pull_review_agent_workspace_ownership_tests
        agent_workspace_ownership_tests.cpp
        ../../src/adapters/git/src/installed_git_process.cpp
    )
    target_include_directories(
        test_better_pull_review_agent_workspace_ownership_tests
        PRIVATE ../../src/adapters/git/include
    )
    target_link_libraries(
        test_better_pull_review_agent_workspace_ownership_tests
        PRIVATE BetterPullReview::Application glaze::glaze Qt6::Core Threads::Threads
    )
    if(WIN32)
        target_include_directories(
            test_better_pull_review_agent_workspace_ownership_tests
            PRIVATE ../../src/adapters/agent/include
        )
        # [[BPR-0825]]. The sqlite-root course creates its data root through the
        # SQLite adapter, as the product does.
        target_link_libraries(test_better_pull_review_agent_workspace_ownership_tests PRIVATE Advapi32 BetterPullReview::Platform BetterPullReview::AdapterSQLite)
    endif()
    target_compile_definitions(
        test_better_pull_review_agent_workspace_ownership_tests
        PRIVATE BPR_WORKSPACE_OWNERSHIP_FAULT_INJECTION=1
    )
    if(APPLE AND CMAKE_CXX_COMPILER_ID MATCHES "Clang")
        target_compile_definitions(
            test_better_pull_review_agent_workspace_ownership_tests
            PRIVATE _LIBCPP_ENABLE_EXPERIMENTAL
        )
    endif()
    bpr_enable_hardening(test_better_pull_review_agent_workspace_ownership_tests)
    bpr_enable_warnings(test_better_pull_review_agent_workspace_ownership_tests)
    bpr_add_network_isolated_test(
        NAME agent_workspace_ownership
        WINDOWS_UNCONTAINED
        COMMAND Python3::Interpreter
            "${PROJECT_SOURCE_DIR}/tests/scripts/agent_workspace_ownership_tests.py"
            --executable "$<TARGET_FILE:test_better_pull_review_agent_workspace_ownership_tests>"
    )
    set_tests_properties(agent_workspace_ownership PROPERTIES TIMEOUT 120)
endif()

# [[BPR-2293]]. Retained agent workspaces expire over the real catalog and
# installed Git: AC1-AC3 of the card, on scratch roots only.
if(UNIX AND (BPR_BUILD_QT OR BPR_BUILD_TOUR_CLI))
    bpr_add_executable(test_better_pull_review_retained_workspace_expiry_course retained_workspace_expiry_course.cpp)
    target_link_libraries(
        test_better_pull_review_retained_workspace_expiry_course
        PRIVATE BetterPullReview::AdapterGit BetterPullReview::AdapterSQLite BetterPullReview::Application Qt6::Core
    )
    target_compile_definitions(
        test_better_pull_review_retained_workspace_expiry_course
        PRIVATE BPR_TEST_GIT_EXECUTABLE="$<TARGET_FILE:Git::Git>"
    )
    bpr_enable_hardening(test_better_pull_review_retained_workspace_expiry_course)
    bpr_enable_warnings(test_better_pull_review_retained_workspace_expiry_course)
    bpr_add_network_isolated_test(
        NAME retained_workspace_expiry
        COMMAND test_better_pull_review_retained_workspace_expiry_course
    )
    set_tests_properties(retained_workspace_expiry PROPERTIES PASS_REGULAR_EXPRESSION "RETAINED_WORKSPACE_EXPIRY_OK" TIMEOUT 180)
endif()

# [[BPR-0900]]. The product, the CMake helper and the Python helper each
# narrow a directory inside a root that grants Authenticated Users Modify, and
# the product's own `workspace_parent_trusted` must trust all three and refuse
# an unnarrowed control. Windows only: elsewhere every author is mode 0700.
if(WIN32)
    bpr_add_executable(test_owner_private_descriptor_agreement owner_private_descriptor_agreement_tests.cpp)
    target_link_libraries(test_owner_private_descriptor_agreement PRIVATE BetterPullReview::AdapterGit BetterPullReview::AdapterSQLite)
    bpr_enable_hardening(test_owner_private_descriptor_agreement)
    bpr_enable_warnings(test_owner_private_descriptor_agreement)
    bpr_add_network_isolated_test(
        NAME owner_private_descriptor_agreement
        WINDOWS_UNCONTAINED
        COMMAND Python3::Interpreter
            "${PROJECT_SOURCE_DIR}/tests/scripts/owner_private_descriptor_agreement_tests.py"
            --tool "$<TARGET_FILE:test_owner_private_descriptor_agreement>"
            --cmake "${CMAKE_COMMAND}"
            --helper "${PROJECT_SOURCE_DIR}/tests/end_to_end/bpr_narrow_owner_private.cmake"
    )
    set_tests_properties(owner_private_descriptor_agreement PROPERTIES
        PASS_REGULAR_EXPRESSION "OWNER_PRIVATE_DESCRIPTORS_AGREE"
        TIMEOUT 120)
endif()

# [[BPR-0622]]. Targets that compile installed_git_process.cpp directly carry
# its Windows ownership-journal dependencies: the header-only guard rules and
# the security API.
if(WIN32)
    foreach(
        bpr_git_source_target
        IN ITEMS
            test_better_pull_review_git_process_contract_tests
            test_better_pull_review_git_cache_contract_tests
            test_better_pull_review_git_anonymous_public_read_tests
    )
        if(TARGET ${bpr_git_source_target})
            target_include_directories(${bpr_git_source_target} PRIVATE "${PROJECT_SOURCE_DIR}/src/adapters/agent/include")
            target_link_libraries(${bpr_git_source_target} PRIVATE Advapi32 BetterPullReview::Platform)
        endif()
    endforeach()
endif()
# [[BPR-1252]]. On Unix they carry the bound each Git launch puts on its
# child's descriptor sweep.
if(UNIX)
    foreach(
        bpr_git_source_target
        IN ITEMS
            test_better_pull_review_git_process_contract_tests
            test_better_pull_review_git_cache_contract_tests
            test_better_pull_review_git_anonymous_public_read_tests
            test_better_pull_review_agent_workspace_ownership_tests
    )
        if(TARGET ${bpr_git_source_target})
            target_link_libraries(${bpr_git_source_target} PRIVATE BetterPullReview::Platform)
        endif()
    endforeach()
endif()
# [[BPR-1436]]. They also carry the QProcess supervision the Git runner shares
# with the gh runner.
foreach(
    bpr_git_source_target
    IN ITEMS
        test_better_pull_review_git_process_contract_tests
        test_better_pull_review_git_cache_contract_tests
        test_better_pull_review_git_anonymous_public_read_tests
        test_better_pull_review_agent_workspace_ownership_tests
)
    if(TARGET ${bpr_git_source_target})
        target_link_libraries(${bpr_git_source_target} PRIVATE BetterPullReview::ProcessSupport)
    endif()
endforeach()

bpr_add_executable(test_git_insights_storage insights_storage_tests.cpp)
target_link_libraries(test_git_insights_storage PRIVATE BetterPullReview::AdapterGit BetterPullReview::AdapterSQLite)
if(WIN32)
    target_link_libraries(test_git_insights_storage PRIVATE advapi32 BetterPullReview::Platform)
endif()
bpr_enable_hardening(test_git_insights_storage)
bpr_enable_warnings(test_git_insights_storage)
bpr_add_network_isolated_test(NAME git_insights_storage COMMAND test_git_insights_storage)
