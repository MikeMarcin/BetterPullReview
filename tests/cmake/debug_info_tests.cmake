# The compact debug information policy in cmake/BprDebugInfo.cmake: every
# graph it applies to and every one it must leave alone and, when run from a
# configured graph, the flags its compile commands really carry.
#
#   cmake -DBPR_SOURCE_DIR=<checkout>
#         [-DBPR_CONFIGURED_BINARY_DIR=<build> -DBPR_CONFIGURED_COMPACT=<bool>
#          -DBPR_CONFIGURED_QT=<bool>]
#         -P tests/cmake/debug_info_tests.cmake

cmake_minimum_required(VERSION 4.4.2)

if(NOT BPR_SOURCE_DIR)
    message(FATAL_ERROR "BPR_SOURCE_DIR is required")
endif()
include("${BPR_SOURCE_DIR}/cmake/BprDebugInfo.cmake")

# expect(<ON|OFF> [KEY=VALUE]...): each case starts as the macOS `dev` graph.
function(expect expected)
    set(SYSTEM Darwin)
    set(BUILD_TYPE Debug)
    set(MULTI_CONFIG OFF)
    set(DISTRIBUTION OFF)
    set(FUZZERS OFF)
    set(C_COMPILER_ID AppleClang)
    set(CXX_COMPILER_ID AppleClang)
    foreach(override IN LISTS ARGN)
        if(NOT override MATCHES "^([A-Z_]+)=(.*)$")
            message(FATAL_ERROR "not KEY=VALUE: ${override}")
        endif()
        set("${CMAKE_MATCH_1}" "${CMAKE_MATCH_2}")
    endforeach()
    bpr_compact_debug_info_eligible(
        actual
        SYSTEM "${SYSTEM}"
        BUILD_TYPE "${BUILD_TYPE}"
        MULTI_CONFIG "${MULTI_CONFIG}"
        DISTRIBUTION "${DISTRIBUTION}"
        FUZZERS "${FUZZERS}"
        C_COMPILER_ID "${C_COMPILER_ID}"
        CXX_COMPILER_ID "${CXX_COMPILER_ID}"
    )
    if(NOT actual STREQUAL expected)
        message(SEND_ERROR "eligible ${ARGN}: expected ${expected}, got ${actual}")
    endif()
endfunction()

expect(ON)
expect(ON C_COMPILER_ID=Clang CXX_COMPILER_ID=Clang)
expect(OFF SYSTEM=Linux C_COMPILER_ID=Clang CXX_COMPILER_ID=Clang)
expect(OFF SYSTEM=Windows C_COMPILER_ID=MSVC CXX_COMPILER_ID=MSVC)
expect(OFF BUILD_TYPE=Release)
expect(OFF BUILD_TYPE=RelWithDebInfo)
expect(OFF BUILD_TYPE=)
expect(OFF MULTI_CONFIG=ON)
expect(OFF DISTRIBUTION=ON)
expect(OFF FUZZERS=ON)
expect(OFF CXX_COMPILER_ID=GNU)
expect(OFF C_COMPILER_ID=GNU)

if(NOT DEFINED BPR_CONFIGURED_BINARY_DIR)
    return()
endif()
set(database "${BPR_CONFIGURED_BINARY_DIR}/compile_commands.json")
if(NOT EXISTS "${database}")
    if(BPR_CONFIGURED_COMPACT)
        message(FATAL_ERROR "No compile database at ${database}")
    endif()
    # A Visual Studio graph writes none, and never uses the compact form.
    return()
endif()

file(STRINGS "${database}" commands REGEX "^ *\"command\": ")
set(compact "${commands}")
list(FILTER compact INCLUDE REGEX " -fno-standalone-debug( |\")")
set(full "${commands}")
list(FILTER full INCLUDE REGEX " -fstandalone-debug( |\")")
list(LENGTH commands command_count)
list(LENGTH compact compact_count)
list(LENGTH full full_count)
if(command_count EQUAL 0)
    message(FATAL_ERROR "${database} holds no commands")
endif()

set(expected_compact 0)
set(expected_full 0)
if(BPR_CONFIGURED_COMPACT)
    set(expected_compact "${command_count}")
    if(BPR_CONFIGURED_QT)
        set(expected_full 1)
    endif()
endif()
if(NOT compact_count EQUAL expected_compact OR NOT full_count EQUAL expected_full)
    message(
        SEND_ERROR
        "Of ${command_count} commands, ${compact_count} are compact (expected ${expected_compact}) "
        "and ${full_count} hold full descriptions (expected ${expected_full})"
    )
endif()
# The last of the two flags wins, so the Qt descriptions must come second.
if(full AND NOT full MATCHES " -fno-standalone-debug .* -fstandalone-debug .*debug_types\\.cpp")
    message(SEND_ERROR "The full descriptions are not debug_types.cpp's: ${full}")
endif()

# A graph that cannot use the switch must not record it as a release input.
set(observed "${BPR_CONFIGURED_BINARY_DIR}/_bpr/release-observed.json")
if(EXISTS "${observed}")
    file(READ "${observed}" observed_text)
    file(STRINGS "${BPR_CONFIGURED_BINARY_DIR}/CMakeCache.txt" build_type REGEX "^CMAKE_BUILD_TYPE:")
    if(observed_text MATCHES "BPR_FULL_DEBUG_INFO" AND NOT build_type MATCHES "=Debug$")
        message(SEND_ERROR "${observed} records BPR_FULL_DEBUG_INFO")
    endif()
endif()
