cmake_minimum_required(VERSION 4.4.2)

include("${CMAKE_CURRENT_LIST_DIR}/cmake/BprVisualStudio.cmake")

if(CMAKE_PROJECT_TOP_LEVEL_INCLUDES)
    message(
        FATAL_ERROR
        "BetterPullReview does not permit CMAKE_PROJECT_TOP_LEVEL_INCLUDES; "
        "top-level dependency providers can replace audited dependencies"
    )
endif()

if(DEFINED BPR_BUILD_TESTS)
    message(
        FATAL_ERROR
        "BPR_BUILD_TESTS was removed. Use the standard BUILD_TESTING option "
        "(-DBUILD_TESTING=ON or -DBUILD_TESTING=OFF)."
    )
endif()

project(
    BetterPullReview
    VERSION 0.6.1
    DESCRIPTION "Native GitHub pull-request review workbench"
    HOMEPAGE_URL "https://github.com/MikeMarcin/BetterPullReview"
    LANGUAGES C CXX
)

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(CMAKE_PROJECT_TOP_LEVEL_INCLUDES)
    message(
        FATAL_ERROR
        "BetterPullReview does not permit CMAKE_PROJECT_TOP_LEVEL_INCLUDES; "
        "top-level dependency providers can replace audited dependencies"
    )
endif()

if(NOT PROJECT_IS_TOP_LEVEL)
    message(
        FATAL_ERROR
        "BetterPullReview must be configured as the top-level project so "
        "dependency providers cannot intercept audited package discovery"
    )
endif()

option(BPR_BUILD_QT "Build the Qt presentation adapter" ON)
option(BPR_CORE_SHA256_PORTABLE "Use portable HACL SHA-256 instead of AWS-LC or platform crypto" OFF)
option(BPR_BUILD_TOUR_CLI "Build the non-GUI bpr tour terminal frontend" OFF)
# [[BPR-1179]]. Two removable component families (RFC-BPR-0060). Agent
# integrations are the agent launch adapter, the application's agent hosts, the
# MCP context helper and the desktop surfaces that drive them; without them the
# desktop composes no agent and ships no agent helper. Local automation is the
# bpr command line and the desktop's owner command channel it reaches; without
# it the desktop opens no command channel and the graph builds no bpr. Each is
# independent of the other, and neither touches stored reviews or cycles.
option(BPR_BUILD_AGENT_INTEGRATIONS "Build the agent launch adapter, agent hosts and MCP context helper" ON)
option(BPR_BUILD_LOCAL_AUTOMATION "Build the bpr command line and the desktop's owner command channel" ON)
if(BPR_BUILD_TOUR_CLI AND NOT BPR_BUILD_LOCAL_AUTOMATION)
    message(FATAL_ERROR "BPR_BUILD_TOUR_CLI builds bpr, which is local automation: it needs BPR_BUILD_LOCAL_AUTOMATION=ON")
endif()
option(
    BPR_BUILD_DESIGNATED_LIVE_MACOS_CAPSULE
    "Build the narrow tests-disabled macOS attended-review execution capsule"
    OFF
)
if(BPR_BUILD_DESIGNATED_LIVE_MACOS_CAPSULE AND NOT APPLE)
    message(
        FATAL_ERROR
        "BPR_BUILD_DESIGNATED_LIVE_MACOS_CAPSULE is supported only on macOS"
    )
endif()
if(BPR_BUILD_DESIGNATED_LIVE_MACOS_CAPSULE AND BUILD_TESTING)
    message(
        FATAL_ERROR
        "The designated live macOS capsule requires BUILD_TESTING=OFF"
    )
endif()
option(
    BPR_DEPENDENCY_OFFLINE
    "Require all CPM-managed source dependencies to exist in CPM_SOURCE_CACHE"
    OFF
)

include("${CMAKE_ROOT}/Modules/CTest.cmake")
# [[BPR-0970]]. An opt-in graph for the parser and mapping fuzz targets in
# tests/fuzz. Every first-party unit is instrumented, not only the harnesses:
# libFuzzer steers by the coverage of the production parser it calls, and
# AddressSanitizer can only see that parser's accesses if it was compiled for
# them. The flags are set here, before any first-party target exists.
option(BPR_BUILD_FUZZERS "Build the libFuzzer parser and mapping targets (Clang on macOS or Linux)" OFF)
if(BPR_BUILD_FUZZERS)
    if(NOT BUILD_TESTING)
        message(FATAL_ERROR "BPR_BUILD_FUZZERS requires BUILD_TESTING=ON")
    endif()
    if(WIN32 OR NOT CMAKE_CXX_COMPILER_ID MATCHES "^(Apple)?Clang$")
        message(
            FATAL_ERROR
            "BPR_BUILD_FUZZERS needs Clang or Apple clang on macOS or Linux "
            "(see docs/development/build-and-test-reference.md)"
        )
    endif()
    # -O1 keeps a campaign fast enough to matter; line tables keep its stacks
    # readable. Both follow the libFuzzer documentation's recommendation.
    set(BPR_FUZZ_INSTRUMENTATION
        -fsanitize=fuzzer-no-link,address,undefined
        -fno-omit-frame-pointer
        -fno-sanitize-recover=all
        -O1
        -gline-tables-only
    )
    list(JOIN BPR_FUZZ_INSTRUMENTATION " " bpr_fuzz_flags)
    string(APPEND CMAKE_C_FLAGS " ${bpr_fuzz_flags}")
    string(APPEND CMAKE_CXX_FLAGS " ${bpr_fuzz_flags}")
    string(APPEND CMAKE_EXE_LINKER_FLAGS " -fsanitize=address,undefined")
    string(APPEND CMAKE_SHARED_LINKER_FLAGS " -fsanitize=address,undefined")
endif()
# [[BPR-2631]]. Keep this out of release configuration inputs, even if a
# developer explicitly requests it in a build that cannot use it.
include(CMakeDependentOption)
cmake_dependent_option(
    BPR_SHARE_TEST_COMPOSITION "Share the composition across macOS Debug tests" ON
    "BUILD_TESTING;BPR_BUILD_QT;CMAKE_SYSTEM_NAME STREQUAL Darwin;CMAKE_BUILD_TYPE STREQUAL Debug;NOT CMAKE_CONFIGURATION_TYPES;NOT BPR_BUILD_FUZZERS"
    OFF
)
# [[BPR-2575]]. Record the same opt-in state on cold and warm configure.
option(BPR_BUILD_LIVE_FEEDBACK_COURSE "Build the manual BPR-Test feedback course on macOS" OFF)
# [[BPR-1442]]. RFC-BPR-0081's C++ identifier parser evaluation harness, in
# tests/syntax_evaluation. It acquires the candidate parser and builds only
# evaluation executables; with it off, as by default, no target acquires or
# links the candidate, and it can never reach a tests-disabled package.
option(BPR_BUILD_SYNTAX_EVALUATION "Build the RFC-BPR-0081 parser evaluation harness (never shipped)" OFF)
if(BPR_BUILD_SYNTAX_EVALUATION AND (NOT BPR_BUILD_QT OR NOT BUILD_TESTING))
    message(FATAL_ERROR "BPR_BUILD_SYNTAX_EVALUATION requires BPR_BUILD_QT=ON and BUILD_TESTING=ON")
endif()
option(BPR_DISTRIBUTION_BUILD "Restrict the product to its deployed runtime" OFF)
if(BPR_DISTRIBUTION_BUILD AND (BUILD_TESTING OR NOT BPR_BUILD_QT))
    message(FATAL_ERROR "Distribution builds require the tests-disabled application graph")
endif()
option(
    BPR_ENABLE_CODING_TARGETS
    "Enable BetterPullReview coding-standard utility targets"
    "${BUILD_TESTING}"
)
# The publisher the Windows installer and version resources name.
set(BPR_VENDOR_NAME "GameCoreTech")
# [[BPR-1832]]. Before any target, dependencies included, so that every unit
# the graph compiles goes through the shared ccache when it is enabled.
include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/BprCompilerCache.cmake")
bpr_configure_compiler_cache()
include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/BprDebugInfo.cmake")
bpr_configure_debug_info()
include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/Hardening.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/Warnings.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/BprWindowsImage.cmake")
# Before the dependencies: whether the syntax definitions are embedded in
# KSyntaxHighlighting depends on where this graph keeps its Qt resources.
include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/BprQtResources.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/BprDependencies.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/BprSQLiteProvider.cmake")

include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/BprMimallocProvider.cmake")
bpr_configure_mimalloc()

bpr_configure_dependencies()
include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/BprReleaseCohort.cmake")
include("${CMAKE_CURRENT_SOURCE_DIR}/_coding-standard/cmake/CodingStandard.cmake")
bpr_acquire_sqlite(BPR_SQLITE_SOURCE_DIR)

function(bpr_add_executable target)
    if(NOT target MATCHES "^(app|bench|demo|fuzz|test|tool)_")
        message(
            FATAL_ERROR
            "First-party executable target '${target}' requires a coding-standard category prefix"
        )
    endif()

    add_executable("${target}" ${ARGN})
    if(TARGET bpr_release_cohort_check)
        add_dependencies("${target}" bpr_release_cohort_check)
    endif()
    bpr_attach_product_allocator("${target}")
    string(REGEX REPLACE "^[^_]+_" "" output_name "${target}")
    set_target_properties("${target}" PROPERTIES OUTPUT_NAME "${output_name}")
    if(MSVC)
        # The Git cache's ref layout crosses MAX_PATH by design; Git writes
        # through the extended-length form on its own, and every first-party
        # process that walks those paths with std::filesystem needs the
        # manifest opt-in for the Win32 APIs to do the same (BPR-0437).
        target_sources(
            "${target}"
            PRIVATE
                "${PROJECT_SOURCE_DIR}/cmake/bpr_long_paths.manifest"
        )
    endif()

    # Every first-party executable passes through here, which is the only
    # place that can enumerate them without a directory walk guessing at the
    # naming convention. Non-production targets are collected so
    # `live_mutation_isolation` can prove none of them links a live GitHub
    # mutation. A future bench_, demo_, fuzz_, or tool_ target is covered the
    # day it is added, because it has to be added here.
    if(NOT target MATCHES "^app_")
        set_property(
            GLOBAL
            APPEND
            PROPERTY BPR_AUTOMATED_EXECUTABLES "${target}"
        )
        # The Debug CRT reports abort() and failed assertions with a modal box
        # that waits for a person. Every automated executable gets the unit
        # that routes those to stderr instead, so a failure is an exit code
        # CTest can act on rather than a dialog an unattended run stalls on
        # (BPR-0434). Shipped tools are also non-application executables, but
        # must not inherit test-only CRT/crash policy in a distribution graph.
        if(MSVC AND BUILD_TESTING)
            target_sources(
                "${target}"
                PRIVATE
                    "${PROJECT_SOURCE_DIR}/tests/msvc_quiet_crt_reports.cpp"
            )
        endif()
    endif()
endfunction()

if(BUILD_TESTING)
    include("${CMAKE_CURRENT_SOURCE_DIR}/cmake/BprTestIsolation.cmake")
endif()

add_subdirectory(third_party/sqlite)

add_subdirectory(src/core)
add_subdirectory(src/application)
add_subdirectory(src/platform)
add_subdirectory(src/adapters)
add_subdirectory(src/app)
if(BPR_DISTRIBUTION_BUILD)
    include("${CMAKE_CURRENT_SOURCE_DIR}/packaging/Install.cmake")
endif()

if(BUILD_TESTING)
    add_subdirectory(tests)
endif()

# [[BPR-2575]]. Only the tests-disabled composition can post inline
# replies on a real pull request. Never register this as a CTest row.
if(BPR_BUILD_LIVE_FEEDBACK_COURSE)
    if(NOT APPLE OR BUILD_TESTING OR BPR_DISTRIBUTION_BUILD OR NOT BPR_BUILD_QT OR NOT BPR_BUILD_AGENT_INTEGRATIONS)
        message(FATAL_ERROR "Use app-release for the manual feedback course")
    endif()
    bpr_add_executable(test_bpr_fixture_agent EXCLUDE_FROM_ALL tests/support/fixture_agent_main.cpp)
    target_compile_features(test_bpr_fixture_agent PRIVATE cxx_std_23)
    bpr_add_executable(test_live_feedback EXCLUDE_FROM_ALL tests/end_to_end/live_second_account_course.cpp)
    target_compile_definitions(test_live_feedback PRIVATE BPR_LIVE_FEEDBACK_COURSE=1)
    target_include_directories(test_live_feedback PRIVATE tests)
    target_link_libraries(test_live_feedback PRIVATE BetterPullReview::Composition)
    bpr_enable_hardening(test_live_feedback)
    bpr_enable_warnings(test_live_feedback)
    add_dependencies(test_live_feedback test_bpr_fixture_agent)
    foreach(helper IN ITEMS agent_supervisor gh_avatar_helper mcp_context_helper)
        set(tool "tool_better_pull_review_${helper}")
        add_dependencies(test_live_feedback "${tool}")
        set_property(TARGET test_live_feedback APPEND PROPERTY LINK_DEPENDS "$<TARGET_FILE:${tool}>")
        add_custom_command(TARGET test_live_feedback POST_BUILD
            COMMAND "${CMAKE_COMMAND}" -E copy_if_different "$<TARGET_FILE:${tool}>" "$<TARGET_FILE_DIR:test_live_feedback>"
            VERBATIM)
    endforeach()
endif()
