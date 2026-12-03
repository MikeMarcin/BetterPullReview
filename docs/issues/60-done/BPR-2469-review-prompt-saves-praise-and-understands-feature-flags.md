---
schema: "implement-rfc.card.v1"
id: "BPR-2469"
title: "The review prompt saves praise for uncommon work and understands feature flags"
status: "Done"
rfcs: ["RFC-BPR-0128"]
depends_on: []
metadata: {"reservation":"docs/issues/_reservations/BPR-2469--BPR-2469--40cdb48ee932.json","origin":"owner, 2026-12-02, about the default Review this pull request prompt"}
acceptance: [{"criterion":"AC-a","outcome":"pass","revision":"fddf032cf","evidence":{"kind":"command","detail":"core_prompt_macro (test_review_prompts_carry_their_instructions): the three review built-ins say Good is only what is uncommonly clear, efficient or clever, that work meeting expectations goes in the summary not as a finding, and no longer say 'only where it is earned'"}},{"criterion":"AC-b","outcome":"pass","revision":"fddf032cf","evidence":{"kind":"command","detail":"core_prompt_macro: the three review built-ins carry the Feature flags paragraph (fast flags as the example; an unchanged flag-off path is not mentioned; one that differs from the base is an issue)"}},{"criterion":"AC-c","outcome":"pass","revision":"fddf032cf","evidence":{"kind":"command","detail":"core_prompt_macro: the three review built-ins say the runner sets flags on and off and an unpinned flag in a test is not a finding unless the test only works with one value"}},{"criterion":"AC-d","outcome":"pass","revision":"fddf032cf","evidence":{"kind":"command","detail":"core_prompt_macro: the three review built-ins are at shipped revision 2 and a copy edited against revision 1 merges Changed, Outdated and keeps its text; core_prompt_editor, core_prompt_pack, application_prompt_macro_host, sqlite_prompt_pack_storage pass"}},{"criterion":"AC-e","outcome":"pass","revision":"fddf032cf","evidence":{"kind":"command","detail":"core_prompt_macro, qt_prompts_page, qt_prompt_macro_chips pass (dev); clang-format 22 check and clang-tidy (warnings as errors) pass on both touched C++ files; python3 scripts/verify_documentation.py --root . DOCUMENTATION_OK"}}]
---

# The review prompt saves praise for uncommon work and understands feature flags

## Origin

The owner, 2026-12-02: "I think it is too willing to give praise for
something that is basic level and benign when that stuff should usually be in
the summary at top not a comment. Praise should be reserved for something
actually uncommonly clear/optimized/clever.. something praiseworthy not
meeting expectations.

I think it doesn't really understand that when we use feature flags (like
roblox fast flags style) there's no need to mention that the flag off path of
a branch matches master... that's expected and table stakes. If it doesn't
then it's an issue. But for a new feature properly flagged we shouldn't
mention the unflagged path at all if it's unchanged.

Related it often complains a unit test is only ran with the flag at its
default value and so it doesn't test the feature. But that's not true flags
are set from outside in the test runner and are tested as on and off. So
really unit tests should only mention feature flags not being pinned for a
unit test only if the test absolutely requries the flag. If the test doesn't
pin the flag and would function with or without it with just the behavior
difference of the flag path then there is no reason to comment."

The default review prompts are the review built-ins of
`src/core/src/prompt_macro_shipped.cpp` (`review_body`, [[BPR-2219]]):
**Review this pull request**, **Review {file}** and **Review these commits**.
Their body is the review's visible, editable instructions in Settings ›
Prompts.

## Scope and acceptance

- **AC-a. Praise is for uncommon work.** The review built-ins ask for praise
  (the Good section and a `praise` finding) only for work that is uncommonly
  clear, efficient or clever. Work that only meets expectations is not a
  finding or a comment: at most a line of the summary.
- **AC-b. A flag-off path that matches the base goes unmentioned.** The
  review built-ins say that behind a feature flag set from outside the code
  (Roblox-style fast flags as the example, not Roblox-specific), the flag-off
  path behaving as the base does is expected; an unchanged flag-off path is
  not mentioned, and one that differs from the base is an issue.
- **AC-c. An unpinned flag in a test is not a finding.** The review
  built-ins say tests can run with flags on and off, so a test that does not pin a flag is raised only when the
  test needs one particular value of the flag to work.
- **AC-d. Edited copies are told.** The three review built-ins move to
  shipped revision 2, so a reviewer's edited copy written against revision 1
  is Outdated (the existing `prompt_builtin::Revision` mechanism); an
  unedited one follows the new text.
- **AC-e. Gates.** `core_prompt_macro` pins the new guidance and revision;
  the focused prompt suites (`qt_prompts_page`, `qt_prompt_macro_chips`)
  pass; clang-format 22 on touched C++; `python3
  scripts/verify_documentation.py --root .` passes.

Whether a real agent's reviews actually praise less and stop raising flag
noise is a judgement on real-agent output; it is not run here (looks never
spend the owner's agent usage) and stays the owner's to observe in use.

## Owner revision, 2026-12-03

The owner: the test-runner wording was context, not something every
project's runner does. The prompt now says "Tests can run with flags on and
off" instead.

## Owner addition, 2026-12-03: the review skill too

The owner asked for the same guidance in the bundled `bpr-pr-review` skill,
so a review asked in the reviewer's own words gets it. The skill gains
"Keep findings to what matters" and moves to version 8
(`core_review_skill`, `application_review_skill_host`,
`application_agent_invocation_composition_contract` pass).

## Owner addition, 2026-12-03: suggestion is not the default label

The owner: reviews reach for `suggestion` too quickly where `issue` or
another label fits; `nitpick` and `question` are used well. The review
prompt asks for the label that names what the finding is, a defect being an
`issue` however small its fix, and an improvement to code that works a
`suggestion`. (The owner: suggestion is still the most common finding on a
decently written pull request, so the wording targets mislabelled defects,
not suggestions as such.) Following conventionalcomments.org, the review
prompt also offers `todo` (a small change to make) and `chore` (a process
step such as a changelog entry), `typo` and `polish` (a small quality
improvement, leaving `suggestion` for a larger change of approach), none
blocking on its own. The Comment labels Feature says the same and gives `praise` the
uncommon-work bar (`comment-labels-v3`). `core_prompt_macro` and
`application_writing_delivery` pin the wording.
