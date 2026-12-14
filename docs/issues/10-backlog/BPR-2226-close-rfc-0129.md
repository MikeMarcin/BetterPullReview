---
schema: "implement-rfc.card.v1"
id: "BPR-2226"
title: "Verify and close RFC-BPR-0129"
status: "Backlog"
rfcs: ["RFC-BPR-0129"]
depends_on: ["BPR-2219", "BPR-2264", "BPR-2270", "BPR-2222", "BPR-2223", "BPR-2224", "BPR-2225", "BPR-2227", "BPR-2229", "BPR-2230", "BPR-2150"]
closeout_for: ["RFC-BPR-0129"]
priority: "P2"
platforms: ["mac","linux","win"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2222--BPR-2226--052c4bca31ba.json","reconciled":"2026-12-07: BPR-2219, BPR-2264 and BPR-2270 added as delivered-ahead evidence sources","milestone_plan":{"id":"prompt-results-and-features-v1","path":"docs/rfcs/plans/prompt-results-and-features-v1/milestone-plan.json"}}
---

# BPR-2226: Verify and close RFC-BPR-0129

RFC base: `51e39545084ece348e80c4af10b7cc086fcb40ad`.

Evidence for each of AC01 to AC21 against the
[RFC](../../rfcs/RFC-BPR-0129-prompts-declare-a-result-and-features.md), the owner's accepted looks (AC09), the documentation gate, and
the RFC's status in its front matter and in the index.

Delivered ahead of the milestones, and evidence to reuse where its inputs
are unchanged: [[BPR-2219]] (the Findings report contract), [[BPR-2264]]
(the Feature registry, `bpr:`, sent once, the substituted-value rule; part
of AC06 and AC15) and [[BPR-2270]] (the second editable Feature). Read AC12's
"version 2" as the Profile Settings version [[BPR-2224]] introduces, and its
refusal of older files as the owner's answer to Q7 decides.

## Evidence assembled on 2026-12-13

The implementation cards are complete. This table indexes their checks
and the revisions that produced them. It records no closeout decision.
[[BPR-2150]] still needs the spoken VoiceOver observations for RFC-BPR-0125
AC18. That dependency is separate from the names checked through Qt here.

The 18 focused dev checks passed together at `29f552517` on macOS. The run
covered `core_prompt_results`, `core_agent_queue`, `core_prompt_editor`,
`core_skill_references`, `sqlite_agent_setup_storage`,
`application_agent_launch_policy`, `application_writing_delivery`,
`qt_skill_completion_keys`, `qt_enhance_control`,
`application_enhance_comment_note_public_path`,
`application_feature_block_surfaces_public_path`,
`application_returning_review_addressed_public_path`,
`application_review_round_trip_composition_contract`, `qt_prompts_page`,
`qt_agent_configuration_dialogs`, `architecture_boundaries`,
`core_boundary_contract` and `test_waits_contract`.
The in-progress opt-in reminder driver was outside these prompt behaviors.

### Windows prompt checks on 2026-12-13

The Windows Release suite on JaegAW at `8e2279243` failed
`sqlite_prompt_pack_storage` on the first saved profile. The file
handle reported an extended DOS path and the reader compared it with
the unprefixed name. Matching the checked path fixed the stored reads.
With a writer still open, SQLite had created a write-ahead log with
inherited access. The reader now holds the private parent open and
accepts the exact inherited owner grants only for the log.

The original Windows course passed with the corrected reader. The
extended course passed on the same machine with both new objects
linked against that Release build. It checked the committed edit,
unchanged protection and file bytes, then added an extra reader and
checked refusal without a repair or a stale result. This covers the
storage path of [[BPR-2230]] AC21.

## Closeout checklist

| Criterion | Result | Revision |
|---|---|---|
| **AC01:** No product text, accessible name or setting calls a Result or Feature a skill; the editor, picker and Settings say Result and Feature, and `/skill-name` references are still called skills. | Catalog names, editor and picker ([[BPR-2222]], [[BPR-2223]]) | `d10c3ce88`, `ee49e5fc3` |
| **AC02:** Every prompt has exactly one Result: saving without one is refused, a placement its Result cannot open in is not offered, changing the Result to one its placements do not allow names those placements and does not save, and a shipped flow prompt's Result is read-only. | Placement and required Result checks ([[BPR-2222]], [[BPR-2223]]) | `d10c3ce88`, `3920cecb4` |
| **AC03:** With the Fixture agent, for every Result in the catalog, a prompt with that Result whose text is replaced by one sentence with no format guidance still yields output the app parses into that Result's surface (for Findings report: a verdict, Keep summary, and a keep action on each finding with a place; for Thread claims: a chip on each thread). | Fixture agent through flow and Agent tab surfaces ([[BPR-2224]], [[BPR-2227]]) | `cd135b2de`, `2092ff1f4` |
| **AC04:** For each family, each agent kind, and each grant on and off, every byte of a captured request falls in exactly one of the nine classes; classes 1 to 7 appear verbatim in that prompt's editor (6 and 7 under their agent kind or condition), class 8 is listed by field name, and class 9 matches the documented frame. | Disclosure and byte classification across both agent families ([[BPR-2223]], [[BPR-2224]]) | `ee49e5fc3`, `cd135b2de` |
| **AC05:** Typing `/` in the prompt editor and in a typed chat question lists Features beside the personal and repository skills, each marked by source; `/bpr:` lists Features only; a Feature the Result cannot carry (every Feature in a tour chat) is listed disabled with its reason; choosing a row inserts its reference, and a typed question sent with one carries that Feature's contract. | Both completion menus and launch contract ([[BPR-2222]], [[BPR-2223]]) | `d10c3ce88`, `ee49e5fc3` |
| **AC06:** A prompt naming `/bpr:suggested-change` and a repository `/repo:<name>` skill, run against a Claude agent and a Codex agent, carries the same class 1 to 5 bytes in both requests; only the route and class 6 differ, and both are shown; a fifth `/skill` is noted as today and a Feature does not count toward the four. | Captured Feature and skill requests for Claude Code and Codex ([[BPR-2222]]) | `d10c3ce88` |
| **AC07:** A Suggested comment block's Draft comment creates a draft whose body is that block's text at that block's place, while the answer's own keep action still drafts the whole answer; a Suggested change block becomes a draft comment's suggestion at its lines; a Proposed fix block shows a copyable diff with Apply disabled and naming its reason; an omitted or malformed declared block leaves the rest of the Result presented with a note that the agent gave none. | Suggested comment draft placement and independent keep action ([[BPR-2227]]) | `2092ff1f4` |
| **AC08:** Stored and repository-layer macros, and queued prompts, of `prompt_ask::question` and `prompt_ask::review` load with the Result the migration gives (a tour place gives Tour reply) and their text unchanged; a coerced placement is kept and named; each shipped prompt has the Result and Features of its row in the per-ID table. | Legacy macros, queued prompts, stored rows and shipped references ([[BPR-2222]], [[BPR-2227]]) | `d10c3ce88`, `2092ff1f4` |
| **AC09:** The editor's Result field, read-only sections, `/bpr:` completion, Compare, the dropped-edits notice, a flow control with several prompts and each Feature surface are reachable and operable by keyboard and named to assistive technology, and the owner has accepted them in looks at frozen Fixture-agent builds. | Owner accepted the editor, warning, recovery notice, flow comparison and Feature surfaces. Keyboard and accessible names checked ([[BPR-2223]], [[BPR-2224]], [[BPR-2225]], [[BPR-2227]]) | `2092ff1f4`, `b82c847dc`, `36ff8b194`, `c699398bd` |
| **AC10:** Every row of the per-ID table marked fixed is a shipped prompt in Settings › Prompts; editing its text changes what the next press of that flow sends; the writing-hooks panel, its Built-in prompts list and the review skill's panel are gone. | Shipped prompt inventory and send after editing ([[BPR-2224]]) | `cd135b2de` |
| **AC11:** A profile holding writing-hook overrides and an edited review skill, started once, ends with each dropped text in a file and none of the edits left, and shows the notice naming each prompt and file once and not on the next start; if the first start is stopped before the files and names are saved, the edits are still there at the next start; a profile with no edits sees no notice. | Startup recovery and notice ([[BPR-2224]]) | `b82c847dc` |
| **AC12:** Every new export uses the next `bpr.profile-settings` version and round-trips flow prompt text unchanged. Read versions 3–5. On confirmed import preserve retired writing hooks and review skill edits separately in Downloads, identify them in the notice and import supported items. Refuse unsupported versions by name. | Version 6 export and import, versions 3–5 recovery and refusal paths ([[BPR-2224]]) | `b82c847dc` |
| **AC13:** Across a built-in revision, an untouched shipped flow prompt sends the new text with no flag; an edited one keeps and sends its own text and shows A newer built-in version exists, whose Compare shows both texts and whose Use built-in replaces the text only when pressed; a contract revision reaches both with no flag. | Revised defaults, preserved edits, Compare, reset and export ([[BPR-2225]]) | `36ff8b194` |
| **AC14:** A person's own prompt with Rewrite text appears in the Enhance menu of a comment being written, after the shipped prompt, and its output replaces that comment's text; it is offered in no chat, and a person's prompt with any flow Result is offered only in that flow. | Enhance menu and selection replacement ([[BPR-2227]]) | `2092ff1f4` |
| **AC15:** A pull request titled `/bpr:proposed-fix`, or material containing a Feature reference, brings in no Feature; an answer containing a Feature block its request did not declare shows the block as plain code with no action. | Substituted material and inert undeclared blocks ([[BPR-2222]], [[BPR-2227]]) | `d10c3ce88`, `2092ff1f4` |
| **AC16:** A typed Agent tab question, a person's Answer prompt and each returning question each carry the Agent tab contract's boundary, legend and conversation rule, whatever their text says; a writing request carries only its Result's writing rule, not another Result's. | Agent tab and returning questions, isolated writing rules ([[BPR-2222]]) | `d10c3ce88` |
| **AC17:** Core decides the catalog, placements, which Features a Result carries, the request's instruction classes and the actions an output unlocks; the host performs, Qt presents, and no widget composes instruction text. | Core catalog, placements, instruction classes and actions ([[BPR-2222]]) | `d10c3ce88` |
| **AC18:** Every export carries a top-level `guide` section that names every Result and Feature of the core catalog with its one-line description, where each Result may be placed, which Features each Result carries, every rule listed under "A self-describing export", and the worked example; a core test fails if any catalog entry or rule is missing; the same file with its guide edited or removed imports with identical decisions. | Export guide against the catalog ([[BPR-2229]]) | `652022120` |
| **AC19:** The guide's worked example, added verbatim to an exported file as a new prompt, imports with no refusal, and the imported prompt sends that Feature's contract. | Worked example imported and sent ([[BPR-2229]]) | `652022120` |
| **AC20:** Importing a file that holds one prompt for each mistake (an unknown Result, a Feature its Result does not carry, a placement its Result cannot open in, an unknown `/bpr:` name, a flow prompt's Result changed) lists each as Refused with its reason and the valid prompts as Add or Change, writes nothing before confirmation and nothing on Cancel, and on confirmation writes exactly the listed Adds and Changes; core gives equal decisions for equal file and profile. | Five invalid rows, valid changes and preview ([[BPR-2229]]) | `652022120` |
| **AC21:** `bpr prompts check FILE`, run on the AC20 file, prints the same decisions and reasons as the import check, exits non-zero, and leaves the profile and the file unchanged; on the file with only valid prompts it exits zero. | Read-only checker and matching preview reasons ([[BPR-2230]]) | `e0b029b70` |
