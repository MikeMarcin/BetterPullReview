---
schema: "implement-rfc.card.v1"
id: "BPR-2511"
title: "An unpublished local draft's publish steps print no git command by default: its push is behind Show command, with Copy, only when the author must push by hand"
status: "Done"
rfcs: ["RFC-BPR-0111"]
depends_on: ["BPR-2507", "BPR-2508"]
priority: "P1"
platforms: ["mac", "windows", "linux"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2511--BPR-2511--3ea7ecf0bd8e.json","kind":"defect","found_by":"owner, 2026-12-04, of Author's push corner: \"certainly we don't need to show that big ass git command line by default.\" BPR-2508 hid the Workflow row's command; asked about the unpublished draft's publish steps, which BPR-2507 AC3 had kept as they were, the owner answered \"Do both\": keep Push on the row while commits wait (already so) and put this push behind Show command too","related_cards":["BPR-2507","BPR-2508"],"related_rfcs":["RFC-BPR-0111"],"frontend_design":"frontend-design:frontend-design loaded before the Qt change; the disclosure is the Workflow row's own (BPR-2508): a Show command / Hide command push button, then the read-only fixed-pitch line and a Copy button in a wrapping row. No new visual language","owner_step":"none: looks waived by the owner for this card"}
acceptance: [{"criterion":"AC1: an unpublished local draft's publish steps show no git command text by default","outcome":"pass","revision":"lane worktree-agent-a702c2b6c82cdc929 over main 7bc6450be","evidence":{"kind":"command","command":"ctest --preset dev -R '^qt_local_draft_window$'","detail":"an_unpublished_drafts_push_is_behind_show_command: with the branch not on GitHub and a named push, the Workflow page's visible words hold no 'git ', and the push line and Copy are hidden."}},{"criterion":"AC2: Show command, offered only when the author must push by hand, reveals the read-only push with Copy","outcome":"pass","revision":"lane worktree-agent-a702c2b6c82cdc929 over main 7bc6450be","evidence":{"kind":"command","command":"ctest --preset dev -R '^(qt_local_draft_window|application_local_draft_publication_desktop_public_path)$'","detail":"No worktree read: Show command shows; pressed, the read-only 'git -C …' line and Copy show and the button says Hide command; Copy hands the exact line; Hide command hides it. The worktree read with BetterPullReview's Git allowed and commits to push: the branch row offers Push and the publish steps offer no Show command. Git declined: Show command again, still no command text. The publication public path presses Show command before it reads and copies the push, and the push is hidden once the branch is the candidate."}},{"criterion":"AC3: everything else in the area, the local draft courses and the drawer fit hold","outcome":"pass","revision":"lane worktree-agent-a702c2b6c82cdc929 over main 7bc6450be","evidence":{"kind":"command","command":"ctest --preset dev -R '^(qt_drawer_surfaces_fit_scale_(100|125|200)|application_local_draft_.*_public_path|application_review_round_trip_composition_contract)$'","detail":"All pass. The drawer course opens the publish steps' long push under Show command beside the Workflow row's and fits at 280 and 760 px in each theme at 100, 125 and 200. The composition contract is resealed for the production application manifest (c249366f…); the other digests are unchanged."}}]
---

# BPR-2511: An unpublished draft's push is behind Show command

## What the owner asked (2026-12-04)

[[BPR-2508]] took the always-printed push command off Author's Changes
corner and put it behind Show command on the Workflow row "Your commits
are on GitHub", shown only when the author declined BetterPullReview's Git.
One place still printed a whole `git -C <worktree> push <url>
<commit>:refs/heads/<branch>` line by default: an unpublished local
draft's publish steps (`local_draft_publication_area`, the "Create draft
pull request" steps), kept as they were by [[BPR-2507]] AC3. The owner
decided "Do both": Push stays on the row while commits wait (already so),
and this push goes behind Show command too.

## What changed

- `local_draft_publication_area` no longer shows its push line and Copy
  whenever the branch is not the candidate. Its action row starts with
  Show command (Hide command when open), the Workflow row's words and
  tooltip; pressed, the read-only fixed-pitch line ("Push command to run in
  your terminal") and Copy show under it in a wrapping row. Changing draft,
  the branch reaching GitHub or the push no longer being the author's
  closes it again.
- Show command is offered only when the author must push by hand:
  `local_draft_parts::present_local` tells the area
  (`set_push_by_hand`) unless the worktree was read, BetterPullReview's Git
  is not declined and Push is offered, that is unless the Workflow row's
  Push is the push.
- The steps, Check GitHub / Check Again, Create Draft PR, the existing
  pull request's link, the banner and What is sent are as they were.

## Other raw git commands found in the app (not changed)

- The Changes tab's banner after the author declines BetterPullReview's
  Git: "Nothing ran. To commit or push yourself:" with the `git -C … commit`
  and `git -C … push …` lines (`local_changes_panel.cpp`).
- Overview's merge conflict box: "Or resolve them on the command line:"
  with `git fetch origin`, `git switch <head>`, `git merge origin/<base>`
  (`pull_request_overview_page.cpp`, `pull_request_overview_chips_and_details.cpp`).
- The Set Up Worktree dialog's preview of the two Git commands it will run
  (`author_worktree_dialog.cpp`).

Each is a different kind (a reply to declining, conflict help, a preview of
what the app runs) and is left for the owner to decide.

## Acceptance

- AC1. An unpublished local draft's publish steps show no git command text
  by default.
- AC2. Show command, offered only when the author must push by hand,
  reveals the read-only push with Copy.
- AC3. Everything else in the area, the local draft courses and the drawer
  fit at 100, 125 and 200 hold.
