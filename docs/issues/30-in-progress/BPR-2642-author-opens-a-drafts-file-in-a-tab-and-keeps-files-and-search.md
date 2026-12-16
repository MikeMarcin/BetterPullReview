---
schema: "implement-rfc.card.v1"
id: "BPR-2642"
title: "In Author, Open first file leaves for Review and shows a file with no document tab, and Author has no Files or Search"
status: "In Progress"
rfcs: []
depends_on: []
priority: "P1"
platforms: ["mac", "windows", "linux"]
metadata: {"kind":"defect","reservation":"docs/issues/_reservations/BPR-2642--BPR-2645--55179efdc083.json","found_by":"owner, 2026-12-15, at the second attended look at the Feedback report (session 9f8c59baa19939056007b3a5d8230194, candidate tour-tab-close, pull request bpr-fixtures/conversations#418 opened as a local draft with a worktree): \"There's something weird in author. If I click open first file it goes to review tab, not author, and then I have a file open without a document tab. Seems totally busted. I also seemingly don't have files or search in author anymore. Actually open first file doesnt have a tab even when clicked from review.\"","related_cards":["BPR-2196","BPR-2634","BPR-2639","BPR-2643","BPR-1132","BPR-2446"],"related_rfcs":["RFC-BPR-0052","RFC-BPR-0112","RFC-BPR-0122","RFC-BPR-0133"],"frontend_design":"frontend-design:frontend-design loaded before the Qt work"}
---

# BPR-2642: Author opens a draft's file in a tab and keeps Files and Search

## What is wrong

The owner, 2026-12-15, at the second look at the Feedback report (attended
session `9f8c59baa19939056007b3a5d8230194`, candidate `tour-tab-close`), on
pull request bpr-fixtures/conversations#418 opened as a local draft with a
worktree:

> There's something weird in author. If I click open first file it goes to
> review tab, not author, and then I have a file open without a document
> tab. Seems totally busted. I also seemingly don't have files or search in
> author anymore. Actually open first file doesnt have a tab even when
> clicked from review.

Three causes were found. None is a regression of [[BPR-2634]] or
[[BPR-2639]]; those two made them visible, because Author now holds a
document tab (the Feedback report) beside which a file with no tab looks
broken.

- **Open first file left Author.** The comparison's Open first file presses
  Next file. For a local draft, `workbench_window::dispatch_navigation`
  chose Review before stepping, whatever mode showed, copying the pull
  request rule of RFC-BPR-0076 (file navigation enters Review). Author reads
  the same comparison as Review, so nothing needed the change of mode.
- **A local draft's file never had a document tab.** The draft's own host
  (`application::local_draft_workbench`) presents its file straight into the
  comparison; the tab host was never told. The core refuses a file tab
  without a GitHub comparison (`no_window_comparison`), which a draft has
  none of. This has been so since the draft moved into the pull request
  window (commit `096dade80`); RFC-BPR-0133's "as built" note and
  [[BPR-2634]] both worked around it by closing the tour's and the report's
  tab for a draft's code. In Author with the Edit view picked the file was
  further a page of the centre that covered the tab strip altogether.
- **Author's left drawer showed This update alone.** [[BPR-2196]] (commit
  `737e06d81`, 2026-11-15) built Author from the accepted design
  `docs/design/local-draft-workflow-v2`, which describes Author's left
  column as This update. `apply_author_surface` implemented that by hiding
  Files and Search in Author. RFC-BPR-0112's amendment records "The Edit
  view and the Changes tab (This update) leave Review for Author"; neither
  it nor any other RFC records a decision that Author has no Files or
  Search. The owner now asks for them.

## Change

- **A draft's file is a document tab.** `core::document_tab` gains `Local`,
  the path of the local draft's file, with `show_local_file_tab_intent`
  (one tab per window, renamed in place as the draft shows another file; in
  front for a person's gesture, behind the tab in front otherwise) and
  `close_local_file_tab_intent`. The tab never loads, takes no comparison
  and is not persisted. The window keeps one rule: while a draft shows, the
  comparison shows a file exactly while the strip has that tab, and the tab
  names the file shown.
- **Closing the tab leaves no file open**, as on a pull request whose last
  tab closed: the comparison says so and offers Open first file. The tab's
  menu offers Close Tab and Copy Relative Path; New tab is off for it.
- **A draft's code is read where the reader is.** `core::local_code_mode`
  keeps Author in Author and Review in Review; Overview and Discuss, which
  show no code, read it in Review; with the tour's tab in front it is Review
  as RFC-BPR-0133 built it. Open first file, Next and Previous file, a file
  chosen in Files or This update, a Search result, Find in Files, Find and
  Go to line all follow it.
- **Author has Files and Search beside This update.**
  `core::decide_left_drawer_tabs` decides the left drawer: Author on a draft
  with the author's Git has Files, Search and This update, opening on This
  update; a draft read without it has Files and Search; a pull request with
  no worktree has the worktree's ask alone; Review has Files and Search.
  Author's own tab comes in front when Author is entered, and the author's
  pick of Files or Search then stays.
- **The Edit view stands under the tabs.** It is a page of the document
  column, where the comparison, a report and the tour's document stand, and
  gives way to a document in front.

Not changed: the tour's tab still closes for a draft's code and the drawer
follows the tour (RFC-BPR-0133, as built), and the Feedback report still
closes for its code. [[BPR-2643]] takes the report; the tour's lifetime is a
later card's.

## Acceptance

- AC1. The core holds one local file tab: opened in front or behind, renamed
  in place, closed by its intent or as any tab, never loaded or given a
  comparison; a report can open behind the tab in front.
- AC2. The core decides the mode a draft's code is read in and the left
  drawer's tabs for every case.
- AC3. In the window, from Author on a local draft: Open first file keeps
  Author and the file has a document tab in front; a file chosen in Files
  keeps Author and names the same tab; closing the tab leaves no file open
  and a presentation does not reopen it; Open first file opens the first
  file again.
- AC4. From Review, Open first file and Next file make and keep the tab;
  from Overview a file is read in Review.
- AC5. Author's left drawer shows Files, Search and This update, opens on
  This update, and keeps the author's pick of Search while Author is
  presented again.
- AC6. Author's Edit view stands in the document column under the tab strip;
  Review reads the comparison.
- AC7. The composed local draft and Feedback courses pass with the Fixture
  agent; RFC-BPR-0112, the product contract, the tour architecture note and
  the Qt adapter guide carry the change; the documentation gate,
  clang-format 22 and clang-tidy pass.
