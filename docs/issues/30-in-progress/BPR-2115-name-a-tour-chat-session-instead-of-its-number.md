---
schema: "implement-rfc.card.v1"
id: "BPR-2115"
title: "Ask the owner whether an unnamed chat session should take the agent's own title"
status: "In Progress"
rfcs: ["RFC-BPR-0100"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2115--BPR-2115--595cd4a2b09f.json","origin":"owner feedback note on RFC-BPR-0100-chat-lower-edge, session c46887c9, 2026-11-11","related_cards":["BPR-1995"],"milestone_plan":{"id":"bpr-2115-agent-session-titles","path":"docs/rfcs/plans/bpr-2115-agent-session-titles/milestone-plan.json"}}
depends_on: []
---

# Name a tour chat session instead of showing its number

## Origin

The owner, after accepting the chat's lower edge in session `c46887c9`
(2026-11-11), as a suggestion rather than a rejection
([RFC-BPR-0100 ledger](../../verification/RFC-BPR-0100.md)): "Instead of
session number can we get the name/title of the session from the agent?
Maybe that title wouldn't be good I dunno. Being able to name it like vscode
let's you would be cool."

## Today (2026-12-07)

"Session %1" is gone. `f2f8ba711` (RFC-BPR-0130) gave the Agent tab and the
tour side chat one History menu whose session rows can be renamed. A row's
title is the name the reviewer gave, otherwise the session's first question,
otherwise "New session" (`core::agent_session_title`). The rename half of
this card's scope, and its reach to Agent tab sessions, shipped there.

## Scope

Show a session's name instead of its number, in the Session menu's label
and in History:

- a name the reviewer gives (rename, as VS Code allows), stored with the
  session and kept across restarts;
- otherwise, where the agent reports a session title or summary, that
  title; otherwise the number as today.

Open question for the owner before it is built: whether the agent's own
title is wanted at all ("Maybe that title wouldn't be good"), and whether a
name also applies to Agent tab sessions. Load `frontend-design:frontend-design`
before the Qt work.

## Intended verification

Core or host tests for the label's choice (given name, agent title, number);
storage round trip of a given name; a Qt test that renames from the menu;
an owner look on a frozen build.

Not started: Backlog. No requirement of RFC-BPR-0100 changes until an RFC
amendment is written for it.

## Hygiene audit 2026-11-15

Verdict: **STILL-VALID**. tour_side_chat.cpp:700 still shows 'Session %1'. The card holds its own open owner question (the agent's title or not).
This is a read-only tracker audit: it changes no status, folder or metadata.

## Parked on human-review (2026-12-07)

Only the owner's open question is left, the one this card held since
2026-11-11 ("Maybe that title wouldn't be good"). One question:

> For a chat session you haven't renamed, should History show the agent's
> own title for the session (where the agent reports one) instead of its
> first question? Accept to build it, Reject to keep the first question.

On Accept, this card returns to Backlog for the agent-title work and an
RFC-BPR-0100 amendment; on Reject it closes.

## Owner decision (2026-12-12)

The owner accepted `chat-history-title` in attended review
`87e0648c1b41789c1978a68a231a702e`, handed back at event 16. History uses a
session title where the agent reports one. A name the reviewer gives always
wins. Sessions without either use the first question, or “New session” when
empty. The decision applies to the shared History menu, including the Agent
tab and the tour and review-item side chats. The build still needs its owner
look.

## Acceptance criteria

- **AC1:** Shared History picks the reviewer's name, then the agent's reported
  title, then the first question or “New session”. Renaming and clearing the
  name use the same stored session, including after a restart.
- **AC2:** The runtime reads available title metadata for the exact native
  session and stores it with that session. Metadata cannot change selection,
  transcript, resume or deletion behavior. Engines without usable title
  metadata continue to use the fallback.
- **AC3:** The owner accepts the titles and renaming in shared History on a
  frozen tests-on build using the Fixture agent.
