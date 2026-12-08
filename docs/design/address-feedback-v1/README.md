# Addressing feedback: the workflow and the replies view (BPR-2570)

Design round for [RFC-BPR-0145](../../rfcs/RFC-BPR-0145-addressing-feedback-is-three-decisions.md),
criterion AC14. `frontend-design:frontend-design` was loaded first. The frames
in `html/` are HTML with invented content, built by `build_frames.py` and
rendered headless to `png/` by `render.sh`, light and dark. Nothing ran the
application or an agent.

Owner review: attended-review session `2a5530994c4a21eae030c84c4da9a8d8`
(state `~/.mask/attended-review-state/bpr2570-address-feedback-v1`), handed
back 2026-12-08, on frames at commit 9144e8c3c.

## The stages: all four accepted

| Stage | Frame | Verdict |
|---|---|---|
| The feedback | [light](png/stage-1-feedback-light.png) · [dark](png/stage-1-feedback-dark.png) | Accept |
| The proposal | [light](png/stage-2-proposal-light.png) · [dark](png/stage-2-proposal-dark.png) | Accept |
| Changes and replies (the preview) | [light](png/stage-3-changes-and-replies-light.png) · [dark](png/stage-3-changes-and-replies-dark.png) | Accept |
| Published | [light](png/stage-4-published-light.png) · [dark](png/stage-4-published-dark.png) | Accept |

What was accepted: a strip of the four stages across the top of the Feedback
area with the stage's decision at its right (Address feedback as an agent
control with Without an agent in its menu; Iterate… and Implement; Iterate…
and Push and post replies); Iterate… as a one-line field under the strip,
never a dialog; the agent's reason and plan on each item in the agent accent,
a question only the author can answer inline on its item; the result page
with the changes and their attribution, the replies, what was not done, and a
side column of exactly what the press sends; the published stage as a ledger
of what reached GitHub and what stays open.

## The replies view: B, a sheet in the Feedback area

| Candidate | Frame |
|---|---|
| A: a Draft replies filter in Discuss | [light](png/replies-a-discuss-filter-light.png) · [dark](png/replies-a-discuss-filter-dark.png) |
| **B: a Replies sheet in the Feedback area (chosen)** | [light](png/replies-b-feedback-sheet-light.png) · [dark](png/replies-b-feedback-sheet-dark.png) |

The owner chose B, with this note, verbatim:

> Although I'm not sure what I'm looking at there since that mockup looks
> sort of like feedback is a new top level modality which I don't think it is.

### Correction the build must carry

The frames drew Feedback as a third top-level tab beside Files and Discuss.
That is wrong, and was the frames' invention: the Feedback area is an area of
the local draft beside Changes, Evidence, Description and Tour
([RFC-BPR-0122](../../rfcs/RFC-BPR-0122-address-feedback-opens-my-pull-request-with-each-conversation-as-an-item.md)).
The Qt work keeps the accepted stage strip, pages and sheet inside that
existing area and adds no top-level modality.
