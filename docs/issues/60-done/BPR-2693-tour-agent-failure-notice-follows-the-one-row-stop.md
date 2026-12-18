---
schema: "implement-rfc.card.v1"
id: "BPR-2693"
title: "The tour agent's failure notice follows the one-row stop"
status: "Done"
rfcs: []
depends_on: ["BPR-2687","BPR-2690"]
priority: "P1"
platforms: ["mac","linux","win"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2693--BPR-2693--65a94953e720.json"}
acceptance: [{"criterion": "AC1", "outcome": "pass", "revision": "206c5207f", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^qt_review_tour_agent_failure$'", "detail": "Fails on main at 37c2dd7fe ('it sits under the helper's row'); passes at 206c5207f. The notice is directly above the helper's row (0 to 16 px), the helper on Accept's row, the notice under the explanation, spanning over the helper, whole (Show the run inside it), and the row closes up after Dismiss."}}, {"criterion": "AC2", "outcome": "pass", "revision": "206c5207f", "evidence": {"kind": "command", "command": "ctest --preset dev -R '^qt_review_tour_agent_|^qt_tour_stop_|^qt_review_tour_stop_view$|^qt_tour_side_chat|^test_waits_contract$|^qt_tour_agent_session_view$|^qt_tour_chat_in_tab$'", "detail": "All 14 pass after a full dev build through the jobserver; coding-format-check passes with clang-format 22.1.8."}}]
---

# BPR-2693: The tour agent's failure notice follows the one-row stop

Found by BPR-2690. `qt_review_tour_agent_failure` fails on main ("it sits under the helper's row"). BPR-2687 moved Enhance onto the stop's bottom row, so Enhance now sits below the agent error notice, while the test still expects the notice under it.

Decide where the failure notice belongs on the one-row stop, so it is read next to what failed. Fix the product or the test to match, and rerun the tour Qt rows.

## Decision

The notice goes directly above the stop's one control row, the last thing
under the explanation: read just before Enhance, the control that failed,
and over the explanation it would have changed. A beside-the-row placement
would crowd a row that already barely fits a narrow drawer, and below the row
it would read as the card's footnote. The product already added the notice
just before the foot; the test still expected the pre-[[BPR-2687]] order.

## Change

- **Qt** (`review_tour_editor.cpp`). A stop text proposal is inserted above
  the comment's failure notice, not between it and the row. Showing,
  clearing or dismissing the notice places the stop card again
  (`place_stop_card_now`): before, the card kept its height, so the shown
  notice squeezed into the explanation and was cut off.
- **Test** (`review_tour_agent_failure_tests.cpp`). Expects the notice
  directly above the helper's row, the helper on Accept's row, the notice
  under the explanation and spanning over the helper, whole, and the row
  closing up after Dismiss.
- **Document.** `docs/architecture/review-tours.md` names the notice's place.

## Acceptance

- **AC1.** The stop's failure notice sits directly above the one control
  row, under the explanation, whole; `qt_review_tour_agent_failure` passes.
- **AC2.** The tour Qt rows still pass.

## Done

Built at `206c5207f` on `main` `37c2dd7fe`. The `frontend-design` skill
was loaded before the Qt work. Verified on macOS in the dev preset through
the jobserver: `qt_review_tour_agent_help`, `qt_review_tour_agent_setup_call`,
`qt_review_tour_agent_failure`, `qt_review_tour_stop_view`,
`qt_tour_stop_acceptance_card`, `qt_tour_stop_card`,
`qt_tour_stop_card_cleanup`, `qt_tour_side_chat`,
`qt_tour_side_chat_width_scale_{100,125,200}`, `qt_tour_agent_session_view`,
`qt_tour_chat_in_tab`, `test_waits_contract` and `coding-format-check`
pass. An offscreen render of the failure case shows the notice whole between
the explanation and Cancel, Accept, Generate comment, More and the trash.
Not changed here: at 380 px the worded Generate comment chip is clipped at
the row's right end ([[BPR-2690]]'s row), with or without the notice.
