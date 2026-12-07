---
schema: "implement-rfc.card.v1"
id: "BPR-2533"
title: "Verify the enhance-note and continued-chat race fixes in the next Ubuntu qualification"
status: "Backlog"
rfcs: []
depends_on: []
priority: "P3"
platforms: ["linux"]
metadata: {"kind":"verification","reservation":"docs/issues/_reservations/BPR-2525--BPR-2534--48d5c1b516e8.json","origin":"0.5.5 build 151 (19acbfd0c, release/0.5.5) qualification, accepted by the owner on condition each failure is carded (2026-12-07)"}
---

# BPR-2533: Verify the enhance-note and continued-chat race fixes in the next Ubuntu qualification

## Finding

In the build 151 Ubuntu Release qualification (WSL,
`/mnt/d/BetterPullReview-release-v055/wsl151-qualify-release/`, 2026-12-07)
`application_enhance_comment_note_public_path` and
`application_agent_chat_continued_contract` failed on test races. Both are
fixed on `main` in `3c297603f` ("Wait for Enhance and a settled comparison
before the courses act on them"), which is not in 19acbfd0c.

Carded although the fix has landed, because the owner accepted the release on
condition every failure is carded and the fix is not yet seen on Ubuntu.

## Acceptance

- The next Ubuntu Release qualification at or after `3c297603f` passes both
  courses; record the build and log path here and move the card to Done.
