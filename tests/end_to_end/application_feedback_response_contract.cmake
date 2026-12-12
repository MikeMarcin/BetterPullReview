cmake_minimum_required(VERSION 4.4.2)

# RFC-BPR-0124 as amended by A8 ([[BPR-2112]]). Push and post replies' GitHub
# steps through the composed application over the github.com fixture: the
# window's own bound feedback_response_github dispatch, which its press calls,
# answered by window_feedback_response.cpp through the pull request's own
# paths. Two replies are drafted as Feedback drafts them (on PRRT_fixture_1
# and PRRT_fixture_3, unsent). Then, in turn:
#
# - Observe answers done at once for the head GitHub shows; for a head GitHub
#   does not show it reads the pull request again and fails, posting nothing.
# - A reply whose draft holds other words than the press authorized is
#   refused; GitHub is not asked.
# - A reply GitHub refuses fails with GitHub's words; nothing is written and
#   the draft is an unsent reply again.
# - A reply GitHub writes but whose answer is lost reads unknown.
# - The read before resuming finds that reply in its conversation and marks
#   its draft published, so it is never sent again; nothing is sent.
# - A fixed item's reply is posted once, bound to its thread, ending
#   "Fixed in <commit>.", and its draft is published.
# - Resolve resolves the conversation; asked again after a read, it answers
#   done with no second resolution.
# - Re-request review asks GitHub once for octo-reviewer; a login with no
#   review fails without asking.
# - The last read finds both replies, the resolution and the request, and
#   GitHub received exactly two replies.
#
# FEEDBACK_RESPONSE_EVIDENCE's digits, in order: Observed, Drafted, Changed,
# Refused, Lost, ReadFirst, Posted, Resolved, Requested, ReadAll.

foreach(required IN ITEMS BPR_APPLICATION BPR_RUN_BUDGET_MS)
    if(NOT DEFINED ${required} OR "${${required}}" STREQUAL "")
        message(FATAL_ERROR "${required} is required")
    endif()
endforeach()

math(EXPR bpr_timeout "${BPR_RUN_BUDGET_MS} / 1000 + 30")

execute_process(
    COMMAND
        "${CMAKE_COMMAND}"
        -E
        env
        "QT_QPA_PLATFORM=offscreen"
        "${BPR_APPLICATION}"
        --github-fixture
        github-com
        --feedback-response-course
        --automated-run-budget-ms
        "${BPR_RUN_BUDGET_MS}"
    RESULT_VARIABLE probe_result
    OUTPUT_VARIABLE probe_output
    ERROR_VARIABLE probe_error
    TIMEOUT ${bpr_timeout}
)
if(NOT probe_result EQUAL 0)
    message(FATAL_ERROR
        "feedback response process failed (${probe_result})\n"
        "stdout:\n${probe_output}\n"
        "stderr:\n${probe_error}"
    )
endif()
foreach(marker IN ITEMS
    PUBLIC_PATH_OK
    GITHUB_FIXTURE_OK:github.com
    FEEDBACK_RESPONSE_OK
    "FEEDBACK_RESPONSE_EVIDENCE:1111111111\n"
)
    string(FIND "${probe_output}" "${marker}" found)
    if(found EQUAL -1)
        message(FATAL_ERROR
            "feedback response process omitted ${marker}\n"
            "stdout:\n${probe_output}"
        )
    endif()
endforeach()
string(REGEX MATCH "FEEDBACK_RESPONSE_DIAGNOSTIC:[^\n]*" diagnostic "${probe_output}")
message(STATUS "${diagnostic}")
message(STATUS "FEEDBACK_RESPONSE_CONTRACT_OK")
