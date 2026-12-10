---
schema: "implement-rfc.card.v1"
id: "BPR-2588"
title: "Change-run buttons are offered on Windows where they always refuse"
status: "Done"
rfcs: []
depends_on: []
priority: "P2"
platforms: ["windows"]
metadata: {"origin":"BPR-2586 implementer report, 2026-12-08","reservation":"docs/issues/_reservations/BPR-2587--BPR-2588--a3624f79cce1.json","related_rfcs":["RFC-BPR-0114","RFC-BPR-0115"],"related_cards":["BPR-2586"]}
acceptance: [{"criterion": "On Windows, Fix and the other change-run commands are hidden or say plainly why they cannot run, as RFC-BPR-0114 does for Commit and Push", "outcome": "pass", "revision": "9558edf8c", "evidence": {"kind": "command", "detail": "Hidden through the composition's per-platform author-Git qualification (local_draft_desktop.cpp author_git_qualified, Q_OS_UNIX; the same switch keeps Author's worktree set-up off Windows): Fix and Check the fix on a Local comment, a finding card's Fix, Ask for a change… and its grant get no dispatch there and are absent; a run started anyway refuses first with core's author_git_unqualified words. macOS dev build at 9558edf8c: ctest -R '^(core_local_draft_change_run|qt_local_finding_cards|qt_local_draft_window|application_local_draft_self_review_desktop_public_path)$' 4/4 passed; application_review_round_trip_composition_contract and architecture_boundaries rows passed; format dry-run clean; verify_documentation DOCUMENTATION_OK. The self-review course's _WIN32 branch, which asserts the controls are absent, is not yet run on the Windows station."}}]
---

# BPR-2588: Change-run buttons are offered on Windows where they always refuse

The author's Git runs only on macOS and Linux, so on Windows every change run
fails with "The worktree could not be read, so nothing ran." RFC-BPR-0114 hides
Commit and Push where that Git cannot run; RFC-BPR-0115 has no matching rule.
Hide the commands or reword the refusal, and record the rule in RFC-BPR-0115.

## Resolution (2026-12-09)

Hidden, as RFC-BPR-0114 keeps Commit… and Push and Author's worktree set-up
off a platform where the author's Git is not qualified. The composition's
`author_git_qualified` (`Q_OS_UNIX`, in `src/app/src/local_draft_desktop.cpp`)
now drives both that set-up and the change runs: off it, Fix and Check the
fix on a Local comment, a finding card's Fix, and Ask for a change… with the
Edits this worktree grant get no dispatch, and Qt shows no control without
one. The core's `change_run_facts::AuthorGit` and the
`author_git_unqualified` block, checked first, make a run started anyway
refuse before it reads the worktree: "An agent cannot change this worktree
here: BPR runs your Git only on macOS and Linux." Review my change, Keep
local and Resolve stay. RFC-BPR-0115's Boundaries records the rule.

Tests: `core_local_draft_change_run` (the block for every kind and fact set,
its words, and that it alone hides the controls), `qt_local_finding_cards`
(a card without Fix has none), `qt_local_draft_window` (no Fix and Check the
fix without their dispatch; Resolve stays), and the self-review course,
whose Windows branch now checks the controls are absent and nothing ran
instead of expecting the old refusal.

Not run here: the Windows station. The `_WIN32` branch of
`application_local_draft_self_review_desktop_public_path` has only been
compiled and run as its POSIX branch on macOS.

## Note (2026-12-09): Windows qualified by BPR-2603

[[BPR-2603]] writes the author's Git and its worktree file port for Windows
and sets `author_git_qualified` true on every platform, so Fix, Check the
fix, a finding card's Fix and Ask for a change… now appear on Windows too.
The rule this card recorded stands for any platform that is not qualified;
the core's `author_git_unqualified` block and the Qt rule that shows no
control without a dispatch are unchanged. The self-review course's `_WIN32`
branch is gone: the course runs whole on Windows.
