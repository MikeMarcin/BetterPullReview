# Run one boundary gate script and record each message it says, exactly
# (RFC-BPR-0135's equality record; tests/scripts/boundary_equality.py).
#
#   cmake -DBPR_ROOT=<tree> -DBPR_EQUALITY_GATE=<script> -DBPR_EQUALITY_LOG=<file>
#         -P boundary_equality_capture.cmake
#
# The gate runs unmodified through include(). This file defines message()
# first, so it receives every message the gate says: the architecture gate's
# own override (BPR-2207) calls it as _message(SEND_ERROR ...) for each
# violation and _message(FATAL_ERROR ...) for the count; the core gate calls
# it as message(FATAL_ERROR ...) for its first violation. CMake's own output
# rewraps text, so the log keeps each message's bytes: "<mode> <bytes>\n",
# the message, "\n". A FATAL_ERROR stops the run as CMake's would (exit 1).
# A run that reaches the gate's end writes "END 0". A command error, such as
# file(READ) of a missing file, stops CMake before that line and is read
# from standard error.
if(NOT DEFINED BPR_EQUALITY_GATE OR NOT DEFINED BPR_EQUALITY_LOG)
    message(FATAL_ERROR "BPR_EQUALITY_GATE and BPR_EQUALITY_LOG are required")
endif()

file(WRITE "${BPR_EQUALITY_LOG}" "")
set_property(GLOBAL PROPERTY BPR_EQUALITY_SEND_ERROR FALSE)

# It never calls _message: once the gate defines its own message(), the name
# _message is this function.
function(message mode)
    set(said "")
    if(ARGC GREATER 1)
        math(EXPR last "${ARGC} - 1")
        foreach(index RANGE 1 ${last})
            string(APPEND said "${ARGV${index}}")
        endforeach()
    endif()
    string(LENGTH "${said}" said_bytes)
    file(APPEND "${BPR_EQUALITY_LOG}" "${mode} ${said_bytes}\n${said}\n")
    if(mode STREQUAL "FATAL_ERROR")
        cmake_language(EXIT 1)
    elseif(mode STREQUAL "SEND_ERROR")
        set_property(GLOBAL PROPERTY BPR_EQUALITY_SEND_ERROR TRUE)
    endif()
endfunction()

include("${BPR_EQUALITY_GATE}")

file(APPEND "${BPR_EQUALITY_LOG}" "END 0\n\n")
get_property(send_error GLOBAL PROPERTY BPR_EQUALITY_SEND_ERROR)
if(send_error)
    cmake_language(EXIT 1)
endif()
