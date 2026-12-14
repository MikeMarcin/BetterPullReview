---
schema: "implement-rfc.card.v1"
id: "BPR-1224"
title: "Qualify remaining native review-tour stations"
status: "Parked"
rfcs: []
depends_on: ["BPR-1013"]
metadata: {"standalone_follow_up":true,"owner_amendment":"r2-20260927-close-implemented-scope","originating_pack":"bpr-review-tour-v1","originating_rfcs":["RFC-BPR-0039","RFC-BPR-0040","RFC-BPR-0041","RFC-BPR-0042","RFC-BPR-0043"],"original_criteria":["AC39-06"],"source_card":"BPR-1013","excluded_from_terminal_scope":true,"milestone_plan":{"id":"bpr-1224-native-tour-stations","path":"docs/rfcs/plans/bpr-1224-native-tour-stations/milestone-plan.json"}}
platforms: ["mac","win","linux"]
parked_on: "human-review"
---

# BPR-1224: Qualify remaining native review-tour stations

## Owner amendment and retained obligation

Standalone follow-up under the owner's 2026-09-27 instruction: “Just close and land it on main anyways, can file the GHE stuff as blocked follow-ups.” The [r2 mandate](../../verification/RFC-BPR-0039-0043.owner-closeout-r2.md) accepts only the verified implementation. This card remains Blocked; no external qualification is passed by that scope change.

## Required course and blocker

Execute the existing keyboard, native input/IME/clipboard/undo, accessibility/conflict, ordinary/large layout and responsiveness course on every remaining eligible native station, including Windows/Linux and any unobserved supported Mac target. Bind OS, architecture, Qt, display scale, source, executable and each human verdict. Preserve the seven accepted Mac Cocoa/arm64 candidates from session 7834eb10dc5260f8cc14257a669c1109 cursor99; those accepts do not generalize to another station. Keep CLI Windows/Linux unavailable under their existing eligibility. Required station access and observations remain absent.

Use the [existing qualification course](../../verification/RFC-BPR-0039-0043.manual-course.md) and preserve the [candidate/evidence ledger](../../verification/RFC-BPR-0039-0043.md). No live mutation, inference, platform activation or unrelated predecessor work is authorized by this card alone.

## Original criteria retained verbatim

- **AC39-06:** Current workbench composition is keyboard-accessible and usable at supported sizes/scales; navigation and readiness change no remote review state.

These original criteria require the direct evidence described above for this card's host/platform/provider slice. Shared criterion IDs on the GitHub.com and GHES cards partition host scope; neither card closes the other.

## Completion evidence

Record exact candidate, environment/host/provider identities, command or observed action, result and relevant human verdict. Unsupported/not-run rows retain their limitations; do not generalize fixture or historical evidence. This card starts with no passing qualification record.

## Hygiene audit 2026-11-15

Verdict: **STILL-VALID**. Needs the Windows and Linux native stations; nothing run.
This is a read-only tracker audit: it changes no status, folder or metadata.

## Native station handoff on 2026-12-13

I checked all three [frozen station builds](../../verification/RFC-BPR-0039-0043.md#bpr-1224-frozen-stations-on-2026-12-13)
on Windows 11, Ubuntu 26.04 under WSL2 and macOS 15.8.1 Intel. All five
offscreen qualification runs passed, including the 256-stop route. All
nine attended fixture launches reached readiness offscreen.

AC39-06 remains open for keyboard, input, spoken names, conflict handling,
two layout sizes and responsiveness at the console on each system.
The [device guide](../../verification/RFC-BPR-0039-0043.manual-course.md#native-attended-criteria)
opened with 21 unanswered prompts in session
`ff8459c8-9392-452e-a972-30210d6766f5`. No verdict carries across stations.
The earlier seven Cocoa arm64 decisions are unchanged.
