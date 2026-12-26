include_guard(GLOBAL)
include("${CMAKE_CURRENT_LIST_DIR}/AitoCpm.cmake")

# [[BPR-1446]]. RFC-BPR-0080's evaluation-only hash candidates. Nothing here is
# part of the product: only tests/hash_evaluation includes this file, and only
# when BPR_HASH_EVALUATION is ON. Core links none of these targets.
#
# Each archive is pinned by SHA-256 and size, verified before use, and
# extracted again from the verified archive into the build tree, so an edited
# cached source tree is never trusted (the zlib provider's pattern).

function(bpr_hash_evaluation_archive aName aUrl aFile aDigest aBytes aOutput)
    bpr_load_cpm()
    set(archive "${CPM_SOURCE_CACHE}/${aFile}")
    file(LOCK "${archive}.lock" GUARD FUNCTION TIMEOUT 120)
    if(NOT EXISTS "${archive}")
        if(BPR_DEPENDENCY_OFFLINE)
            message(FATAL_ERROR "Offline mode requires the cached ${aName} archive ${aFile}")
        endif()
        file(DOWNLOAD "${aUrl}" "${archive}" EXPECTED_HASH "SHA256=${aDigest}" TLS_VERIFY ON)
    endif()
    file(SHA256 "${archive}" actual)
    file(SIZE "${archive}" bytes)
    if(NOT actual STREQUAL aDigest OR NOT bytes EQUAL aBytes)
        message(FATAL_ERROR "The ${aName} archive does not match its pin")
    endif()
    set(stage "${CMAKE_BINARY_DIR}/_bpr/hash-evaluation/${aName}")
    file(REMOVE_RECURSE "${stage}")
    file(MAKE_DIRECTORY "${stage}")
    file(ARCHIVE_EXTRACT INPUT "${archive}" DESTINATION "${stage}")
    set(${aOutput} "${stage}" PARENT_SCOPE)
endfunction()

function(bpr_hash_evaluation_require_digest aFile aDigest)
    file(SHA256 "${aFile}" actual)
    if(NOT actual STREQUAL aDigest)
        message(FATAL_ERROR "${aFile} does not match its pinned digest")
    endif()
endfunction()

# Sets aVectors to the directory of the NIST CAVP byte-oriented SHA vectors
# and aCollisions to sha1dc's collision test files. Both candidate libraries
# are now the product's own targets: sha1collisiondetection is
# BetterPullReview::Sha1dc ([[BPR-1450]]) and HACL*'s SHA-2 is
# BetterPullReview::HaclSha2 ([[BPR-1451]]). The core links them, so the
# evaluation measures those same targets instead of building second copies,
# which would also define their symbols twice.
function(bpr_acquire_hash_evaluation aVectors aCollisions)
    if(NOT TARGET BetterPullReview::Sha1dc OR NOT BPR_SHA1DC_TEST_DIRECTORY)
        message(FATAL_ERROR "The hash evaluation needs the product's sha1collisiondetection provider")
    endif()
    if(NOT TARGET BetterPullReview::HaclSha2)
        message(FATAL_ERROR "The hash evaluation needs the product's HACL* SHA-2 provider")
    endif()

    # NIST CAVP SHA byte-oriented test vectors (SHAVS), the RFC's known answers.
    bpr_hash_evaluation_archive(
        cavp
        "https://csrc.nist.gov/CSRC/media/Projects/Cryptographic-Algorithm-Validation-Program/documents/shs/shabytetestvectors.zip"
        "nist-cavp-shabytetestvectors.zip"
        "929ef80b7b3418aca026643f6f248815913b60e01741a44bba9e118067f4c9b8"
        4909729
        cavp_stage
    )

    set(${aVectors} "${cavp_stage}/shabytetestvectors" PARENT_SCOPE)
    set(${aCollisions} "${BPR_SHA1DC_TEST_DIRECTORY}" PARENT_SCOPE)
endfunction()

# [[BPR-1449]]. A core-only evaluation still needs the Linux reference arm
# even when no GitHub adapter requested it from the product provider.
function(bpr_find_hash_evaluation_libcrypto aTarget)
    if(NOT TARGET OpenSSL::Crypto)
        find_package(OpenSSL REQUIRED COMPONENTS Crypto)
    endif()
    set(${aTarget} OpenSSL::Crypto PARENT_SCOPE)
endfunction()

# AWS-LC v5.19.0's generated SHA-256 assembly (Apache-2.0 per file), an
# evaluation arm only. Each file is pinned by its own SHA-256, so the build
# never fetches the whole library. The block functions are renamed with a
# bpr_awslc_ prefix so they cannot clash with another libcrypto in the process.
# Windows needs NASM for its files and has no arm here.
function(bpr_acquire_awslc_sha256 aTarget)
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
    set(stage "${CMAKE_BINARY_DIR}/_bpr/hash-evaluation/aws-lc")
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
        bpr_hash_evaluation_require_digest("${root}/${name}" "${digest}")
        configure_file("${root}/${name}" "${stage}/${name}" COPYONLY)
    endforeach()
    # Each file guards itself by system and CPU, so a universal build compiles
    # both macOS files for both slices.
    if(APPLE)
        set(sources generated-src/ios-aarch64/crypto/fipsmodule/sha256-armv8.S generated-src/mac-x86_64/crypto/fipsmodule/sha256-x86_64.S)
        set(underscore "_")
    else()
        set(sources generated-src/linux-aarch64/crypto/fipsmodule/sha256-armv8.S generated-src/linux-x86_64/crypto/fipsmodule/sha256-x86_64.S)
        set(underscore "")
    endif()
    list(TRANSFORM sources PREPEND "${stage}/")
    add_library(${aTarget} STATIC ${sources})
    target_include_directories(${aTarget} PRIVATE "${stage}/include")
    foreach(variant IN ITEMS hw nohw avx ssse3)
        target_compile_definitions(
            ${aTarget}
            PRIVATE "${underscore}sha256_block_data_order_${variant}=${underscore}bpr_awslc_sha256_block_data_order_${variant}"
        )
    endforeach()
    set_target_properties(${aTarget} PROPERTIES POSITION_INDEPENDENT_CODE ON)
endfunction()
