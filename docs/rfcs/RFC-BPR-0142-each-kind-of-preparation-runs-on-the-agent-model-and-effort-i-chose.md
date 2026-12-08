---
id: "RFC-BPR-0142"
title: "Each kind of preparation runs on the agent, model and effort I chose for it"
status: "Deferred"
metadata: {"origin":"imported 2026-12-07 from the babysit-pr-v1 pack, where it was RFC-DRAFT-0005","inspected_revision":"9054d41629d9adf489dcc04a8e2904d8cebe9ce7","deferred":"owner, 2026-12-07 (D08): no cards and in no milestone","baseline":"1469e64e152b56018158513599ce24921b7406b2"}
depends_on: ["RFC-BPR-0107", "RFC-BPR-0134", "RFC-BPR-0141"]
---

# Each kind of preparation runs on the agent, model and effort I chose for it

## Deferred by the owner, 2026-12-07

Asked whether to build this at all, the owner answered: "defer, I think we
could manage this in the skill prompt hooks we'll add to BPR, if not then we
can revist." ([note 5](assets/babysit-pr-v1/SOURCE_NOTES.md)). This RFC is kept as written for
that revisit. It has no cards and is in no milestone, and nothing else in
the pack depends on it.

## Problem and grounded current behavior

The owner sees "maybe room for agentic dispatch at different
roles/model/effort levels", and adds "i'm less sure about that part"
([note 1](assets/babysit-pr-v1/SOURCE_NOTES.md)). This RFC is the smallest form of that idea
that fits what exists, kept apart so it can be built last, deferred or
rejected without touching the rest of the pack.

The case for it is cost. [The preparation RFC](RFC-BPR-0141-babysitting-has-an-agent-prepare-the-answer.md)
starts runs with nobody present, and they are not alike: saying whether a
timed-out job is the change's fault is a small question asked often, and
evaluating twelve review conversations against the code is a large one
asked rarely. Run on one agent at one setting, either the small ones cost
too much or the large ones are done badly.

What exists:

- A saved agent holds a model and an effort (`agent_entry::Model`,
  `agent_entry::Effort`,
  [agent_entry.hpp](../../src/core/include/bpr/core/agent_entry.hpp));
  empty means the agent's own default. A launch carries both
  (`launch_intent`, [RFC-BPR-0134](RFC-BPR-0134-an-agents-command-line-is-an-editable-launch-profile.md)),
  and the Agent tab can override them for one conversation.
- A prompt cannot name an agent, a model or an effort: `local_prompt` has a
  purpose and a kind and nothing of the sort
  ([agent_configuration.hpp](../../src/core/include/bpr/core/agent_configuration.hpp)).
  Every question runs on whichever agent is current.
- What the owner calls a role already has a home: each question has its own
  built-in prompt with a stable purpose
  ([RFC-BPR-0107](RFC-BPR-0107-agent-and-prompt-sharing.md)). What is
  missing is only the choice of how much agent each one gets.

## Proposed behavior and boundaries

### Three tiers

Settings › Agents gains **Babysitting**, with three **tiers**: Quick,
Standard and Thorough. A tier is a saved agent, and optionally a model and
an effort from the ones that agent offers. A tier left unset is the default
agent with its own model and effort, so with nothing set every preparation
run behaves exactly as the preparation RFC describes.

### A tier per kind

Each kind of preparation run has a tier. The defaults:

| Kind | Tier |
|---|---|
| Why the check failed | Quick |
| Was this addressed | Quick |
| What changed | Standard |
| Evaluate feedback | Standard |

I can change any of them. Thorough is used only where I choose it or a run
is stepped up to it.

### One step up, on stated facts

Core may run one job one tier higher than its kind's, never more than one
step and never more than once for a subject, in exactly two cases:

- **It is large.** What changed over more than 20 interesting files, or
  Evaluate feedback over more than 10 items, starts one tier up.
- **It could not tell.** An answer that leads with "cannot tell" is asked
  once more, one tier up. That second run counts against the budget like
  any other, and is the one exception to once per subject.

The decision uses the kind, the counts and the answer's leading word, and
nothing else in an answer. A job already at Thorough is not stepped up.

### What it changes and what it does not

- A tier changes which agent, model and effort a preparation run is
  launched with. The brief, the prompt, the grants and the budget are the
  preparation RFC's, unchanged. A run's record and the activity log name
  the tier and why it was used.
- Tiers apply to preparation runs only. A question I press runs as it does
  today.
- [Check tools](RFC-BPR-0143-a-check-question-can-use-the-tools-i-named.md)
  belong to an agent, so Why the check failed uses those of its tier's
  agent.
- A tier whose agent is not set up, or whose model or effort the agent no
  longer offers, falls back to the default agent and says so in the log.
- The tiers and the per-kind choices travel with the agent configuration
  file RFC-BPR-0107 exports.

### Boundaries

- No agent decides which agent runs. Dispatch is the table and the two
  rules above.
- A cheap first pass that decides whether a costlier run is worth starting,
  and runs split among several agents, are not in this RFC.

Everything here is proposed (P17 in the
[decision record](assets/babysit-pr-v1/DECISIONS.md#decisions)) and deferred (D08).

## Acceptance criteria

- **AC01:** With no tier set, every preparation run launches with the default agent, model and effort, exactly as before this RFC.
- **AC02:** With Quick set to one agent and effort and Standard to another, Why the check failed launches with Quick's and What changed with Standard's, and changing a kind's tier changes only that kind's next run.
- **AC03:** What changed over 21 interesting files and Evaluate feedback over 11 items start one tier above their kind's; at 20 files and 10 items they do not.
- **AC04:** An answer leading with "cannot tell" is asked once more one tier up and never a third time; that run counts against the budget; a job at Thorough is not stepped up; and no other text of an answer changes the tier.
- **AC05:** A run's record and the activity log name the tier used and the reason for a step up; a question I press is launched as before, whatever the tiers are.
- **AC06:** A tier whose agent, model or effort is unavailable falls back to the default agent with a log entry, and the tiers survive an export and import of the agent configuration.
- **AC07:** On a frozen build with the fixture agent, the owner accepts the Babysitting page of Settings › Agents and a log showing a run stepped up.

## Proposed delivery

None while deferred.
