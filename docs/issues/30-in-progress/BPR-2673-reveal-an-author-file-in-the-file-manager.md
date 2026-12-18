---
schema: "implement-rfc.card.v1"
id: "BPR-2673"
title: "Reveal Author's local file or worktree in Finder, Explorer or the file manager"
status: "In Progress"
rfcs: []
depends_on: []
priority: "P2"
platforms: ["mac", "windows", "linux"]
metadata: {"kind":"feature","reservation":"docs/issues/_reservations/BPR-2673--BPR-2673--f7f64b600e98.json","found_by":"owner, 2026-12-18: \"In Author mode, I expect to be able to reveal in Finder to browse to the file when working with a local workspace. Or the equivalent on Windows like Show in Explorer, and whatever they call it on Ubuntu.\"","related_cards":["BPR-2287","BPR-2642","BPR-2062"],"related_rfcs":["RFC-BPR-0113","RFC-BPR-0054"]}
acceptance: []
---

# BPR-2673: Reveal Author's local file or worktree in the file manager

## What the owner asked

2026-12-18:

> In Author mode, I expect to be able to reveal in Finder to browse to the
> file when working with a local workspace. Or the equivalent on Windows like
> Show in Explorer, and whatever they call it on Ubuntu.

## Change

Planned: a reveal action wherever Author shows a file of the bound worktree
(the Files tree's menu, This update's lists, the file's document tab) and
where the worktree folder is shown (the branch menu), named as each platform
names it. The core decides the offer and the path; the application host
checks the path beneath the worktree without following links and asks a
narrow launcher port; composition launches the platform's file manager.

## Acceptance

To be recorded with the change.
