include_guard(GLOBAL)
include("${CMAKE_CURRENT_LIST_DIR}/AitoCpm.cmake")

# RFC-BPR-0080 r6 ([[BPR-2708]]). AWS-LC v5.19.0's generated SHA-256 assembly
# for the core on macOS and Linux: an owner-approved core library (2026-12-25).
# The upstream archive is 160 MB, so the nine files used are fetched by
# themselves at the pinned commit, each checked against its own SHA-256 on
# every configure and copied from the verified cache into the build tree.
#
# Only the block functions are built. They are hidden symbols, and renamed with
# a bpr_awslc_ prefix so they cannot clash with an OpenSSL, BoringSSL or AWS-LC
# in the same process. Windows has no target here: its files are NASM.
#
# BprDependencies.cmake enables the ASM language first; CMake refuses that in a
# function.
function(bpr_acquire_awslc_sha256)
    if(TARGET BetterPullReview::AwsLcSha256 OR TARGET better_pull_review_awslc_sha256)
        message(FATAL_ERROR "AWS-LC SHA-256 target must be owned by the pinned provider")
    endif()
    if(NOT CMAKE_ASM_COMPILER)
        message(FATAL_ERROR "AWS-LC SHA-256 needs the ASM language")
    endif()
    bpr_load_cpm()
    set(revision "99ba05918ab9a80159d7404f8aefc2c21fb668ed")
    set(root "${CPM_SOURCE_CACHE}/aws-lc-sha256-${revision}")
    file(MAKE_DIRECTORY "${root}")
    file(LOCK "${root}.lock" GUARD FUNCTION TIMEOUT 120)
    set(files
        "8a363c35c80246c8d0274a99ac50d33fc7ffbdf93ad3743e65fab30a277f77c6|LICENSE"
        "9bb3cdfce042cfcb0aa36bf6acaad081d6ffe3368253c9493308f76a95487ae2|include/openssl/asm_base.h"
        "ee65133ec5dab82157459e02a2c812ab51a5edacaab18d318303163ae66e95fb|include/openssl/arm_arch.h"
        "a7c8d488a5d8ca5cf728f10fabf14ab22d9acc1b240519b1dda897c86e440936|include/openssl/boringssl_prefix_symbols_asm.h"
        "b4eb3eeeeb2da46043da60b81a961d031580ecd093d5980ffc627605eed9ef0e|include/openssl/target.h"
        "ddaca861a9d235ba6ac0c1b7e01c72f1b492f642a0279b53e4586b360274b5a0|generated-src/ios-aarch64/crypto/fipsmodule/sha256-armv8.S"
        "18614c92713bdc2f11b95ad98f7ccc97fa038511a7995db2cfc6d4ddcead98e5|generated-src/mac-x86_64/crypto/fipsmodule/sha256-x86_64.S"
        "911b61f4b1e050322f4ec1bbc704da89bd4fa7fc188def51c4f49b79b52b0834|generated-src/linux-aarch64/crypto/fipsmodule/sha256-armv8.S"
        "5207eb7e02ad11e7457096f0f964e7836e77fd0650b2bbad7f56eaca9b622485|generated-src/linux-x86_64/crypto/fipsmodule/sha256-x86_64.S"
    )
    set(stage "${CMAKE_BINARY_DIR}/_bpr/aws-lc-sha256")
    file(REMOVE_RECURSE "${stage}")
    foreach(entry IN LISTS files)
        string(REPLACE "|" ";" entry "${entry}")
        list(GET entry 0 digest)
        list(GET entry 1 name)
        if(NOT EXISTS "${root}/${name}")
            if(BPR_DEPENDENCY_OFFLINE)
                message(FATAL_ERROR "Offline mode requires the cached AWS-LC file ${name}")
            endif()
            file(DOWNLOAD "https://raw.githubusercontent.com/aws/aws-lc/${revision}/${name}" "${root}/${name}"
                 EXPECTED_HASH "SHA256=${digest}" TLS_VERIFY ON)
        endif()
        file(SHA256 "${root}/${name}" actual)
        if(NOT actual STREQUAL digest)
            message(FATAL_ERROR "AWS-LC file ${name} does not match its pin")
        endif()
        configure_file("${root}/${name}" "${stage}/${name}" COPYONLY)
    endforeach()
    # Each file guards itself by system and CPU, so a universal build compiles
    # both macOS files for both slices.
    if(APPLE)
        set(systems ios-aarch64/crypto/fipsmodule/sha256-armv8.S mac-x86_64/crypto/fipsmodule/sha256-x86_64.S)
        set(underscore "_")
    else()
        set(systems linux-aarch64/crypto/fipsmodule/sha256-armv8.S linux-x86_64/crypto/fipsmodule/sha256-x86_64.S)
        set(underscore "")
    endif()
    list(TRANSFORM systems PREPEND "${stage}/generated-src/")
    add_library(better_pull_review_awslc_sha256 STATIC ${systems})
    add_library(BetterPullReview::AwsLcSha256 ALIAS better_pull_review_awslc_sha256)
    target_include_directories(better_pull_review_awslc_sha256 PRIVATE "${stage}/include")
    foreach(variant IN ITEMS hw nohw avx ssse3)
        target_compile_definitions(
            better_pull_review_awslc_sha256
            PRIVATE "${underscore}sha256_block_data_order_${variant}=${underscore}bpr_awslc_sha256_block_data_order_${variant}"
        )
    endforeach()
    set_target_properties(better_pull_review_awslc_sha256 PROPERTIES POSITION_INDEPENDENT_CODE ON)
endfunction()
