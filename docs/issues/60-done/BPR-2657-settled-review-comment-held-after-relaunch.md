---
schema: "implement-rfc.card.v1"
id: "BPR-2657"
title: "A review comment settled while a relaunched review opens its file stays held, being submitted, for the session, so Comment is unavailable on its line and application_unattachable_comment_public_path fails on a loaded Ubuntu machine"
status: "Done"
rfcs: []
depends_on: []
priority: "P1"
platforms: ["mac", "windows", "linux"]
metadata: {"kind":"defect","reservation":"docs/issues/_reservations/BPR-2657--BPR-2657--4bc8aab58698.json","found_by":"0.6.0 release build 171 (03d6a25d5), ubuntu26-x64 qualification-release (GNU 15.2.0, WSL2)","related_cards":["BPR-1345","BPR-2323","BPR-2457"],"related_rfcs":[]}
acceptance: [{"criterion":"AC1","outcome":"pass","revision":"this commit","evidence":{"kind":"command","detail":"Ubuntu (WSL2 on the signing PC, GNU 15.2.0, qualification-release -O3, offscreen Qt), 40 copies of unattachable_comment_public_path at once on 20 logical processors: build 171's binary failed 16 of 80 runs with build 171's message; instrumented builds of main failed 32 of 80 and 16, 11, 10 and 4 of 40, and their trace showed the relaunch's settle committed and its answer dropped for a changed generation. With this change 120 of 120 pass. The application_unattachable_comment_public_path, application_start_review_contract and application_review_submission_composition_public_path rows pass."}},{"criterion":"AC2","outcome":"pass","revision":"this commit","evidence":{"kind":"command","detail":"macOS dev preset: application_unattachable_comment_public_path (three runs), application_start_review_contract, application_review_submission_composition_public_path, test_waits_contract and architecture_boundaries pass; coding-format-check passes."}}]
---

# BPR-2657: A settled review comment stays held after a relaunch

## What is wrong

Release build 171's Ubuntu qualification failed
`application_unattachable_comment_public_path`:

```text
unattachable-comment:fail Comment is offered on line 86: Comment (Alt+C): No editable draft is available. ...
```

The course passes on an idle machine. Forty copies run at once on the
build PC fail about one run in four. Each failure is the third comment on
head line 86, the first after the relaunch that follows the submitted
review. Line 86's draft is still the file comment the review carried. It
is in the `publishing` state, held by the review's submission and
read-only, and it is still held 45 s later.

The course shuts down as soon as the fixture server has the submit. The
submission's answer arrives while the window is closing, so the held
drafts are not settled then (BPR-1345). The relaunch is meant to settle
them: the held key is looked up, the review is found published, and
`private_review_workflow::settle_review_comments` posts the settle. The
settle commits to the private store, but its answer is delivered only if
the workflow's binding has not changed. On a loaded machine the relaunched
window opens `review.cpp` while the settle runs. That new binding bumps
`Generation`, and `post` drops the answer. The window's draft owner keeps
the draft held. The key is in `LookedUp`, so it is not asked again. For
the rest of the session the line reopens that draft read-only, and
Comment says no editable draft is available.

`restore` handles the same case by reading again under the new binding.
`settle_review_comments` posted without a completion, so its retired
answer was lost.

The failure message was also misleading. `write` built it before the
wait began, so it named the tooltip shown before the line's draft
arrived, not the state when the wait gave up.

## Fix

- `settle_review_comments` answers through a completion. If a binding
  changed while the settle ran, and the workflow and its store are still
  the same, the drafts are read again with `restore` under the current
  binding and handed to the window as before. Otherwise the settle's own
  commit is handed over, as `post` did.
- The course reads Comment's reason when its wait ends, and names the
  state of the line's draft.

## Not changed

A line selected before the answer lands still shows the held draft once
the settle is adopted: `adopt_private_drafts` presents a shown draft
again only when it was removed. No course reaches this ordering, so it
is left for a card of its own.
