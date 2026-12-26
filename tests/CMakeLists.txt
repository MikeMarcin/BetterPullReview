add_subdirectory(mimalloc)

if(BPR_BUILD_TOUR_CLI)
    bpr_add_executable(test_tour_publication_cli application/tour_publication_cli_tests.cpp "${PROJECT_SOURCE_DIR}/src/app/src/review_submission_fixture.cpp")
    target_compile_definitions(test_tour_publication_cli PRIVATE BPR_BUILD_TESTING=1)
    target_include_directories(test_tour_publication_cli PRIVATE "${PROJECT_SOURCE_DIR}/src/adapters/github/src")
    target_link_libraries(test_tour_publication_cli PRIVATE BetterPullReview::TourRuntime BetterPullReview::AdapterGitHub BetterPullReview::AdapterSQLite Qt6::Core)
    if(WIN32)
        # [[BPR-1138]]. scratch_root's Windows branch builds the platform's owner-private descriptor.
        target_link_libraries(test_tour_publication_cli PRIVATE advapi32 BetterPullReview::Platform)
    endif()
    bpr_enable_hardening(test_tour_publication_cli)
    bpr_enable_warnings(test_tour_publication_cli)
    bpr_add_network_isolated_test(NAME tour_cli_publication WINDOWS_UNCONTAINED COMMAND test_tour_publication_cli)
    bpr_add_network_isolated_test(NAME tour_cli_terminal_publication COMMAND Python3::Interpreter "${PROJECT_SOURCE_DIR}/tests/scripts/tour_cli_publication_tests.py" "$<TARGET_FILE:test_tour_publication_cli>")
    bpr_add_executable(test_tour_cli_composition application/tour_cli_tests.cpp)
    target_link_libraries(test_tour_cli_composition PRIVATE BetterPullReview::TourRuntime BetterPullReview::AdapterSQLite Qt6::Core)
    if(WIN32)
        # [[BPR-1138]]. scratch_root's Windows branch builds the platform's owner-private descriptor.
        target_link_libraries(test_tour_cli_composition PRIVATE advapi32 BetterPullReview::Platform)
    endif()
    bpr_enable_hardening(test_tour_cli_composition)
    bpr_enable_warnings(test_tour_cli_composition)
    bpr_add_network_isolated_test(NAME tour_cli_composition WINDOWS_UNCONTAINED COMMAND test_tour_cli_composition)
    bpr_add_network_isolated_test(NAME tour_cli_process_commands WINDOWS_UNCONTAINED
        COMMAND Python3::Interpreter "${PROJECT_SOURCE_DIR}/tests/scripts/tour_cli_commands_tests.py" "$<TARGET_FILE:test_tour_cli_composition>")
    bpr_add_network_isolated_test(NAME skill_pr_tour_package WINDOWS_UNCONTAINED
        COMMAND Python3::Interpreter "${PROJECT_SOURCE_DIR}/tests/scripts/pr_tour_skill_tests.py"
        "${PROJECT_SOURCE_DIR}/packaging/agent-skills/pr-tour" "$<TARGET_FILE:test_tour_cli_composition>")
    bpr_add_network_isolated_test(NAME tour_cli_public_entry
        COMMAND Python3::Interpreter "${PROJECT_SOURCE_DIR}/tests/scripts/tour_cli_tests.py" "$<TARGET_FILE:app_bpr>")
    # [[BPR-1092]]. `bpr tour labels` as real processes: the real `bpr` for the catalog, the pack's
    # parser cases and label edits, the fixture CLI for counts, each compared with what the desktop's
    # own core and application functions decide on the same fixture (`--desktop-services`), plus no
    # store of its own, a conflict, a missing capability, partial coverage and a running owner.
    bpr_add_network_isolated_test(NAME tour_cli_labels WINDOWS_UNCONTAINED
        COMMAND Python3::Interpreter "${PROJECT_SOURCE_DIR}/tests/scripts/tour_cli_labels_tests.py" "$<TARGET_FILE:app_bpr>"
        "$<TARGET_FILE:test_tour_cli_composition>"
        "${PROJECT_SOURCE_DIR}/docs/rfcs/assets/betterpullreview-conventional-comments-rfc-pack-v1/fixtures/parser-cases.json"
        "$<TARGET_EXISTS:BetterPullReview::AdapterLogging>")
    set_tests_properties(tour_cli_labels PROPERTIES TIMEOUT 300 PASS_REGULAR_EXPRESSION "tour-cli-labels:pass")
    # [[BPR-1302]]. The real `bpr` through the real remote reader against a
    # loopback GitHub: one CONNECT proxy and TLS origin at 127.0.0.1 under a
    # disposable authority, reached through the adapter's BUILD_TESTING-only
    # seam. Linux signs in through the device flow into a private Secret
    # Service and then opens, reads pinned source, refreshes, publishes (to the
    # typed confirmation, cancelled, no writes) and recovers; every platform refuses a
    # never-signed-in open at once. Each step is bounded, so a hang fails in
    # seconds at its own path.
    set(bpr_tour_loopback_openssl "")
    if(NOT WIN32)
        find_program(BPR_TOUR_LOOPBACK_OPENSSL NAMES openssl REQUIRED)
        set(bpr_tour_loopback_openssl --openssl "${BPR_TOUR_LOOPBACK_OPENSSL}")
    endif()
    bpr_add_network_isolated_test(NAME tour_cli_loopback_provider WINDOWS_UNCONTAINED LOOPBACK_PORT_COUNT 1
        COMMAND Python3::Interpreter "${PROJECT_SOURCE_DIR}/tests/scripts/tour_cli_loopback_tests.py" "$<TARGET_FILE:app_bpr>"
        --diagnostics "$<TARGET_EXISTS:BetterPullReview::AdapterLogging>" ${bpr_tour_loopback_openssl})
    set_tests_properties(tour_cli_loopback_provider PROPERTIES TIMEOUT 300 PASS_REGULAR_EXPRESSION "tour-cli-loopback:pass")
endif()

bpr_add_executable(
    test_better_pull_review_designated_live_mutation_gate_tests
    "${PROJECT_SOURCE_DIR}/tests/network_isolation/designated_live_mutation_gate.cpp"
    "${PROJECT_SOURCE_DIR}/tests/network_isolation/designated_live_mutation_gate_tests.cpp"
)
target_compile_features(
    test_better_pull_review_designated_live_mutation_gate_tests
    PRIVATE
        cxx_std_23
)
target_link_libraries(
    test_better_pull_review_designated_live_mutation_gate_tests
    PRIVATE
        Threads::Threads
)
bpr_enable_hardening(test_better_pull_review_designated_live_mutation_gate_tests)
bpr_enable_warnings(test_better_pull_review_designated_live_mutation_gate_tests)
bpr_add_network_isolated_test(
    NAME designated_live_mutation_gate
    COMMAND test_better_pull_review_designated_live_mutation_gate_tests
)

set(bpr_designated_live_canary_surface_material "")
foreach(
    bpr_designated_live_canary_surface_file
    IN ITEMS
        designated_live_mutation_canary.cpp
        designated_live_mutation_canary.hpp
        designated_live_mutation_child.cpp
        designated_live_mutation_child.hpp
)
    set(
        bpr_designated_live_canary_surface_path
        "${PROJECT_SOURCE_DIR}/tests/network_isolation/${bpr_designated_live_canary_surface_file}"
    )
    set_property(
        DIRECTORY
        APPEND
        PROPERTY CMAKE_CONFIGURE_DEPENDS
            "${bpr_designated_live_canary_surface_path}"
    )
    file(
        SHA256
        "${bpr_designated_live_canary_surface_path}"
        bpr_designated_live_canary_surface_file_sha256
    )
    string(
        APPEND
        bpr_designated_live_canary_surface_material
        "${bpr_designated_live_canary_surface_file}=${bpr_designated_live_canary_surface_file_sha256}\n"
    )
endforeach()
string(
    SHA256
    BPR_DESIGNATED_LIVE_CANARY_SURFACE_SHA256
    "${bpr_designated_live_canary_surface_material}"
)

if(BPR_BUILD_QT)
    bpr_add_executable(
        tool_better_pull_review_designated_live_mutation_runner
        "${PROJECT_SOURCE_DIR}/tests/network_isolation/designated_live_mutation_canary.cpp"
        "${PROJECT_SOURCE_DIR}/tests/network_isolation/designated_live_mutation_child.cpp"
        "${PROJECT_SOURCE_DIR}/tests/network_isolation/designated_live_mutation_gate.cpp"
        "${PROJECT_SOURCE_DIR}/tests/network_isolation/designated_live_mutation_runner.cpp"
    )
    target_compile_features(
        tool_better_pull_review_designated_live_mutation_runner
        PRIVATE
            cxx_std_23
    )
    target_link_libraries(
        tool_better_pull_review_designated_live_mutation_runner
        PRIVATE
            glaze::glaze
            Qt6::Core
            Qt6::Network
    )
    bpr_enable_hardening(tool_better_pull_review_designated_live_mutation_runner)
    bpr_enable_warnings(tool_better_pull_review_designated_live_mutation_runner)

    bpr_add_executable(
        test_better_pull_review_designated_live_mutation_canary
        "${PROJECT_SOURCE_DIR}/tests/network_isolation/designated_live_mutation_canary.cpp"
    )
    target_compile_features(
        test_better_pull_review_designated_live_mutation_canary
        PRIVATE
            cxx_std_23
    )
    bpr_enable_hardening(test_better_pull_review_designated_live_mutation_canary)
    bpr_enable_warnings(test_better_pull_review_designated_live_mutation_canary)
    target_compile_definitions(
        tool_better_pull_review_designated_live_mutation_runner
        PRIVATE
            BPR_DESIGNATED_LIVE_CANARY_NO_MAIN=1
            BPR_DESIGNATED_LIVE_CANARY_SURFACE_SHA256="${BPR_DESIGNATED_LIVE_CANARY_SURFACE_SHA256}"
    )

    bpr_add_executable(
        test_better_pull_review_designated_live_mutation_runner_digest_mismatch
        "${PROJECT_SOURCE_DIR}/tests/network_isolation/designated_live_mutation_canary.cpp"
        "${PROJECT_SOURCE_DIR}/tests/network_isolation/designated_live_mutation_child.cpp"
        "${PROJECT_SOURCE_DIR}/tests/network_isolation/designated_live_mutation_runner_tests.cpp"
    )
    target_compile_features(
        test_better_pull_review_designated_live_mutation_runner_digest_mismatch
        PRIVATE
            cxx_std_23
    )
    target_compile_definitions(
        test_better_pull_review_designated_live_mutation_runner_digest_mismatch
        PRIVATE
            BPR_DESIGNATED_LIVE_CANARY_NO_MAIN=1
            BPR_DESIGNATED_LIVE_CANARY_SURFACE_SHA256="${BPR_DESIGNATED_LIVE_CANARY_SURFACE_SHA256}"
    )
    target_link_libraries(
        test_better_pull_review_designated_live_mutation_runner_digest_mismatch
        PRIVATE
            glaze::glaze
            Threads::Threads
    )
    bpr_enable_hardening(test_better_pull_review_designated_live_mutation_runner_digest_mismatch)
    bpr_enable_warnings(test_better_pull_review_designated_live_mutation_runner_digest_mismatch)
    bpr_add_network_isolated_test(
        NAME designated_live_mutation_runner_digest_mismatch
        COMMAND test_better_pull_review_designated_live_mutation_runner_digest_mismatch
    )
endif()

bpr_add_designated_live_mutation_test()

# RFC-BPR-0135. Both boundary gates are one Python checker over a declared rule
# table (scripts/architecture_boundaries) on the MASK-pinned engine
# cpp-architecture-rules. Without that engine, or at a version other than
# .mask.lock.json pins, the gate exits 2 and names `mask repair`.
#
# The Windows AppContainer reads the checkout but not the MASK store under the
# user's profile that the deployed link points into, and this build does not
# widen that profile's ACLs. Configure, which runs uncontained, copies the
# verified deployment into the build tree the container already reads, and
# the rows that load the engine name that copy. The gate reads it only while
# the deployment's link still names what was copied and the copy is the
# pinned payload, so a missing or changed deployment still refuses. macOS and
# Linux contain only the network, so their rows read the deployment itself.
set(bpr_architecture_engine_stage_environment "")
if(BPR_AUTOMATED_TEST_ISOLATION_BACKEND STREQUAL "windows-appcontainer")
    set(bpr_architecture_engine_stage "${CMAKE_BINARY_DIR}/architecture-engine")
    get_target_property(bpr_architecture_engine_python Python3::Interpreter IMPORTED_LOCATION)
    execute_process(
        COMMAND
            "${bpr_architecture_engine_python}" -I -B
            "${PROJECT_SOURCE_DIR}/scripts/verify_architecture_boundaries.py"
            --stage-engine
            "${bpr_architecture_engine_stage}"
        RESULT_VARIABLE bpr_architecture_engine_stage_result
        OUTPUT_VARIABLE bpr_architecture_engine_stage_log
        ERROR_VARIABLE bpr_architecture_engine_stage_log
    )
    if(NOT bpr_architecture_engine_stage_result EQUAL 0)
        # Not fatal: the boundary rows then refuse at test time and name
        # `mask repair`, as they do anywhere the engine is missing.
        message(WARNING "${bpr_architecture_engine_stage_log}")
    endif()
    # A new pin reconfigures, which restages.
    set_property(
        DIRECTORY
        APPEND
        PROPERTY CMAKE_CONFIGURE_DEPENDS "${PROJECT_SOURCE_DIR}/.mask.lock.json"
    )
    set(
        bpr_architecture_engine_stage_environment
        "BPR_ARCHITECTURE_ENGINE_STAGE=set:${bpr_architecture_engine_stage}"
    )
endif()
bpr_add_network_isolated_test(
    NAME core_dependency_boundary
    COMMAND
        Python3::Interpreter
        "${PROJECT_SOURCE_DIR}/scripts/verify_architecture_boundaries.py"
        --root
        "${PROJECT_SOURCE_DIR}"
        --gate
        core
)

bpr_add_network_isolated_test(
    NAME core_boundary_contract
    COMMAND
        Python3::Interpreter
        "${PROJECT_SOURCE_DIR}/tests/scripts/core_boundary_tests.py"
)

bpr_add_network_isolated_test(
    NAME architecture_boundaries
    COMMAND
        Python3::Interpreter
        "${PROJECT_SOURCE_DIR}/scripts/verify_architecture_boundaries.py"
        --root
        "${PROJECT_SOURCE_DIR}"
        --gate
        architecture
)

# The contract runs serially in one process: each case builds its tree in
# memory and calls the checker directly; a few run the command on disk.
bpr_add_network_isolated_test(
    NAME architecture_boundary_contract
    COMMAND
        Python3::Interpreter
        "${PROJECT_SOURCE_DIR}/tests/scripts/architecture_boundary_tests.py"
)

# The gate's entry: a missing engine, one at another version than the lock,
# and a lock without it each exit 2 naming the skill and `mask repair`.
bpr_add_network_isolated_test(
    NAME architecture_boundary_entry_contract
    COMMAND
        Python3::Interpreter
        "${PROJECT_SOURCE_DIR}/tests/scripts/verify_architecture_boundaries_tests.py"
)

if(bpr_architecture_engine_stage_environment)
    foreach(
        bpr_engine_row
        core_dependency_boundary
        core_boundary_contract
        architecture_boundaries
        architecture_boundary_contract
        architecture_boundary_entry_contract
    )
        set_property(
            TEST "${bpr_engine_row}"
            APPEND
            PROPERTY ENVIRONMENT_MODIFICATION "${bpr_architecture_engine_stage_environment}"
        )
    endforeach()
endif()

# The rules' CMake regex dialect against vectors the real cmake produced.
bpr_add_network_isolated_test(
    NAME cmake_dialect_contract
    COMMAND
        Python3::Interpreter
        "${PROJECT_SOURCE_DIR}/tests/scripts/cmake_dialect_tests.py"
)

bpr_add_network_isolated_test(
    NAME git_protocol_boundary
    COMMAND
        Python3::Interpreter
        "${PROJECT_SOURCE_DIR}/tests/scripts/git_protocol_boundary_tests.py"
)

# The branches this host does not compile. Every other gate here is downstream
# of a compiler, and a compiler that never sees `#elif defined(__linux__)`
# cannot report anything about it. Before BPR-0155 three translation units did
# not compile for Windows or Linux while every local gate stayed green.
bpr_add_network_isolated_test(
    NAME conditional_branch_identifiers
    COMMAND
        Python3::Interpreter
        "${PROJECT_SOURCE_DIR}/scripts/verify_conditional_branches.py"
        --root
        "${PROJECT_SOURCE_DIR}"
)

# The gate above reports on source it cannot compile, so nothing downstream
# catches it being wrong. It read `return _read(x)` as declaring `_read` and
# then, because spelling comparison strips underscores, called the POSIX `read`
# in the opposite branch a rename of it. These cases pin both directions: a real
# rename is still caught, and two correct platform spellings are not.
bpr_add_network_isolated_test(
    NAME conditional_branch_identifier_contract
    COMMAND
        Python3::Interpreter
        "${PROJECT_SOURCE_DIR}/tests/scripts/conditional_branch_identifier_tests.py"
)
set_tests_properties(
    conditional_branch_identifiers
    PROPERTIES
        PASS_REGULAR_EXPRESSION "CONDITIONAL_BRANCH_IDENTIFIERS_OK"
        TIMEOUT 60
)

# Only the inventory half runs here. The tests-disabled Release absence scan
# needs a build this graph does not contain, so it stays a closeout command
# documented in docs/development/build-and-test-reference.md.
# BPR-0528: the inventory shells `ctest --show-only`, which needs the
# drive-letter translation a lowbox token is refused, so inside the
# AppContainer CTest lists the Python-driven tests with no command at all;
# it reads a listing and opens no socket, so the exemption costs no network
# claim.
bpr_add_network_isolated_test(
    NAME rfc0017_test_inventory
    WINDOWS_UNCONTAINED
    COMMAND
        Python3::Interpreter
        "${PROJECT_SOURCE_DIR}/scripts/verify_rfc0017_test_inventory.py"
        --build-root
        "${PROJECT_BINARY_DIR}"
        --build-config
        "$<CONFIG>"
)
set_tests_properties(
    rfc0017_test_inventory
    PROPERTIES
        PASS_REGULAR_EXPRESSION "RFC0017_TEST_INVENTORY_OK"
        TIMEOUT 60
)

# The negative control for the absence half. This graph's application is
# tests-enabled and links the `BPR_NATIVE_HTTPS_TESTING` factories, so the
# scan that must pass against a shipped artifact must fail against it, naming
# a test seam. Windows PE images need not retain a public symbol table, but
# the tests-only command-line flag remains observable in their bytes.
# A scan that could pass here would pass against
# anything (BPR-0451). The core-only graph has no application to scan.
if(TARGET app_better_pull_review)
    # BPR-0890. The scan it runs must fail here, so this row's child exits 1 on
    # purpose and the row pins the refusal text below. `EXPECTS_NONZERO_EXIT`
    # says that in the registration rather than leaving the seam's exit-status
    # guard to discover it: the run verdict `PUBLIC_PATH_FAILED` still fails
    # this row, only the non-zero exit does not.
    bpr_add_network_isolated_test(
        NAME rfc0017_release_absence_negative_control
        EXPECTS_NONZERO_EXIT
        COMMAND
            Python3::Interpreter
            "${PROJECT_SOURCE_DIR}/scripts/verify_rfc0017_test_inventory.py"
            --release-binary
            "$<TARGET_FILE:app_better_pull_review>"
    )
    if(WIN32)
        set(bpr_rfc0017_absence_refusal "string present in release binary: --network-denied")
    else()
        set(bpr_rfc0017_absence_refusal "symbol present in release binary: make_native_https_credential_free_transport_for_test")
    endif()
    set_tests_properties(
        rfc0017_release_absence_negative_control
        PROPERTIES
            PASS_REGULAR_EXPRESSION
                "${bpr_rfc0017_absence_refusal}"
            TIMEOUT 120
    )
endif()

# Same split as above, for the same reason. The inventory half runs in every
# configured graph and anchors itself on whether Qt and the loopback fixture
# were built; the shipped-artifact scan needs a tests-disabled Release build
# this graph does not contain, so it stays a closeout command documented in
# docs/development/build-and-test-reference.md and named in the RFC-BPR-0016 ledger.
# BPR-0528: the inventory shells `ctest --show-only`, which needs the
# drive-letter translation a lowbox token is refused, so inside the
# AppContainer CTest lists the Python-driven tests with no command at all;
# it reads a listing and opens no socket, so the exemption costs no network
# claim.
bpr_add_network_isolated_test(
    NAME rfc0016_test_inventory
    WINDOWS_UNCONTAINED
    COMMAND
        Python3::Interpreter
        "${PROJECT_SOURCE_DIR}/scripts/verify_rfc0016_test_inventory.py"
        --build-dir
        "${PROJECT_BINARY_DIR}"
        --repository-root
        "${PROJECT_SOURCE_DIR}"
        --build-config
        "$<CONFIG>"
)
set_tests_properties(
    rfc0016_test_inventory
    PROPERTIES
        PASS_REGULAR_EXPRESSION "RFC0016_TEST_INVENTORY_OK"
        TIMEOUT 60
)

bpr_add_network_isolated_test(
    NAME documentation_structure
    WINDOWS_UNCONTAINED
    COMMAND
        Python3::Interpreter
        "${PROJECT_SOURCE_DIR}/scripts/verify_documentation.py"
        --root
        "${PROJECT_SOURCE_DIR}"
)

bpr_add_network_isolated_test(
    NAME documentation_issue_graph_contract
    WINDOWS_UNCONTAINED
    COMMAND
        Python3::Interpreter
        "${PROJECT_SOURCE_DIR}/tests/scripts/verify_documentation_tests.py"
)

# [[BPR-1832]]. The optional ccache launcher: every AUTO, ON and OFF branch in
# script mode, then this graph's own launchers against the decision configure
# recorded (applied when present, absent when skipped or opted out). The
# launcher lists travel `|`-joined, because the test wrapper splits on `;`.
string(REPLACE ";" "|" bpr_cache_launcher "${BPR_COMPILER_CACHE_LAUNCHER}")
string(REPLACE ";" "|" bpr_cache_c_launcher "${CMAKE_C_COMPILER_LAUNCHER}")
string(REPLACE ";" "|" bpr_cache_cxx_launcher "${CMAKE_CXX_COMPILER_LAUNCHER}")
bpr_add_network_isolated_test(
    NAME compiler_cache_contract
    COMMAND
        "${CMAKE_COMMAND}"
        "-DBPR_SOURCE_DIR=${PROJECT_SOURCE_DIR}"
        "-DBPR_CONFIGURED_STATE=${BPR_COMPILER_CACHE_STATE}"
        "-DBPR_CONFIGURED_LAUNCHER=${bpr_cache_launcher}"
        "-DBPR_CONFIGURED_C_LAUNCHER=${bpr_cache_c_launcher}"
        "-DBPR_CONFIGURED_CXX_LAUNCHER=${bpr_cache_cxx_launcher}"
        -P "${PROJECT_SOURCE_DIR}/tests/cmake/compiler_cache_tests.cmake"
)
set_tests_properties(compiler_cache_contract PROPERTIES TIMEOUT 60)

# Compact debug information (cmake/BprDebugInfo.cmake): which graphs get it,
# and that this graph's compile commands carry exactly what it decided.
bpr_add_network_isolated_test(
    NAME debug_info_contract
    COMMAND
        "${CMAKE_COMMAND}"
        "-DBPR_SOURCE_DIR=${PROJECT_SOURCE_DIR}"
        "-DBPR_CONFIGURED_BINARY_DIR=${PROJECT_BINARY_DIR}"
        "-DBPR_CONFIGURED_COMPACT=${BPR_COMPACT_DEBUG_INFO}"
        "-DBPR_CONFIGURED_QT=${BPR_BUILD_QT}"
        -P "${PROJECT_SOURCE_DIR}/tests/cmake/debug_info_tests.cmake"
)
set_tests_properties(debug_info_contract PROPERTIES TIMEOUT 60)

# [[RFC-BPR-0137]] [[BPR-2544]]. Shared per-user CPM_SOURCE_CACHE precedence
# and platform default contract in cmake/AitoCpm.cmake.
bpr_add_network_isolated_test(
    NAME cpm_cache_contract
    COMMAND
        "${CMAKE_COMMAND}"
        "-DBPR_SOURCE_DIR=${PROJECT_SOURCE_DIR}"
        "-DBPR_CONFIGURED_CPM_CACHE=${CPM_SOURCE_CACHE}"
        -P "${PROJECT_SOURCE_DIR}/tests/cmake/cpm_cache_tests.cmake"
)
set_tests_properties(cpm_cache_contract PROPERTIES TIMEOUT 60)

bpr_add_network_isolated_test(
    NAME package_runtime_contract
    WINDOWS_UNCONTAINED
    COMMAND Python3::Interpreter "${PROJECT_SOURCE_DIR}/tests/scripts/package_runtime_tests.py"
)

bpr_add_network_isolated_test(
    NAME release_source_assets_contract
    WINDOWS_UNCONTAINED
    COMMAND Python3::Interpreter "${PROJECT_SOURCE_DIR}/tests/scripts/release_source_assets_tests.py"
)

bpr_add_network_isolated_test(
    NAME native_release_contract
    WINDOWS_UNCONTAINED
    COMMAND Python3::Interpreter "${PROJECT_SOURCE_DIR}/tests/scripts/native_release_tests.py"
)
# [[BPR-2215]]. The production configure it runs offline reads the build's
# own dependency cache, which need not be the checkout's build/.cpm-cache.
set_property(TEST native_release_contract APPEND PROPERTY ENVIRONMENT "BPR_TEST_CPM_SOURCE_CACHE=${CPM_SOURCE_CACHE}")

# [[BPR-1020]]. Both audit contracts pass inside the Windows AppContainer (6 and
# 9 tests, measured on the Windows station 2026-09-23), so they run contained on
# every platform.
bpr_add_network_isolated_test(
    NAME release_package_audit_contract
    COMMAND Python3::Interpreter "${PROJECT_SOURCE_DIR}/tests/scripts/verify_release_package_tests.py"
)

bpr_add_network_isolated_test(
    NAME release_security_audit_contract
    COMMAND Python3::Interpreter "${PROJECT_SOURCE_DIR}/tests/scripts/verify_release_security_tests.py"
)

bpr_add_network_isolated_test(
    NAME release_vulnerability_scan_contract
    COMMAND Python3::Interpreter "${PROJECT_SOURCE_DIR}/tests/scripts/verify_release_vulnerability_scan_tests.py"
)

bpr_add_network_isolated_test(
    NAME issue_id_allocation_contract
    WINDOWS_UNCONTAINED
    COMMAND
        Python3::Interpreter
        "${PROJECT_SOURCE_DIR}/tests/scripts/allocate_issue_id_tests.py"
)

# RFC-BPR-0084. markdown-images-v1 regenerates byte for byte and is consistent.
bpr_add_network_isolated_test(
    NAME markdown_images_fixture_contract
    COMMAND
        Python3::Interpreter
        "${PROJECT_SOURCE_DIR}/tests/scripts/markdown_images_fixture_tests.py"
)

# [[BPR-1560]]. merge-base-v1 regenerates byte for byte and its descriptor
# names the commits it built.
bpr_add_network_isolated_test(
    NAME merge_base_fixture_contract
    WINDOWS_UNCONTAINED
    COMMAND
        Python3::Interpreter
        "${PROJECT_SOURCE_DIR}/tests/scripts/merge_base_fixture_tests.py"
)

# RFC-BPR-0089. commit-filter-v1 regenerates byte for byte and serves its
# chain's parents.
bpr_add_network_isolated_test(
    NAME commit_filter_fixture_contract
    WINDOWS_UNCONTAINED
    COMMAND
        Python3::Interpreter
        "${PROJECT_SOURCE_DIR}/tests/scripts/commit_filter_fixture_tests.py"
)

bpr_add_network_isolated_test(
    NAME github_recorded_fixture_contract
    WINDOWS_UNCONTAINED
    COMMAND
        Python3::Interpreter
        "${PROJECT_SOURCE_DIR}/tests/scripts/recorded_pull_request_fixture_tests.py"
)

if(TARGET Git::Git)
    bpr_add_network_isolated_test(
        NAME large_review_fixture_contract
        WINDOWS_UNCONTAINED
        COMMAND Python3::Interpreter
            "${PROJECT_SOURCE_DIR}/tests/scripts/large_review_fixture_tests.py"
            --git "$<TARGET_FILE:Git::Git>"
    )
    set_tests_properties(large_review_fixture_contract PROPERTIES
        PASS_REGULAR_EXPRESSION "LARGE_REVIEW_FIXTURE_OK"
        TIMEOUT 90)
endif()

bpr_add_network_isolated_test(
    NAME github_conversation_fixture_contract
    COMMAND
        Python3::Interpreter
        "${PROJECT_SOURCE_DIR}/tests/scripts/bpr0417_deep_conversation_fixture_contract_tests.py"
)

# [[BPR-1331]]. The frozen attended build's launcher template and the check
# a freeze runs (`scripts/freeze_attended_build.py`). The launcher starts a
# POSIX process group, as the macOS attended builds it serves do.
if(NOT WIN32)
    bpr_add_network_isolated_test(
        NAME freeze_attended_build_contract
        COMMAND
            Python3::Interpreter
            "${PROJECT_SOURCE_DIR}/tests/scripts/freeze_attended_build_tests.py"
    )
    set_tests_properties(freeze_attended_build_contract PROPERTIES
        PASS_REGULAR_EXPRESSION "FREEZE_ATTENDED_BUILD_OK")
endif()

bpr_add_network_isolated_test(
    NAME attended_review_verdict_contract
    WINDOWS_UNCONTAINED
    COMMAND
        Python3::Interpreter
        "${PROJECT_SOURCE_DIR}/tests/scripts/attended_review_verdict_tests.py"
)

# The operator-packet validator moved with the rest of the retained RFC-0016
# authority when the shared skills were adopted; its own contract tests moved
# beside it, and this registration named the deleted source until then.
bpr_add_network_isolated_test(
    NAME operator_response_validation_contract
    WINDOWS_UNCONTAINED
    COMMAND
        Python3::Interpreter
        "${PROJECT_SOURCE_DIR}/scripts/verification/rfc0016_attended_contract/scripts/test_validate_operator_packet.py"
)

bpr_add_network_isolated_test(
    NAME project_source_dump_contract
    WINDOWS_UNCONTAINED
    COMMAND
        Python3::Interpreter
        "${PROJECT_SOURCE_DIR}/tests/scripts/make_project_source_dumps_tests.py"
)

bpr_add_network_isolated_test(
    NAME runtime_audit_contract
    COMMAND
        Python3::Interpreter
        "${PROJECT_SOURCE_DIR}/tests/scripts/verify_runtime_surface_tests.py"
)

bpr_add_network_isolated_test(
    NAME binary_dependency_audit_contract
    COMMAND
        Python3::Interpreter
        "${PROJECT_SOURCE_DIR}/tests/scripts/verify_binary_dependencies_tests.py"
)

bpr_add_network_isolated_test(
    NAME composed_host_verifier_contract
    COMMAND
        Python3::Interpreter
        "${PROJECT_SOURCE_DIR}/tests/scripts/verify_composed_hosts_tests.py"
)
set_tests_properties(
    composed_host_verifier_contract
    PROPERTIES
        TIMEOUT 60
)

bpr_add_network_isolated_test(
    NAME contained_temporary_usage_contract
    COMMAND
        Python3::Interpreter
        "${PROJECT_SOURCE_DIR}/tests/scripts/contained_temporary_usage_tests.py"
)

# [[BPR-1025]]. Which compilers the GCC aggregate-cleanup survey calibrates:
# by each unit's language, every distinct C++ compiler, before any unit is
# surveyed. The compiler-facing steps are replaced, so no compiler is needed.
bpr_add_network_isolated_test(
    NAME gcc_aggregate_survey_selection_contract
    COMMAND
        Python3::Interpreter
        "${PROJECT_SOURCE_DIR}/tests/scripts/survey_gcc_aggregate_cleanups_tests.py"
)

# The same helper's own behaviour: it works at the declared interpreter floor
# ([[BPR-0867]]) and names a removal it cannot perform ([[BPR-0868]]). Contained
# on Windows like its neighbour above; nothing in it needs the host.
bpr_add_network_isolated_test(
    NAME contained_temporary_support_contract
    COMMAND
        Python3::Interpreter
        "${PROJECT_SOURCE_DIR}/tests/scripts/contained_temporary_support_tests.py"
)

# RFC-BPR-0135, AC08 ([[BPR-2520]]). One Python floor, BPR_PYTHON_MINIMUM_VERSION:
# every interpreter guard names it, the documentation gate, the boundary checker
# and the RFC's new entry points refuse 3.12 with exit 2, and no live document
# states an older requirement. Reads the tree and starts the interpreter only.
bpr_add_network_isolated_test(
    NAME python_floor_contract
    COMMAND
        Python3::Interpreter
        "${PROJECT_SOURCE_DIR}/tests/scripts/python_floor_tests.py"
)

# [[BPR-0871]]. A passing unittest row that skipped a case showed only an "s"
# and a count. skip_report.py names each skipped case and its reason in the
# row's output; this row pins that, and fails when a unittest script under
# tests/ can skip a case without running through it. Contained on Windows: it
# runs in-process and only reads the tree.
bpr_add_network_isolated_test(
    NAME skip_report_contract
    COMMAND
        Python3::Interpreter
        "${PROJECT_SOURCE_DIR}/tests/scripts/skip_report_tests.py"
)

bpr_add_network_isolated_test(
    NAME coding_standard_format_gate_contract
    WINDOWS_UNCONTAINED
    COMMAND
        Python3::Interpreter
        "${PROJECT_SOURCE_DIR}/tests/scripts/coding_standard_format_gate_tests.py"
        --cmake
        "${CMAKE_COMMAND}"
)

# BPR-1598: bounded parallel analysis preserves failures; shared-header fixes
# must stay serial. The contract mocks the analyser and needs no native tool.
bpr_add_network_isolated_test(
    NAME coding_standard_tidy_contract
    COMMAND Python3::Interpreter "${PROJECT_SOURCE_DIR}/tests/scripts/coding_standard_tidy_tests.py"
)

# [[BPR-0865]]. The repo-wide format gate as a test in the sweep. The row
# above tests the gate script. This row runs the gate on the project, so an
# unformatted file under src/ or tests/ fails the sweep.
#
# It runs the clang-format 22 that configure found
# (CodingStandardClangFormat.cmake). Configure passes over any other release
# earlier on PATH ([[BPR-1352]]). Where there is no 22, the row reports Skipped:
# another release or a missing tool says nothing about whether the source is
# formatted, so it must not fail the row. A skip still appears in the sweep's
# summary, so it is not mistaken for a pass.
#
# The skip is an exit code, not an output expression. If CTest stopped applying
# SKIP_RETURN_CODE before the inherited TEST_RUNNER_CHILD_EXIT_FAILED error
# expression, the row would fail, which is visible, rather than pass. It is
# applied first on CMake 4.4.2 (measured).
#
# Contained on Windows too. The gate launches clang-format.exe from its install
# directory, and the container allows that. Measured on the Windows station on
# 2026-09-23 ([[BPR-0865]]): contained, it checked all 791 files. It had been
# pinned child-process-denied only by analogy with BPR-0872's rows.
if(BPR_ENABLE_CODING_TARGETS)
    set(bpr_format_check_skip_exit_code 77)
    set(bpr_format_check_tool)
    if(BPR_CLANG_FORMAT_EXECUTABLE)
        set(bpr_format_check_tool --clang-format "${BPR_CLANG_FORMAT_EXECUTABLE}")
    endif()
    bpr_add_network_isolated_test(
        NAME coding_format_check
        COMMAND
            Python3::Interpreter
            "${CODING_STANDARD_FORMAT_CHECK_OR_SKIP_SCRIPT}"
            --root
            "${PROJECT_SOURCE_DIR}"
            --skip-exit-code
            "${bpr_format_check_skip_exit_code}"
            ${bpr_format_check_tool}
    )
    set_tests_properties(
        coding_format_check
        PROPERTIES
            SKIP_RETURN_CODE "${bpr_format_check_skip_exit_code}"
            TIMEOUT 600
    )
endif()

bpr_add_network_isolated_test(
    NAME platform_configuration_contract
    COMMAND
        Python3::Interpreter
        "${PROJECT_SOURCE_DIR}/tests/scripts/platform_configuration_tests.py"
        --build-dir "${CMAKE_BINARY_DIR}"
)

bpr_add_network_isolated_test(
    NAME application_icon_assets_contract
    COMMAND
        Python3::Interpreter
        "${PROJECT_SOURCE_DIR}/tests/scripts/app_icon_assets_tests.py"
)

bpr_add_network_isolated_test(
    NAME dif_status_item_template_contract
    COMMAND
        Python3::Interpreter
        "${PROJECT_SOURCE_DIR}/tests/scripts/dif_status_item_template_tests.py"
)

bpr_add_network_isolated_test(
    NAME dif_assets_contract
    WINDOWS_UNCONTAINED
    COMMAND
        Python3::Interpreter
        "${PROJECT_SOURCE_DIR}/tests/scripts/dif_asset_tests.py"
        --cxx
        "${CMAKE_CXX_COMPILER}"
)

bpr_add_network_isolated_test(
    NAME dependency_modernization_contract
    WINDOWS_UNCONTAINED
    COMMAND
        Python3::Interpreter
        "${PROJECT_SOURCE_DIR}/tests/scripts/dependency_modernization_tests.py"
        --build-dir
        "${CMAKE_BINARY_DIR}"
        --cmake
        "${CMAKE_COMMAND}"
        --cpm-source-cache
        "${CPM_SOURCE_CACHE}"
        --sqlite-source
        "${BPR_SQLITE_SOURCE_DIR}"
)

bpr_add_network_isolated_test(
    NAME github_contract_fixture_security
    COMMAND
        Python3::Interpreter
        "${PROJECT_SOURCE_DIR}/tests/scripts/github_contract_fixture_security_tests.py"
)

bpr_add_network_isolated_test(
    NAME rfc0016_device_capture_security
    WINDOWS_UNCONTAINED
    COMMAND
        Python3::Interpreter
        "${PROJECT_SOURCE_DIR}/tests/scripts/rfc0016_device_capture_tests.py"
)

# Retained RFC-0016 authority remains valid after shared-skill cutover.
bpr_add_network_isolated_test(
    NAME rfc0016_relocated_operator_contract
    WINDOWS_UNCONTAINED
    COMMAND
        Python3::Interpreter
        "${PROJECT_SOURCE_DIR}/tests/scripts/rfc0016_relocated_operator_contract_tests.py"
)

# BPR-0312. The gate standing between "the owner approved building public
# preview" and "these four definitions are what gets built". It reaches no
# network and writes only inside a scratch repository it creates.
bpr_add_network_isolated_test(
    NAME rfc0017_public_preview_decision_contract
    WINDOWS_UNCONTAINED
    COMMAND
        Python3::Interpreter
        "${PROJECT_SOURCE_DIR}/tests/scripts/validate_rfc0017_public_preview_decision_tests.py"
)

# The RFC-BPR-0017 evidence-selector inventory's own refusal table, fed
# inventories directly so no build tree or CTest is consulted: a missing or
# duplicated selector, an anchored selector present where its graph does not
# build the anchor, the ledger's --required/--all insistence, an unknown name,
# and a command that lost the argument that makes it the right suite.
bpr_add_network_isolated_test(
    NAME rfc0017_test_inventory_contract
    COMMAND
        Python3::Interpreter
        "${PROJECT_SOURCE_DIR}/tests/scripts/verify_rfc0017_test_inventory_tests.py"
)

bpr_add_network_isolated_test(
    NAME rfc0016_device_live_runner_security
    COMMAND
        Python3::Interpreter
        "${PROJECT_SOURCE_DIR}/tests/scripts/rfc0016_device_live_runner_tests.py"
)

bpr_add_network_isolated_test(
    NAME rfc0016_production_identity_security
    WINDOWS_UNCONTAINED
    COMMAND
        Python3::Interpreter
        "${PROJECT_SOURCE_DIR}/tests/scripts/verify_rfc0016_production_identity_tests.py"
)

bpr_add_network_isolated_test(
    NAME rfc0016_production_course_security
    COMMAND
        Python3::Interpreter
        "${PROJECT_SOURCE_DIR}/tests/scripts/rfc0016_production_course_tests.py"
)

# BPR-0511. The platform course launches the shipped artifact outside CTest,
# so it must carry the Qt runtime directory the registered tests declare.
# BPR-0518. The type-read structured-binding idiom must carry
# [[maybe_unused]], or MSVC's C4189 breaks the Windows lane one slice at a time.
# BPR-0519. std::getenv in a Windows-built unit must carry the scoped C4996
# suppression or a _dupenv_s branch, or MSVC refuses it on the lane alone.
bpr_add_network_isolated_test(
    NAME msvc_secure_crt_contract
    COMMAND
        Python3::Interpreter
        "${PROJECT_SOURCE_DIR}/tests/scripts/msvc_secure_crt_tests.py"
)

# BPR-1027. An incremental relink can leave a vtable's new thunk out of the
# Guard CF function table, and a correct program then fails fast on a virtual
# call. /guard:cf links must be complete, in the sources and in this tree's
# generated link lines.
bpr_add_network_isolated_test(
    NAME cfg_complete_link_contract
    COMMAND
        Python3::Interpreter
        "${PROJECT_SOURCE_DIR}/tests/scripts/cfg_complete_link_tests.py"
        --build-dir
        "${CMAKE_BINARY_DIR}"
)

bpr_add_network_isolated_test(
    NAME type_read_binding_contract
    COMMAND
        Python3::Interpreter
        "${PROJECT_SOURCE_DIR}/tests/scripts/type_read_binding_tests.py"
)

bpr_add_network_isolated_test(
    NAME rfc0016_platform_course_launch_contract
    COMMAND
        Python3::Interpreter
        "${PROJECT_SOURCE_DIR}/tests/scripts/rfc0016_platform_course_tests.py"
)

# BPR-0306. The RFC-BPR-0017 courses take an hour and a target-native host, so
# every refusal they make — a selector missing, doubled, or unknown to the
# inventory; a preview stage, request, header, or vault effect that is not what
# the platform promised; a sanitizer diagnostic under a green CTest run — is
# driven here against fabricated listings and fabricated output instead.
bpr_add_network_isolated_test(
    NAME rfc0017_platform_course_launch_contract
    COMMAND
        Python3::Interpreter
        "${PROJECT_SOURCE_DIR}/tests/scripts/rfc0017_platform_course_tests.py"
)

bpr_add_network_isolated_test(
    NAME rfc0017_sanitizer_course_contract
    COMMAND
        Python3::Interpreter
        "${PROJECT_SOURCE_DIR}/tests/scripts/rfc0017_sanitizer_course_tests.py"
)

bpr_add_network_isolated_test(
    NAME test_network_isolation_structure_contract
    WINDOWS_UNCONTAINED
    COMMAND
        Python3::Interpreter
        "${PROJECT_SOURCE_DIR}/tests/scripts/verify_test_network_isolation_tests.py"
)

# RFC-BPR-0136 ([[BPR-2536]]). Tests wait on state: no new fixed-sleep wait,
# local wait_for or SQLite write lock without a busy timeout, over a ratchet
# (tests/test_waits_ratchet.json) that may only shrink.
bpr_add_network_isolated_test(
    NAME test_waits_contract
    COMMAND
        Python3::Interpreter
        "${PROJECT_SOURCE_DIR}/tests/scripts/verify_test_waits_tests.py"
)

if(APPLE)
    bpr_add_network_isolated_test(
        NAME designated_live_macos_capsule_contract
        COMMAND
            Python3::Interpreter
            "${PROJECT_SOURCE_DIR}/tests/scripts/designated_live_macos_capsule_tests.py"
    )
endif()

# BPR-0357. The Mach mechanism BPR-0262 fact_3 and fact_4 rest on exists nowhere
# else in the tree, so it is proven on its own before anything is built on it.
# The target links no product library: this is a platform contract, not a
# composition one, and it must stay outside src/app so no pinned digest moves.
if(APPLE)
    bpr_add_executable(
        test_better_pull_review_macos_service_slot_handshake_tests
        platform/macos_service_slot_handshake_tests.cpp
    )
    target_link_libraries(
        test_better_pull_review_macos_service_slot_handshake_tests
        PRIVATE
            "-framework CoreFoundation"
            "-framework Security"
            bsm
    )
    # This target links no product library, so nothing propagates the standard
    # to it the way BetterPullReview::Application does elsewhere.
    target_compile_features(
        test_better_pull_review_macos_service_slot_handshake_tests
        PRIVATE
            cxx_std_23
    )
    bpr_enable_hardening(
        test_better_pull_review_macos_service_slot_handshake_tests
    )
    bpr_enable_warnings(
        test_better_pull_review_macos_service_slot_handshake_tests
    )

    # The linker already applies an ad-hoc signature on arm64, but it sets the
    # linker-signed bit. Re-sign exactly as scripts/designated_live_macos_capsule.py
    # signs the capsule, so the contract answers the question actually asked
    # rather than a friendlier one.
    add_custom_command(
        TARGET test_better_pull_review_macos_service_slot_handshake_tests
        POST_BUILD
        COMMAND
            codesign --force --sign - --timestamp=none
            "$<TARGET_FILE:test_better_pull_review_macos_service_slot_handshake_tests>"
        VERBATIM
        COMMENT "Signing the SERVICE_SLOT contract as the capsule is signed"
    )

    bpr_add_network_isolated_test(
        NAME macos_service_slot_handshake
        COMMAND test_better_pull_review_macos_service_slot_handshake_tests
    )
    set_tests_properties(
        macos_service_slot_handshake
        PROPERTIES
            PASS_REGULAR_EXPRESSION "macos-service-slot-handshake-tests:pass"
    )

    # BPR-0396. The two targets below compile sources out of `src/app/src`, so
    # they belong only to a graph that is allowed to contain application code.
    # `core-only` is not: its whole value is proving the lower tiers stand alone,
    # and a test reaching into `src/app` is part of what that proves. The
    # designated-live capsule these exercise exists only in a Qt application
    # graph in any case, so nothing is lost by scoping them to one.
    if(BPR_BUILD_QT)
        # BPR-0351. The product's own halves of the authenticated launch channel,
        # exercised against each other. This one links the shipped source rather
        # than a copy, so a change to the channel is a change to what is proven.
        bpr_add_executable(
            test_better_pull_review_macos_supervisor_provenance_tests
            platform/macos_supervisor_provenance_tests.cpp
            "${PROJECT_SOURCE_DIR}/src/app/src/designated_live_macos_provenance.cpp"
        )
        target_include_directories(
            test_better_pull_review_macos_supervisor_provenance_tests
            PRIVATE
                "${PROJECT_SOURCE_DIR}/src/app/src"
        )
        target_link_libraries(
            test_better_pull_review_macos_supervisor_provenance_tests
            PRIVATE
                "-framework CoreFoundation"
                "-framework Security"
                bsm
        )
        target_compile_features(
            test_better_pull_review_macos_supervisor_provenance_tests
            PRIVATE
                cxx_std_23
        )
        bpr_enable_hardening(
            test_better_pull_review_macos_supervisor_provenance_tests
        )
        bpr_enable_warnings(
            test_better_pull_review_macos_supervisor_provenance_tests
        )

        # Signed exactly as the capsule signs, so the contract answers the question
        # actually asked rather than a friendlier one.
        add_custom_command(
            TARGET test_better_pull_review_macos_supervisor_provenance_tests
            POST_BUILD
            COMMAND
                codesign --force --sign - --timestamp=none
                "$<TARGET_FILE:test_better_pull_review_macos_supervisor_provenance_tests>"
            VERBATIM
            COMMENT "Signing the provenance contract as the capsule is signed"
        )

        bpr_add_network_isolated_test(
            NAME macos_supervisor_provenance
            COMMAND test_better_pull_review_macos_supervisor_provenance_tests
        )
        set_tests_properties(
            macos_supervisor_provenance
            PROPERTIES
                PASS_REGULAR_EXPRESSION "macos-supervisor-provenance-tests:pass"
        )

        # BPR-0354. The nested check/use window, closed against a retained
        # descriptor. The barrier is a function call rather than a race.
        bpr_add_executable(
            test_better_pull_review_macos_capsule_identity_tests
            platform/macos_capsule_identity_tests.cpp
            "${PROJECT_SOURCE_DIR}/src/app/src/designated_live_macos_capsule_identity.cpp"
        )
        target_include_directories(
            test_better_pull_review_macos_capsule_identity_tests
            PRIVATE
                "${PROJECT_SOURCE_DIR}/src/app/src"
        )
        target_compile_features(
            test_better_pull_review_macos_capsule_identity_tests
            PRIVATE
                cxx_std_23
        )
        bpr_enable_hardening(test_better_pull_review_macos_capsule_identity_tests)
        bpr_enable_warnings(test_better_pull_review_macos_capsule_identity_tests)
        bpr_add_network_isolated_test(
            NAME macos_capsule_identity
            COMMAND test_better_pull_review_macos_capsule_identity_tests
        )
        set_tests_properties(
            macos_capsule_identity
            PROPERTIES
                PASS_REGULAR_EXPRESSION "macos-capsule-identity-tests:pass"
        )

        # BPR-0448. The real static verifier and the production retained-session
        # component are exercised together. Whole-root and inventory pathname
        # substitutions are deterministic phase changes, not timing races.
        bpr_add_executable(
            test_better_pull_review_macos_supervisor_identity_continuity_tests
            platform/macos_supervisor_identity_continuity_tests.cpp
            "${PROJECT_SOURCE_DIR}/src/app/src/designated_live_macos_capsule_identity.cpp"
            "${PROJECT_SOURCE_DIR}/src/app/src/designated_live_macos_supervisor_identity.cpp"
            "${PROJECT_SOURCE_DIR}/src/app/src/designated_live_macos_supervisor_launch.cpp"
        )
        target_include_directories(
            test_better_pull_review_macos_supervisor_identity_continuity_tests
            PRIVATE
                "${PROJECT_SOURCE_DIR}/src/app/src"
        )
        target_compile_features(
            test_better_pull_review_macos_supervisor_identity_continuity_tests
            PRIVATE
                cxx_std_23
        )
        bpr_enable_hardening(
            test_better_pull_review_macos_supervisor_identity_continuity_tests
        )
        bpr_enable_warnings(
            test_better_pull_review_macos_supervisor_identity_continuity_tests
        )
        add_custom_command(
            TARGET
                test_better_pull_review_macos_supervisor_identity_continuity_tests
            POST_BUILD
            COMMAND
                codesign --force --sign - --timestamp=none
                "$<TARGET_FILE:test_better_pull_review_macos_supervisor_identity_continuity_tests>"
            VERBATIM
            COMMENT "Signing the retained supervisor identity contract"
        )
        bpr_add_network_isolated_test(
            NAME macos_supervisor_identity_continuity
            COMMAND
                test_better_pull_review_macos_supervisor_identity_continuity_tests
                "${PROJECT_SOURCE_DIR}/scripts/designated_live_macos_capsule.py"
        )
        set_tests_properties(
            macos_supervisor_identity_continuity
            PROPERTIES
                PASS_REGULAR_EXPRESSION
                    "macos-supervisor-identity-continuity-tests:pass"
                TIMEOUT 60
        )
    endif()
endif()

set(bpr_network_isolation_verifier_command
    Python3::Interpreter
    "${PROJECT_SOURCE_DIR}/scripts/verify_test_network_isolation.py"
    --root
    "${PROJECT_SOURCE_DIR}"
    --build-dir
    "${CMAKE_BINARY_DIR}"
    --ctest
    "${CMAKE_CTEST_COMMAND}"
    --python
    "$<TARGET_FILE:Python3::Interpreter>"
    --backend
    "${BPR_AUTOMATED_TEST_ISOLATION_BACKEND}"
)
if(APPLE)
    list(
        APPEND
        bpr_network_isolation_verifier_command
        --profile
        "${BPR_MACOS_TEST_SANDBOX_PROFILE}"
        --macos-runner
        "${BPR_MACOS_TEST_SANDBOX_RUNNER}"
    )
elseif(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    list(
        APPEND
        bpr_network_isolation_verifier_command
        --linux-launcher
        "$<TARGET_FILE:tool_better_pull_review_network_sandbox>"
    )
elseif(WIN32)
    list(
        APPEND
        bpr_network_isolation_verifier_command
        --windows-launcher
        "$<TARGET_FILE:tool_better_pull_review_network_sandbox>"
    )
endif()
get_property(bpr_network_isolation_multi_config GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
if(bpr_network_isolation_multi_config)
    # `ctest --show-only` lists nothing for a multi-configuration tree until
    # told which configuration, so the gate names the one it runs in.
    list(
        APPEND
        bpr_network_isolation_verifier_command
        --build-config
        "$<CONFIG>"
    )
endif()
if(BPR_ENABLE_DESIGNATED_LIVE_MUTATION_TEST)
    list(
        APPEND
        bpr_network_isolation_verifier_command
        --live-image
        "${BPR_DESIGNATED_LIVE_MUTATION_IMAGE}"
        --live-image-sha256
        "${BPR_DESIGNATED_LIVE_MUTATION_IMAGE_SHA256}"
        --live-mount-parent
        "${BPR_DESIGNATED_LIVE_MUTATION_MOUNT_PARENT}"
        --live-build-dir
        "${BPR_DESIGNATED_LIVE_MUTATION_BUILD_DIR}"
        --live-approval
        "${BPR_DESIGNATED_LIVE_MUTATION_APPROVAL}"
    )
    if(NOT "${BPR_DESIGNATED_LIVE_MUTATION_PROFILE}" STREQUAL "")
        list(APPEND bpr_network_isolation_verifier_command --live-profile "${BPR_DESIGNATED_LIVE_MUTATION_PROFILE}")
    endif()
endif()
bpr_add_network_isolated_test(
    NAME test_network_isolation_manifest
    COMMAND ${bpr_network_isolation_verifier_command}
)
set_tests_properties(
    test_network_isolation_manifest
    PROPERTIES
        TIMEOUT 60
)

# [[BPR-0903]]. These two are never pinned WINDOWS_UNCONTAINED, so they are
# not in `scripts/verify_test_network_isolation.py`'s Windows pin list. Each
# passes only with the container's own refusal: `external` needs WSAEACCES
# (10013) and an AppContainer token on itself, and `child` needs both on a
# child it starts. Run uncontained on Windows, they print
# `NETWORK_ISOLATION_EXTERNAL_NOT_DENIED:0` and
# `NETWORK_ISOLATION_CHILD_NOT_DENIED` and fail, so a pin could only turn a
# working proof into a red row.
foreach(bpr_network_probe IN ITEMS external child)
    bpr_add_network_isolated_test(
        NAME "test_network_isolation_${bpr_network_probe}"
        COMMAND
            Python3::Interpreter
            "${PROJECT_SOURCE_DIR}/tests/scripts/network_isolation_counterexamples.py"
            "${bpr_network_probe}"
            "${BPR_AUTOMATED_TEST_ISOLATION_BACKEND}"
    )
endforeach()
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    # The launcher's user namespace must buy a network namespace and nothing
    # else. Without this, a future launcher could map the caller to 0 again and
    # every permission assertion in the suite would silently stop testing.
    bpr_add_network_isolated_test(
        NAME test_network_isolation_identity
        COMMAND
            Python3::Interpreter
            "${PROJECT_SOURCE_DIR}/tests/scripts/network_isolation_counterexamples.py"
            identity
            "${BPR_AUTOMATED_TEST_ISOLATION_BACKEND}"
    )
    set_tests_properties(
        test_network_isolation_identity
        PROPERTIES
            TIMEOUT 15
    )
    # [[BPR-1113]]. Preloaded into nested launcher runs by the row below, so
    # it can reach the launcher's failure paths. It is a test tool only and
    # is never installed.
    add_library(
        better_pull_review_launcher_fault_shim
        MODULE
            "${PROJECT_SOURCE_DIR}/tests/network_isolation/linux_launcher_fault_shim.cpp"
    )
    target_compile_features(
        better_pull_review_launcher_fault_shim
        PRIVATE
            cxx_std_23
    )
    target_link_libraries(
        better_pull_review_launcher_fault_shim
        PRIVATE
            ${CMAKE_DL_LIBS}
    )
    bpr_enable_hardening(better_pull_review_launcher_fault_shim)
    bpr_enable_warnings(better_pull_review_launcher_fault_shim)
    # [[BPR-0906]]. The launcher gives each row its own runtime directory and
    # removes it afterwards, so an owner that a row ends with a signal leaves
    # its activation socket there rather than in the user's /run/user/<uid>.
    # The row runs the launcher once more around such an owner, beside a live
    # endpoint the cleanup must not reach and links that lead out to it
    # ([[BPR-1113]]). Then it runs the launcher with the shim above, into
    # each failure path after the directory exists.
    bpr_add_network_isolated_test(
        NAME test_network_isolation_runtime_directory
        COMMAND
            Python3::Interpreter
            "${PROJECT_SOURCE_DIR}/tests/scripts/network_isolation_counterexamples.py"
            runtime
            "${BPR_AUTOMATED_TEST_ISOLATION_BACKEND}"
            "$<TARGET_FILE:tool_better_pull_review_network_sandbox>"
            "$<TARGET_FILE:better_pull_review_launcher_fault_shim>"
    )
    set_tests_properties(
        test_network_isolation_runtime_directory
        PROPERTIES
            TIMEOUT 60
    )
endif()
bpr_add_network_isolated_test(
    NAME test_network_isolation_loopback
    LOOPBACK_PORT_COUNT 1
    COMMAND
        Python3::Interpreter
        "${PROJECT_SOURCE_DIR}/tests/scripts/network_isolation_counterexamples.py"
        loopback
        "${BPR_AUTOMATED_TEST_ISOLATION_BACKEND}"
)
if(WIN32)
    # [[BPR-1072]]. Every contained Windows row enters the one AppContainer
    # profile through the launcher, several at once under `ctest -j`. This row
    # starts four launchers at the same moment for eight rounds and requires
    # every child to report the container's token. It runs the launcher itself,
    # so it cannot run inside the container.
    bpr_add_network_isolated_test(
        NAME test_network_isolation_concurrent_launch
        WINDOWS_UNCONTAINED
        COMMAND
            Python3::Interpreter
            "${PROJECT_SOURCE_DIR}/tests/scripts/network_isolation_counterexamples.py"
            concurrent
            "${BPR_AUTOMATED_TEST_ISOLATION_BACKEND}"
            "$<TARGET_FILE:tool_better_pull_review_network_sandbox>"
    )
    set_tests_properties(
        test_network_isolation_concurrent_launch
        PROPERTIES
            PASS_REGULAR_EXPRESSION "NETWORK_ISOLATION_CONCURRENT_LAUNCHES_CONTAINED:32"
            TIMEOUT 180
    )
endif()
if(APPLE)
    bpr_add_network_isolated_test(
        NAME test_network_isolation_unrelated
        LOOPBACK_PORT_COUNT 1
        UNRELATED_ENDPOINT_PROBE
        COMMAND
            Python3::Interpreter
            "${PROJECT_SOURCE_DIR}/tests/scripts/network_isolation_counterexamples.py"
            unrelated
            "${BPR_AUTOMATED_TEST_ISOLATION_BACKEND}"
    )
endif()
if(TARGET app_better_pull_review)
    bpr_add_network_isolated_test(
        NAME test_network_isolation_application
        COMMAND
            app_better_pull_review
            --network-isolation-probe
    )
endif()
set_tests_properties(
    test_network_isolation_external
    PROPERTIES
        TIMEOUT 15
)
set_tests_properties(
    test_network_isolation_loopback
    PROPERTIES
        TIMEOUT 15
)
if(APPLE)
    set_tests_properties(
        test_network_isolation_unrelated
        PROPERTIES
            TIMEOUT 15
    )
endif()
set_tests_properties(
    test_network_isolation_child
    PROPERTIES
        TIMEOUT 15
)
if(TEST test_network_isolation_application)
    set_tests_properties(
        test_network_isolation_application
        PROPERTIES
            ENVIRONMENT "QT_QPA_PLATFORM=offscreen"
            TIMEOUT 15
    )
endif()

add_custom_target(
    check_boundaries
    COMMAND
        Python3::Interpreter
        "${PROJECT_SOURCE_DIR}/scripts/verify_architecture_boundaries.py"
        --root
        "${PROJECT_SOURCE_DIR}"
        --gate
        core
    COMMAND
        Python3::Interpreter
        "${PROJECT_SOURCE_DIR}/scripts/verify_architecture_boundaries.py"
        --root
        "${PROJECT_SOURCE_DIR}"
        --gate
        architecture
    VERBATIM
)

# [[BPR-1485]]. The product's diff for tests: the core engine with the linked
# xdiff line matcher (tests/support/product_diff.hpp).
add_library(bpr_test_product_diff INTERFACE)
target_include_directories(bpr_test_product_diff INTERFACE "${CMAKE_CURRENT_SOURCE_DIR}/support")
target_link_libraries(bpr_test_product_diff INTERFACE BetterPullReview::Application)
# Every test target below may compute the product's diff, directly or through a
# shared fixture header.
link_libraries(bpr_test_product_diff)

add_subdirectory(core)
add_subdirectory(application)
add_subdirectory(contract)
add_subdirectory(sqlite_contract)
add_subdirectory(workspace_contract)
# [[BPR-1458]] and [[BPR-1459]]. RFC-BPR-0083's evaluation-only libgit2
# candidate. Off by default: with it off nothing new is acquired, built or
# linked.
option(BPR_EVALUATE_LIBGIT2 "Acquire and build libgit2 for RFC-BPR-0083's evaluation-only candidate L" OFF)
if(BPR_EVALUATE_LIBGIT2)
    add_subdirectory(evaluation)
endif()
if(BPR_BUILD_FUZZERS)
    add_subdirectory(fuzz)
endif()
# [[BPR-1446]]. RFC-BPR-0080's hash candidates, evaluation only: OFF acquires
# nothing, and the product never links what this builds.
option(BPR_HASH_EVALUATION "Build the RFC-BPR-0080 hash evaluation harness and its pinned candidates" OFF)
if(BPR_HASH_EVALUATION)
    add_subdirectory(hash_evaluation)
endif()

if(BPR_BUILD_QT)
    add_subdirectory(adapters_qt)
    add_subdirectory(github_contract)
    add_subdirectory(git_contract)
    add_subdirectory(syntax_contract)
    add_subdirectory(end_to_end)
endif()

# [[RFC-BPR-0082]] The opt-in diff-engine evaluation; never part of a shipping
# configuration.
add_subdirectory(evaluation/xdiff_equivalence)

# [[BPR-1485]] Retired with the adoption of linked xdiff: the harness measured
# every candidate against the first-party primary matcher, which is deleted,
# and handed candidates to the engine through a hook on the one-argument entry
# points, which no longer exist. Its sources and scripts stay as the record of
# the measurement; build them from the last commit that has the baseline.
option(BPR_DIFF_ENGINE_EVALUATION "Build the retired diff-engine evaluation harness (refused)" OFF)
if(BPR_DIFF_ENGINE_EVALUATION)
    message(
        FATAL_ERROR
        "BPR_DIFF_ENGINE_EVALUATION was retired by BPR-1485: it measured the "
        "deleted first-party diff matcher. Configure commit cd4860e30 to rerun it."
    )
endif()

# Deliberately last: every `bpr_add_executable` call in the tree must already
# have run, or the manifest describes a subset of the binaries and the
# isolation guard passes by not looking. The list is smaller under `core-only`
# because the Qt suites above are not added there, which is correct - each
# configuration proves the property for the binaries it actually built.
get_property(bpr_automated_executables GLOBAL PROPERTY BPR_AUTOMATED_EXECUTABLES)
if(NOT bpr_automated_executables)
    message(
        FATAL_ERROR
        "No non-production executables were registered. Either bpr_add_executable "
        "stopped collecting them or this block moved above the test "
        "subdirectories; in both cases live_mutation_isolation would pass "
        "against an empty manifest."
    )
endif()
if(TARGET better_pull_review_test_composition)
    # [[BPR-2631]]. Scan the code that moved out of the test executables too.
    list(APPEND bpr_automated_executables better_pull_review_test_composition)
endif()
list(LENGTH bpr_automated_executables bpr_automated_executable_count)
message(
    STATUS
    "bpr: live_mutation_isolation covers ${bpr_automated_executable_count} "
    "non-production binaries"
)

# The manifest embeds $<TARGET_FILE:...>, whose value differs per
# configuration. A multi-config generator such as Visual Studio evaluates this
# file once per configuration, so a single fixed path would be written
# repeatedly with different content and generation fails. Keying the path by
# configuration is correct for single-config generators too, where $<CONFIG>
# is simply the one build type.
set(bpr_automated_executable_manifest
    "${CMAKE_BINARY_DIR}/_bpr/$<CONFIG>/automated-executables.txt"
)
set(bpr_automated_executable_files "")
foreach(bpr_automated_target IN LISTS bpr_automated_executables)
    string(
        APPEND
        bpr_automated_executable_files
        "$<TARGET_FILE:${bpr_automated_target}>\n"
    )
endforeach()
file(
    GENERATE
    OUTPUT "${bpr_automated_executable_manifest}"
    CONTENT "${bpr_automated_executable_files}"
)

if(BPR_SHARE_TEST_COMPOSITION)
    bpr_add_network_isolated_test(
        NAME macos_test_composition_linkage
        COMMAND "${CMAKE_COMMAND}"
            "-DDRIVER=$<TARGET_FILE:test_setup_destination_public_path>"
            "-DAPPLICATION=$<TARGET_FILE:app_better_pull_review>"
            "-DLIBRARY=$<TARGET_FILE:better_pull_review_test_composition>"
            "-DMANIFEST=${bpr_automated_executable_manifest}"
            -P "${CMAKE_CURRENT_SOURCE_DIR}/cmake/macos_test_composition.cmake"
    )
endif()

# The MSVC linker consumes the COFF symbol table, so `dumpbin /symbols` reports
# only a section summary for a linked image and the binary half of the guard
# would be reading an empty table. The objects that composed each binary do
# carry the table, so record them and let the verifier read those on Windows.
# Written on every platform so the two sides cannot drift apart unnoticed, and
# keyed by binary so the guard keeps its per-binary granularity: the claim is
# that a *non-production* binary carries no live provider, not that the tree
# contains none anywhere.
set(bpr_automated_executable_object_manifest
    "${CMAKE_BINARY_DIR}/_bpr/$<CONFIG>/automated-executable-objects.txt"
)
set(bpr_automated_executable_objects "")
foreach(bpr_automated_target IN LISTS bpr_automated_executables)
    string(
        APPEND
        bpr_automated_executable_objects
        "$<TARGET_FILE:${bpr_automated_target}>"
        "|"
        "$<JOIN:$<TARGET_OBJECTS:${bpr_automated_target}>,|>"
        "\n"
    )
endforeach()
file(
    GENERATE
    OUTPUT "${bpr_automated_executable_object_manifest}"
    CONTENT "${bpr_automated_executable_objects}"
)

bpr_add_network_isolated_test(
    NAME live_mutation_isolation
    COMMAND
        Python3::Interpreter
        "${PROJECT_SOURCE_DIR}/scripts/verify_live_mutation_isolation.py"
        --root
        "${PROJECT_SOURCE_DIR}"
        --manifest
        "${bpr_automated_executable_manifest}"
        --object-manifest
        "${bpr_automated_executable_object_manifest}"
)
# Its cost is one symbol-table read per manifest binary, and Debug tables are
# large. 0.6.0 build 155's macOS Debug lane (727 binaries, de318e4db,
# 2026-12-09, other agents building) was cut off at 300 s with every check
# unreached; read one at a time the same tree passed in 361 s at load 44-48,
# and read four at a time in 129 s at load 40-77. Under the standing Debug
# timing policy a bounded Debug-only watchdog lets the reads finish; every
# other configuration keeps 300 s.
set_tests_properties(
    live_mutation_isolation
    PROPERTIES
        TIMEOUT "$<IF:$<CONFIG:Debug>,900,300>"
)

bpr_add_network_isolated_test(
    NAME live_mutation_isolation_contract
    COMMAND
        Python3::Interpreter
        "${PROJECT_SOURCE_DIR}/tests/scripts/verify_live_mutation_isolation_tests.py"
)
# No PASS_REGULAR_EXPRESSION. This is a `unittest` suite and its exit code is
# already the verdict; setting the property makes CTest ignore that exit code
# and pass on a substring match instead. "OK" is satisfied by any incidental
# `..._OK` marker in captured output, which is how a failing suite reported
# Passed.
set_tests_properties(
    live_mutation_isolation_contract
    PROPERTIES
        TIMEOUT 60
)

# [[BPR-1442]]. Last among the suites, so the evaluation's candidate twins
# see every target they mirror.
if(BPR_BUILD_SYNTAX_EVALUATION)
    add_subdirectory(syntax_evaluation)
endif()

add_subdirectory(logging)

bpr_add_network_isolated_test(NAME test_suite_runner_contract
    COMMAND Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/scripts/test_suite_runner_tests.py")

bpr_add_network_isolated_test(NAME test_runtime_root_contract
    COMMAND Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/scripts/test_runtime_root_tests.py")
set_tests_properties(test_runtime_root_contract PROPERTIES TIMEOUT 30)

# Its fixtures configure with the Ninja generator, which resolves ninja even
# for a project that builds nothing. Visual Studio carries one that its own
# environment puts on PATH; a plain shell does not, so the course is handed
# the program and the build's own CMake and CTest.
find_program(BPR_TEST_NINJA NAMES ninja
    HINTS "${CMAKE_GENERATOR_INSTANCE}/Common7/IDE/CommonExtensions/Microsoft/CMake/Ninja")
set(bpr_command_registry_tools --cmake "${CMAKE_COMMAND}" --ctest "${CMAKE_CTEST_COMMAND}")
if(BPR_TEST_NINJA)
    list(APPEND bpr_command_registry_tools --ninja "${BPR_TEST_NINJA}")
endif()
bpr_add_network_isolated_test(NAME command_correctness_registry_contract
    COMMAND Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/scripts/command_correctness_registry_tests.py"
        ${bpr_command_registry_tools})
# The qualification case inventory is bound to its sources' hashes; run it so
# a changed host or drawer source cannot leave it stale unnoticed.
bpr_add_network_isolated_test(NAME qualification_case_inventory_contract
    COMMAND Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/scripts/qualification_case_inventory_tests.py")
set_tests_properties(qualification_case_inventory_contract PROPERTIES TIMEOUT 30)
# Hermetic script contracts that ran only by hand: no secret, application,
# Git or network (the isolation wrapper refuses the network).
bpr_add_network_isolated_test(NAME profile_recovery_connection_lifetime_contract
    COMMAND Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/scripts/profile_recovery_connection_lifetime_tests.py")
set_tests_properties(profile_recovery_connection_lifetime_contract PROPERTIES TIMEOUT 30)
# [[BPR-2215]]. Not on Windows: the recorder makes each capture durable by
# syncing its directory, which Python cannot open there ("capture bindings
# directory cannot be opened for durable sync", measured uncontained at
# 5c0a5c902), and its contract asserts that sync.
if(NOT WIN32)
    bpr_add_network_isolated_test(NAME record_rfc0017_anonymous_contracts_recorder
        COMMAND Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/scripts/record_rfc0017_anonymous_contracts_tests.py")
    set_tests_properties(record_rfc0017_anonymous_contracts_recorder PROPERTIES TIMEOUT 120)
endif()
bpr_add_network_isolated_test(NAME settings_inventory_comparison_contract
    COMMAND Python3::Interpreter "${CMAKE_CURRENT_SOURCE_DIR}/scripts/settings_inventory_comparison_tests.py")
set_tests_properties(settings_inventory_comparison_contract PROPERTIES TIMEOUT 30)

# [[BPR-1386]] keeps unclassified GUI/application courses exclusive. BPR-1670
# permits only the audited correctness declarations below to share four slots.
include("${PROJECT_SOURCE_DIR}/cmake/BprTestScheduling.cmake")
bpr_schedule_test_directory("${CMAKE_CURRENT_SOURCE_DIR}")

# Bind the audited feature and diagnostic mode. A custom macro override is an
# unknown configuration even when its preset happens to be named Debug.
string(REGEX REPLACE "(^| )[-/]DNDEBUG( |$)" " " bpr_release_diagnostic_flags "${CMAKE_CXX_FLAGS_RELEASE}")
set(bpr_standard_correctness_inputs TRUE)
if(NOT BPR_BUILD_QT OR NOT BUILD_TESTING OR NOT BPR_BUILD_AGENT_INTEGRATIONS
   OR BPR_BUILD_TOUR_CLI OR BPR_DISTRIBUTION_BUILD
   OR "${CMAKE_CXX_FLAGS} ${CMAKE_CXX_FLAGS_DEBUG} ${bpr_release_diagnostic_flags}" MATCHES "NDEBUG|QT_NO_DEBUG|_ITERATOR_DEBUG_LEVEL")
    set(bpr_standard_correctness_inputs FALSE)
endif()

# [[BPR-1670]]. Native Windows source/ownership audit and same-binary causal
# control are recorded in docs/verification/BPR-1670-windows-suite-runtime.md.
# Unknown, timing, native desktop and shared-global-state courses stay exclusive.
if(WIN32 AND bpr_standard_correctness_inputs)
    # Model properties need QCoreApplication only. The remaining Qt correctness
    # families share a conservative lock for their build/render directory;
    # offscreen clipboard, focus and application state are process-private.
    bpr_allow_isolated_correctness(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/adapters_qt"
        CONFIGURATIONS Debug MODE headless RESOURCE conversation_model
        TESTS
            qt_github_conversation_model_property)
    bpr_allow_isolated_correctness(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/adapters_qt"
        CONFIGURATIONS Debug MODE offscreen RESOURCE qt_render_directory
        TESTS
            qt_pull_request_overview_page
            qt_pull_request_overview_chips_scale_125
            qt_pull_request_overview_chips_scale_200
            qt_pull_request_overview_folder_rows_125
            qt_pull_request_overview_folder_rows_200
            qt_overview_read_marks
            qt_settings_window
            qt_settings_window_scale_125
            qt_settings_window_scale_150
            qt_settings_window_scale_200
            qt_home_list_scale_100
            qt_home_list_scale_125
            qt_home_list_scale_200
            qt_surface_capture_course_scale_100
            qt_surface_capture_course_scale_125
            qt_surface_capture_course_scale_150
            qt_surface_capture_course_scale_200
            qt_discuss_comment_bodies)
    bpr_allow_isolated_correctness(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/end_to_end"
        CONFIGURATIONS Debug MODE offscreen RESOURCE epoch_catalogues
        TESTS
            application_epoch_portable_occurrence_two_catalogues)
    bpr_allow_isolated_correctness(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/end_to_end"
        CONFIGURATIONS Debug MODE headless RESOURCE binary_graph_inspection
        TESTS
            binary_dependency_surface)
    bpr_allow_isolated_correctness(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/end_to_end"
        CONFIGURATIONS Debug MODE offscreen RESOURCE profile_layout
        TESTS
            application_profile_window_layout_public_path)
    bpr_allow_isolated_correctness(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/end_to_end"
        CONFIGURATIONS Debug MODE offscreen RESOURCE review_restoration
        TESTS
            application_document_tabs_restoration_public_path)
    bpr_allow_isolated_correctness(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/end_to_end"
        CONFIGURATIONS Debug MODE offscreen RESOURCE offline_inventory
        TESTS
            application_offline_inventory
            application_recent_account_isolation)
    bpr_allow_isolated_correctness(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}/end_to_end"
        CONFIGURATIONS Debug MODE headless RESOURCE diagnostic_contract
        TESTS
            diagnostic_subsystem_contract)
endif()

# Source and exact argv are checked before widening the default serial policy.
# BPR-1675 audits the registry's portable commands with native Release images
# on macOS/Linux too. Those single-config Release graphs are the only portable
# activation; Debug and unknown generators/configurations retain exclusivity.
# Platform-specific rows still require their explicit registry platform entry.
set(bpr_portable_release_registry FALSE)
if(CMAKE_BUILD_TYPE STREQUAL "Release" AND CMAKE_SYSTEM_NAME MATCHES "^(Darwin|Linux)$")
    set(bpr_portable_release_registry TRUE)
endif()
if((WIN32 OR bpr_portable_release_registry) AND bpr_standard_correctness_inputs)
    bpr_apply_command_correctness_registry("${CMAKE_CURRENT_SOURCE_DIR}/command_correctness_registry.json")
endif()

# Measured on the native Windows Release graph only
# (docs/verification/windows-release-gui-overlap.md); macOS, Linux and every
# Debug graph keep the exclusive default. Configure with
# -DBPR_WINDOWS_RELEASE_GUI_OVERLAP=OFF to get the exclusive schedule back.
option(BPR_WINDOWS_RELEASE_GUI_OVERLAP
    "Let GUI/application rows that are serial only by default overlap in the Windows Release graph" ON)
if(WIN32 AND bpr_standard_correctness_inputs AND BPR_WINDOWS_RELEASE_GUI_OVERLAP)
    bpr_overlap_unclassified_gui_rows(DIRECTORY "${CMAKE_CURRENT_SOURCE_DIR}" CONFIGURATION Release
        KEEP_SERIAL
            # Failed both overlapped passes.
            application_cpp_identifier_appearance
            application_enhance_comment_note_public_path
            application_local_comments_composition_public_path
            application_personal_discovery_public_path
            application_setup_destination_public_path
            # Failed one of the two.
            application_automated_run_budget
            application_dependable_session_public_path
            application_personal_discovery_cli_public_path
            application_review_submission_composition_public_path
            application_review_submission_composition_scale_125
            application_review_submission_composition_scale_200
            # Build 145 failed these during overlap and passed the serial control.
            application_defect_composition_contract
            application_header_source_navigation
            application_profile_window_restart_public_path
            application_queue_composition_contract
            application_review_ledger_composition_contract
            application_start_review_contract
            application_uiforetw_selected_diff_contract
            application_unattachable_comment_public_path
            application_update_from_target_public_path
            # [[BPR-2582]]. Timed out under overlap on JaegAW and passed alone.
            application_review_tour_publication_reconciliation
            application_review_tour_writing
            # Builds a nested Release tree up to eight jobs wide.
            application_composition_contract
            # Courses that enforce first-paint or interaction timing.
            application_home_open_responsive_public_path
            application_source_pr_search_performance)
endif()
