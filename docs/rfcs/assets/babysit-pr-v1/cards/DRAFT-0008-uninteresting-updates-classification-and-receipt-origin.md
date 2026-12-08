---
schema: "implement-rfc.card.v1"
id: "DRAFT-0008"
title: "Uninteresting updates: classification and receipt origin"
status: "Backlog"
rfcs: ["RFC-DRAFT-0003"]
depends_on: ["DRAFT-0001"]
metadata: {"criteria": ["AC02", "AC03", "AC04", "AC05"], "milestone_plan": {"id": "babysit-pr-v1", "path": "docs/rfcs/assets/babysit-pr-v1/milestone-plan.json"}}
---

# Uninteresting updates: classification and receipt origin

## Scope and acceptance

Authoritative requirements: [RFC-DRAFT-0003](../RFC-DRAFT-0003-an-uninteresting-update-is-marked-seen-for-me.md), criteria `AC02`, `AC03`, `AC04`, `AC05`.

Core and the ledger store. The deterministic decision that a file is uninteresting for one of the four reasons, from the two heads, the base and my diff options; the same-shown-change comparison over the review's own diff output; everything interesting when the returning point cannot be read or more than 300 files changed; the receipt's origin (babysitting, and the reason) with its schema migration; the carry of an uninteresting file's receipt onto the new material; and Show as new. `carry_over` for a pull request that is not babysat is unchanged. The comparison uses what the diff engine already produces; if it turns out to need a general patch-identity engine, ask the owner first as `src/core/AGENTS.md` requires.

## Intended verification

Core tests over fixture pairs of heads: a merge of the base that touches a reviewed file, a clean rebase, a one-line difference, whitespace under each whitespace setting, a generated file, an Excluded file, a file that left the pull request, an unreadable returning point and 301 files. Ledger store tests for the origin and its migration, and for Show as new.

## Draft boundary

This is proposed work, not a live claim or acceptance record. No baseline,
implementation revision or passing result has been assigned. Follow the
[implementation entrypoint](../IMPLEMENTATION_PROMPT.md).
