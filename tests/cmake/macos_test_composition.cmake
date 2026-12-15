# [[BPR-2631]]. Check the linked images. A dylib on the link line alone
# cannot prove that the driver stopped embedding the composition.
cmake_minimum_required(VERSION 4.4.2)

get_filename_component(name "${LIBRARY}" NAME)
foreach(image IN ITEMS DRIVER APPLICATION)
    execute_process(COMMAND /usr/bin/otool -L "${${image}}"
        OUTPUT_VARIABLE dependencies COMMAND_ERROR_IS_FATAL ANY)
    string(FIND "${dependencies}" "/${name} " position)
    if(image STREQUAL "DRIVER" AND position EQUAL -1)
        message(FATAL_ERROR "${DRIVER} does not load ${name}")
    elseif(image STREQUAL "APPLICATION" AND NOT position EQUAL -1)
        message(FATAL_ERROR "${APPLICATION} depends on the test library ${name}")
    endif()
endforeach()

file(SIZE "${DRIVER}" driver_bytes)
file(SIZE "${LIBRARY}" library_bytes)
# The former static driver was just smaller than the library (263 vs
# 264 MB). Allow ample growth from 3 MB without accepting a second copy.
math(EXPR limit "${library_bytes} / 2")
if(driver_bytes GREATER_EQUAL limit)
    message(FATAL_ERROR "Expected a small test driver, got ${driver_bytes} bytes for a ${library_bytes} byte composition")
endif()

file(STRINGS "${MANIFEST}" scanned)
if(NOT LIBRARY IN_LIST scanned)
    message(FATAL_ERROR "live_mutation_isolation does not scan ${LIBRARY}")
endif()
