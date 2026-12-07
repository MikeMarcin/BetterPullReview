---
schema: "implement-rfc.card.v1"
id: "BPR-1790"
title: "On the owner's Windows machine, agent workspace recovery is refused as repair-required"
status: "Done"
rfcs: []
depends_on: []
priority: "P2"
platforms: ["windows"]
metadata: {"reservation":"docs/issues/_reservations/BPR-1789--BPR-1790--55a3d3d1a1c6.json","kind":"defect","found_by":"owner chat, 2026-10-27","related_rfcs":["RFC-BPR-0033"],"superseded_by":"BPR-1857","triage_20261207":{"date":"2026-12-07","disposition":"superseded","reason":"Folded into BPR-1857, whose root cause 2 and AC3 own the same refusal."}}
acceptance: []
---

# BPR-1790: Agent workspace recovery refused on Windows (repair-required)

## Observed

The owner, 2026-10-27, launching the installed app on Windows: the console
(BPR-1789) showed `AGENT_WORKSPACE_RECOVERY_REFUSED:path=omitted:repair-required`.

## What it means

At startup `recover_installed_agent_workspaces` reads the profile's
`agent-workspace-ownership-v1` registry and the private workspace folder
beside it (`src/app/src/github_application.cpp`, BPR-0817/BPR-0875). It
returned `workspace_ownership_failure::repair_required`, so every window says
"Disposable agent workspaces are unavailable: their folder needs repair or has
reached its limit" and the agent cannot make workspaces on that machine. The
app offers no repair action.

## To find out

- On that machine, which record or directory the recovery refused, and why
  (identity mismatch, unreadable record, leftover lock, a workspace from the
  BPR-1772 failure); read the app's own diagnostics, not personal data.
- Whether it is a Windows-specific defect or a real leftover that needs a
  repair path the reviewer can use.

Needs access to the owner's Windows machine (SSH, or a wizard).

## Update (BPR-1857, 2026-11-04)

The refusal now names its check, the folder and, on Windows, the account it
found (`AGENT_WORKSPACE_RECOVERY_REFUSED:path=omitted:<failure>:check=<name>`,
and the full sentence on Home). Inherit-only entries on the neighbourhood's
parent no longer refuse it. The check this machine hits is still to be read
from that build; [[BPR-1857]] lists every condition.

## Note (BPR-2118, 2026-11-11)

macOS had a second cause unrelated to Windows ACLs: ownership records stored
the mount-time `st_dev`, which a restart can renumber, so every retained record
was refused as `record-unreadable`. [[BPR-2118]] fixed that; a Windows refusal
now names `record-malformed`, `record-moved` or `record-cleanup-failed` with a
record count when a record is the cause.

## Hygiene audit 2026-11-15

Verdict: **STILL-VALID**. Not confirmed on the owner's Windows machine. It overlaps BPR-1857's root cause 2, and that card's AC3 owns the corporate-machine check. Lane `codex/bpr-native-handoff-20261028` holds three unmerged notes for this card (d47c32c1f, 813d65aea, e36e2d050).
This is a read-only tracker audit: it changes no status, folder or metadata.

## Closed: folded into BPR-1857 (2026-12-07)

This card's refusal is [[BPR-1857]]'s root cause 2, and BPR-1857's AC3 owns
the owner-machine check that would name the failing condition. Since
2026-11-04 the refusal names its check, folder and (on Windows) account, and
[[BPR-2118]] split the record failures. Nothing here is fixed by this
closure; the open work continues on BPR-1857, which links back here. The
three unmerged notes on lane `codex/bpr-native-handoff-20261028`
(d47c32c1f, 813d65aea, e36e2d050) stay where they are.
