# [[RFC-BPR-0137]] [[BPR-2544]]. Shared per-user CPM_SOURCE_CACHE resolution
# contract in cmake/AitoCpm.cmake: explicit CLI cache variable > ENV >
# platform per-user bpr-cpm-cache root > ${CMAKE_BINARY_DIR}/_cpm-cache
# fallback, plus optional check of a configured build graph's cache path.
#
#   cmake -DBPR_SOURCE_DIR=<checkout>
#         [-DBPR_CONFIGURED_CPM_CACHE=<path>]
#         -P tests/cmake/cpm_cache_tests.cmake

cmake_minimum_required(VERSION 4.4.2)

if(NOT BPR_SOURCE_DIR)
    message(FATAL_ERROR "BPR_SOURCE_DIR is required")
endif()

include("${BPR_SOURCE_DIR}/cmake/AitoCpm.cmake")

set_property(GLOBAL PROPERTY bpr_cpm_cache_failures 0)
function(fail text)
    message(SEND_ERROR "${text}")
    get_property(count GLOBAL PROPERTY bpr_cpm_cache_failures)
    math(EXPR count "${count} + 1")
    set_property(GLOBAL PROPERTY bpr_cpm_cache_failures "${count}")
endfunction()

function(expect_equal label expected actual)
    if(NOT actual STREQUAL expected)
        fail("${label}\n  expected: ${expected}\n  actual:   ${actual}")
    endif()
endfunction()

# Platform per-user defaults.
bpr_cpm_cache_default_directory(
    actual
    SYSTEM_NAME Darwin
    HOME "/Users/tester"
    BINARY_DIR "/tmp/build"
)
expect_equal("macOS default" "/Users/tester/Library/Caches/bpr-cpm-cache" "${actual}")

bpr_cpm_cache_default_directory(
    actual
    SYSTEM_NAME Darwin
    HOME "/Users/tester/"
    BINARY_DIR "/tmp/build"
)
expect_equal("macOS trailing slash" "/Users/tester/Library/Caches/bpr-cpm-cache" "${actual}")

bpr_cpm_cache_default_directory(
    actual
    SYSTEM_NAME Windows
    LOCALAPPDATA "C:\\Users\\tester\\AppData\\Local"
    BINARY_DIR "C:/tmp/build"
)
expect_equal("Windows default" "C:/Users/tester/AppData/Local/bpr-cpm-cache" "${actual}")

bpr_cpm_cache_default_directory(
    actual
    SYSTEM_NAME Linux
    XDG_CACHE_HOME "/var/cache/tester"
    HOME "/home/tester"
    BINARY_DIR "/tmp/build"
)
expect_equal("Linux XDG_CACHE_HOME" "/var/cache/tester/bpr-cpm-cache" "${actual}")

bpr_cpm_cache_default_directory(
    actual
    SYSTEM_NAME Linux
    XDG_CACHE_HOME ""
    HOME "/home/tester"
    BINARY_DIR "/tmp/build"
)
expect_equal("Linux HOME fallback" "/home/tester/.cache/bpr-cpm-cache" "${actual}")

# Last-resort fallback when user cache environment variables are unset/empty.
bpr_cpm_cache_default_directory(
    actual
    SYSTEM_NAME Darwin
    HOME ""
    BINARY_DIR "/tmp/build"
)
expect_equal("macOS unset HOME fallback" "/tmp/build/_cpm-cache" "${actual}")

bpr_cpm_cache_default_directory(
    actual
    SYSTEM_NAME Windows
    LOCALAPPDATA ""
    BINARY_DIR "C:/tmp/build"
)
expect_equal("Windows unset LOCALAPPDATA fallback" "C:/tmp/build/_cpm-cache" "${actual}")

bpr_cpm_cache_default_directory(
    actual
    SYSTEM_NAME Linux
    XDG_CACHE_HOME ""
    HOME ""
    BINARY_DIR "/tmp/build"
)
expect_equal("Linux unset XDG and HOME fallback" "/tmp/build/_cpm-cache" "${actual}")

# Precedence: explicit cache variable > ENV > per-user default > binary dir fallback.
bpr_resolve_cpm_source_cache(
    actual
    EXPLICIT_CACHE "/explicit/cache"
    ENV_CACHE "/env/cache"
    SYSTEM_NAME Darwin
    HOME "/Users/tester"
    BINARY_DIR "/tmp/build"
)
expect_equal("explicit beats env and default" "/explicit/cache" "${actual}")

bpr_resolve_cpm_source_cache(
    actual
    EXPLICIT_CACHE ""
    ENV_CACHE "/env/cache"
    SYSTEM_NAME Darwin
    HOME "/Users/tester"
    BINARY_DIR "/tmp/build"
)
expect_equal("env beats default" "/env/cache" "${actual}")

bpr_resolve_cpm_source_cache(
    actual
    EXPLICIT_CACHE ""
    ENV_CACHE ""
    SYSTEM_NAME Darwin
    HOME "/Users/tester"
    BINARY_DIR "/tmp/build"
)
expect_equal("default when explicit and env empty" "/Users/tester/Library/Caches/bpr-cpm-cache" "${actual}")

bpr_resolve_cpm_source_cache(
    actual
    EXPLICIT_CACHE ""
    ENV_CACHE ""
    SYSTEM_NAME Linux
    XDG_CACHE_HOME ""
    HOME ""
    BINARY_DIR "/tmp/build"
)
expect_equal("fallback when explicit, env and user env empty" "/tmp/build/_cpm-cache" "${actual}")

# Real host default directory is outside the checkout and named bpr-cpm-cache
# (whenever the host provides a user cache environment variable).
bpr_cpm_cache_default_directory(host_default BINARY_DIR "/tmp/bpr-fallback-build")
if(NOT host_default STREQUAL "/tmp/bpr-fallback-build/_cpm-cache")
    cmake_path(IS_PREFIX BPR_SOURCE_DIR "${host_default}" NORMALIZE inside)
    if(inside OR NOT host_default MATCHES "/bpr-cpm-cache$")
        fail("host default CPM cache ${host_default} must be bpr-cpm-cache outside ${BPR_SOURCE_DIR}")
    endif()
endif()

if(DEFINED BPR_CONFIGURED_CPM_CACHE)
    if(BPR_CONFIGURED_CPM_CACHE STREQUAL "" OR NOT IS_DIRECTORY "${BPR_CONFIGURED_CPM_CACHE}")
        fail("configured CPM_SOURCE_CACHE must name an existing directory, not '${BPR_CONFIGURED_CPM_CACHE}'")
    endif()
    message(STATUS "configured CPM_SOURCE_CACHE: ${BPR_CONFIGURED_CPM_CACHE}")
endif()

get_property(count GLOBAL PROPERTY bpr_cpm_cache_failures)
if(count GREATER 0)
    message(FATAL_ERROR "${count} cpm-cache contract check(s) failed")
endif()
message(STATUS "CPM_CACHE_CONTRACT_OK")
