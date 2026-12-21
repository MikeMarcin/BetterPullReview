bpr_add_executable(
    test_better_pull_review_sqlite_storage_contract_tests
    epoch_catalog_storage_tests.cpp
)
target_link_libraries(
    test_better_pull_review_sqlite_storage_contract_tests
    PRIVATE
        BetterPullReview::AdapterSQLite
        BetterPullReview::SQLite3
)
target_compile_definitions(
    test_better_pull_review_sqlite_storage_contract_tests
    PRIVATE BPR_SQLITE_TESTING=1
)
if(WIN32)
    target_link_libraries(
        test_better_pull_review_sqlite_storage_contract_tests
        PRIVATE advapi32
    )
endif()
bpr_enable_hardening(
    test_better_pull_review_sqlite_storage_contract_tests
)
bpr_enable_warnings(
    test_better_pull_review_sqlite_storage_contract_tests
)

bpr_add_network_isolated_test(
    NAME sqlite_epoch_catalog_storage_contract
    WINDOWS_UNCONTAINED
    COMMAND test_better_pull_review_sqlite_storage_contract_tests
)
set_tests_properties(
    sqlite_epoch_catalog_storage_contract
    PROPERTIES
        PASS_REGULAR_EXPRESSION "sqlite-epoch-catalog-storage-tests:pass"
        TIMEOUT 30
)
if(WIN32)
    set_property(
        TEST sqlite_epoch_catalog_storage_contract
        APPEND PROPERTY LABELS "BPR-0053;target-native-windows"
    )
endif()

bpr_add_executable(
    test_better_pull_review_sqlite_behavior_contract_tests
    epoch_catalog_behavior_tests.cpp
)
target_compile_definitions(
    test_better_pull_review_sqlite_behavior_contract_tests
    PRIVATE BPR_SQLITE_TESTING=1
)
target_link_libraries(
    test_better_pull_review_sqlite_behavior_contract_tests
    PRIVATE
        BetterPullReview::AdapterSQLite
        BetterPullReview::SQLite3
)
if(WIN32)
    target_link_libraries(
        test_better_pull_review_sqlite_behavior_contract_tests
        PRIVATE advapi32
    )
endif()
bpr_enable_hardening(
    test_better_pull_review_sqlite_behavior_contract_tests
)
bpr_enable_warnings(
    test_better_pull_review_sqlite_behavior_contract_tests
)

bpr_add_network_isolated_test(
    NAME sqlite_epoch_catalog_behavior_contract
    WINDOWS_UNCONTAINED
    COMMAND test_better_pull_review_sqlite_behavior_contract_tests
)
set_tests_properties(
    sqlite_epoch_catalog_behavior_contract
    PROPERTIES
        PASS_REGULAR_EXPRESSION "sqlite-epoch-catalog-behavior-tests:pass"
        # BPR-0905: 122.65 s isolated on Linux and >180 s in two full sweeps.
        # 420 s = 3 * 122.65 s rounded up to the next minute (3.42x quiet).
        # The contended completions remain unmeasured, not claimed below 180 s.
        TIMEOUT 420
)
if(WIN32)
    set_property(
        TEST sqlite_epoch_catalog_behavior_contract
        APPEND PROPERTY LABELS "BPR-0053;target-native-windows"
    )
endif()

bpr_add_executable(
    test_better_pull_review_sqlite_review_ledger_tests
    review_ledger_storage_tests.cpp
)

bpr_add_executable(
    test_better_pull_review_review_mutation_recovery_storage_tests
    review_mutation_recovery_storage_tests.cpp
)
target_link_libraries(
    test_better_pull_review_review_mutation_recovery_storage_tests
    PRIVATE
        BetterPullReview::AdapterSQLite
        BetterPullReview::SQLite3
)
bpr_enable_hardening(
    test_better_pull_review_review_mutation_recovery_storage_tests
)
if(WIN32)
    # [[BPR-1138]]. tests/support/scratch_directory.hpp makes a Windows root
    # with the platform target's owner-private descriptor.
    target_link_libraries(test_better_pull_review_review_mutation_recovery_storage_tests PRIVATE advapi32 BetterPullReview::Platform)
endif()
bpr_enable_warnings(
    test_better_pull_review_review_mutation_recovery_storage_tests
)
bpr_add_network_isolated_test(
    NAME sqlite_review_mutation_recovery_storage
    WINDOWS_UNCONTAINED
    COMMAND test_better_pull_review_review_mutation_recovery_storage_tests
)
set_tests_properties(
    sqlite_review_mutation_recovery_storage
    PROPERTIES
        PASS_REGULAR_EXPRESSION "review-mutation-recovery-storage-tests:pass"
        TIMEOUT 30
)
target_link_libraries(
    test_better_pull_review_sqlite_review_ledger_tests
    PRIVATE
        BetterPullReview::AdapterSQLite
        BetterPullReview::SQLite3
)
target_compile_definitions(
    test_better_pull_review_sqlite_review_ledger_tests
    PRIVATE BPR_SQLITE_TESTING=1
    "BPR_REVIEW_LEDGER_FIXTURES=\"${PROJECT_SOURCE_DIR}/tests/fixtures/review-ledger\""
)
if(WIN32)
    # [[BPR-1126]]. scratch_root.hpp makes a Windows root with the platform
    # target's owner-private descriptor.
    target_link_libraries(
        test_better_pull_review_sqlite_review_ledger_tests
        PRIVATE advapi32 BetterPullReview::Platform
    )
endif()
bpr_enable_hardening(test_better_pull_review_sqlite_review_ledger_tests)
bpr_enable_warnings(test_better_pull_review_sqlite_review_ledger_tests)

bpr_add_network_isolated_test(
    NAME sqlite_review_ledger_storage
    WINDOWS_UNCONTAINED
    COMMAND test_better_pull_review_sqlite_review_ledger_tests
)

bpr_add_executable(
    test_better_pull_review_queue_enrollment_tests
    queue_enrollment_storage_tests.cpp
)
target_link_libraries(
    test_better_pull_review_queue_enrollment_tests
    PRIVATE
        BetterPullReview::AdapterSQLite
        BetterPullReview::SQLite3
)
target_compile_definitions(
    test_better_pull_review_queue_enrollment_tests
    PRIVATE BPR_SQLITE_TESTING=1
)
if(WIN32)
    # [[BPR-1126]]. scratch_root.hpp makes a Windows root with the platform
    # target's owner-private descriptor.
    target_link_libraries(
        test_better_pull_review_queue_enrollment_tests
        PRIVATE advapi32 BetterPullReview::Platform
    )
endif()
bpr_enable_hardening(test_better_pull_review_queue_enrollment_tests)
bpr_enable_warnings(test_better_pull_review_queue_enrollment_tests)

bpr_add_network_isolated_test(
    NAME sqlite_queue_enrollment_storage
    WINDOWS_UNCONTAINED
    COMMAND test_better_pull_review_queue_enrollment_tests
)
set_tests_properties(
    sqlite_queue_enrollment_storage
    PROPERTIES
        PASS_REGULAR_EXPRESSION "queue-enrollment-storage-tests:pass"
        TIMEOUT 60
)

bpr_add_executable(
    test_better_pull_review_workbench_settings_tests
    workbench_settings_storage_tests.cpp
)
target_link_libraries(
    test_better_pull_review_workbench_settings_tests
    PRIVATE
        BetterPullReview::AdapterSQLite
        BetterPullReview::SQLite3
)
target_compile_definitions(
    test_better_pull_review_workbench_settings_tests
    PRIVATE BPR_SQLITE_TESTING=1
)
if(WIN32)
    # [[BPR-1126]]. scratch_root.hpp makes a Windows root with the platform
    # target's owner-private descriptor.
    target_link_libraries(
        test_better_pull_review_workbench_settings_tests
        PRIVATE advapi32 BetterPullReview::Platform
    )
endif()
bpr_enable_hardening(test_better_pull_review_workbench_settings_tests)
bpr_enable_warnings(test_better_pull_review_workbench_settings_tests)

bpr_add_network_isolated_test(
    NAME sqlite_workbench_settings_storage
    WINDOWS_UNCONTAINED
    COMMAND test_better_pull_review_workbench_settings_tests
)
# [[BPR-2660]]. 120 s: three times the Linux isolated run, rounded up to a
# minute. Ubuntu 26.04 WSL2 (i9, GCC 15.2 Release, f54a64f11), alone with
# TMPDIR=/var/tmp ([[BPR-2215]]): 31.55-32.16 s in five runs (4.0 s on tmpfs;
# the time is durable writes). Beside the three SQLite rows it starts with
# in the suite: 60.29 and 61.34 s to completion, the build 168 and 175
# 60 s timeouts. Windows Release runs it serially at 20-25 s.
set_tests_properties(
    sqlite_workbench_settings_storage
    PROPERTIES
        PASS_REGULAR_EXPRESSION "workbench-settings-storage-tests:pass"
        TIMEOUT 120
)
if(WIN32)
    # Both build 145 Release rows timed out with co-runners and passed serially.
    set_tests_properties(
        sqlite_review_mutation_recovery_storage
        sqlite_workbench_settings_storage
        PROPERTIES RUN_SERIAL "$<CONFIG:Release>"
    )
endif()

bpr_add_executable(
    test_better_pull_review_appearance_settings_tests
    appearance_settings_storage_tests.cpp
)
target_link_libraries(
    test_better_pull_review_appearance_settings_tests
    PRIVATE
        BetterPullReview::AdapterSQLite
        BetterPullReview::SQLite3
)
target_compile_definitions(
    test_better_pull_review_appearance_settings_tests
    PRIVATE BPR_SQLITE_TESTING=1
)
if(WIN32)
    # [[BPR-1126]]. scratch_root.hpp makes a Windows root with the platform
    # target's owner-private descriptor.
    target_link_libraries(
        test_better_pull_review_appearance_settings_tests
        PRIVATE advapi32 BetterPullReview::Platform
    )
endif()
bpr_enable_hardening(test_better_pull_review_appearance_settings_tests)
bpr_enable_warnings(test_better_pull_review_appearance_settings_tests)

bpr_add_network_isolated_test(
    NAME sqlite_appearance_settings_storage
    COMMAND test_better_pull_review_appearance_settings_tests
)
set_tests_properties(
    sqlite_appearance_settings_storage
    PROPERTIES
        PASS_REGULAR_EXPRESSION "appearance-settings-storage-tests:pass"
        TIMEOUT 60
)

# The Windows boundary is an AppContainer, and this is the one sqlite_contract
# test that has to run inside it: the claim under test is that the product's
# own owner-private descriptor stays usable by a contained process. It carries
# no `WINDOWS_UNCONTAINED` keyword for that reason. The scratch parent is the
# build tree, which the container is granted at configure time.
if(WIN32)
    bpr_add_executable(
        test_better_pull_review_sqlite_appcontainer_private_descriptor_tests
        appcontainer_private_descriptor_tests.cpp
    )
    target_link_libraries(
        test_better_pull_review_sqlite_appcontainer_private_descriptor_tests
        PRIVATE
            BetterPullReview::AdapterSQLite
            advapi32
    )
    target_compile_definitions(
        test_better_pull_review_sqlite_appcontainer_private_descriptor_tests
        PRIVATE BPR_SQLITE_TESTING=1
    )
    bpr_enable_hardening(
        test_better_pull_review_sqlite_appcontainer_private_descriptor_tests
    )
    bpr_enable_warnings(
        test_better_pull_review_sqlite_appcontainer_private_descriptor_tests
    )

    bpr_add_network_isolated_test(
        NAME sqlite_appcontainer_private_descriptor
        COMMAND
            test_better_pull_review_sqlite_appcontainer_private_descriptor_tests
            "${CMAKE_CURRENT_BINARY_DIR}"
    )
    set_tests_properties(
        sqlite_appcontainer_private_descriptor
        PROPERTIES
            PASS_REGULAR_EXPRESSION
                "appcontainer-private-descriptor-tests:pass"
            TIMEOUT 30
    )
    set_property(
        TEST sqlite_appcontainer_private_descriptor
        APPEND PROPERTY LABELS "BPR-0360;target-native-windows"
    )
endif()

bpr_add_executable(
    test_better_pull_review_sqlite_storage_root_tests
    storage_root_tests.cpp
)
target_link_libraries(
    test_better_pull_review_sqlite_storage_root_tests
    PRIVATE
        BetterPullReview::AdapterSQLite
)
bpr_enable_hardening(test_better_pull_review_sqlite_storage_root_tests)
bpr_enable_warnings(test_better_pull_review_sqlite_storage_root_tests)

# Opens the catalog through its public path, whose retained ancestor chain
# needs the DOS volume name a lowbox cannot resolve (BPR-0362), so on Windows
# this runs outside the container like the other storage contracts.
bpr_add_network_isolated_test(
    NAME sqlite_storage_root_contract
    WINDOWS_UNCONTAINED
    COMMAND
        test_better_pull_review_sqlite_storage_root_tests
        "${CMAKE_CURRENT_BINARY_DIR}"
)
set_tests_properties(
    sqlite_storage_root_contract
    PROPERTIES
        PASS_REGULAR_EXPRESSION "storage-root-tests:pass"
        TIMEOUT 60
)

bpr_add_executable(
    test_better_pull_review_contained_catalog_probe_tests
    contained_catalog_probe_tests.cpp
)
target_link_libraries(
    test_better_pull_review_contained_catalog_probe_tests
    PRIVATE
        BetterPullReview::AdapterSQLite
)
bpr_enable_hardening(test_better_pull_review_contained_catalog_probe_tests)
if(WIN32)
    # [[BPR-1138]]. tests/support/scratch_directory.hpp makes a Windows root
    # with the platform target's owner-private descriptor.
    target_link_libraries(test_better_pull_review_contained_catalog_probe_tests PRIVATE advapi32 BetterPullReview::Platform)
endif()
bpr_enable_warnings(test_better_pull_review_contained_catalog_probe_tests)

# BPR-0427's deliberate contained probe: the two catalog contracts run
# outside the container by BPR-0362's measured pins, so this is the one
# registration that asks the catalog for a typed, bounded answer with the
# ancestor chain as the container presents it.
bpr_add_network_isolated_test(
    NAME contained_catalog_probe
    COMMAND test_better_pull_review_contained_catalog_probe_tests
)
set_tests_properties(
    contained_catalog_probe
    PROPERTIES
        TIMEOUT 60
        PASS_REGULAR_EXPRESSION "CONTAINED_CATALOG_PROBE_OK"
)

bpr_add_executable(
    test_better_pull_review_sqlite_anonymous_epoch_authority_tests
    anonymous_epoch_authority_tests.cpp
)
target_link_libraries(
    test_better_pull_review_sqlite_anonymous_epoch_authority_tests
    PRIVATE
        BetterPullReview::AdapterSQLite
        BetterPullReview::SQLite3
)
target_compile_definitions(
    test_better_pull_review_sqlite_anonymous_epoch_authority_tests
    PRIVATE BPR_SQLITE_TESTING=1
)
if(WIN32)
    target_link_libraries(
        test_better_pull_review_sqlite_anonymous_epoch_authority_tests
        PRIVATE advapi32
    )
endif()
bpr_enable_hardening(
    test_better_pull_review_sqlite_anonymous_epoch_authority_tests
)
bpr_enable_warnings(
    test_better_pull_review_sqlite_anonymous_epoch_authority_tests
)

bpr_add_network_isolated_test(
    NAME sqlite_anonymous_epoch_authority
    WINDOWS_UNCONTAINED
    COMMAND test_better_pull_review_sqlite_anonymous_epoch_authority_tests
)
set_tests_properties(
    sqlite_anonymous_epoch_authority
    PROPERTIES
        PASS_REGULAR_EXPRESSION
            "sqlite-anonymous-epoch-authority-tests:pass"
        TIMEOUT 60
)

# [[BPR-0813]]. Windows private stores bind SQLite's held handle to the
# admitted name, and open under a root outside the ANSI code page.
# [[BPR-0883]]. Every store factory opens under that root, on every platform,
# and on POSIX every store file is owner-only under umask 0.
bpr_add_executable(test_private_store_open private_store_open_tests.cpp)
target_link_libraries(test_private_store_open PRIVATE BetterPullReview::AdapterSQLite BetterPullReview::SQLite3)
target_compile_definitions(test_private_store_open PRIVATE BPR_SQLITE_TESTING=1)
bpr_enable_hardening(test_private_store_open)
if(WIN32)
    # [[BPR-1138]]. tests/support/scratch_directory.hpp makes a Windows root
    # with the platform target's owner-private descriptor.
    target_link_libraries(test_private_store_open PRIVATE advapi32 BetterPullReview::Platform)
endif()
bpr_enable_warnings(test_private_store_open)
bpr_add_network_isolated_test(NAME sqlite_private_store_open WINDOWS_UNCONTAINED COMMAND test_private_store_open)
set_tests_properties(sqlite_private_store_open PROPERTIES TIMEOUT 60 PASS_REGULAR_EXPRESSION "private-store-open-tests:pass")

bpr_add_executable(test_device_binding_storage device_binding_storage_tests.cpp)
target_link_libraries(test_device_binding_storage PRIVATE BetterPullReview::AdapterSQLite BetterPullReview::SQLite3)
# [[BPR-1111]]. The read classifier's pin for results no contract can inject.
target_compile_definitions(test_device_binding_storage PRIVATE BPR_SQLITE_TESTING=1)
bpr_enable_hardening(test_device_binding_storage)
if(WIN32)
    # [[BPR-1126]]. scratch_root.hpp makes a Windows root with the platform
    # target's owner-private descriptor.
    target_link_libraries(test_device_binding_storage PRIVATE advapi32 BetterPullReview::Platform)
endif()
bpr_enable_warnings(test_device_binding_storage)
bpr_add_network_isolated_test(NAME sqlite_device_binding_storage WINDOWS_UNCONTAINED COMMAND test_device_binding_storage)
set_tests_properties(sqlite_device_binding_storage PROPERTIES TIMEOUT 30 PASS_REGULAR_EXPRESSION "device-binding-storage-tests:pass")

bpr_add_executable(
    test_better_pull_review_review_submission_recovery_storage_tests
    review_submission_recovery_storage_tests.cpp
)
target_link_libraries(
    test_better_pull_review_review_submission_recovery_storage_tests
    PRIVATE
        BetterPullReview::AdapterSQLite
        BetterPullReview::SQLite3
)
bpr_enable_hardening(
    test_better_pull_review_review_submission_recovery_storage_tests
)
bpr_enable_warnings(
    test_better_pull_review_review_submission_recovery_storage_tests
)
bpr_add_network_isolated_test(
    NAME sqlite_review_submission_recovery_storage
    WINDOWS_UNCONTAINED
    COMMAND test_better_pull_review_review_submission_recovery_storage_tests
)
# [[BPR-2701]]. 120 s: three times the Windows contended completion, rounded
# up to a minute. Windows Release (i9-10900KF, MSVC, Qt 6.12.1), alone: 5.08
# to 5.18 s in three runs of a422ed86f. In the suite it starts beside three
# agent courses in the failure-first batch and completed in 19.0, 20.2 and
# 19.3 s (builds 183, 188 and 190's first tree, the time is durable writes);
# build 190's release tree cut it at the old 30 s. The rows beside it keep
# their own bounds.
set_tests_properties(
    sqlite_review_submission_recovery_storage
    PROPERTIES
        PASS_REGULAR_EXPRESSION "review-submission-recovery-storage-tests:pass"
        TIMEOUT 120
)

bpr_add_executable(test_better_pull_review_profile_registry_storage_tests profile_registry_storage_tests.cpp)
target_link_libraries(test_better_pull_review_profile_registry_storage_tests PRIVATE BetterPullReview::AdapterSQLite BetterPullReview::SQLite3)
bpr_enable_hardening(test_better_pull_review_profile_registry_storage_tests)
if(WIN32)
    # [[BPR-1126]]. scratch_root.hpp makes a Windows root with the platform
    # target's owner-private descriptor.
    target_link_libraries(test_better_pull_review_profile_registry_storage_tests PRIVATE advapi32 BetterPullReview::Platform)
endif()
bpr_enable_warnings(test_better_pull_review_profile_registry_storage_tests)
bpr_add_network_isolated_test(NAME sqlite_profile_registry_storage WINDOWS_UNCONTAINED COMMAND test_better_pull_review_profile_registry_storage_tests)
set_tests_properties(sqlite_profile_registry_storage PROPERTIES TIMEOUT 60)

bpr_add_executable(test_better_pull_review_profile_storage_root_tests profile_storage_root_tests.cpp)
target_link_libraries(test_better_pull_review_profile_storage_root_tests PRIVATE BetterPullReview::AdapterSQLite)
bpr_enable_hardening(test_better_pull_review_profile_storage_root_tests)
if(WIN32)
    # [[BPR-1126]]. scratch_root.hpp makes a Windows root with the platform
    # target's owner-private descriptor.
    target_link_libraries(test_better_pull_review_profile_storage_root_tests PRIVATE advapi32 BetterPullReview::Platform)
endif()
bpr_enable_warnings(test_better_pull_review_profile_storage_root_tests)
bpr_add_network_isolated_test(NAME sqlite_profile_storage_root WINDOWS_UNCONTAINED COMMAND test_better_pull_review_profile_storage_root_tests)
set_tests_properties(sqlite_profile_storage_root PROPERTIES TIMEOUT 60)

bpr_add_executable(test_profile_runtime_lease profile_runtime_lease_tests.cpp)
target_compile_definitions(test_profile_runtime_lease PRIVATE BPR_LEASE_TEST_EXECUTABLE="$<TARGET_FILE:test_profile_runtime_lease>")
target_link_libraries(test_profile_runtime_lease PRIVATE BetterPullReview::AdapterSQLite)
bpr_enable_hardening(test_profile_runtime_lease)
bpr_enable_warnings(test_profile_runtime_lease)
bpr_add_network_isolated_test(NAME sqlite_profile_runtime_lease WINDOWS_UNCONTAINED COMMAND test_profile_runtime_lease)
set_tests_properties(sqlite_profile_runtime_lease PROPERTIES TIMEOUT 30)

bpr_add_executable(test_profile_activation profile_activation_tests.cpp)
target_compile_definitions(test_profile_activation PRIVATE BPR_ACTIVATION_TEST_EXECUTABLE="$<TARGET_FILE:test_profile_activation>")
target_link_libraries(test_profile_activation PRIVATE BetterPullReview::AdapterSQLite)
bpr_enable_hardening(test_profile_activation)
bpr_enable_warnings(test_profile_activation)
# [[BPR-0812]] measured the Windows stub inside the AppContainer on 2026-09-17.
# [[BPR-0979]] gives Windows a real lease-bound named pipe, so the row now walks
# the same canonical private root as sqlite_profile_runtime_lease and is pinned
# uncontained by that shape; not yet measured on the Windows station.
bpr_add_network_isolated_test(NAME sqlite_profile_activation WINDOWS_UNCONTAINED COMMAND test_profile_activation)
set_tests_properties(sqlite_profile_activation PROPERTIES TIMEOUT 30)

bpr_add_executable(test_tour_owner_channel tour_owner_channel_tests.cpp)
target_link_libraries(test_tour_owner_channel PRIVATE BetterPullReview::AdapterSQLite)
if(WIN32)
    # [[BPR-1138]]. scratch_root's Windows branch builds the platform's owner-private descriptor.
    target_link_libraries(test_tour_owner_channel PRIVATE advapi32 BetterPullReview::Platform)
endif()
bpr_enable_hardening(test_tour_owner_channel)
bpr_enable_warnings(test_tour_owner_channel)
# [[BPR-1061]]. Real native sockets under the same private root shape as sqlite_profile_activation.
# [[BPR-1168]]. Uncontained on Windows again: since BPR-1168 it opens a real
# named pipe under a scratch root, which the container refuses (measured
# 2026-10-02; the pin in verify_test_network_isolation.py names it).
bpr_add_network_isolated_test(NAME sqlite_tour_owner_channel WINDOWS_UNCONTAINED COMMAND test_tour_owner_channel)
set_tests_properties(sqlite_tour_owner_channel PROPERTIES TIMEOUT 60)

bpr_add_executable(test_better_pull_review_window_review_restoration_storage_tests window_review_restoration_storage_tests.cpp)
target_link_libraries(test_better_pull_review_window_review_restoration_storage_tests PRIVATE BetterPullReview::AdapterSQLite BetterPullReview::SQLite3)
bpr_enable_hardening(test_better_pull_review_window_review_restoration_storage_tests)
if(WIN32)
    # [[BPR-1126]]. scratch_root.hpp makes a Windows root with the platform
    # target's owner-private descriptor.
    target_link_libraries(test_better_pull_review_window_review_restoration_storage_tests PRIVATE advapi32 BetterPullReview::Platform)
endif()
bpr_enable_warnings(test_better_pull_review_window_review_restoration_storage_tests)
bpr_add_network_isolated_test(NAME sqlite_window_review_restoration_storage WINDOWS_UNCONTAINED COMMAND test_better_pull_review_window_review_restoration_storage_tests)
set_tests_properties(sqlite_window_review_restoration_storage PROPERTIES TIMEOUT 60)
if(WIN32)
    # [[BPR-2582]]. The file-backed corruption and migration cases took 9 s
    # alone and timed out twice alongside other writers on the Release host.
    # Keep every case and the 60 s deadline.
    set_tests_properties(sqlite_window_review_restoration_storage PROPERTIES RUN_SERIAL TRUE)
endif()

bpr_add_executable(test_release_maintenance_files release_maintenance_files_tests.cpp)
target_link_libraries(test_release_maintenance_files PRIVATE BetterPullReview::AdapterSQLite BetterPullReview::Platform)
bpr_enable_hardening(test_release_maintenance_files)
bpr_enable_warnings(test_release_maintenance_files)
bpr_add_network_isolated_test(NAME sqlite_release_maintenance_files WINDOWS_UNCONTAINED COMMAND test_release_maintenance_files)
set_tests_properties(sqlite_release_maintenance_files PROPERTIES TIMEOUT 30)

bpr_add_executable(test_profile_data_reset_files profile_data_reset_files_tests.cpp)
target_link_libraries(test_profile_data_reset_files PRIVATE BetterPullReview::AdapterSQLite BetterPullReview::Platform)
if(WIN32)
    target_link_libraries(test_profile_data_reset_files PRIVATE advapi32)
endif()
bpr_enable_hardening(test_profile_data_reset_files)
bpr_enable_warnings(test_profile_data_reset_files)
bpr_add_network_isolated_test(NAME sqlite_profile_data_reset_files WINDOWS_UNCONTAINED COMMAND test_profile_data_reset_files)
set_tests_properties(sqlite_profile_data_reset_files PROPERTIES TIMEOUT 60)

bpr_add_executable(test_cached_review_overview_storage cached_review_overview_storage_tests.cpp)
target_link_libraries(test_cached_review_overview_storage PRIVATE BetterPullReview::AdapterSQLite BetterPullReview::SQLite3)
bpr_enable_hardening(test_cached_review_overview_storage)
if(WIN32)
    # [[BPR-1126]]. scratch_root.hpp makes a Windows root with the platform
    # target's owner-private descriptor.
    target_link_libraries(test_cached_review_overview_storage PRIVATE advapi32 BetterPullReview::Platform)
endif()
bpr_enable_warnings(test_cached_review_overview_storage)
bpr_add_network_isolated_test(NAME sqlite_cached_review_overview WINDOWS_UNCONTAINED COMMAND test_cached_review_overview_storage)
set_tests_properties(sqlite_cached_review_overview PROPERTIES TIMEOUT 60)

bpr_add_executable(test_review_tour_storage review_tour_storage_tests.cpp)
target_link_libraries(test_review_tour_storage PRIVATE BetterPullReview::AdapterSQLite BetterPullReview::SQLite3)
bpr_enable_hardening(test_review_tour_storage)
if(WIN32)
    # [[BPR-1126]]. scratch_root.hpp makes a Windows root with the platform
    # target's owner-private descriptor.
    target_link_libraries(test_review_tour_storage PRIVATE advapi32 BetterPullReview::Platform)
endif()
bpr_enable_warnings(test_review_tour_storage)
bpr_add_network_isolated_test(NAME sqlite_review_tour_storage WINDOWS_UNCONTAINED COMMAND test_review_tour_storage)

if(BPR_BUILD_AGENT_INTEGRATIONS) # [[BPR-1179]]
bpr_add_executable(test_private_review_storage private_review_storage_tests.cpp)
target_compile_definitions(test_private_review_storage PRIVATE BPR_SQLITE_TESTING=1)
target_link_libraries(test_private_review_storage PRIVATE BetterPullReview::AdapterSQLite BetterPullReview::SQLite3 BetterPullReview::Application)
if(WIN32)
    target_link_libraries(test_private_review_storage PRIVATE advapi32 BetterPullReview::Platform)
endif()
bpr_enable_hardening(test_private_review_storage)
bpr_enable_warnings(test_private_review_storage)
bpr_add_network_isolated_test(NAME sqlite_private_review_storage WINDOWS_UNCONTAINED COMMAND test_private_review_storage)
set_tests_properties(sqlite_private_review_storage PROPERTIES TIMEOUT 120 PASS_REGULAR_EXPRESSION "private-review-storage-tests:pass")

bpr_add_executable(test_private_review_host private_review_host_tests.cpp)
target_link_libraries(test_private_review_host PRIVATE BetterPullReview::AdapterSQLite BetterPullReview::SQLite3 BetterPullReview::Application)
bpr_enable_hardening(test_private_review_host)
if(WIN32)
    # [[BPR-1126]]. scratch_root.hpp makes a Windows root with the platform
    # target's owner-private descriptor.
    target_link_libraries(test_private_review_host PRIVATE advapi32 BetterPullReview::Platform)
endif()
bpr_enable_warnings(test_private_review_host)
bpr_add_network_isolated_test(NAME application_private_review_host WINDOWS_UNCONTAINED COMMAND test_private_review_host)
set_tests_properties(application_private_review_host PROPERTIES TIMEOUT 120 PASS_REGULAR_EXPRESSION "private-review-host-tests:pass")
endif()

# [[BPR-1082]]. Conventional Comments header edits through the durable comment-draft and tour owners.
bpr_add_executable(test_feedback_draft_store feedback_draft_store_tests.cpp)
target_link_libraries(test_feedback_draft_store PRIVATE BetterPullReview::AdapterSQLite BetterPullReview::SQLite3 BetterPullReview::Application)
bpr_enable_hardening(test_feedback_draft_store)
if(WIN32)
    # [[BPR-1126]]. scratch_root.hpp makes a Windows root with the platform
    # target's owner-private descriptor.
    target_link_libraries(test_feedback_draft_store PRIVATE advapi32 BetterPullReview::Platform)
endif()
bpr_enable_warnings(test_feedback_draft_store)
bpr_add_network_isolated_test(NAME application_feedback_draft_store WINDOWS_UNCONTAINED COMMAND test_feedback_draft_store)
set_tests_properties(application_feedback_draft_store PROPERTIES PASS_REGULAR_EXPRESSION "FEEDBACK_DRAFT_STORE_OK")

# [[BPR-1212]]. A draft on several lines through the durable comment-draft owners.
bpr_add_executable(test_comment_range_draft_store comment_range_draft_store_tests.cpp)
target_link_libraries(test_comment_range_draft_store PRIVATE BetterPullReview::AdapterSQLite BetterPullReview::SQLite3 BetterPullReview::Application)
bpr_enable_hardening(test_comment_range_draft_store)
if(WIN32)
    target_link_libraries(test_comment_range_draft_store PRIVATE advapi32 BetterPullReview::Platform)
endif()
bpr_enable_warnings(test_comment_range_draft_store)
bpr_add_network_isolated_test(NAME application_comment_range_draft_store WINDOWS_UNCONTAINED COMMAND test_comment_range_draft_store)
set_tests_properties(application_comment_range_draft_store PROPERTIES PASS_REGULAR_EXPRESSION "COMMENT_RANGE_DRAFT_STORE_OK")

# [[BPR-1374]]. An unsent reply through the durable draft owners: held again
# after a Refresh, presented after a restart, kept and flagged when its thread
# is resolved or deleted on the server, kept as a comment or discarded.
bpr_add_executable(test_reply_draft_survival reply_draft_survival_tests.cpp)
target_link_libraries(test_reply_draft_survival PRIVATE BetterPullReview::AdapterSQLite BetterPullReview::SQLite3 BetterPullReview::Application)
bpr_enable_hardening(test_reply_draft_survival)
if(WIN32)
    target_link_libraries(test_reply_draft_survival PRIVATE advapi32 BetterPullReview::Platform)
endif()
bpr_enable_warnings(test_reply_draft_survival)
bpr_add_network_isolated_test(NAME application_reply_draft_survival WINDOWS_UNCONTAINED COMMAND test_reply_draft_survival)
set_tests_properties(application_reply_draft_survival PROPERTIES PASS_REGULAR_EXPRESSION "REPLY_DRAFT_SURVIVAL_OK")

bpr_add_executable(test_remembered_connection_storage remembered_connection_storage_tests.cpp)
target_compile_definitions(test_remembered_connection_storage PRIVATE BPR_SQLITE_TESTING=1)
target_link_libraries(test_remembered_connection_storage PRIVATE BetterPullReview::AdapterSQLite BetterPullReview::SQLite3)
bpr_enable_hardening(test_remembered_connection_storage)
bpr_enable_warnings(test_remembered_connection_storage)
if(WIN32)
    target_link_libraries(test_remembered_connection_storage PRIVATE advapi32 BetterPullReview::Platform)
endif()
bpr_add_network_isolated_test(NAME sqlite_remembered_connection_storage WINDOWS_UNCONTAINED COMMAND test_remembered_connection_storage)
set_tests_properties(sqlite_remembered_connection_storage PROPERTIES TIMEOUT 30)

# RFC-BPR-0084 AC06. The profile's on-disk image cache.
bpr_add_executable(test_markdown_image_disk_cache markdown_image_disk_cache_tests.cpp)
target_link_libraries(test_markdown_image_disk_cache PRIVATE BetterPullReview::AdapterSQLite)
bpr_enable_hardening(test_markdown_image_disk_cache)
if(WIN32)
    target_link_libraries(test_markdown_image_disk_cache PRIVATE advapi32 BetterPullReview::Platform)
endif()
bpr_enable_warnings(test_markdown_image_disk_cache)
bpr_add_network_isolated_test(NAME sqlite_markdown_image_disk_cache WINDOWS_UNCONTAINED COMMAND test_markdown_image_disk_cache)
set_tests_properties(sqlite_markdown_image_disk_cache PROPERTIES TIMEOUT 120)

# [[BPR-1831]]. The SQLite stores' open, migration and statement diagnostics.
bpr_add_executable(test_storage_diagnostics storage_diagnostics_tests.cpp)
target_link_libraries(test_storage_diagnostics PRIVATE BetterPullReview::AdapterSQLite BetterPullReview::SQLite3)
bpr_enable_hardening(test_storage_diagnostics)
if(WIN32)
    target_link_libraries(test_storage_diagnostics PRIVATE advapi32 BetterPullReview::Platform)
endif()
bpr_enable_warnings(test_storage_diagnostics)
bpr_add_network_isolated_test(NAME sqlite_storage_diagnostics WINDOWS_UNCONTAINED COMMAND test_storage_diagnostics)
set_tests_properties(sqlite_storage_diagnostics PROPERTIES PASS_REGULAR_EXPRESSION "storage-diagnostics:pass" TIMEOUT 120)

bpr_add_executable(test_insights_storage insights_storage_tests.cpp)
target_link_libraries(test_insights_storage PRIVATE BetterPullReview::AdapterSQLite)
if(WIN32)
    target_link_libraries(test_insights_storage PRIVATE advapi32 BetterPullReview::Platform)
endif()
bpr_enable_hardening(test_insights_storage)
bpr_enable_warnings(test_insights_storage)
# [[BPR-1628]]. The native store passes normally; inside the Windows
# AppContainer its retained ancestor walk cannot READ_CONTROL the drive root
# (Win32 5). The exact measured cause is pinned by the isolation manifest.
bpr_add_network_isolated_test(NAME sqlite_insights_storage WINDOWS_UNCONTAINED COMMAND test_insights_storage)
set_tests_properties(sqlite_insights_storage PROPERTIES ENVIRONMENT "TZ=PST8PDT")

# RFC-BPR-0121 ([[BPR-2084]]). The Agents section's counts in the Insights store.
bpr_add_executable(test_insights_agents_storage insights_agents_storage_tests.cpp)
target_link_libraries(test_insights_agents_storage PRIVATE BetterPullReview::AdapterSQLite BetterPullReview::Application BetterPullReview::SQLite3)
if(WIN32)
    target_link_libraries(test_insights_agents_storage PRIVATE advapi32 BetterPullReview::Platform)
endif()
bpr_enable_hardening(test_insights_agents_storage)
bpr_enable_warnings(test_insights_agents_storage)
bpr_add_network_isolated_test(NAME sqlite_insights_agents_storage WINDOWS_UNCONTAINED COMMAND test_insights_agents_storage)
set_tests_properties(sqlite_insights_agents_storage PROPERTIES PASS_REGULAR_EXPRESSION "insights-agents-storage:pass" TIMEOUT 120)

# [[BPR-1749]]. RFC-BPR-0092's agent setup preferences store.
bpr_add_executable(test_agent_setup_storage agent_setup_storage_tests.cpp)
target_compile_definitions(test_agent_setup_storage PRIVATE BPR_SQLITE_TESTING=1)
target_link_libraries(test_agent_setup_storage PRIVATE BetterPullReview::AdapterSQLite BetterPullReview::SQLite3)
# [[BPR-2254]]'s check through the setup host needs the agent integrations;
# an agent-free graph checks the store alone.
if(BPR_BUILD_AGENT_INTEGRATIONS)
    target_compile_definitions(test_agent_setup_storage PRIVATE BPR_TEST_AGENT_SETUP_HOST=1)
endif()
bpr_enable_hardening(test_agent_setup_storage)
if(WIN32)
    target_link_libraries(test_agent_setup_storage PRIVATE advapi32 BetterPullReview::Platform)
endif()
bpr_enable_warnings(test_agent_setup_storage)
bpr_add_network_isolated_test(NAME sqlite_agent_setup_storage WINDOWS_UNCONTAINED COMMAND test_agent_setup_storage)
set_tests_properties(sqlite_agent_setup_storage PROPERTIES PASS_REGULAR_EXPRESSION "agent-setup-storage:pass" TIMEOUT 120)

# [[BPR-2377]]. Renaming, deleting and clearing agent sessions over the
# real catalog.
bpr_add_executable(test_agent_session_management agent_session_management_tests.cpp)
target_link_libraries(test_agent_session_management PRIVATE BetterPullReview::AdapterSQLite BetterPullReview::SQLite3)
bpr_enable_hardening(test_agent_session_management)
if(WIN32)
    target_link_libraries(test_agent_session_management PRIVATE advapi32 BetterPullReview::Platform)
endif()
bpr_enable_warnings(test_agent_session_management)
bpr_add_network_isolated_test(NAME sqlite_agent_session_management WINDOWS_UNCONTAINED COMMAND test_agent_session_management)
set_tests_properties(sqlite_agent_session_management PROPERTIES PASS_REGULAR_EXPRESSION "agent-session-management:pass" TIMEOUT 120)

# [[BPR-1844]]. The remembered view filters' own store.
bpr_add_executable(test_view_filter_memory_store view_filter_memory_store_tests.cpp)
target_link_libraries(test_view_filter_memory_store PRIVATE BetterPullReview::AdapterSQLite BetterPullReview::SQLite3)
bpr_enable_hardening(test_view_filter_memory_store)
if(WIN32)
    target_link_libraries(test_view_filter_memory_store PRIVATE advapi32 BetterPullReview::Platform)
endif()
bpr_enable_warnings(test_view_filter_memory_store)
bpr_add_network_isolated_test(NAME sqlite_view_filter_memory_store WINDOWS_UNCONTAINED COMMAND test_view_filter_memory_store)
set_tests_properties(sqlite_view_filter_memory_store PROPERTIES PASS_REGULAR_EXPRESSION "view-filter-memory-store:pass" TIMEOUT 120)

# [[BPR-2171]].
bpr_add_executable(test_discuss_preferences_store discuss_preferences_store_tests.cpp)
target_link_libraries(test_discuss_preferences_store PRIVATE BetterPullReview::AdapterSQLite BetterPullReview::SQLite3)
bpr_enable_hardening(test_discuss_preferences_store)
if(WIN32)
    target_link_libraries(test_discuss_preferences_store PRIVATE advapi32 BetterPullReview::Platform)
endif()
bpr_enable_warnings(test_discuss_preferences_store)
bpr_add_network_isolated_test(NAME sqlite_discuss_preferences_store WINDOWS_UNCONTAINED COMMAND test_discuss_preferences_store)
set_tests_properties(sqlite_discuss_preferences_store PROPERTIES PASS_REGULAR_EXPRESSION "discuss-preferences-store:pass" TIMEOUT 120)

# [[BPR-1850]]. Activity notifications' own store.
bpr_add_executable(test_pull_request_activity_store pull_request_activity_store_tests.cpp)
target_link_libraries(test_pull_request_activity_store PRIVATE BetterPullReview::AdapterSQLite BetterPullReview::SQLite3)
bpr_enable_hardening(test_pull_request_activity_store)
if(WIN32)
    target_link_libraries(test_pull_request_activity_store PRIVATE advapi32 BetterPullReview::Platform)
endif()
bpr_enable_warnings(test_pull_request_activity_store)
bpr_add_network_isolated_test(NAME sqlite_pull_request_activity_store WINDOWS_UNCONTAINED COMMAND test_pull_request_activity_store)
set_tests_properties(sqlite_pull_request_activity_store PROPERTIES PASS_REGULAR_EXPRESSION "pull-request-activity-store:pass" TIMEOUT 120)

# RFC-BPR-0138 ([[BPR-2552]]). Babysitting's own store.
bpr_add_executable(test_babysitting_store babysitting_store_tests.cpp)
target_link_libraries(test_babysitting_store PRIVATE BetterPullReview::AdapterSQLite BetterPullReview::SQLite3)
bpr_enable_hardening(test_babysitting_store)
if(WIN32)
    target_link_libraries(test_babysitting_store PRIVATE advapi32 BetterPullReview::Platform)
endif()
bpr_enable_warnings(test_babysitting_store)
bpr_add_network_isolated_test(NAME sqlite_babysitting_store WINDOWS_UNCONTAINED COMMAND test_babysitting_store)
set_tests_properties(sqlite_babysitting_store PROPERTIES PASS_REGULAR_EXPRESSION "babysitting-store:pass" TIMEOUT 120)

# [[BPR-2016]], RFC-BPR-0107. Agents and prompts shared between two profiles
# through the real stores.
if(BPR_BUILD_AGENT_INTEGRATIONS)
    bpr_add_executable(test_agent_configuration_storage agent_configuration_storage_tests.cpp)
    target_link_libraries(test_agent_configuration_storage PRIVATE BetterPullReview::AdapterSQLite BetterPullReview::Application BetterPullReview::SQLite3)
    bpr_enable_hardening(test_agent_configuration_storage)
    if(WIN32)
        target_link_libraries(test_agent_configuration_storage PRIVATE advapi32 BetterPullReview::Platform)
    endif()
    bpr_enable_warnings(test_agent_configuration_storage)
    bpr_add_network_isolated_test(NAME sqlite_agent_configuration_storage WINDOWS_UNCONTAINED COMMAND test_agent_configuration_storage)
    set_tests_properties(sqlite_agent_configuration_storage PROPERTIES PASS_REGULAR_EXPRESSION "agent-configuration-storage:pass" TIMEOUT 120)
endif()
# RFC-BPR-0125 AC24 and AC26 ([[BPR-2149]]). A prompt pack exported, imported
# into a clean profile and updated in place, through the real stores; the pack
# table made where an earlier build's store lacks it.
if(BPR_BUILD_AGENT_INTEGRATIONS)
    bpr_add_executable(test_prompt_pack_storage prompt_pack_storage_tests.cpp)
    target_link_libraries(test_prompt_pack_storage PRIVATE BetterPullReview::AdapterSQLite BetterPullReview::Application BetterPullReview::SQLite3)
    target_compile_definitions(
        test_prompt_pack_storage PRIVATE
        "BPR_PROMPT_CHECK_FIXTURE=\"${PROJECT_SOURCE_DIR}/tests/fixtures/agent-configuration/prompt-check.bprsettings\""
    )
    bpr_enable_hardening(test_prompt_pack_storage)
    if(WIN32)
        target_link_libraries(test_prompt_pack_storage PRIVATE advapi32 BetterPullReview::Platform)
    endif()
    bpr_enable_warnings(test_prompt_pack_storage)
    bpr_add_network_isolated_test(NAME sqlite_prompt_pack_storage WINDOWS_UNCONTAINED COMMAND test_prompt_pack_storage)
    set_tests_properties(sqlite_prompt_pack_storage PROPERTIES PASS_REGULAR_EXPRESSION "prompt-pack-storage:pass" TIMEOUT 120)
endif()
