# Compact debug information for macOS Debug development graphs
# (docs/development/build-and-test.md, "Compact debug information").
#
# Apple's Clang defaults to -fstandalone-debug, which describes every type a
# unit uses inside that unit's object. The same window and Qt types were then
# repeated in hundreds of objects, their archives and their compiler-cache
# entries. -fno-standalone-debug is Clang's default elsewhere. Qt ships no
# type descriptions, so src/adapters/qt adds one small object that keeps the
# common Qt types readable (bpr_attach_debug_types).

# Decide from explicit inputs only, so tests/cmake/debug_info_tests.cmake can
# drive every branch in script mode. Sets <output> to ON where the compact
# form applies and BPR_FULL_DEBUG_INFO is therefore offered.
function(bpr_compact_debug_info_eligible output)
    cmake_parse_arguments(
        PARSE_ARGV
        1
        arg
        ""
        "SYSTEM;BUILD_TYPE;MULTI_CONFIG;DISTRIBUTION;FUZZERS;C_COMPILER_ID;CXX_COMPILER_ID"
        ""
    )
    set("${output}" OFF PARENT_SCOPE)
    if(
        arg_SYSTEM STREQUAL "Darwin"
        AND arg_BUILD_TYPE STREQUAL "Debug"
        AND NOT arg_MULTI_CONFIG
        AND NOT arg_DISTRIBUTION
        AND NOT arg_FUZZERS
        AND arg_C_COMPILER_ID MATCHES "^(AppleClang|Clang)$"
        AND arg_CXX_COMPILER_ID MATCHES "^(AppleClang|Clang)$"
    )
        set("${output}" ON PARENT_SCOPE)
    endif()
endfunction()

# Call before any target exists, dependencies included. Sets
# BPR_COMPACT_DEBUG_INFO for the caller. A nested dependency build, such as
# KSyntaxHighlighting's, keeps its own flags.
macro(bpr_configure_debug_info)
    set(bpr_multi_config OFF)
    if(CMAKE_CONFIGURATION_TYPES)
        set(bpr_multi_config ON)
    endif()
    bpr_compact_debug_info_eligible(
        bpr_compact_debug_info_eligible
        SYSTEM "${CMAKE_SYSTEM_NAME}"
        BUILD_TYPE "${CMAKE_BUILD_TYPE}"
        MULTI_CONFIG "${bpr_multi_config}"
        DISTRIBUTION "${BPR_DISTRIBUTION_BUILD}"
        FUZZERS "${BPR_BUILD_FUZZERS}"
        C_COMPILER_ID "${CMAKE_C_COMPILER_ID}"
        CXX_COMPILER_ID "${CMAKE_CXX_COMPILER_ID}"
    )
    # A dependent option, as BPR_SHARE_TEST_COMPOSITION is: a release graph
    # records every BPR_ option it holds (cmake/BprReleaseCohort.cmake), and
    # must not hold this one even when a developer passes it.
    include(CMakeDependentOption)
    cmake_dependent_option(
        BPR_FULL_DEBUG_INFO
        "Describe every type in every object of a macOS Debug graph"
        OFF
        "bpr_compact_debug_info_eligible"
        OFF
    )
    set(BPR_COMPACT_DEBUG_INFO OFF)
    if(bpr_compact_debug_info_eligible AND NOT BPR_FULL_DEBUG_INFO)
        set(BPR_COMPACT_DEBUG_INFO ON)
        add_compile_options("$<$<COMPILE_LANGUAGE:C,CXX,OBJCXX>:-fno-standalone-debug>")
    endif()
endmacro()

# Give every image that links <target> the full descriptions <source> holds.
# The linker never extracts such an object from a static archive, because
# nothing refers to it, and LLDB's variable view does not look for a type in
# another image. So the object travels as an interface source: each executable
# and shared library that links <target> carries it directly.
function(bpr_attach_debug_types target source)
    if(NOT BPR_COMPACT_DEBUG_INFO)
        return()
    endif()
    add_library("${target}_debug_types" OBJECT "${source}")
    target_link_libraries("${target}_debug_types" PRIVATE Qt6::Core Qt6::Gui Qt6::Widgets)
    target_compile_features("${target}_debug_types" PRIVATE cxx_std_23)
    bpr_enable_hardening("${target}_debug_types")
    bpr_enable_warnings("${target}_debug_types")
    # After the directory's -fno-standalone-debug, so this one wins.
    target_compile_options("${target}_debug_types" PRIVATE -fstandalone-debug)
    target_sources("${target}" INTERFACE "$<TARGET_OBJECTS:${target}_debug_types>")
endfunction()
