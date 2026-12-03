---
schema: "implement-rfc.card.v1"
id: "BPR-2491"
title: "The scoped writing stub refuses every chat since web search off denies the web tools by name"
status: "Done"
rfcs: []
depends_on: []
priority: "P1"
platforms: ["mac", "win", "linux"]
metadata: {"kind":"defect","found_by":"the RFC-BPR-0134 implementer, 2026-12-03, on main: application_ask_setup_review_public_path and application_ask_queue_public_path fail; their launch arguments match the golden lists from before the change","reservation":"docs/issues/_reservations/BPR-2490--BPR-2491--caebd75a08bd.json","breaking_commit":"7f5965201","related":["BPR-2181","BPR-2245","BPR-2437"],"acceptance":["BPR-2491:chat-answered","BPR-2491:writing-still-refused","BPR-2491:neighbours","BPR-2491:gates"]}
acceptance: [{"criterion":"BPR-2491:chat-answered","outcome":"pass","revision":"df01eb1d5","evidence":{"kind":"command","detail":"failed before on a9e9d67fd (every turn Finished: nonzero_exit, stub exit 3); both pass","command":"ctest --preset dev -R '^(application_ask_queue_public_path|application_ask_setup_review_public_path)$'"}},{"criterion":"BPR-2491:writing-still-refused","outcome":"pass","revision":"df01eb1d5","evidence":{"kind":"command","detail":"writing and read-only tour launches keep their exact-argument paths; the chat path refuses --tools and a * argument, tokens and non-stream-JSON launches; the tour writing and enhance courses pass","command":"ctest --preset dev -R '^(application_review_tour_writing|application_enhance_comment_note_public_path)$'"}},{"criterion":"BPR-2491:neighbours","outcome":"pass","revision":"df01eb1d5","evidence":{"kind":"command","detail":"every other course run with the stub in this set passes: ask_menu, ask_addressed, ask_report, prompt_macros, tour_feedback_queue, returning_review_latest, explain_file, suggest_change","command":"ctest --preset dev -R '^application_(ask_menu|ask_addressed|ask_report|prompt_macros|tour_feedback_queue|returning_review_latest|explain_file|suggest_change)_public_path$'"}},{"criterion":"BPR-2491:gates","outcome":"pass","revision":"df01eb1d5","evidence":{"kind":"command","detail":"clang-format 22.1.8 clean; tidy.py --warnings-as-errors on scoped_writing_agent.cpp passed; documentation gate DOCUMENTATION_OK","command":"python3 _coding-standard/scripts/tidy.py --warnings-as-errors --paths tests/end_to_end/scoped_writing_agent.cpp; python3 scripts/verify_documentation.py --root ."}}]
---

# BPR-2491: The scoped writing stub refuses every chat since web search off denies the web tools

## Observed

On main (`a9e9d67fd`), `application_ask_queue_public_path` and
`application_ask_setup_review_public_path` fail. Every Agent-tab turn ends
`Finished: nonzero_exit` with "Claude Code exited with an error before
answering."

## Cause

Test stub, not product. [[BPR-2437]] (`7f5965201`, merged into main by
`bc9ab314d`) has every Claude chat with web search off carry
`--disallowedTools WebSearch,WebFetch`. The stub `test_scoped_writing_agent`
(`tests/end_to_end/scoped_writing_agent.cpp`) answers an Agent-tab chat
([[BPR-2181]]). It told a writing launch from a chat by the presence of
`--disallowedTools` and refused with exit 3. Now that a chat carries the
option too, it refuses every chat.

What the stub refuses: a writing launch (`--tools ""` with
`--disallowedTools *`) sent down the chat path. That was written as "has
`--disallowedTools`" only because no chat carried it before.

## Change

The chat path refuses a launch that has `--tools` or a `*` argument (the
writing launch's markers). A chat's named web-tool denial is answered.
Launches carrying GitHub tokens or lacking stream-JSON input and output are
still refused. The product is unchanged.

## Acceptance

- BPR-2491:chat-answered. The queue and setup-review Ask courses get answers
  from the stub chat.
- BPR-2491:writing-still-refused. Writing and read-only tour launches keep
  their own exact-argument paths. A writing launch that reaches the chat path
  is still refused.
- BPR-2491:neighbours. Every other course that runs the stub still passes.
- BPR-2491:gates. clang-format 22, tidy on the changed unit, documentation
  gate.
