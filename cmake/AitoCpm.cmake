include_guard(GLOBAL)

set(BPR_CPM_VERSION "0.43.1")
set(
    BPR_CPM_SHA256
    "1c40fc102ce9625d7de7eb14f541cab30cc3138dca627f0b0ec40293ce6c2934"
)

# [[RFC-BPR-0137]] [[BPR-2544]]. Default shared CPM cache directory: the
# platform's per-user cache root (matching bpr_compiler_cache_default_directory
# in cmake/BprCompilerCache.cmake), never inside a checkout, falling back to
# ${CMAKE_BINARY_DIR}/_cpm-cache only when no user cache environment variable
# is set. Accepts explicit keyword overrides so script-mode tests can drive
# every platform branch deterministically.
function(bpr_cpm_cache_default_directory output)
    cmake_parse_arguments(
        PARSE_ARGV
        1
        arg
        ""
        "SYSTEM_NAME;HOME;LOCALAPPDATA;XDG_CACHE_HOME;BINARY_DIR"
        ""
    )
    if(DEFINED arg_SYSTEM_NAME)
        set(system_name "${arg_SYSTEM_NAME}")
    elseif(APPLE)
        set(system_name "Darwin")
    elseif(WIN32)
        set(system_name "Windows")
    else()
        set(system_name "Linux")
    endif()

    if(DEFINED arg_HOME)
        set(user_home "${arg_HOME}")
    else()
        set(user_home "$ENV{HOME}")
    endif()

    if(DEFINED arg_LOCALAPPDATA)
        set(local_app_data "${arg_LOCALAPPDATA}")
    else()
        set(local_app_data "$ENV{LOCALAPPDATA}")
    endif()

    if(DEFINED arg_XDG_CACHE_HOME)
        set(xdg_cache_home "${arg_XDG_CACHE_HOME}")
    else()
        set(xdg_cache_home "$ENV{XDG_CACHE_HOME}")
    endif()

    if(DEFINED arg_BINARY_DIR)
        set(binary_dir "${arg_BINARY_DIR}")
    else()
        set(binary_dir "${CMAKE_BINARY_DIR}")
    endif()

    set(root "")
    if(system_name STREQUAL "Darwin")
        if(NOT user_home STREQUAL "")
            string(REGEX REPLACE "/+$" "" user_home "${user_home}")
            set(root "${user_home}/Library/Caches")
        endif()
    elseif(system_name STREQUAL "Windows")
        if(NOT local_app_data STREQUAL "")
            if(WIN32)
                file(TO_CMAKE_PATH "${local_app_data}" root)
            else()
                string(REPLACE "\\" "/" root "${local_app_data}")
            endif()
            string(REGEX REPLACE "/+$" "" root "${root}")
        endif()
    else()
        if(NOT xdg_cache_home STREQUAL "")
            string(REGEX REPLACE "/+$" "" root "${xdg_cache_home}")
        elseif(NOT user_home STREQUAL "")
            string(REGEX REPLACE "/+$" "" user_home "${user_home}")
            set(root "${user_home}/.cache")
        endif()
    endif()

    if(NOT root STREQUAL "")
        set("${output}" "${root}/bpr-cpm-cache" PARENT_SCOPE)
    else()
        string(REGEX REPLACE "/+$" "" binary_dir "${binary_dir}")
        set("${output}" "${binary_dir}/_cpm-cache" PARENT_SCOPE)
    endif()
endfunction()

# Resolve CPM_SOURCE_CACHE in precedence order:
#   1. Explicit CMake variable (-DCPM_SOURCE_CACHE=...)
#   2. Non-empty environment variable ($ENV{CPM_SOURCE_CACHE})
#   3. Platform per-user bpr-cpm-cache root (or ${CMAKE_BINARY_DIR}/_cpm-cache)
function(bpr_resolve_cpm_source_cache output)
    cmake_parse_arguments(
        PARSE_ARGV
        1
        arg
        ""
        "EXPLICIT_CACHE;ENV_CACHE;SYSTEM_NAME;HOME;LOCALAPPDATA;XDG_CACHE_HOME;BINARY_DIR"
        ""
    )
    if(DEFINED arg_EXPLICIT_CACHE)
        set(explicit_cache "${arg_EXPLICIT_CACHE}")
    elseif(DEFINED CPM_SOURCE_CACHE)
        set(explicit_cache "${CPM_SOURCE_CACHE}")
    else()
        set(explicit_cache "")
    endif()

    if(DEFINED arg_ENV_CACHE)
        set(env_cache "${arg_ENV_CACHE}")
    else()
        set(env_cache "$ENV{CPM_SOURCE_CACHE}")
    endif()

    set(resolved "")
    if(NOT explicit_cache STREQUAL "")
        set(resolved "${explicit_cache}")
    elseif(NOT env_cache STREQUAL "")
        set(resolved "${env_cache}")
    else()
        set(default_args)
        foreach(key IN ITEMS SYSTEM_NAME HOME LOCALAPPDATA XDG_CACHE_HOME BINARY_DIR)
            if(DEFINED arg_${key})
                list(APPEND default_args "${key}" "${arg_${key}}")
            endif()
        endforeach()
        bpr_cpm_cache_default_directory(resolved ${default_args})
    endif()

    if(WIN32)
        file(TO_CMAKE_PATH "${resolved}" resolved)
    elseif(DEFINED arg_SYSTEM_NAME AND arg_SYSTEM_NAME STREQUAL "Windows")
        string(REPLACE "\\" "/" resolved "${resolved}")
    endif()
    set("${output}" "${resolved}" PARENT_SCOPE)
endfunction()

function(bpr_load_cpm)
    set(bpr_cpm_options
        CPM_USE_LOCAL_PACKAGES
        CPM_LOCAL_PACKAGES_ONLY
        CPM_DOWNLOAD_ALL
        CPM_DONT_UPDATE_MODULE_PATH
        CPM_DONT_CREATE_PACKAGE_LOCK
        CPM_INCLUDE_ALL_IN_PACKAGE_LOCK
        CPM_USE_NAMED_CACHE_DIRECTORIES
    )
    foreach(option IN LISTS bpr_cpm_options)
        if(NOT DEFINED ${option})
            set(${option} OFF CACHE BOOL "CPM ${option} default" FORCE)
        endif()
        if(DEFINED ENV{${option}})
            set("bpr_saved_${option}" "$ENV{${option}}")
            set("bpr_saved_${option}_defined" TRUE)
        else()
            set("bpr_saved_${option}_defined" FALSE)
        endif()
        set(ENV{${option}} "${${option}}")
    endforeach()
    if(NOT CPM_SOURCE_CACHE)
        bpr_resolve_cpm_source_cache(bpr_resolved_cpm_cache)
        set(
            CPM_SOURCE_CACHE
            "${bpr_resolved_cpm_cache}"
            CACHE PATH
            "Shared CPM source cache"
            FORCE
        )
    endif()
    get_property(bpr_cpm_cache_reported GLOBAL PROPERTY BPR_CPM_CACHE_REPORTED)
    if(NOT bpr_cpm_cache_reported)
        set_property(GLOBAL PROPERTY BPR_CPM_CACHE_REPORTED TRUE)
        message(STATUS "CPM source cache: ${CPM_SOURCE_CACHE}")
    endif()
    file(MAKE_DIRECTORY "${CPM_SOURCE_CACHE}/cpm")
    set(cpm_script "${CPM_SOURCE_CACHE}/cpm/CPM-${BPR_CPM_VERSION}.cmake")
    set(cpm_lock "${cpm_script}.lock")
    file(
        LOCK "${cpm_lock}"
        GUARD FUNCTION
        TIMEOUT 120
        RESULT_VARIABLE lock_result
    )
    if(lock_result)
        message(
            FATAL_ERROR
            "Unable to lock the shared CPM.cmake cache: ${lock_result}"
        )
    endif()

    if(EXISTS "${cpm_script}")
        file(SHA256 "${cpm_script}" actual_sha256)
        if(NOT actual_sha256 STREQUAL BPR_CPM_SHA256)
            message(FATAL_ERROR "Cached CPM.cmake ${BPR_CPM_VERSION} has the wrong SHA-256")
        endif()
    elseif(BPR_DEPENDENCY_OFFLINE)
        message(
            FATAL_ERROR
            "BPR_DEPENDENCY_OFFLINE=ON requires cached CPM.cmake ${BPR_CPM_VERSION}: "
            "'${cpm_script}'"
        )
    else()
        set(download "${cpm_script}.download")
        file(
            DOWNLOAD
            "https://github.com/cpm-cmake/CPM.cmake/releases/download/v${BPR_CPM_VERSION}/CPM.cmake"
            "${download}"
            EXPECTED_HASH "SHA256=${BPR_CPM_SHA256}"
            STATUS status
            TLS_VERIFY ON
        )
        list(GET status 0 status_code)
        list(GET status 1 status_message)
        if(NOT status_code EQUAL 0)
            file(REMOVE "${download}")
            message(FATAL_ERROR "Unable to download verified CPM.cmake: ${status_message}")
        endif()
        file(RENAME "${download}" "${cpm_script}")
    endif()

    if(BPR_DEPENDENCY_OFFLINE)
        set(FETCHCONTENT_FULLY_DISCONNECTED ON CACHE BOOL "Offline dependency mode" FORCE)
        set(FETCHCONTENT_UPDATES_DISCONNECTED ON CACHE BOOL "Offline dependency mode" FORCE)
    endif()
    set(CMAKE_MODULE_PATH "")
    # CPM declares an older policy floor when it defines its functions.
    # Populate DOWNLOAD_ONLY dependencies directly. An independent helper
    # project would not inherit our Visual Studio vcpkg opt-out (BPR-1903).
    set(CMAKE_POLICY_DEFAULT_CMP0168 NEW)
    include("${cpm_script}")
    foreach(option IN LISTS bpr_cpm_options)
        if(bpr_saved_${option}_defined)
            set(ENV{${option}} "${bpr_saved_${option}}")
        else()
            unset(ENV{${option}})
        endif()
    endforeach()
endfunction()

# The caller has already found and locked the cached source. Keep that
# offline choice explicit in FetchContent as well. With SOURCE_DIR alone,
# CMake 4.4's direct population passes an empty first argument to the
# download parser, which fails the Windows build's strict author checks.
function(bpr_cpm_cached_source package version directory)
    CPMAddPackage(
        NAME "${package}"
        VERSION "${version}"
        SOURCE_DIR "${directory}"
        UPDATE_DISCONNECTED YES
        DOWNLOAD_ONLY YES
        FORCE YES
    )
    set(${package}_SOURCE_DIR "${${package}_SOURCE_DIR}" PARENT_SCOPE)
endfunction()
