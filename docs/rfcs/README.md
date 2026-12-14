# BetterPullReview RFC Index

Current delivery priority (owner direction, 2026-09-06): follow the
[private-alpha route](../development/private-alpha.md) to a personal work build
for GitHub.com and GitHub Enterprise. Reuse implemented surfaces, address only
the essential reading/publication gaps, and defer nonessential features and
hardening. This bounded delivery priority does not change RFC statuses or
explicit RFC dependencies, and does not by itself activate the deferred redesign RFCs.

RFCs close when their acceptance criteria and every explicit RFC dependency are
satisfied. Index position and RFC number do not impose a global start or closeout
order. A dependent RFC does not become `Auto-Verified` before every listed
dependency is `Auto-Verified`.

Owner amendment, 2026-09-27: the canonical-order rule is outdated and removed
globally. The project workflow now uses dependency sequencing. Historical order
statements in cards, plans and evidence do not reinstate that obsolete global
gate. Separately recorded owner scheduling decisions, authored milestone
prerequisites, scoped pack order and required human/native acceptance remain in
force; this amendment alone does not activate deferred work.

RFC statuses are `Proposed`, `In Progress`, `Auto-Verified`, `Deferred` and
`Rejected`; the documentation gate refuses any other. `Auto-Verified` and
`Rejected` are terminal. `Deferred` keeps an RFC for later; `Rejected` is the
owner's permanent no (first used for RFC-BPR-0109, owner, 2026-11-15: "it
shouldnt be deferred it should be rejected or something stronger so it doesnt
come back"). A Rejected RFC is not reactivated by a plan, a card or an
amendment: the gate refuses an open card that names it and a milestone plan
whose scope includes it. A new idea in its area needs a new RFC that argues
for itself from scratch. Its cards close in `60-done/` with
`metadata.resolution: "rejected"`, which never counts as delivered.

All live RFCs reside directly in `docs/rfcs/`, regardless of status or milestone.
There is no `future/` status folder. RFC front matter and this index carry RFC
status; issue-card lanes carry implementation backlog and progress. `plans/`
and imported `assets/` remain source/reference material, not alternate live RFCs.

Historical original-pack delivery exception (retained for provenance): real
Windows x64 evidence retained by BPR-0036 was
temporarily unavailable. RFC-BPR-0002 was then the closure frontier,
but that hardware-only gate does not block implementation, tests,
documentation, security review, simplification, or otherwise authorized work on
available targets. RFC-BPR-0003 and RFC-BPR-0004 retain explicit closeout
cards.

By further product-owner direction the implementation frontier now advances
past RFC-BPR-0004 through the remainder of the pack on available targets.
Implementation, tests, documentation, security review, and simplification for
RFC-BPR-0005 through RFC-BPR-0014 may proceed while earlier RFCs remain
`Proposed`. Each such RFC ends its available-target work at a closeout card in
`10-backlog/` and stays `Proposed`.

Every requirement that cannot be met on an available target is recorded on a
live issue card naming exactly what is missing and who must supply it. Three
classes are deferred: target-native Windows x64 execution, owner-attended
checks that need a person at the keyboard, and external authority such as a
designated safe GitHub mutation target or a signing identity.

The exception does not waive any Windows claim, change an RFC status, permit
closeout with unmet explicit dependencies, or make GitHub Actions an evidence
surface. Every listed dependency must be `Auto-Verified` before closeout.

| RFC | Title | Status | Depends on |
|---|---|---|---|
| [RFC-BPR-0001](RFC-BPR-0001-product-contract-native-architecture.md) | Product Contract, Native Architecture, and Repository Foundation | Auto-Verified | — |
| [RFC-BPR-0002](RFC-BPR-0002-github-host-auth-capability-layer.md) | GitHub Host, Authentication, and Capability Layer | Auto-Verified | RFC-BPR-0001 |
| [RFC-BPR-0003](RFC-BPR-0003-git-cache-pr-identity-review-epochs.md) | Local Git Cache, Pull Request Identity, and Review Epochs | Auto-Verified | RFC-BPR-0001, RFC-BPR-0002 |
| [RFC-BPR-0004](RFC-BPR-0004-diff-computation-line-mapping-grouping.md) | Diff Computation, Correspondence Mapping, Grouping, and Alignment-Space Scrolling | Auto-Verified | RFC-BPR-0003 |
| [RFC-BPR-0005](RFC-BPR-0005-native-workbench-virtualized-review-surface.md) | Native Workbench Shell and Virtualized Review Surface | Auto-Verified | RFC-BPR-0004 |
| [RFC-BPR-0006](RFC-BPR-0006-syntax-highlighting-themes-appearance.md) | Syntax Highlighting, Themes, Fonts, and Appearance Profiles | Auto-Verified | RFC-BPR-0005 |
| [RFC-BPR-0007](RFC-BPR-0007-local-review-ledger-actionability.md) | Local Review Ledger, File and Conversation Receipts, and Actionability | Auto-Verified | RFC-BPR-0003, RFC-BPR-0005 |
| [RFC-BPR-0008](RFC-BPR-0008-github-review-round-trip-interactions.md) | GitHub Review Synchronization and Round-Trip Interactions | Auto-Verified | RFC-BPR-0002, RFC-BPR-0003, RFC-BPR-0007 |
| [RFC-BPR-0009](RFC-BPR-0009-defect-fix-verification-workflow.md) | Defect Classification, Fix Claims, and Verification | Auto-Verified | RFC-BPR-0008 |
| [RFC-BPR-0010](RFC-BPR-0010-review-queue-observers-notifications.md) | Review Queue, Observer Rules, and Local Notifications | Auto-Verified | RFC-BPR-0007, RFC-BPR-0008 |
| [RFC-BPR-0011](RFC-BPR-0011-ai-agent-profiles-context-supplements.md) | AI Agent Profiles, Launch, Authentication Isolation, and Context Supplements | Auto-Verified | RFC-BPR-0002, RFC-BPR-0003, RFC-BPR-0007 |
| [RFC-BPR-0012](RFC-BPR-0012-ai-review-chat-findings-mcp.md) | AI Review Findings, Comment Workshop, Side Chat, and MCP Context | Auto-Verified | RFC-BPR-0008, RFC-BPR-0011 |
| [RFC-BPR-0013](RFC-BPR-0013-performance-resilience-resource-limits.md) | Performance, Resource Limits, Resilience, and Recovery | Auto-Verified | RFC-BPR-0004, RFC-BPR-0005, RFC-BPR-0007, RFC-BPR-0008, RFC-BPR-0010, RFC-BPR-0012 |
| [RFC-BPR-0014](RFC-BPR-0014-cross-platform-packaging-security-release.md) | Release Packaging and Maintenance Foundation | Auto-Verified | RFC-BPR-0013 |

On 2026-09-20 the owner closed RFC-BPR-0013's selected-diff investigation under
an explicit acceptance amendment: the unusual-target comparison-basis and
partial-pane anomaly is deferred to BPR-0944, not marked fixed. BPR-0794/0795
are Done. That amendment left the wider acceptance and then-open predecessors
unresolved. The later r4 terminal amendment below explicitly supersedes that
stopping boundary; no historical target observation is upgraded to a pass.

On 2026-09-21, owner amendment r4 to land RFC-BPR-0014 was applied by explicit
coordinator assignment to RFC-BPR-0008's blocking closeout. BPR-0242 closes its
implemented scope with existing exact live comment/reply evidence, current local
public-path/safety checks and documented source-pin reconciliation. BPR-0143
and BPR-0144 remain parked standalone follow-ups for unobserved live
mixed-client/state-loss and real review attribution. BPR-0641's private-PR
smoke was accepted by the owner on 2026-09-25 (session 06ad5734) and the card
is Done; the file comparison that did not render is BPR-1199.
The [RFC-0008 ledger](../verification/RFC-BPR-0008.md#owner-amended-closeout-r4--2026-09-21)
distinguishes that acceptance change from passing observations. The later RFCs
were not closed by that step.

The same explicit r4 assignment now closes RFC-BPR-0009 through BPR-0243.
Its [ledger](../verification/RFC-BPR-0009.md#owner-amended-closeout-r4--2026-09-21)
records passing lifecycle, persistence, Qt defect-card and shipped multi-defect
composition evidence. BPR-0153 remains a standalone parked follow-up for the
unobserved GitHub-only collaborator comprehension/reply criterion; no human
verdict is inferred. The existing broad workbench layout failure remains open
on BPR-0940, now a standalone r4 follow-up, and is not described as a passing suite.

RFC-BPR-0010 now closes through BPR-0244 under the same explicit r4 assignment.
Its [ledger](../verification/RFC-BPR-0010.md#owner-amended-closeout-r4--2026-09-21)
records current local queue, durable rule/preferences and notification
composition checks, preserving the exact accepted v006 native checkpoint.
BPR-0169 remains Parked for independent live server non-mutation observation;
BPR-0168 remains Backlog for terminal candidate identity replay and any required
successor native verdict after BPR-0169. Both are standalone follow-ups, and
neither pending result is inferred from RFC status.

RFC-BPR-0011 closes through BPR-0245 under the same r4 assignment. Its
[ledger](../verification/RFC-BPR-0011.md#owner-amended-closeout-r4--2026-09-21)
binds current local process/public-composition checks and exact historical
Windows/Linux evidence. Installed-agent compatibility, live agent identity
and human judgment of the existing-checkout wording remain unobserved optional
follow-ups. Native package qualification and the separately owned
BPR-0825/BPR-0875 obligations remain open; RFC status supplies none of those
observations.

RFC-BPR-0012 closes through BPR-0507 under r4, retaining its original nine
fixture/core/Qt acceptance criteria. Its
[ledger](../verification/RFC-BPR-0012.md#owner-amended-closeout-r4--2026-09-21)
records current finding, chat, workshop, MCP and ordinary synchronization
checks, and reconciles the completed historical fixes. The broader run's Dif
workshop-cue failure is preserved as standalone BPR-0966; no pass is inferred
for it, live external-agent behavior or native packages. That closure cleared
RFC-BPR-0013's predecessor gate.

RFC-BPR-0013 now closes through BPR-0617 under r4. Its
[ledger](../verification/RFC-BPR-0013.md#owner-amended-closeout-r4--2026-09-21)
accepts the recorded bounded hardening scope and preserves all original wider
criteria as explicit follow-ups: BPR-0967–0972 for platform/performance/current
memory failures, rendered backoff/offline, fuzzing, pathological privacy and
broader structural evidence; BPR-0817/0825/0940/0944/0945 retain their existing
human/layout/comparison/tidy obligations. RFC0033 remains associated with
BPR-0817. No failed or missing observation is marked passing.

RFC-BPR-0014 is Auto-Verified under owner amendment r4 for its implemented
foundation, completing the original fourteen-RFC pack. BPR-0965 is Done for
that explicitly amended scope. RFC-BPR-0038 retains all nine original release
criteria and owns unchanged-criteria Blocked BPR-0958–0962 plus BPR-0973
closeout. The transfer supplies no native, trust, licensing, vulnerability or
publication acceptance.

The imported files in [plans](plans/README.md) are immutable planning source.
Live work is tracked on the [issue board](../issues/README.md).

RFC-BPR-0014's [extended shared plan](plans/rfc-bpr-0014-release-readiness/milestone-plan.json)
keeps M1–M11 unchanged, amends M12 under r4 and adds RFC0038's M13. Its
[verification ledger](../verification/RFC-BPR-0014.md) distinguishes inherited
icon/private-macOS-release evidence from pending clean Windows, macOS
Intel/Apple Silicon and Linux package/security acceptance. BPR-0965 retains
the explicit RFC-BPR-0013 dependency. M8/M9 remain unaccepted under
the successor; completing RFC0014 does not complete the shared qualification plan.

## Additional RFCs

The table above is the complete fourteen-RFC pack-v2 sequence. The following
live RFCs are outside that original pack and cannot block its implementation or
closeout. Their status and eligibility are explicit below; unstarted work is
tracked on the issue board's backlog, in the same way as other RFC work.

| RFC | Title | Status | Eligibility |
|---|---|---|---|
| [RFC-BPR-0015](RFC-BPR-0015-github-cli-production-enablement.md) | Opt-in GitHub CLI Account Profile | Auto-Verified | Closed 2026-09-23 after RFC-BPR-0014 by [BPR-0788](../issues/60-done/BPR-0788-close-rfc-0015.md) for the qualified macOS scope: the six criteria were reconciled at `0f67560e` (r3) and rechecked at `c1a336a0` (r4). Owner amendment r4 approved the pending review of the CLI authority/protocol changes after `26f1c22e`; that is an owner decision, not an independent reviewer's report. Windows/Linux compose no CLI entry, no live pull request was written, and BPR-0803 remains separate Backlog work |
| [RFC-BPR-0016](RFC-BPR-0016-github-device-authorization-flow.md) | GitHub Device Authorization Flow | Auto-Verified | Closed 2026-09-04 at `0d19c990` by [BPR-0285](../issues/60-done/BPR-0285-anchor-rfc-0016-verification.md): RFC-BPR-0002 was Auto-Verified first, the recorded distributable identity is admitted, and the final-head course replayed green target-native on macOS, Linux, and Windows x64 |
| [RFC-BPR-0017](RFC-BPR-0017-unauthenticated-public-review-read.md) | Unauthenticated Public Review Read | Auto-Verified | Closed 2026-09-04 by BPR-0309 after RFC-BPR-0002 eligibility, validated owner build decision, focused macOS evidence and clean review of `d9006237`; macOS enabled at original closeout; [BPR-1664 platform amendment](amendments/RFC-BPR-0017-public-preview-platforms-r1.md) adds native Windows/Linux qualification |
| [RFC-BPR-0018](RFC-BPR-0018-robust-settings-center.md) | Robust Settings Center and Preference Ownership | Auto-Verified | RFC-0014 foundation dependency satisfied. BPR-0593 closes the recorded accepted scope under owner amendment r2; standalone BPR-0974 remains Blocked for Windows Defender/security disposition, full native course/current inventory, and BPR-0975 remains Blocked for Linux native focus/lifetime. No false-positive verdict, Linux course pass or RFC-0038 release qualification is inferred |
| [RFC-BPR-0019](RFC-BPR-0019-dif-visual-identity-sprite-assets.md) | Dif Visual Identity, Sprite Assets, and Animation Contract | Auto-Verified | Closed 2026-09-26 through [BPR-0295](../issues/60-done/BPR-0295-anchor-rfc-0019-verification.md) after RFC-BPR-0006/0013 and all earlier canonical RFCs. The exact v008 AC1 amendment accepts disclosed provenance gaps; RFC-0030/0031 govern changed clips, budgets, regeneration and runtime selection. The [final ledger](../verification/RFC-BPR-0019.md#final-reconciliation--2026-09-26) binds fresh graph evidence and resolved independent findings; no package or new native visual qualification |
| [RFC-BPR-0020](RFC-BPR-0020-animated-dif-mascot-qt-composition.md) | Animated Dif Mascot Qt Presentation and Workbench Composition | Auto-Verified | Closed 2026-09-26 through [BPR-1220](../issues/60-done/BPR-1220-close-rfc-0020.md) after RFC-BPR-0019 and every earlier canonical RFC. The [ledger](../verification/RFC-BPR-0020.md) reconciles all eleven original criteria with accepted RFC-0030/0031 deltas and the later 28-pixel corner verdict; fresh motion, appearance, public composition and scale checks pass. Windows/Linux System observation remains unsupported; BPR-0966's Windows cue follow-up and package qualification remain separate |
| [RFC-BPR-0021](RFC-BPR-0021-conversation-revision-identity.md) | Conversation Revision Identity and the Comment-Code History Join | Rejected | Rejected by the owner on 2026-11-20 ("All, incl. notes check", the vestigial-work list); never implemented and no card opened ([BPR-2313](../issues/60-done/BPR-2313-resolve-superseded-and-shipped-rfcs.md)) |
| [RFC-BPR-0022](RFC-BPR-0022-semantic-source-line-comments-off-hunk-publication.md) | Semantic Source-Line Comments and Off-Hunk Publication Compatibility | Auto-Verified | Closed 2026-09-27 under [owner amendments r4](../issues/_checkpoints/BPR-0575/m4-r4-amendments.md); fifteen criteria and BPR-0575 accepted at source0f3188093. Exact fallback, GET-only recovery and GitHub reply continuity observed; native-success/GHES, installed-uninstall and Windows limits retained. Owner acceptance substitutes for separate independent review; D main integration pending coordinator. |
| [RFC-BPR-0023](RFC-BPR-0023-private-review-threads-provenance-comment-composition.md) | Private Review Threads, Provenance, and Comment Composition | Auto-Verified | Closed 2026-09-27 by [BPR-0591](../issues/60-done/BPR-0591-anchor-rfc-0023-verification.md): all sixteen cards Done, eighteen direct criteria and architecture claims passed, final independent review findings resolved, designated GitHub publication/readback and linked ledger-loss read supplied; dependencies 0007/0008/0011/0012 Auto-Verified |
| [RFC-BPR-0024](RFC-BPR-0024-bpr-profiles-multiple-windows.md) | BPR Profiles and Multiple Windows | Auto-Verified | RFC-BPR-0018 closed first. BPR-0595 closes the recorded accepted scope under owner amendment r3 with owner accepts on the exact signed-out and native-geometry candidates and passing Windows station rows at `1cd7f2f1`; standalone BPR-0980 took the deferred native Windows desktop activation/`--new-window` observation on 2026-09-23, after correcting the owner's foreground right in `f73aa135`; that is the card's observation, not part of this RFC's closure, and no RFC-0038 release qualification is inferred. Owner amendment r4 (2026-09-23) keeps AC-07 closed although its restoration course was red at the close; the course passes again at `0ddf929b` and is bound on BPR-0595 as AC-07's current evidence |
| [RFC-BPR-0025](RFC-BPR-0025-review-workspace-navigation-browser-tabs.md) | Review Workspace Navigation and Browser-Style Tabs | Auto-Verified | Closed 2026-09-22 for the scope reconciled under RFC-BPR-0028 (plan `ux-redesign-pack-0028`): BPR-0981 (resident fuzzy filters with retained selection) and BPR-0985 (the reading-position restoration repair) are Done, and closeout [BPR-0597](../issues/60-done/BPR-0597-close-rfc-0025.md) records direct evidence for every surviving criterion. AC-04, the tab parts of AC-03, AC-05–AC-07 and AC-09, and AC-01's superseded chrome are recorded as superseded or unscheduled, not implemented and not passed; browser-style file tabs stay registered but unscheduled; RFC-BPR-0003, RFC-BPR-0004, RFC-BPR-0005, RFC-BPR-0006, and RFC-BPR-0024 |
| [RFC-BPR-0026](RFC-BPR-0026-personal-review-home-pr-url-navigation.md) | Personal Review Home and PR URL Navigation | Auto-Verified | Closed 2026-09-23 for the scope reconciled under plan `ux-redesign-pack-0028` ([BPR-0598](../issues/60-done/BPR-0598-inventory-personal-discovery-url-flow-and-plan.md)): BPR-0987 (exact link locations), BPR-0988 (personal discovery read), BPR-0989 (discovery scheduler and membership) and BPR-0990 (Home refresh, status, Follow and Save Repository, answering BPR-0801) are Done, and closeout [BPR-0599](../issues/60-done/BPR-0599-close-rfc-0026.md) records direct evidence for every criterion. AC-01's automatic restoration of other windows and its tabs are superseded by the owner's 2026-09-11 Home direction and RFC-BPR-0028, not passed; BPR-1017 (a new window's sign-in card, RFC-BPR-0024) was recorded outside this scope and is Done at `bfd927e7`; RFC-BPR-0002, RFC-BPR-0007, RFC-BPR-0010, RFC-BPR-0016, RFC-BPR-0018, RFC-BPR-0024, and RFC-BPR-0025 |
| [RFC-BPR-0027](RFC-BPR-0027-structured-diagnostic-logging-verbosity-privacy.md) | Structured Diagnostic Logging, Verbosity, and Privacy | Auto-Verified | Closed under owner amendment r3, 2026-09-27: the obsolete global canonical-order rule is removed; explicit RFC-BPR-0001/0002 dependencies are Auto-Verified. BPR-0601 records all nine product criteria and the three exact human Accept judgments. M1–M5 are landed; the RFC-0027 ledger preserves native developer, unpublished package and crash limits |
| [RFC-BPR-0028](RFC-BPR-0028-review-workbench-direction.md) | Review Workbench Direction: Overview, Epoch Line, Modalities, and Conversation | Auto-Verified | Closed 2026-11-20 by owner decision ("All, incl. notes check") to what shipped, the rest withdrawn; BPR-1021 and [BPR-2313](../issues/60-done/BPR-2313-resolve-superseded-and-shipped-rfcs.md). Owner-locked 2026-09-06; supersedes the RFC-BPR-0025 layout and RFC-BPR-0026 Home presentation where they conflict; Settings, explorers and file tree designs follow. 62 of 63 cards Done under plan `ux-redesign-pack-0028`. Open on 2026-09-24: closeout [BPR-1021](../issues/60-done/BPR-1021-close-rfc-0028.md) is under milestone `close-rfc-0028`; since 2026-11-16 it is Ready with its checks not yet run, BPR-0653 (the Windows title row) being Done by the owner's amendment to close on the 150% capture. The owner's verdicts of 2026-09-24 amended AC-01 to admit the review surface's entry rows between the strip and the epoch line (with the standalone design follow-up BPR-1106), accepted Qt's private Windows native interface, and withdrew BPR-0746's unobtainable AC1 and AC2 by amendment, so BPR-0746 is Done |
| [RFC-BPR-0029](RFC-BPR-0029-machine-independent-epoch-identity-update-history.md) | Machine-Independent Epoch Identity and Pull Request Update History | Auto-Verified | Closed 2026-09-23 by [BPR-0750](../issues/60-done/BPR-0750-close-rfc-0029.md) once RFC-BPR-0008 closed and its own dependencies RFC-BPR-0002, RFC-BPR-0003 and RFC-BPR-0017 were `Auto-Verified`. All nine criteria have direct evidence; the closing pass at `58a2d885` was 24/24 across core, host, provider, SQLite, migration, Qt and composed-application rows. Only evidenced update occurrences receive portable identities; incomplete history and unknown historical bases remain explicit; migration is lossless even where identity is unresolved. Supersedes RFC-BPR-0003 in part. The GHES-origin legacy catalogue is synthetic and the agent-process course is macOS-local |
| [RFC-BPR-0030](RFC-BPR-0030-dif-production-animation-revision.md) | Dif Production Animation Revision: Ten Registered Prop-Free Clips | Auto-Verified | Closed in canonical order by BPR-0769: the exact ten-clip production revision, provenance, deterministic regeneration, measured bounds, and bound art/derivative decisions pass after RFC-BPR-0006 |
| [RFC-BPR-0031](RFC-BPR-0031-dif-workbench-animation-integration.md) | Dif Workbench Integration: Profile Preferences, Bounded Qt Playback, and Truthful Cues | Auto-Verified | Closed after RFC-BPR-0030 by BPR-0769: accepted art is composed on Home and the explicit AI tools surface with profile preferences, bounded cues, focused native/rendered evidence, resource/core-only checks, and qualified memory observations. Owner amendment 2026-09-25 (placement only; criteria text kept): Dif leaves the conversations drawer and rests in the status bar's corner unless a screen gives him a prime spot, built by BPR-1209 |
| [RFC-BPR-0032](RFC-BPR-0032-calm-home-and-accounts-surfaces.md) | Calm Home and Accounts & Hosts: One Language for the Surfaces Before a Review | Auto-Verified | Imported 2026-09-13 from the owner's brief for later implementation, Home revised the same day after owner review; a presentation revision that implements the accepted RFC-BPR-0028 Settings and Home statements as one card per server and state-ordered Home panels with grouping, and records the owner's amendment placing Home's Group, State headers, Filter and refresh in the strip; RFC-BPR-0016, RFC-BPR-0018 and RFC-BPR-0028 |
| [RFC-BPR-0033](RFC-BPR-0033-profile-chooser-and-the-last-window.md) | Profile Chooser and the Last Window: Profiles Are a Menu, Not a Gate | Auto-Verified | Closed 2026-09-23 by [BPR-0782](../issues/60-done/BPR-0782-close-rfc-0033.md) once RFC-BPR-0024 was `Auto-Verified`. Closing the last window presents no chooser; macOS stays resident with its full menu bar, and Windows and Linux quit at exit 0 ([BPR-0798](../issues/60-done/BPR-0798-windows-native-empty-desktop-quit-evidence.md), [BPR-0799](../issues/60-done/BPR-0799-linux-native-empty-desktop-quit-evidence.md), and BPR-0817 under the owner-delegated amendment). The chooser is a sheet of rows. The closing recheck at `871c1185` passed 18/18 after [BPR-1035](../issues/60-done/BPR-1035-the-windowless-macos-menu-bar-drops-the-pull-request-menu.md) restored the windowless bar's Pull Request menu. The owner's 2026-09-16 verdicts stay bound to their candidates, and native activation was last observed unlocked at `a78eefcf` |
| [RFC-BPR-0034](RFC-BPR-0034-appearance-page-and-per-theme-colours.md) | Appearance Page and Per-Theme Colour Customisation | Auto-Verified | Closed 2026-09-22 by [BPR-0791](../issues/60-done/BPR-0791-close-rfc-0034.md) once RFC-BPR-0006 and RFC-BPR-0018 were `Auto-Verified`. The page is a theme strip, one-line rows with info-glyph popovers, a labelled preview and a colours card for the theme on screen, and the store keeps one customised palette per theme after a migration. The owner accepted the macOS candidate built from `ed2b3f14`, and the focused and end-to-end appearance courses pass again at `f06088b8`. The real macOS colour panel has no automated course, C1's two storage limitations stand, and C4's painter drift is standalone [BPR-0986](../issues/60-done/BPR-0986-paint-the-hunk-header-and-current-line-roles-in-the-review-panes.md). On 2026-09-24 the owner amended C5 from 47 offered roles to 45 (the two hunk-header roles leave the card, not the theme documents; BPR-0986 builds it) and rejected the panes' tab markers for Sublime Text's white-space model with a setting (BPR-1107) |
| [RFC-BPR-0035](RFC-BPR-0035-github-release-auto-updater.md) | GitHub Release Auto-Updater | Auto-Verified | Closed 2026-11-29 by [BPR-0912](../issues/60-done/BPR-0912-close-rfc-0035.md). The 12 updater, boundary and look rows pass on `main` at `048a92207`, and a live anonymous read of the pinned release routes passes, under the 2026-11-16 AC-03 amendment (public lease, no vault-backed private route). The signed Apple Silicon upgrade, timeout and recovery courses (M3, `b7e2df46`) and the M4 Cocoa menu row stand unchanged, and the owner updated in-app on 2026-11-23. Intel is not claimed: owner amendment r3 defers it to the nonblocking BPR-0950. BPR-2043 and BPR-2044 are open follow-up defects |
| [RFC-BPR-0036](RFC-BPR-0036-native-markdown-rendering.md) | Native Markdown Rendering for Review Content | Auto-Verified | Closed 2026-10-06 by [BPR-1299](../issues/60-done/BPR-1299-close-rfc-0036.md): technical implementation accepted at `a3ab46ee` on BPR-0917; dependencies RFC-BPR-0005, 0006 and 0008 Auto-Verified. The open-thread rendering BPR-1290 had dropped was restored in its v005 (`0a7f72068`); at `e16f78366` the 17 focused rows and the native Cocoa course pass and the conversation captures render. VoiceOver, physical input and Windows/Linux native qualification remain unclaimed. [Owner amendment 1](RFC-BPR-0036-native-markdown-rendering.md#owner-amendment-1--2026-10-16-github-parity) (2026-10-16, GitHub parity including a sanitised HTML subset) is complete: the owner accepted every visible construct on [BPR-1543](../issues/60-done/BPR-1543-markdown-github-parity-comments-breaks-alerts-footnotes.md) and [BPR-1544](../issues/60-done/BPR-1544-markdown-github-parity-details-html-emoji.md), both Done, without reopening the original acceptance. [Owner amendment 2](RFC-BPR-0036-native-markdown-rendering.md#owner-amendment-2--2026-10-16-fenced-code-as-github-draws-it) (2026-10-16, fenced code as GitHub draws it) is complete: the owner accepted language colours, diff blocks and suggested changes on [BPR-1562](../issues/60-done/BPR-1562-markdown-fenced-code-language-colouring.md), [BPR-1563](../issues/60-done/BPR-1563-markdown-diff-blocks.md) and [BPR-1564](../issues/60-done/BPR-1564-markdown-suggestion-blocks.md), all Done |
| [RFC-BPR-0037](RFC-BPR-0037-first-pr-review-workflow.md) | First-PR Review Workflow: Navigation, Source Loading and Conversations | Auto-Verified | Recorded 2026-12-07 by [BPR-2214](../issues/60-done/BPR-2214-record-rfc-0037-status-after-rfc-0028.md) on [BPR-0927](../issues/60-done/BPR-0927-close-rfc-0037.md)'s closeout evidence, every explicit dependency now Auto-Verified. Original technical closeout accepted at `e4096e05`; BPR-0934/AC-10 folder controls accepted at `a88c0d19` and landed on main by merge `0ddf929b`, with test-only correction `b6e14081`. Markdown remains separate under RFC-BPR-0036 |
| [RFC-BPR-0038](RFC-BPR-0038-native-package-release-security-qualification.md) | Native Package and Release Security Qualification | Proposed | Owner r4 successor to RFC0014: unchanged Blocked BPR0958–0962 retain all native/trust/license/privacy/security gaps; BPR0973 owns closeout after actual qualification and its explicit RFC0014 dependency |
| [RFC-BPR-0052](RFC-BPR-0052-review-workbench-scaffolding.md) | Review Workbench Scaffolding: Title Row, Review Bar, Folding Updates Line and Document Tabs | Auto-Verified | Closed 2026-11-20 by owner decision ("All, incl. notes check") to what shipped, the rest withdrawn; BPR-1135 and [BPR-2313](../issues/60-done/BPR-2313-resolve-superseded-and-shipped-rfcs.md). Registered 2026-09-24 from the owner's decision on [BPR-1106](../issues/60-done/BPR-1106-a-design-round-for-where-the-composition-entries-sit-in-the-review-chrome.md): ordered after RFC-BPR-0038 and before the review-tour pack, which builds on it; supersedes RFC-BPR-0028's chrome where they conflict and schedules RFC-BPR-0025's tabs; BPR-1129 to BPR-1134 are its slices and BPR-1135 owns the closeout. Owner amendment 2026-09-25: active now, ahead of canonical order ("The design session is complete, add RFC-BPR-0052 to the active work which should include BPR-1129 to BPR-1135"); decision `1d9104f8` originally held RFC-BPR-0039 to 0051 until RFC-BPR-0028 to 0038 close; the 2026-09-26 amendment below activates RFC-BPR-0039 to 0043 only. [Milestone plan](plans/rfc-bpr-0052-review-workbench-scaffolding/MILESTONES.md): BPR-1129, 1131 and 1134, then 1130, 1132 and 1133, then 1201 to 1207 (owner-approved plan amendment, 2026-09-25), then the closeout. On 2026-09-25 the owner answered all fourteen macOS questions on the m2 build (session 06ad5734): AC-03 amended to file before change, the tab strip amended (the plus activates its tab; tabs fill, shrink, then scroll), the kept-draft page and the Findings name rejected, and seven follow-up slices BPR-1201 to 1207 added before closeout; BPR-1206's width floor decided under the owner's delegation (Xcode's tabs). Owner amendment the same day on the second tray tab: it is the reviewer's private space for non-public notes and AI conversations and review feedback, promoted to drafts in Comments; its name (Notes), the thread controls' form and Dif's placement were decided under the owner's delegation, and BPR-1208 to 1210 join m2b |
| [RFC-BPR-0039](RFC-BPR-0039-manual-first-review-tour-authoring.md) | Manual-First Review Tour Authoring | Auto-Verified | Closed under [owner amendment r2](../verification/RFC-BPR-0039-0043.owner-closeout-r2.md), 2026-09-27, by [BPR-1016](../issues/60-done/BPR-1016-close-rfc-0043.md). Manual authoring and seven exact Mac candidates accepted; other stations remain Blocked BPR-1224; original 0036/0037 formal acceptance remains BPR-1226. |
| [RFC-BPR-0040](RFC-BPR-0040-github-native-tour-format-import-and-navigation.md) | GitHub-Native Tour Format, Import, and Navigation | Auto-Verified | Closed under [owner amendment r2](../verification/RFC-BPR-0039-0043.owner-closeout-r2.md), 2026-09-27, by [BPR-1016](../issues/60-done/BPR-1016-close-rfc-0043.md). Ordinary Markdown, exact links, cold import and navigation verified through production-port fixtures; live GitHub.com/GHES website courses remain Blocked BPR-1222/1223; original 0021/0022 acceptance remains BPR-1226. |
| [RFC-BPR-0041](RFC-BPR-0041-staged-tour-publication-and-recovery.md) | Staged Tour Publication and Recovery | Auto-Verified | Closed under [owner amendment r2](../verification/RFC-BPR-0039-0043.owner-closeout-r2.md), 2026-09-27, by [BPR-1016](../issues/60-done/BPR-1016-close-rfc-0043.md). Staging, exact submission, compatibility and recovery verified through production-port fixtures; all unqualified production Tour operations remain unavailable pending Blocked BPR-1222/1223. |
| [RFC-BPR-0042](RFC-BPR-0042-published-tour-maintenance-and-reconciliation.md) | Published Tour Maintenance and Reconciliation | Auto-Verified | Closed under [owner amendment r2](../verification/RFC-BPR-0039-0043.owner-closeout-r2.md), 2026-09-27, by [BPR-1016](../issues/60-done/BPR-1016-close-rfc-0043.md). Maintenance, conflict/restart, identity/reply preservation and cold reimport verified through production-port fixtures; real website continuation remains Blocked BPR-1222/1223. |
| [RFC-BPR-0043](RFC-BPR-0043-scoped-review-preparation-ai-assistance.md) | Scoped Review Preparation AI Assistance | Auto-Verified | Closed under [owner amendment r2](../verification/RFC-BPR-0039-0043.owner-closeout-r2.md), 2026-09-27, by [BPR-1016](../issues/60-done/BPR-1016-close-rfc-0043.md). Scoped writing, native undo/settings/process delivery and outline/adversarial policy verified; installed-provider/model evidence remains Blocked BPR-1225. |
| [RFC-BPR-0044](RFC-BPR-0044-headless-tour-runtime-and-terminal-cli.md) | Headless Tour Runtime and Terminal CLI | Auto-Verified | Closed 2026-11-20 by owner decision ("All, incl. notes check") to what shipped, the rest withdrawn; BPR-1071 and [BPR-2313](../issues/60-done/BPR-2313-resolve-superseded-and-shipped-rfcs.md). Imported 2026-09-23 from the pr-tour CLI extension pack; an AI-free `bpr tour` terminal frontend over the RFC-BPR-0039 to 0042 tour services, with no GUI or display requirement |
| [RFC-BPR-0045](RFC-BPR-0045-shared-local-tour-drafts-and-cross-interface-recovery.md) | Shared Local Tour Drafts and Cross-Interface Recovery | Auto-Verified | Closed 2026-11-20 by owner decision ("All, incl. notes check") to what shipped, the rest withdrawn; BPR-1071 and [BPR-2313](../issues/60-done/BPR-2313-resolve-superseded-and-shipped-rfcs.md). Imported 2026-09-23; one same-machine WIP draft shared by desktop, CLI and skill through a single profile owner; published tours recover from GitHub alone |
| [RFC-BPR-0046](RFC-BPR-0046-thin-pr-tour-agent-skill.md) | Thin pr-tour Agent Skill | Auto-Verified | Closed 2026-11-20 by owner decision ("All, incl. notes check") to what shipped, the rest withdrawn; BPR-1071 and [BPR-2313](../issues/60-done/BPR-2313-resolve-superseded-and-shipped-rfcs.md). Imported 2026-09-23; a thin `pr-tour` skill over `bpr tour` that uses the active agent and the RFC-BPR-0043 hooks, distributed through the shared skill workflow |
| [RFC-BPR-0047](RFC-BPR-0047-conventional-comment-semantics.md) | Conventional Comment Semantics and Lossless Recognition | Auto-Verified | Closed 2026-11-20 by owner decision ("All, incl. notes check") to what shipped, the rest withdrawn; BPR-1097 and [BPR-2313](../issues/60-done/BPR-2313-resolve-superseded-and-shipped-rfcs.md). Imported 2026-09-23 from the Conventional Comments pack; all twelve labels as optional public intent, recognized losslessly from raw Markdown and kept separate from resolution, defects and review verdicts |
| [RFC-BPR-0048](RFC-BPR-0048-feedback-authoring-native-github-integration.md) | Feedback Authoring and Native GitHub Review Integration | Auto-Verified | Closed 2026-11-20 by owner decision ("All, incl. notes check") to what shipped, the rest withdrawn; BPR-1098 and [BPR-2313](../issues/60-done/BPR-2313-resolve-superseded-and-shipped-rfcs.md). Imported 2026-09-23; optional label authoring through the shared draft, with native suggested changes, all three review decisions, private tracking and tour comments preserved |
| [RFC-BPR-0049](RFC-BPR-0049-label-counters-overview-settings.md) | Label Counters, Resolution-Aware Overview and Settings | Auto-Verified | Closed 2026-11-20 by owner decision ("All, incl. notes check") to what shipped, the rest withdrawn; BPR-1099 and [BPR-2313](../issues/60-done/BPR-2313-resolve-superseded-and-shipped-rfcs.md). Imported 2026-09-23; configurable per-label Overview columns over a disjoint root-conversation partition with catchall, unresolved-first and honest coverage |
| [RFC-BPR-0050](RFC-BPR-0050-feedback-ux-label-icon-design.md) | Feedback UX and Label Icon Design and Delivery | Auto-Verified | Closed 2026-11-20 by owner decision ("All, incl. notes check") to what shipped, the rest withdrawn; BPR-1100 and [BPR-2313](../issues/60-done/BPR-2313-resolve-superseded-and-shipped-rfcs.md). Imported 2026-09-23; a dedicated design workstream selects and delivers the compact controls and twelve label icons; no art is preselected |
| [RFC-BPR-0051](RFC-BPR-0051-convention-aware-hooks-cli-parity.md) | Convention-Aware Skill Hooks and Shared CLI Behavior | Auto-Verified | Closed 2026-11-20 by owner decision ("All, incl. notes check") to what shipped, the rest withdrawn; BPR-1101 and [BPR-2313](../issues/60-done/BPR-2313-resolve-superseded-and-shipped-rfcs.md). Imported 2026-09-23; default hooks teach the convention only when optional AI is invoked, and headless operations share the desktop's semantics |
| [RFC-BPR-0053](RFC-BPR-0053-review-cycles-domain-and-local-authority.md) | Review Cycles: Domain, Local Authority and Durable History | Auto-Verified | Closed 2026-10-04 by [BPR-1186](../issues/60-done/BPR-1186-close-rfc-0053.md): all ten criteria pass on the recorded evidence of BPR-1143–1147, 1152 and the later cards the [ledger](../verification/RFC-BPR-0053-0061.md) names, on macOS and both stations; no owner verdict needed. Windows compiles out the crash courses; no product surface removes a single cycle, and purge after a publication waits on BPR-1283; RFC-BPR-0001, RFC-BPR-0003 and RFC-BPR-0007 Retired 2026-11-20 with Review Cycles by owner decision ([BPR-2308](../issues/60-done/BPR-2308-retire-review-cycles-and-bpr-cycle.md)); local PR drafts (RFC-BPR-0108) replace it, and the RFC's Status section names what remains. |
| [RFC-BPR-0054](RFC-BPR-0054-workspace-source-capture-and-revision-material.md) | Workspace Source Capture and Immutable Revision Material | Auto-Verified | Closed 2026-10-04 by [BPR-1187](../issues/60-done/BPR-1187-close-rfc-0054.md): all ten criteria pass on the recorded evidence of BPR-1148–1152, 1162, 1183, 1184, 1244 and 1284 that the [ledger](../verification/RFC-BPR-0053-0061.md) names, on macOS and both stations, the junction escape observed on native Windows; no owner verdict needed. Windows prevents rather than detects root replacement; since closure a moved project is rebound only by a confirmed `bpr cycle rebind` or Rebind Folder (BPR-1279); RFC-BPR-0053, RFC-BPR-0003 and RFC-BPR-0004 Retired 2026-11-20 with Review Cycles by owner decision ([BPR-2308](../issues/60-done/BPR-2308-retire-review-cycles-and-bpr-cycle.md)); local PR drafts (RFC-BPR-0108) replace it, and the RFC's Status section names what remains. |
| [RFC-BPR-0055](RFC-BPR-0055-source-feedback-and-exact-suggested-edits.md) | Source Feedback, Provenance and Exact Suggested Edits | Auto-Verified | Closed 2026-10-06 by [BPR-1188](../issues/60-done/BPR-1188-close-rfc-0055.md) under the owner's dependency amendment of 2026-10-06 ("Amend and close (Recommended)"): it depends on what it uses (the BPR-1076 recognizer, the BPR-1082/1083 label controls and the native Markdown reader), not on the closure of RFC-BPR-0036, 0047 and 0048, which stay Proposed. All ten RC55 criteria pass on the recorded evidence the [ledger](../verification/RFC-BPR-0053-0061.md) names; RC55-07's native IME and clipboard were observed by the owner on macOS only. [Source and mapping](assets/bpr-review-cycles-v1.LIVE_IMPORT.md); [eleven-milestone plan](plans/bpr-review-cycles-v1/milestone-plan.json) Retired 2026-11-20 with Review Cycles by owner decision ([BPR-2308](../issues/60-done/BPR-2308-retire-review-cycles-and-bpr-cycle.md)); local PR drafts (RFC-BPR-0108) replace it, and the RFC's Status section names what remains. |
| [RFC-BPR-0056](RFC-BPR-0056-frozen-feedback-rounds-and-portable-handoffs.md) | Frozen Feedback Rounds and Portable Handoffs | Auto-Verified | Closed 2026-10-06 by [BPR-1189](../issues/60-done/BPR-1189-close-rfc-0056.md): all ten RC56 criteria pass on the recorded evidence of BPR-1158–1162, 1166, 1180, 1183 and 1272 that the [ledger](../verification/RFC-BPR-0053-0061.md) names, on macOS and both stations, with a fresh macOS selection of 30 rows and an adapter-parity negative control. RC56-04 has the owner's acceptance. No window or `bpr` command imports a bundle yet, so RC56-05's validation runs on the runtime's import path; RFC-BPR-0053, RFC-BPR-0054 and RFC-BPR-0055. [Source and mapping](assets/bpr-review-cycles-v1.LIVE_IMPORT.md); [eleven-milestone plan](plans/bpr-review-cycles-v1/milestone-plan.json) Retired 2026-11-20 with Review Cycles by owner decision ([BPR-2308](../issues/60-done/BPR-2308-retire-review-cycles-and-bpr-cycle.md)); local PR drafts (RFC-BPR-0108) replace it, and the RFC's Status section names what remains. |
| [RFC-BPR-0057](RFC-BPR-0057-local-iteration-responses-and-verification.md) | Local Iteration, Recipient Responses and Reviewer Verification | Auto-Verified | Closed 2026-10-06 by [BPR-1190](../issues/60-done/BPR-1190-close-rfc-0057.md): all ten RC57 criteria pass on the recorded evidence of BPR-1151, 1162–1166, 1169, 1181 and 1183 that the [ledger](../verification/RFC-BPR-0053-0061.md) names, on macOS and both stations, with a fresh macOS selection of 26 rows and a reused-response-identifier negative control. No row needed the owner's judgment; RFC-BPR-0053, RFC-BPR-0054, RFC-BPR-0055 and RFC-BPR-0056. [Source and mapping](assets/bpr-review-cycles-v1.LIVE_IMPORT.md); [eleven-milestone plan](plans/bpr-review-cycles-v1/milestone-plan.json) Retired 2026-11-20 with Review Cycles by owner decision ([BPR-2308](../issues/60-done/BPR-2308-retire-review-cycles-and-bpr-cycle.md)); local PR drafts (RFC-BPR-0108) replace it, and the RFC's Status section names what remains. |
| [RFC-BPR-0058](RFC-BPR-0058-headless-cycle-cli-and-portable-consumer-skill.md) | Headless Cycle CLI and Portable Consumer Skill | Auto-Verified | Closed 2026-10-06 by [BPR-1191](../issues/60-done/BPR-1191-close-rfc-0058.md) under the owner's dependency amendment of 2026-10-06 ("Amend and close (Recommended)"): it depends on what it uses (the BPR-1054 `bpr` runtime, the BPR-1057 trusted editor and the BPR-1061 owner channel), not on the closure of RFC-BPR-0044, 0045 and 0046 (Proposed then; closed 2026-11-20 by owner decision). All ten RC58 criteria pass on the recorded evidence the [ledger](../verification/RFC-BPR-0053-0061.md) names, on macOS and both stations; another OS user's refusal is read from the code, not observed, and the cross-interface IME ran offscreen. [Source and mapping](assets/bpr-review-cycles-v1.LIVE_IMPORT.md); [eleven-milestone plan](plans/bpr-review-cycles-v1/milestone-plan.json) Retired 2026-11-20 with Review Cycles by owner decision ([BPR-2308](../issues/60-done/BPR-2308-retire-review-cycles-and-bpr-cycle.md)); local PR drafts (RFC-BPR-0108) replace it, and the RFC's Status section names what remains. |
| [RFC-BPR-0059](RFC-BPR-0059-clean-pr-publication-and-cycle-continuity.md) | Clean PR Publication and Local Cycle Continuity | Auto-Verified | Closed 2026-10-06 by [BPR-1192](../issues/60-done/BPR-1192-close-rfc-0059.md): all ten RC59 criteria pass on the recorded evidence of BPR-1172–1178, 1244, 1273 and 1283 that the [ledger](../verification/RFC-BPR-0053-0061.md) names, on macOS and both stations, with a fresh macOS selection of 25 rows and an existing-pull-request negative control. Native publication is live-qualified on GitHub.com only (`MikeMarcin/BPR-Test`, from all three platforms); GHES is refused as `unsupported_host`, with no designated target. RC59-09's promotion split and RC59-10's reading are the owner's; RFC-BPR-0053, 0054, 0056, 0057, 0002, 0008 and 0039 to 0042. [Source and mapping](assets/bpr-review-cycles-v1.LIVE_IMPORT.md); [eleven-milestone plan](plans/bpr-review-cycles-v1/milestone-plan.json) Retired 2026-11-20 with Review Cycles by owner decision ([BPR-2308](../issues/60-done/BPR-2308-retire-review-cycles-and-bpr-cycle.md)); local PR drafts (RFC-BPR-0108) replace it, and the RFC's Status section names what remains. |
| [RFC-BPR-0060](RFC-BPR-0060-removable-agent-adapters-and-capability-isolation.md) | Removable Agent Adapters and Capability Isolation | Auto-Verified | Closed 2026-10-06 by [BPR-1193](../issues/60-done/BPR-1193-close-rfc-0060.md) under the owner's dependency amendment of 2026-10-06 ("Amend (Recommended)"): it depends on the RFC-BPR-0014 packaging drivers it uses (the BPR-0956 package graph, the BPR-0957 package audit and the BPR-0908 `tools/release.sh`), not on the closure of RFC-BPR-0038, which stays Proposed. All ten RC60 criteria pass on the recorded evidence of BPR-1147, 1179–1183 and 1185 that the [ledger](../verification/RFC-BPR-0053-0061.md) names, on macOS and both stations, with fresh macOS selections in a full graph (27 rows) and an agent-free, automation-off graph (13 rows) and cross-family negative controls. The Ubuntu 24.04 agent-free DEB is a recorded limit, shared with BPR-0961; the packages are unsigned local candidates, not release qualification. [Source and mapping](assets/bpr-review-cycles-v1.LIVE_IMPORT.md); [eleven-milestone plan](plans/bpr-review-cycles-v1/milestone-plan.json) Retired 2026-11-20 with Review Cycles by owner decision ([BPR-2308](../issues/60-done/BPR-2308-retire-review-cycles-and-bpr-cycle.md)); local PR drafts (RFC-BPR-0108) replace it, and the RFC's Status section names what remains. |
| [RFC-BPR-0061](RFC-BPR-0061-native-review-cycles-workbench-and-usability.md) | Native Review Cycles Workbench and Usability | Auto-Verified | Closed 2026-11-20 to what shipped and retired with Review Cycles by owner decision ([BPR-2308](../issues/60-done/BPR-2308-retire-review-cycles-and-bpr-cycle.md)); its workbench page shipped through plan `bpr-review-cycles-v1` and was removed, no closeout pass ran ([BPR-1194](../issues/60-done/BPR-1194-close-rfc-0061.md) Done, checklist withdrawn), and RFC-BPR-0037 left `depends_on`. [Source and mapping](assets/bpr-review-cycles-v1.LIVE_IMPORT.md); [eleven-milestone plan](plans/bpr-review-cycles-v1/milestone-plan.json) |
| [RFC-BPR-0062](RFC-BPR-0062-saved-repository-onboarding.md) | Saved Repository Onboarding from Home | Auto-Verified | Closed 2026-10-08 by BPR-1311: owner native macOS Accepts of frozen Home v003 and the in-place Repositories page (`873bd4b0b`); AC01/AC05/AC06 as amended by the owner; VoiceOver and Windows/Linux native not claimed |
| [RFC-BPR-0063](RFC-BPR-0063-resizable-overview-summary.md) | Taller, Resizable PR Overview Summary | Auto-Verified | Closed 2026-10-08 by BPR-1315: owner native macOS Accept of frozen v004 (`3e7376512`), focused rows rerun at `5136398e3`; VoiceOver and Windows/Linux native not claimed |
| [RFC-BPR-0064](RFC-BPR-0064-diagnostic-export-location.md) | User-Owned Default Folder for Diagnostic Exports | Auto-Verified | Closed 2026-10-08 by BPR-1318: product `ca51d5df7`, export courses replayed at `3836d3486`, owner native macOS chooser Accept; Windows/Linux native not claimed |
| [RFC-BPR-0065](RFC-BPR-0065-ghes-exact-file-comparison.md) | Restore Exact File Comparisons in the Real GHE Environment | Auto-Verified | Closed 2026-12-07 by [BPR-1323](../issues/60-done/BPR-1323-close-rfc-0065.md) under the owner's amendment dropping GHES qualification ("GHES runs are never going to be qualified on this public repo so there's no point in waiting for them. We just fix bugs as they are reported."): closed on the synthetic, fixture and local installed-tool evidence at `980c08873`; AC05 and the affected-installation parts of AC01, AC03, AC04 and AC06 are dropped, not passed. Registered 2026-10-07 under four-drafts-r1; [source and mapping](assets/bpr-four-drafts-v1.LIVE_IMPORT.md), [seven-milestone plan](plans/bpr-four-drafts-v1/milestone-plan.json) |

The 2026-09-04 daily-workbench registration accepts the design in RFC-BPR-0018
and RFC-BPR-0024 through RFC-BPR-0026, with implementation explicitly deferred.
The requested workstream order is **0018 → 0024 → 0025 → 0026** within the
canonical order above; it does not authorize bypassing earlier eligibility or
closeout gates. Start later with `$implement-rfc` for that exact sequence.
[[BPR-0592]] through [[BPR-0599]] are the unstarted entry/closeout pairs; the
later planning pass allocates additional bounded implementation cards as needed.
On 2026-09-23 that workstream is complete: RFC-BPR-0018, RFC-BPR-0024,
RFC-BPR-0025 and RFC-BPR-0026 are Auto-Verified for their reconciled scopes and
all eight entry and closeout cards are Done.

Owner direction, 2026-09-07: review and implement Claude's RFC-BPR-0028
redesign **and** the broader RFC-BPR-0018/0024/0025/0026 work. This explicitly
activates the post-pack implementation frontier in the requested order
0018 → 0024 → 0025 → 0026 on available targets. Reconcile existing 0028
implementation before adding new authority. Its superseding layout and Home
decisions remain authoritative; browser-style file tabs remain unscheduled.
Earlier dependency and target-native/human criteria still govern terminal
closeout. RFC statuses remain nonterminal while the entry inventories establish
bounded implementation cards and reuse relevant existing evidence.

The ownership split is Settings/direct sign-in/server management (0018), BPR
profile and window isolation/restoration (0024), independent browser-style
review tabs and fuzzy-filtered drawers (0025), and personal discovery/Home/URL
opening (0026). RFC-0018 initially binds the default environment; RFC-0024
extends it to one Settings window per BPR profile without a circular dependency.
The registration baseline and per-criterion not-run evidence are in each
closeout card. Accepted screenshots were design references, not runtime evidence.

The same registration moves the former `future/` RFCs into this directory.
Historical captured paths in immutable imported packs and answered review
evidence describe their original commits and are preserved as provenance;
live links and import destinations use the current paths. Moving a document
does not change its status or invalidate otherwise unchanged product evidence.

RFC-BPR-0016 and RFC-BPR-0017 address the same operator complaint by opposite
routes and are alternatives rather than companions. RFC-BPR-0017 records why
RFC-BPR-0016 is the stronger answer.

RFC-BPR-0018 adopts the interaction system of the product owner's
AllTheThings settings center while preserving BetterPullReview's typed domain
ownership. It is a presentation and preference-orchestration RFC, not authority
to copy unrelated AllTheThings settings or to centralize domain state.

RFC-BPR-0021 (Rejected by the owner on 2026-11-20) was the product owner's own request, accepted from a rendered
mockup on 2026-08-21 after two weeks recorded in [[BPR-0212]] without an RFC.
Its eligibility gate is unusual and deliberate: the design is complete but one
fact it rests on is unproven, because the review-thread selection this product
issues does not currently ask GitHub for a comment's commit. The RFC records
that as requiring probe evidence rather than assuming it, since the same datum
must also be readable unauthenticated for RFC-BPR-0017 and identically on GHES
3.18 for the fixture-security contract.

RFC-BPR-0019 and RFC-BPR-0020 are the ordered Dif mascot program. RFC-BPR-0019
creates the original, provenance-complete BPR asset and clip contract;
RFC-BPR-0020 defines their original Qt workbench composition, now closed through
the accepted RFC-BPR-0030/0031 successor implementation. The product owner's Nib bootstrap contributes process
guidance only. Neither RFC authorizes importing Nib, Mel, AllTheThings art or
code, foreign animation architecture, or mascot-authored review conclusions.

RFC-BPR-0030 and RFC-BPR-0031 are the imported ten-clip Dif revision and
workbench integration. They partially supersede the earlier Dif contracts only
for their explicit deltas. Their [source pack and live ID
mapping](assets/bpr-dif-integration-v1.LIVE_IMPORT.md) and [adopted six-milestone
plan](plans/bpr-dif-integration-v1/milestone-plan.json) retain the source and
execution order. At import all eighteen cards were Backlog and both RFCs were
Proposed. BPR-0769 now records their dependency-ordered `Auto-Verified`
closeout without rewriting the immutable imported packet.

RFC-BPR-0052 is the review workbench's scaffolding, from the owner's design
session on [BPR-1106](../issues/60-done/BPR-1106-a-design-round-for-where-the-composition-entries-sit-in-the-review-chrome.md)
(2026-09-24). It has a calm title row with the modality at its right, and a
review bar that holds the active tab's controls and Compose review and
Comment. Below the bar is an Updates line that folds, and RFC-BPR-0025's
document tabs fill the comparison's header. Asked where it should live, the
owner chose an RFC of its own. It stands after RFC-BPR-0038 and before the
review-tour pack, whose tour tab and Conventional Comments labels fill places
it draws. RFC-BPR-0028 closes on what it built. On 2026-09-25 the owner
made it active work ahead of that order ("The design session is complete,
add RFC-BPR-0052 to the active work which should include BPR-1129 to
BPR-1135"); the amendment is recorded in the RFC's status section and
names this RFC alone.

RFC-BPR-0039 through RFC-BPR-0043 are the imported review-tour pack: an
author-prepared guided review whose published form is ordinary GitHub comments,
usable by reviewers who never open BPR. The manual lifecycle (RFC-BPR-0039 to
0042) precedes the optional AI assistance of RFC-BPR-0043. Their [source pack and
live ID mapping](assets/bpr-review-tour-v1.LIVE_IMPORT.md) and [adopted
eight-milestone plan](plans/bpr-review-tour-v1/milestone-plan.json) retain the
source and execution order. The original import left all twenty-six cards in
Backlog and all five RFCs Proposed; BPR-1016 owns the single ordered closeout.
The 2026-09-26 implementation mandate and current intake baseline are recorded
in the [pack ledger](../verification/RFC-BPR-0039-0043.md).

RFC-BPR-0044 through RFC-BPR-0046 are the imported pr-tour CLI extension pack,
additive to the review-tour pack: a headless `bpr tour` terminal frontend, one
local tour draft shared across desktop, CLI and skill, and a thin `pr-tour`
agent skill that calls the CLI. They reuse the RFC-BPR-0039 to 0043 contracts
rather than reauthoring them. Their [source pack and live ID
mapping](assets/bpr-pr-tour-cli-extension-v1.LIVE_IMPORT.md) and [adopted
six-milestone plan](plans/bpr-pr-tour-cli-extension-v1/milestone-plan.json)
retain the source and execution order. Import leaves all twenty cards in Backlog
and all three RFCs Proposed; BPR-1071 owns the single ordered closeout.

RFC-BPR-0047 through RFC-BPR-0051 are the imported Conventional Comments pack,
ordered after the review-tour pack and its pr-tour CLI extension: all twelve
Conventional Comments labels as optional, lossless review intent; authoring that
keeps native suggested changes and review decisions first-class; resolution-aware
per-label Overview counters; a dedicated compact UX and label-icon design
workstream; and convention-aware default hooks with shared CLI behavior. Their
[source pack and live ID
mapping](assets/betterpullreview-conventional-comments-rfc-pack-v1.LIVE_IMPORT.md)
and [adopted eight-milestone
plan](plans/betterpullreview-conventional-comments-rfc-pack-v1/milestone-plan.json)
retain the source and execution order. Import leaves all twenty-seven cards in
Backlog and all five RFCs Proposed; BPR-1097 to BPR-1101 close them one per RFC
in canonical order.

Owner decision, 2026-09-24 (attended session `cbd48b91000b00f1e72e1ad62c7c384c`,
candidate `RFC-0039-0051-start-v001`, decision `1d9104f8`, 19:17:30Z): asked
whether to start the imported packs now, RFC-BPR-0039 first and then in
canonical order through RFC-BPR-0051, the owner selected, verbatim, "Not yet:
finish RFC-0028 to RFC-0038 first", with an empty note. This held
RFC-BPR-0039 to RFC-BPR-0051 in Backlog pending RFC-BPR-0028 through
RFC-BPR-0038 closure.

Owner amendment, 2026-09-26: "$implement-rfc RFC-BPR-0039–0043 and land it
on main after each milestone". This authorizes the review-tour pack's feature
work now and supersedes the start hold for RFC-BPR-0039 through RFC-BPR-0043
only. Follow its eight authored milestones and integrate each accepted
milestone on local main before assigning the next. The start hold still
applies to RFC-BPR-0044 through RFC-BPR-0051. Formal dependency-ordered
closure, required human/native/server evidence and the existing remote-effect
boundary remain in force; this amendment supplies no acceptance verdict.

Owner closeout amendment r2, 2026-09-27: “Just close and land it on main anyways,
can file the GHE stuff as blocked follow-ups.” This accepts the verified
RFC-BPR-0039–0043 implementation and seven exact Mac candidates. The
[r2 mandate](../verification/RFC-BPR-0039-0043.owner-closeout-r2.md) transfers
GitHub.com live qualification to BPR-1222, GHES to BPR-1223, remaining native
stations to BPR-1224, installed-provider/model evidence to BPR-1225 and formal
RFC-0021/0022/0036/0037 predecessor acceptance to BPR-1226. Those standalone cards
are Blocked; the original predecessor RFCs remain Proposed/Deferred. Other
explicit dependencies and all unavailable production capability flags remain.
The r1 start hold for RFC-BPR-0044–0051 remains outside this amendment.

Owner release, 2026-10-05 (chat): "I dont know what the RFC-0044–0051 hold
is so go lift it". This lifts the 2026-09-24 start hold for RFC-BPR-0044
through RFC-BPR-0051. Their cards may start in dependency order. Explicit
dependencies, required human, native and server evidence, and the
remote-effect boundary remain in force; the release supplies no acceptance
verdict.

RFC-BPR-0032, RFC-BPR-0033 and RFC-BPR-0034 are the imported shell-surfaces pack: the owner's
2026-09-13 verdict that Settings' Accounts & hosts page, Home and the profile
chooser are cluttered, that the chooser must stop appearing when the last
window closes, and, in the same day's review, that the Appearance page should
follow and each theme should keep its own colours. The first two are presentation
and composition revisions that implement
the accepted RFC-BPR-0028 Settings and Home statements and RFC-BPR-0018's row
language; they change no credential, provider, publication, queue, navigation,
profile-identity or runtime-ownership authority; RFC-BPR-0034 adds one domain change,
one customised palette per theme, with a store migration. Their [source pack and live ID
mapping](assets/bpr-shell-surfaces-v1.LIVE_IMPORT.md), [design
reference](assets/bpr-shell-surfaces-v1/design/shell-surfaces-v1.html) and
[adopted five-milestone plan](plans/bpr-shell-surfaces-v1/milestone-plan.json)
retain the source and execution order. Import leaves all seventeen cards in
Backlog and the three RFCs Proposed; the three closeouts are independent of each other.

On 2026-09-16 the owner reviewed the shipped macOS build and returned seventeen
verdicts through the attended-review workflow: sixteen acceptances and one
rejection, that closing the last window closes the menu bar, which is now
[BPR-0796](../issues/60-done/BPR-0796-keep-the-macos-menu-bar-when-the-last-window-closes.md).
They reviewed the fixed build the same day and rejected that too — "it stays
running in the bottom dock but not in the top menu bar" — which turned out to be
about which application owns the menu bar rather than about which menus are on
it, and which needed no further change to `src/`. The eighteenth verdict and its
adjudication are on that card. On the same day they answered the replacement
candidate `bpr-0796-empty-desktop-menu-bar-activation` with `accept` and the note
"I don't care about this right now. move on." — the nineteenth verdict, bound to
the fixed build's own digest. The attended gate B5 names is therefore cleared;
the note closes the question rather than reporting a fresh observation, and the
card says so.
RFC-BPR-0034 closed on 2026-09-22. Its own criteria were already met and its
closeout rows complete, and its only gate was RFC-BPR-0018. [BPR-0791](../issues/60-done/BPR-0791-close-rfc-0034.md)
records the recheck at the closing head. RFC-BPR-0032 closed on 2026-12-12.
[BPR-0781](../issues/60-done/BPR-0781-close-rfc-0032.md)
records the original checks and owner verdicts. Its remaining dependencies,
RFC-BPR-0018 and RFC-BPR-0028, are now Auto-Verified.
RFC-BPR-0033 closed on
2026-09-23. Its recorded gate, RFC-BPR-0024, is `Auto-Verified`, and
[BPR-0782](../issues/60-done/BPR-0782-close-rfc-0033.md) records the recheck of
its closeout rows at the closing head `871c1185`. That recheck first found the
windowless macOS menu bar missing the Pull Request menu that BPR-0990 had added
to the window's bar, which [BPR-1035](../issues/60-done/BPR-1035-the-windowless-macos-menu-bar-drops-the-pull-request-menu.md)
fixed. [BPR-0817](../issues/60-done/BPR-0817-a-linux-close-exits-1-when-the-app-created-its-data-folder-group-writable.md),
which is associated with it, is Done. On 2026-09-23 the owner delegated its
two questions to its implementer, and the decisions are recorded as an
owner-delegated amendment on the card and in RFC-BPR-0033. A refused agent
workspace recovery now leaves an orderly Linux quit at exit 0, and the refusal
is stated at Home in the window's status bar. Both were observed on WSLg. B5's
attended clause is answered. The defect behind the
first rejection is fixed — the windowless menu bar now carries the same menus a
window's bar carries — and B1's macOS half and B2's native half are met on the
fixed build. The first console in this pack that was unlocked closed most of what
had been left to a person: the windowless bar is photographed and is the same
image as the windowed one, and the Dock tile, ⌘N, the Profiles menu and Quit were
all exercised on the real screen. What had been left to the owner — whether
the application was the front one when they closed that window — was put to them
on a replacement candidate bound to the same digest, and they closed the question
rather than answering it on its merits. The Windows and Linux halves of B1 were
later observed on target-native stations and pass for a fresh data root, on
[BPR-0798](../issues/60-done/BPR-0798-windows-native-empty-desktop-quit-evidence.md)
and
[BPR-0799](../issues/60-done/BPR-0799-linux-native-empty-desktop-quit-evidence.md).
[BPR-0782](../issues/60-done/BPR-0782-close-rfc-0033.md)'s B1 row and closing
section now record them.

RFC-BPR-0022 and RFC-BPR-0023 were reconciled and imported together on
2026-09-04 with implementation explicitly deferred. The off-hunk pack retains
0022; the private-thread pack was renumbered to 0023. RFC-BPR-0022 owns semantic
line publication and native/file-permalink compatibility through RFC-BPR-0008.
RFC-BPR-0023 owns private turns, honest provenance, composition, and local
lineage; Squash to Draft stays local and Publish stays separate. Their shared
publication cards consume one logical receipt and distinguish approved prose
from the permalink-prefixed public body. RFC-BPR-0021 keeps the general
historical comment/revision join. The imported pack prompts and earlier
frontier language grant no implementation authority. On 2026-09-26 the owner
explicitly activated RFC-BPR-0022 implementation and main integration, then
RFC-BPR-0023 implementation, plan revision and milestone integration under mandate
r1. The RFC-0023 [live audit](../verification/RFC-BPR-0023-live-audit.md) preserves
the earlier import boundary as history. RFC-0023 amendment r2 moves the M2
authority-boundary review to one capability-critical independent review of the
final integrated candidate at M10/BPR-0591 and directs implementation to continue.
Explicit dependencies and all eighteen feature criteria remain in force; final
independent review was supplied at M10, its findings resolved, and BPR-0591
closed the RFC on 2026-09-27 with designated publication evidence.

RFC-BPR-0027 records the owner's request for useful local diagnostic logging,
Standard/Verbose detail and privacy/export controls inspired by AllTheThings.
Quill v13.0.0 supplied the original foundation in [[BPR-0602]], after [[BPR-0600]]
planning. Mandate r2 activated the full advanced implementation, now qualified
through BPR-1215–1219 with all three owner judgments accepted at cursor34.
[[BPR-0603]] records aggregate acceptance; [[BPR-0601]] closes the RFC after
the owner removed the global ordering rule in amendment r3. Exact native, package
and crash limits remain in the
[verification ledger](../verification/RFC-BPR-0027.md). No live-run authority
or release approval is granted by this acceptance.

RFC-BPR-0029 is the owner's own request. It grew from the RFC-BPR-0028 epoch
line he rejected in v008: an epoch is an update to the pull request, and its
identity is the same on every machine. Asked whether that should amend the
closed RFC-BPR-0003 or stand alone, he answered "It's own rfc" on 2026-09-12. Its
design is [[BPR-0743]]'s design pass. The owner answered its asks and
accepted the revised proposal on 2026-09-12 under mandate r17; [[BPR-0743]]
built it, and [[BPR-0750]] closed it `Auto-Verified` on 2026-09-23. It
supersedes RFC-BPR-0003 in part, in the two respects RFC-BPR-0003's own note
names, and RFC-BPR-0003 is not reopened.

RFC-BPR-0022 mandate r3 permits its closeout ahead of Deferred RFC-BPR-0020 and
RFC-BPR-0021 once its remaining acceptance passes. The
[exact owner decision](../issues/_checkpoints/BPR-0575/m4-r3-amendments.md)
changes only that ordering. Actual fallback, GET-only recovery and the accepted
GitHub-only reply course are observed. Mandate r4 accepts app-closed continuity
and fresh-host reconstruction for AC-10, with actual desktop uninstall still
unobserved, and explicitly substitutes owner acceptance for independent review
of source `0f3188093`. The [current ledger](../verification/RFC-BPR-0022.md)
records Auto-Verified closeout and the retained native-success/platform limits.

Owner amendment, 2026-10-06: RFC-BPR-0055 depends on what it uses, not on
the closure of RFC-BPR-0036, 0047 and 0048. Asked in chat whether to close it
under a dependency amendment or wait for those three closeouts, the owner
answered "Amend and close (Recommended)". What it uses has landed: the shared
label recognizer [[BPR-1076]] of RFC-BPR-0047, the label authoring controls
[[BPR-1082]] and [[BPR-1083]] of RFC-BPR-0048, and the native Markdown reader
of RFC-BPR-0036. Its `depends_on` keeps RFC-BPR-0053 and 0054, and the RFC's
own amendment section records the rest. RFC-BPR-0036, 0047 and 0048 are not
closed by this amendment and stay open on their own cards.

Owner amendment, 2026-10-06: RFC-BPR-0058 depends on what it uses, not on
the closure of RFC-BPR-0044, 0045 and 0046. Asked in chat whether to amend
its dependency and close it on its own evidence, the owner answered "Amend and
close (Recommended)". What it uses has landed: the non-GUI `bpr` runtime
[[BPR-1054]] and the trusted external editor [[BPR-1057]] of RFC-BPR-0044, and
the profile-owner channel [[BPR-1061]] of RFC-BPR-0045. It uses nothing of
RFC-BPR-0046 at run time. Its `depends_on` keeps RFC-BPR-0053, 0056 and 0057,
and the RFC's own amendment section records the rest. RFC-BPR-0044, 0045 and
0046 are not closed by this amendment and stay open on [[BPR-1071]].

Owner amendment, 2026-10-06: RFC-BPR-0060 depends on the RFC-BPR-0014
packaging drivers it uses, not on the closure of RFC-BPR-0038. Asked in chat
whether to amend its dependency and close it on its own evidence, the owner
answered "Amend (Recommended)". What it uses has landed: the package graph
[[BPR-0956]], the package audit [[BPR-0957]] and the macOS release path
[[BPR-0908]], all of RFC-BPR-0014, which is Auto-Verified. It uses nothing of
RFC-BPR-0038's release qualification. Its `depends_on` keeps RFC-BPR-0053,
0056, 0057, 0058, 0011 and 0014, and the RFC's own amendment section records
the rest. RFC-BPR-0038 is not closed by this amendment and stays open on
[[BPR-0973]].

Owner amendment, 2026-10-06: RFC-BPR-0061 does not depend on RFC-BPR-0050.
Asked in chat about its dependencies on RFC-BPR-0050, 0052 and 0037, the owner
answered "Amend 0050, do BPR-0653". The cycle page uses none of RFC-BPR-0050's
label controls, marks or settings. Its `depends_on` keeps RFC-BPR-0053 to 0057,
0052 and 0037, and the RFC's own amendment section records the rest.
RFC-BPR-0050 is not closed by this amendment and stays open on [[BPR-1100]].
RFC-BPR-0052 and 0037 are expected to close in order after RFC-BPR-0028, whose
closeout [[BPR-1021]] waits on [[BPR-0653]]'s Windows title row at 100% display
scale, which the owner looks at in person on JaegAW. Superseded 2026-11-20: Review Cycles were
retired ([[BPR-2308]]), RFC-BPR-0061 closed to what shipped and RFC-BPR-0037
left its `depends_on`.

## Authored Home separation

| RFC | Title | Status | Depends on |
|---|---|---|---|
| [RFC-BPR-0066](RFC-BPR-0066-home-authored-pull-requests.md) | Separate authored pull requests on Home | Auto-Verified | RFC-BPR-0010, RFC-BPR-0026 |

## Draft status on Home

| RFC | Title | Status | Depends on |
|---|---|---|---|
| [RFC-BPR-0067](RFC-BPR-0067-home-draft-pull-requests.md) | Make draft pull requests obvious on Home | Auto-Verified | RFC-BPR-0010, RFC-BPR-0026, RFC-BPR-0066 |

Closed under mandate `home-draft-r1` by [[BPR-1389]] after AC01–AC04 and
the `home-draft-v1/draft-home` milestone exits passed. The
[verification ledger](../verification/RFC-BPR-0067.md) binds the accepted
product candidate `f170654e6`, passing runtime checks and the owner’s Accept
of frozen candidate `bpr1389-home-draft-v001`. Historical RFC0032 A8 and
separate platform/release obligations retain their scope.

## Merge gates and review waiting

| RFC | Title | Status | Depends on |
|---|---|---|---|
| [RFC-BPR-0069](RFC-BPR-0069-reviewers-and-merge-requirements.md) | Show pending reviewers, code-owner teams and merge requirements | Auto-Verified | RFC-BPR-0068 |
| [RFC-BPR-0068](RFC-BPR-0068-inspect-commit-checks.md) | Inspect commit checks and their failures in Overview | Auto-Verified | — |
| [RFC-BPR-0070](RFC-BPR-0070-preserve-home-waiting.md) | Keep authored pull requests waiting on others visible on Home | Auto-Verified | RFC-BPR-0069, RFC-BPR-0066 |
| [RFC-BPR-0071](RFC-BPR-0071-remember-cli-connections.md) | Remember the chosen GitHub CLI connection across launches | Auto-Verified | None |

| [RFC-BPR-0072](RFC-BPR-0072-cpp-identifier-context.md) | Context-aware C++ namespace and enum highlighting | Auto-Verified | RFC-BPR-0006, RFC-BPR-0034 |

| [RFC-BPR-0073](RFC-BPR-0073-smooth-diff-touchpad-panning.md) | Smooth diff touchpad panning without accidental vertical steps | Auto-Verified | RFC-BPR-0004, RFC-BPR-0005 |

| [RFC-BPR-0074](RFC-BPR-0074-header-source-navigation.md) | Jump between a review’s header and source files | Auto-Verified | — |

| [RFC-BPR-0076](RFC-BPR-0076-file-change-navigation-enters-review.md) | File and change navigation enters Review | Auto-Verified | — |

| [RFC-BPR-0075](RFC-BPR-0075-title-row-publication.md) | Refresh the review title row when accepted content arrives | Auto-Verified | — |

## Find and Find in Files

| RFC | Title | Status | Depends on |
|---|---|---|---|
| [RFC-BPR-0077](RFC-BPR-0077-find-and-find-in-files.md) | Find in the current pane and across a pull request | Auto-Verified | — |

Imported under `find-and-find-in-files-v1-r1`; [source and mapping](assets/find-and-find-in-files-v1.LIVE_IMPORT.md) and [authored five-milestone plan](plans/find-and-find-in-files-v1/milestone-plan.json). [[BPR-1419]] is Ready; [[BPR-1424]] owns the complete original AC01–AC08 closeout. Import supplies no implementation or acceptance evidence.

## Strict CLI account credentials and ordinary publication

| RFC | Title | Status | Depends on |
|---|---|---|---|
| [RFC-BPR-0078](RFC-BPR-0078-strict-cli-account-credentials.md) | Use the chosen GitHub CLI account without credential fallback | Auto-Verified | None |
| [RFC-BPR-0079](RFC-BPR-0079-remove-cli-publication-warning.md) | Publish through the chosen CLI account without a second warning popup | Auto-Verified | RFC-BPR-0078 |

Owner mandate `strict-cli-publication-r1` selects this order. [Import and provenance](assets/strict-cli-account-publication-v1.LIVE_IMPORT.md); [plan](plans/strict-cli-account-publication-v1/milestone-plan.json). Historical tokenless and per-write-warning evidence retains its original scope.

| RFC | Title | Status | Depends on |
|---|---|---|---|
| [RFC-BPR-0081](RFC-BPR-0081-cpp-identifier-parser-evaluation.md) | Evaluate a mature parser for C++ identifier refinement | Auto-Verified | RFC-BPR-0072 |

Mandate `cpp-identifier-parser-evaluation-r1` adopts RFC-DRAFT-0021. [Import and provenance](assets/cpp-identifier-parser-evaluation-v1.LIVE_IMPORT.md); [plan](plans/cpp-identifier-parser-evaluation-v1/milestone-plan.json).

## Hashing replacement

| RFC | Title | Status | Depends on |
|---|---|---|---|
| [RFC-BPR-0080](RFC-BPR-0080-hashing-replacement.md) | Evaluate and replace the hand-written SHA-1 and SHA-256 | Auto-Verified | None |

[Import and provenance](assets/hashing-replacement-v1.LIVE_IMPORT.md); [plan](plans/hashing-replacement-v1/milestone-plan.json). Q1 to Q3 are unanswered owner questions.

## Diff engine evaluation

| RFC | Title | Status | Depends on |
|---|---|---|---|
| [RFC-BPR-0082](RFC-BPR-0082-diff-engine-evaluation.md) | Evaluate replacing the hand-written diff engine | Auto-Verified | RFC-BPR-0004 |

Mandate `diff-engine-evaluation-r1` adopts RFC-DRAFT-0018. [Import and provenance](assets/diff-engine-evaluation-v1.LIVE_IMPORT.md). Q1 (LGPL xdiff as its own shared library) and Q2 (rapidfuzz-cpp, and dtl for per-line intraline comparison) were answered Accept on 2026-10-13; linked xdiff ([[BPR-1485]]), rapidfuzz-cpp ([[BPR-1480]]) and dtl ([[BPR-1481]], render set accepted, AC06) are adopted. Closed 2026-12-08 by [BPR-1470](../issues/60-done/BPR-1470-close-rfc-0082.md): AC01–AC07 pass, macOS measured and Linux ([[BPR-1468]]) and Windows ([[BPR-1469]]) qualified with byte-identical equivalence output. Q3 (results that depend on the installed Git) stays unanswered and blocks only the rejected P shapes.

## Git metadata readers

| RFC | Title | Status | Depends on |
|---|---|---|---|
| [RFC-BPR-0083](RFC-BPR-0083-git-metadata-readers.md) | Evaluate replacements for the hand-written Git metadata readers | Auto-Verified | RFC-BPR-0054 |

Mandate `git-metadata-readers-r1` adopts RFC-DRAFT-0019. [Import and provenance](assets/git-metadata-readers-v1.LIVE_IMPORT.md); [plan](plans/git-metadata-readers-v1/milestone-plan.json). The owner answered Q2 (a) on 2026-10-13; Q3 was never asked, because no candidate reached it. Closed 2026-12-08 by [BPR-1464](../issues/60-done/BPR-1464-close-rfc-0083.md): AC01–AC07 pass, K kept for every component, K's canary course passed on macOS, Linux and Windows.

## Inline images in Markdown bodies

| RFC | Title | Status | Depends on |
|---|---|---|---|
| [RFC-BPR-0084](RFC-BPR-0084-inline-markdown-images.md) | Show images in descriptions and comments the way GitHub does | Auto-Verified | Closed 2026-10-16 by [BPR-1550](../issues/60-done/BPR-1550-close-rfc-0084.md): live course on MikeMarcin/BPR-Test#73, owner accepted in attended session 8a5e3c24; owner amendment 1 adds SVG (QtSvg), WebP (qtimageformats' qwebp, libwebp) and the Load images preference (BPR-1554 to BPR-1556). Depends on RFC-BPR-0036 |

Mandate `inline-markdown-images-r1` adopts RFC-DRAFT-0022 (owner decision 2026-10-16, overriding RFC-BPR-0036's no-automatic-image-fetch rule for image references only). [Import and provenance](assets/inline-markdown-images-v1.LIVE_IMPORT.md); [plan](plans/inline-markdown-images-v1/milestone-plan.json). Q1 (SVG), Q2 (WebP) and Q3 (a load-images preference) are open owner questions with recorded defaults.

## Drawer design system

| RFC | Title | Status | Depends on |
|---|---|---|---|
| [RFC-BPR-0085](RFC-BPR-0085-drawer-design-system.md) | One drawer design system: Notes, Tours, Agent, Compose review and the Overview's Status | Auto-Verified | Closed 2026-10-24 by [BPR-1595](../issues/60-done/BPR-1595-close-rfc-0085.md): the milestones' courses and the owner's accept of every milestone's frozen build; AC08's clipping course in the four themes at three scales after [BPR-1757](../issues/60-done/BPR-1757-drawer-surfaces-keep-their-words-at-every-width.md)'s layout repairs. Depends on None |

Mandate `drawer-design-system-r1` adopts RFC-DRAFT-0023 as decided by the owner in attended session 9b6359b5 (BPR-1574). [Import and provenance](assets/drawers-and-agent-redesign-v1.LIVE_IMPORT.md); [plan](plans/drawer-design-system-v1/milestone-plan.json).

## Insights window

| RFC | Title | Status | Depends on |
|---|---|---|---|
| [RFC-BPR-0086](RFC-BPR-0086-insights-window.md) | Insights: what BetterPullReview costs, and what you've reviewed | Auto-Verified | None |

Mandate `insights-window-v1-r3` closes the available implementation: r2 retains official Qt and defers unsupported exact child CPU; r3 explicitly bypasses the full idle hour for this pack and preserves it for later release qualification. No measured idle-budget or Windows/Linux native pass is implied. [Verification and release obligation](../verification/RFC-BPR-0086.md); [import and provenance](assets/insights-window-v1.LIVE_IMPORT.md); [plan](plans/insights-window-v1/milestone-plan.json).

## Shared action buttons

| RFC | Title | Status | Depends on |
|---|---|---|---|
| [RFC-BPR-0087](RFC-BPR-0087-shared-action-buttons.md) | Carry the Overview button treatment through the app | Auto-Verified | Closed 2026-10-22 by [BPR-1662](../issues/60-done/BPR-1662-close-rfc-0087.md): AC02 to AC05 on the rebased candidate through the focused suites and the four-theme style and scale matrix, and the owner's Accept of AC01's look on a frozen build. No dependencies |

Owner mandate `shared-action-buttons-r1` and the later disk-cleanup steering
authorized the planned rollout on a Codex branch; on 2026-10-22 the owner
directed it taken over, and it was rebased onto main with main's newer button
surfaces brought in or retained with reasons. AC02 to AC05 pass on the
rebased candidate, and the owner accepted AC01's look on a frozen build
(session `053ec09c3451efe1c5ae725858a177fd`, closed). Native Windows and Linux
desktops are not claimed. [Takeover and evidence](../verification/RFC-BPR-0087.md#takeover-onto-main--2026-10-22).
[Import](assets/shared-action-buttons-v1.LIVE_IMPORT.md);
[plan](plans/shared-action-buttons-v1/milestone-plan.json).

## Qt 6.12 dependency upgrade

| RFC | Title | Status | Depends on |
|---|---|---|---|
| [RFC-BPR-0088](RFC-BPR-0088-qt-6-12.md) | Upgrade the pinned Qt runtime to 6.12.0 | Auto-Verified | None |

Owner mandate `qt-6-12-r2`. [Plan](plans/qt-6-12-v1/milestone-plan.json);
[verification](../verification/RFC-BPR-0088.md). Native/package release
qualification remains a separate obligation.

## Commit filters and generated files

| RFC | Title | Status | Depends on |
|---|---|---|---|
| [RFC-BPR-0089](RFC-BPR-0089-commit-scoped-review-and-generated-files.md) | Filter a pull request's review by its commits and set generated files aside | Auto-Verified | Closed 2026-10-21 by [BPR-1708](../issues/60-done/BPR-1708-close-rfc-0089.md): fixture courses through the shipped composition and live courses and measurements on MikeMarcin/BPR-Test #109 to #118. Depends on RFC-BPR-0003, RFC-BPR-0004, RFC-BPR-0007, RFC-BPR-0022, RFC-BPR-0029 |

Drafted 2026-10-20 from the owner's report of a change, its regeneration and
follow-ups in separate commits. Revision r2 (2026-10-21) follows the owner's
direction: a Commits tab beside Status whose multi-select context-menu filters
drive the file tree and navigation. Revision r3 records the owner's answers to
Q1 to Q4 (2026-10-21, session recorded on the RFC); no owner question remains
open. Implemented in M1 to M4 and BPR-1688. A filtered line GitHub cannot
resolve is refused before Publish rather than offered RFC-BPR-0022's file
comment (BPR-1706); Windows and Linux are unmeasured.

## Suggest change in pull request review

| RFC | Title | Status | Depends on |
|---|---|---|---|
| [RFC-BPR-0090](RFC-BPR-0090-in-pane-suggest-change-for-pull-requests.md) | Suggest change edits the selected head lines in place in pull request review | Auto-Verified | Closed 2026-10-21 by [BPR-1730](../issues/60-done/BPR-1730-close-rfc-0090.md): fixture courses through the shipped composition, the live course and Commit suggestion measurement on MikeMarcin/BPR-Test #123 and the owner's look on a frozen build; Carry at a newer head on fixtures, accepted by the owner. Depends on RFC-BPR-0022, RFC-BPR-0023, RFC-BPR-0055, RFC-BPR-0089 |

Drafted 2026-10-21 as RFC-DRAFT-0025 from the owner's report that pull
request review lacked the local project's in-pane Suggest change
([BPR-1723](../issues/60-done/BPR-1723-in-pane-suggest-change-for-pull-requests.md)).
Revision r2 records the owner's answers to Q1 to Q5 (session
`e5387830d18edd8d541b96e47ecbd9cb`, closed): only the selected lines are
editable, one suggestion per Suggest change, an unplaceable change is marked
and offered Convert to file comment, one pane shows the head file while
editing, and the drawer no longer prefills a block.
[Import](assets/pr-in-pane-suggestions-v1.LIVE_IMPORT.md).

## Reactions and resolving conversations

| RFC | Title | Status | Depends on |
|---|---|---|---|
| [RFC-BPR-0091](RFC-BPR-0091-comment-reactions-and-resolve-conversation.md) | React to comments and resolve conversations as GitHub's web interface does | Auto-Verified | Closed 2026-10-22 by [BPR-1741](../issues/60-done/BPR-1741-react-to-comments-and-resolve-conversations.md): fixture rows and the composed course through the shipped composition on github-com and ghes-3.18, the live course on MikeMarcin/BPR-Test #132 with a second identity, and the owner's Accept of all three looks on a frozen build. Depends on RFC-BPR-0008, RFC-BPR-0015 |

Drafted 2026-10-22 as RFC-DRAFT-0027 from the owner's report that reacting to
a comment with an emoji and resolving a conversation were missing. Reactions
are read after each snapshot and added or removed through the review mutation
host; a write whose outcome is unclear is confirmed by reading GitHub's state
back, never by sending it again. Resolve and reactions now go through the
GitHub CLI connection as fixed GraphQL documents. The owner accepted the
chips, the picker and Resolve conversation (session
`3b59571c0c371e211a07e6a1c88e5711`, closed). Windows and Linux native runs are
not claimed. [Import](assets/reactions-and-resolve-v1.LIVE_IMPORT.md).

## Agent setup

| RFC | Title | Status | Depends on |
|---|---|---|---|
| [RFC-BPR-0092](RFC-BPR-0092-agent-first-run-setup.md) | Set up an agent the first time the Agent tab opens | Auto-Verified | Closed 2026-10-24 by [BPR-1756](../issues/60-done/BPR-1756-close-rfc-0092.md): fixture courses through the shipped composition and the owner's accept of the frozen build (AC14), AC06, AC07, AC09 and AC12 as the owner amended them. Depends on RFC-BPR-0003, RFC-BPR-0011, RFC-BPR-0012, RFC-BPR-0060, RFC-BPR-0085 |

Drafted 2026-10-22 as RFC-DRAFT-0026 from the owner's request for setup UX
the first time the Agent tab opens
([BPR-1747](../issues/60-done/BPR-1747-set-up-an-agent-the-first-time.md)).
Revision r3 records the owner's decisions D1 (the review workflow ships as an
editable skill) and D2 (a clone folders setting) and answers to Q1 to Q9: a
four-step setup in the tab, detection when it shows, the agent's status
command as the check, plain names, Codex found as Claude is, a worktree of the
reviewer's clone by default with the head from the application's own copy, and
the review skill in each request's brief. Milestones BPR-1748 to AQ9.
[Import](assets/agent-first-run-setup-v1.LIVE_IMPORT.md).

## Process-wide allocation

| RFC | Title | Status | Depends on |
|---|---|---|---|
| [RFC-BPR-0093](RFC-BPR-0093-process-wide-mimalloc.md) | Process-wide mimalloc for BPR executables | Auto-Verified | None |

[Imported pack](assets/mimalloc-process-wide-v1.LIVE_IMPORT.md), with owner-confirmed process-wide scope. Owner amendment r5 accepts verified universal/static x86_64 proof and native arm64 observations without requiring or claiming native Intel execution. Signed-installed/delivered Cocoa and final package acceptance remain pending; the RFC stays In Progress.

## Asking about a conversation

| RFC | Title | Status | Depends on |
|---|---|---|---|
| [RFC-BPR-0094](RFC-BPR-0094-ask-the-agent-about-a-conversation.md) | Ask the agent about a conversation | Auto-Verified | RFC-BPR-0012, RFC-BPR-0023, RFC-BPR-0092 |

From the owner's request of 2026-10-26 ([BPR-1773](../issues/60-done/BPR-1773-ask-the-agent-about-a-conversation.md)).
The owner chose in chat: the pull request's own Agent thread with a removable
conversation chip, Use as reply, and notes sent as a Private history copy.
After the owner's look of 2026-10-27 (r2), Draft comment on every answer
replaces Use as reply.

## Stable diff scroll geometry

| RFC | Title | Status | Depends on |
|---|---|---|---|
| [RFC-BPR-0095](RFC-BPR-0095-stable-diff-gutters-and-find.md) | Keep diff gutters aligned and Find stationary | Auto-Verified | None |

[Import](assets/diff-scroll-geometry-v1.LIVE_IMPORT.md), owner report 2026-11-08.

| RFC | Title | Status | Depends on |
|---|---|---|---|
| [RFC-BPR-0096](RFC-BPR-0096-native-agent-sessions-and-tour-context.md) | Resume native agent sessions and give tour chats their working context | Auto-Verified | None |

Mandate `native-agent-sessions-r1` adopts the reviewed pack. [Import and amendment adoption](assets/native-agent-sessions-v1.LIVE_IMPORT.md); [authored plan](plans/native-agent-sessions-v1/milestone-plan.json). The [final accepted-scope record](../verification/RFC-BPR-0096.md#final-accepted-scope-and-independent-review-reconciliation) binds all criteria, completed independent critical review and reconciled repairs to the final product. Installed Claude remains unverified under the owner's narrow waiver; all other recorded qualification/release limits remain explicit.

## Exact source navigation

| RFC | Title | Status | Depends on |
|---|---|---|---|
| [RFC-BPR-0097](RFC-BPR-0097-go-to-line.md) | Go to a source line in the main diff | Auto-Verified | None |

[Import](assets/go-to-line-v1.LIVE_IMPORT.md), owner request 2026-11-08.

## 0.5.0 prerelease targets

| RFC | Title | Status | Depends on |
|---|---|---|---|
| [RFC-BPR-0098](RFC-BPR-0098-home-says-whose-move-my-pull-request-is.md) | Home says whose move each of my pull requests is | Auto-Verified | None |
| [RFC-BPR-0099](RFC-BPR-0099-tour-publishing-in-reach-and-reported.md) | Keep tour publishing in reach, report each step and choose its form | Auto-Verified | None |
| [RFC-BPR-0100](RFC-BPR-0100-tour-conversation-that-changes-the-tour-in-one-turn.md) | A tour conversation that changes the tour in one turn | Auto-Verified | None |
| [RFC-BPR-0101](RFC-BPR-0101-agent-chat-conventions.md) | One set of conventions for every agent chat: references, send key, cost and colour | Auto-Verified | None |
| [RFC-BPR-0102](RFC-BPR-0102-agent-questions-say-what-they-point-at.md) | An agent question says what it points at, and a suggestion always sends | Auto-Verified | None |
| [RFC-BPR-0103](RFC-BPR-0103-agent-work-is-visible-and-a-turn-ends-when-the-work-does.md) | Agent work is visible, and a turn ends when the work does | Auto-Verified | None |
| [RFC-BPR-0104](RFC-BPR-0104-agent-scratch-folder-and-opt-in-builds.md) | A scratch folder for agent scripts, and opt-in builds and tests | Auto-Verified | None |
| [RFC-BPR-0105](RFC-BPR-0105-a-review-opens-fresh-and-a-submission-always-ends.md) | A review opens fresh, and a submission always ends | Auto-Verified | None |
| [RFC-BPR-0106](RFC-BPR-0106-a-tour-stop-shows-its-code-and-is-accepted-like-a-file.md) | A tour stop shows its code on arrival and is accepted the way a file is | Auto-Verified | None |
| [RFC-BPR-0107](RFC-BPR-0107-agent-and-prompt-sharing.md) | Share selected agents and prompts | Auto-Verified | None |
| [RFC-BPR-0108](RFC-BPR-0108-local-pr-drafts.md) | Prepare a local PR draft from a worktree | Auto-Verified | None |
| [RFC-BPR-0109](RFC-BPR-0109-author-evidence.md) | Build evidence while preparing a local PR draft | Rejected | RFC-BPR-0108 |
| [RFC-BPR-0110](RFC-BPR-0110-local-tours-and-description.md) | Prepare the description and Review Tour before a PR exists | Auto-Verified | RFC-BPR-0107, RFC-BPR-0108 |
| [RFC-BPR-0111](RFC-BPR-0111-draft-publication-and-continuity.md) | Publish a prepared draft and preserve its evidence and tour | Auto-Verified | RFC-BPR-0108, RFC-BPR-0110 |
| [RFC-BPR-0112](RFC-BPR-0112-optional-workflow-extensions.md) | Optional shareable workflow extensions and companion skills | Auto-Verified | RFC-BPR-0107, RFC-BPR-0108, RFC-BPR-0110, RFC-BPR-0111 |

Mandate `v0-5-0-prerelease-targets-r1` (owner, 2026-11-10) implements the pack in the plan's order, starting with `dependable-session`. [Import](assets/v0-5-0-prerelease-targets-v1.LIVE_IMPORT.md); [authored plan](plans/v0-5-0-prerelease-targets-v1/milestone-plan.json). Owner looks on frozen builds, installed-agent facts and live BPR-Test courses remain unaccepted until their evidence is supplied. Owner amendment 2026-11-12 ("Mockups; cut Evidence"): RFC-BPR-0109 was cut from 0.5.0, and RFC-BPR-0110, 0111 and 0112 no longer require evidence. Owner decision 2026-11-15: "it shouldnt be deferred it should be rejected or something stronger so it doesnt come back". RFC-BPR-0109 is Rejected and will not be reconsidered; its cards BPR-2023, 2024 and 2025 are closed in Done with `resolution: "rejected"` (not delivered). RFC-BPR-0120 ran a check into its evidence record; BPR-2082 is closed the same way, and on 2026-11-15 the owner directed "Rewrite without evidence": RFC-BPR-0120 now runs a planned check in a disposable copy and reports in a file tab, the owner accepted the rewrite and its five defaults the same day (session `ab74a8e4`), BPR-2189 built it and BPR-2083 closed it on 2026-11-16 after the owner accepted its look (session `7a0e21ad`); RFC-BPR-0120 is Auto-Verified.

## Local draft authoring

| RFC | Title | Status | Depends on |
|---|---|---|---|
| [RFC-BPR-0113](RFC-BPR-0113-edit-and-save-files-in-a-local-pr-draft.md) | Edit and save files in a local PR draft | Auto-Verified | RFC-BPR-0108 |
| [RFC-BPR-0114](RFC-BPR-0114-commit-and-push-a-local-pr-draft-through-the-authors-own-git.md) | Commit and push a local PR draft through the author's own Git | Auto-Verified | RFC-BPR-0108, RFC-BPR-0111 |
| [RFC-BPR-0115](RFC-BPR-0115-agent-changes-in-a-local-pr-draft-worktree.md) | The agent changes a local PR draft's worktree: fixes and history operations | Auto-Verified | RFC-BPR-0096, RFC-BPR-0103, RFC-BPR-0104, RFC-BPR-0107, RFC-BPR-0108, RFC-BPR-0110, RFC-BPR-0113, RFC-BPR-0114 |

Imported 2026-11-10 at the owner's request. RFC-BPR-0113 and RFC-BPR-0114 closed on 2026-12-13. RFC-BPR-0115 still needs the agent history operations and closeout. [Import](assets/local-draft-authoring-v1.LIVE_IMPORT.md); [authored plan](plans/local-draft-authoring-v1/milestone-plan.json). RFC-BPR-0114 reopens PUBLISH-01 of RFC-BPR-0111; the [proposed amendments](assets/local-draft-authoring-v1/AMENDMENTS.md) to RFC-BPR-0104, 0108 and 0111 are applied by the owning milestones, not at import.

## Agent assistance

| RFC | Title | Status | Depends on |
|---|---|---|---|
| [RFC-BPR-0116](RFC-BPR-0116-a-returning-pull-request-says-what-changed-and-whether-a-comment-was-addressed.md) | A returning pull request says what changed, and whether a comment was addressed | Auto-Verified | RFC-BPR-0009, RFC-BPR-0094, RFC-BPR-0101, RFC-BPR-0102 |
| [RFC-BPR-0117](RFC-BPR-0117-explain-this-file-where-i-am-reading.md) | Explain this file where I am reading | Auto-Verified | RFC-BPR-0101, RFC-BPR-0102 |
| [RFC-BPR-0118](RFC-BPR-0118-turn-a-draft-comment-into-an-exact-suggested-change.md) | Turn a draft comment into an exact suggested change | Auto-Verified | RFC-BPR-0090, RFC-BPR-0101 |
| [RFC-BPR-0119](RFC-BPR-0119-ask-the-agent-why-a-check-failed.md) | Ask the agent why a check failed | Auto-Verified | RFC-BPR-0011, RFC-BPR-0068, RFC-BPR-0101, RFC-BPR-0102 |
| [RFC-BPR-0120](RFC-BPR-0120-the-agent-runs-a-planned-check-on-a-local-pr-draft.md) | The agent runs a planned check on a local PR draft | Auto-Verified | RFC-BPR-0101, RFC-BPR-0103, RFC-BPR-0104, RFC-BPR-0107, RFC-BPR-0108, RFC-BPR-0110, RFC-BPR-0128 |
| [RFC-BPR-0121](RFC-BPR-0121-insights-shows-what-the-agents-did-and-what-was-kept.md) | Insights shows what the agents did and which suggestions were kept | Auto-Verified | RFC-BPR-0086, RFC-BPR-0101 |

Imported 2026-11-10 at the owner's request. RFC-BPR-0116 and RFC-BPR-0117 closed 2026-11-16 on the owner's decision, delivered through RFC-BPR-0128's Ask ([[BPR-2075]]; [[BPR-2077]], whose answer card criteria AC02 and AC03 are superseded, not passed); BPR-2074 and BPR-2076 closed as superseded by it. BPR-2078 is parked for owner review. [Import](assets/agent-assistance-v1.LIVE_IMPORT.md); [authored plan](plans/agent-assistance-v1/milestone-plan.json). The [proposed amendments](assets/agent-assistance-v1/AMENDMENTS.md) change the subject rule of two agent entry points and are applied by the owning milestones, not at import.

## Address review feedback

| RFC | Title | Status | Depends on |
|---|---|---|---|
| [RFC-BPR-0122](RFC-BPR-0122-address-feedback-opens-my-pull-request-with-each-conversation-as-an-item.md) | Address feedback opens my pull request as a local draft, with each conversation as an item | Auto-Verified | RFC-BPR-0098, RFC-BPR-0108, RFC-BPR-0111 |
| [RFC-BPR-0123](RFC-BPR-0123-the-agent-evaluates-feedback-fixes-what-i-accept-and-drafts-the-replies.md) | The agent evaluates feedback, fixes what I accept and drafts the replies | Auto-Verified | RFC-BPR-0101, RFC-BPR-0103, RFC-BPR-0107, RFC-BPR-0110, RFC-BPR-0115, RFC-BPR-0122 |
| [RFC-BPR-0124](RFC-BPR-0124-one-press-publishes-the-response-push-then-replies.md) | One press publishes the response: push, then replies | Auto-Verified | RFC-BPR-0069, RFC-BPR-0091, RFC-BPR-0098, RFC-BPR-0099, RFC-BPR-0105, RFC-BPR-0111, RFC-BPR-0114, RFC-BPR-0122 |

Imported 2026-11-11 at the owner's request ("/author-rfc a pack for this and message the other session to add it to it's work"); no implementation mandate has been given. [Import](assets/address-review-feedback-v1.LIVE_IMPORT.md); [authored plan](plans/address-review-feedback-v1/milestone-plan.json). The [decision record](assets/address-review-feedback-v1/DECISIONS.md) proposed P01 through P09. On 2026-12-13 the owner adopted P09, the Waiting rule in RFC-BPR-0098 ([[BPR-2113]]). The [proposed amendments](assets/address-review-feedback-v1/AMENDMENTS.md) are applied by the owning milestones, not at import. Amendment A8 of the babysit-pr-v1 pack (owner, 2026-12-07) makes the Feedback area a workflow of three decisions defined by [RFC-BPR-0145](RFC-BPR-0145-addressing-feedback-is-three-decisions.md); it is published on all three RFCs and the plan ([record](assets/address-review-feedback-v1.LIVE_IMPORT.md#amendment-a8-2026-12-07)).

## Suggested prompts as macros

| RFC | Title | Status | Depends on |
|---|---|---|---|
| [RFC-BPR-0125](RFC-BPR-0125-suggested-prompts-are-editable-macros.md) | Suggested prompts are editable macros with rules for where and when they show | In Progress | RFC-BPR-0092, RFC-BPR-0101, RFC-BPR-0102, RFC-BPR-0107 |

Drafted 2026-11-12 from the owner's idea ("I wonder if we can make suggested prompts configurable macros we can add/remove/edit in the settings"). The owner answered Q1 to Q10 the same day, Q6 otherwise than recommended (`/` stays skills only; prompts are reached with `/p `), and asked for implementation. BPR-2144 to BPR-2149 are Done (BPR-2147 superseded by the Prompts section). The closeout BPR-2150 ran on 2026-12-08 and left it In Progress: AC14 waits on BPR-2223's look, AC21 on an owner look, AC16 and AC18 on the owner's word. [Mockup](RFC-BPR-0125-suggested-prompts-are-editable-macros-mockup.html). Its proposed amendments to RFC-BPR-0102 and RFC-BPR-0107 are recorded on RFC-BPR-0102, RFC-BPR-0107, RFC-BPR-0119 and BPR-1934 (2026-12-08).

## Queue and steer

| RFC | Title | Status | Depends on |
|---|---|---|---|
| [RFC-BPR-0126](RFC-BPR-0126-queue-follow-ups-and-steer-native-agent-chats.md) | Queue follow-ups in BPR and steer native agent chats | Auto-Verified | Closed 2026-11-16 by [BPR-2155](../issues/60-done/BPR-2155-close-rfc-0126.md): every criterion evidenced on the [ledger](../verification/RFC-BPR-0126.md), owner looks accepted through queue-tour-v003 (Queue and Steer in the Agent tab, every tour part, the whole tour and the local draft discussion; Stop all). Depends on RFC-BPR-0092, RFC-BPR-0096, RFC-BPR-0101, RFC-BPR-0102, RFC-BPR-0103 |

Imported 2026-11-12 at the owner's request ("Add to queue /implement-rfc Implement the RFC"); BPR-2151 is Done, BPR-2181 is In Progress, and BPR-2152 to BPR-2154 wait in Backlog. [Import](assets/queue-and-steer-v1.LIVE_IMPORT.md); [plan](plans/queue-and-steer-v1/MILESTONES.md), one milestone. The owner answered Q1 to Q18 on 2026-11-13 (the tour feedback buffer folds into the queue, the local draft's discussion is included, follow-up behaviour is a Queue or Steer setting defaulting to Queue, a queue belongs to its session, queued messages are edited in place) and added one Stop all in the agent footer (AC09).

## Comments absorb notes

| RFC | Title | Status | Depends on |
|---|---|---|---|
| [RFC-BPR-0127](RFC-BPR-0127-comments-absorb-notes.md) | Comments absorb notes: one comment that is Local, Draft or Published | Auto-Verified | Closed 2026-11-14 by [BPR-2162](../issues/60-done/BPR-2162-close-rfc-0127.md): every criterion evidenced on the [ledger](../verification/RFC-BPR-0127.md), owner looks accepted through v007, AC10 as the owner amended it (Draft alone on agent surfaces); follow-ups BPR-2172 to BPR-2175 |

Imported 2026-11-13; the owner accepted the design and all fourteen defaults, with a computer icon ("Only on this computer") instead of a lock for Local comments. [Import](assets/comments-absorb-notes-v1.LIVE_IMPORT.md); [plan](plans/comments-absorb-notes-v1/MILESTONES.md), five milestones; [accepted design](../design/comments-absorb-notes-v1/README.md). Its amendments are recorded on RFC-BPR-0007, 0011, 0012, 0023, 0049, 0085, 0086, 0094, 0101, 0102, 0107, 0108, 0110, 0111, 0113, 0115, 0116, 0117, 0118, 0121 and 0125.

## Ask

| RFC | Title | Status | Depends on |
|---|---|---|---|
| [RFC-BPR-0128](RFC-BPR-0128-ask-quick-asks-three-scopes-reports-in-a-file-tab.md) | Ask: quick asks at three scopes, and long answers read in a file tab | Auto-Verified | Closed 2026-11-14 by [BPR-2168](../issues/60-done/BPR-2168-close-rfc-0128.md): every criterion evidenced on the [ledger](../verification/RFC-BPR-0128.md), owner looks accepted through ask-v008 and report-templates-v004 (dressed reports, report colours in Appearance, the Agent tab's code boxes); Why did a check fail? has no row (RFC-BPR-0119 not built) |

Written at import 2026-11-13 from the owner's Ask decisions: option 1C, quick asks as macros with a Quick ask checkbox filtered by context, Ask at the pull request, a file and a thread, Was this addressed? on any thread, a merge of main as one line, and the report read in a file tab. Q1 to Q14 other than the host are open, each built as its default unless answered. [Import](assets/ask-v1.LIVE_IMPORT.md); [plan](plans/ask-v1/MILESTONES.md), three milestones; [chosen design](../design/ask-v1/README.md). Its amendments are recorded on RFC-BPR-0116, 0117, 0118, 0119 and 0125.

## Results and Features

| RFC | Title | Status | Depends on |
|---|---|---|---|
| [RFC-BPR-0129](RFC-BPR-0129-prompts-declare-a-result-and-features.md) | Prompts declare a Result and Features; nothing the agent is told is hidden | Proposed | RFC-BPR-0092, RFC-BPR-0101, RFC-BPR-0107, RFC-BPR-0125, RFC-BPR-0126, RFC-BPR-0128 |

Written 2026-11-16 from the owner's grill-rfc interview after [[BPR-2219]]. A prompt is its editable text plus one required Result and any number of Features, each of them a fixed output contract and the app action it unlocks, with a read-only family contract appended to every run. Features are referenced inline as `/bpr:<name>` from the skills picker and expanded the same way for Claude and Codex. Every agent instruction the app sends is shown in the prompt's editor or documented once. Every app flow becomes a shipped prompt, the writing-hooks and review-skill editors are removed with their edits saved to files and dropped behind a one-time notice, and an edited prompt is flagged when a newer built-in ships. Q1 to Q6 were resolved the same day: the owner answered four, and the coordinator accepted the defaults for Q2 and Q4. A critical review's fixes followed the same day; the owner accepted its product choices O1 to O5 as proposed. The owner then decided on a self-describing export (a top-level guide in a version 2 file, with no compatibility with older builds or version 1 files), an import that checks before it writes, and an optional `bpr prompts check`. Depends also on RFC-BPR-0126. Cards [[BPR-2222]] to [[BPR-2227]], [[BPR-2229]] and [[BPR-2230]] wait in Backlog.

## One chat component

| RFC | Title | Status | Depends on |
|---|---|---|---|
| [RFC-BPR-0130](RFC-BPR-0130-one-chat-for-the-agent-tab-and-the-side-chats.md) | One chat for the Agent tab and the side chats, under one header | Auto-Verified | RFC-BPR-0085, RFC-BPR-0100, RFC-BPR-0101, RFC-BPR-0126, RFC-BPR-0128 |

Written 2026-11-24 from the owner's request to clean up the top controls of the agent chats and to stop implementing each chat change two or three times. The Agent tab, the tour side chat, the report item side chat and a local draft's discussion become one chat component: one header, one transcript, one notice, one composer, with each chat's own extras as attachments. The owner chose the header in an attended review the same day (one row; New session first in the History menu; rename, delete and an info tooltip on each session row), accepted the replacement words with the agent's name substituted, and accepted the direction. The ID is provisional until the coordinator allocates it; no card is allocated. Four owner questions are open, and only the last stage waits on one.

## Antigravity CLI

| RFC | Title | Status | Depends on |
|---|---|---|---|
| [RFC-BPR-0131](RFC-BPR-0131-antigravity-cli-agent.md) | Antigravity CLI for Gemini-powered pull request review | In Progress | RFC-BPR-0011, RFC-BPR-0012, RFC-BPR-0023, RFC-BPR-0092, RFC-BPR-0096, RFC-BPR-0101, RFC-BPR-0103, RFC-BPR-0104, RFC-BPR-0107, RFC-BPR-0126 |

Written 2026-11-29 from the owner's request to add Gemini models, retargeted the same day to Antigravity CLI after Gemini CLI stopped serving individual accounts. Adds an ACP driver (`agy acp`) for private review chats with MCP Off, a read-only workspace or Review context only, model and thinking-level choice from the account's options, native resume and cooperative Stop. No card is allocated yet; the implementer plans the milestones.

## Per-agent web search setting

| RFC | Title | Status | Depends on |
|---|---|---|---|
| [RFC-BPR-0132](RFC-BPR-0132-agent-web-search-setting.md) | Web search is a per-agent setting the reviewer chooses | In Progress | RFC-BPR-0104, RFC-BPR-0107, RFC-BPR-0131 |

Imported 2026-11-30 from the owner's draft after RFC-BPR-0131 blocked Antigravity's built-in search. Gives each agent entry a **Web search** setting (`Off`, `Search only` where search is separable from page fetch, and `Use the agent's own configuration` where user settings apply), defaulting new agents and carried-over Antigravity entries to Off and carried-over Claude Code / Codex entries to own configuration. Milestone plan: [agent-web-search-v1](plans/agent-web-search-v1/MILESTONES.md); cards BPR-2436 to BPR-2439.

## A tour is written in its own tab

| RFC | Title | Status | Depends on |
|---|---|---|---|
| [RFC-BPR-0133](RFC-BPR-0133-a-tour-is-written-in-its-own-tab.md) | A tour is written in its own tab, in Author, with its chats in the drawer; following a tour stays in the drawer | Auto-Verified | RFC-BPR-0085, RFC-BPR-0100, RFC-BPR-0106, RFC-BPR-0112, RFC-BPR-0128, RFC-BPR-0130 |

Written 2026-12-01 from the owner's request to move tour authoring from a drawer tab to a main-pane tab. The owner answered its seven questions in attended review session `017a037d3aeb753a0c549dc1aecc3ea0` the same day: the direction accepted; the tab opens when asked; following stays in the drawer only; tour writing is the author's and enters Author; the tour's chats sit in the drawer's Tour tab beside the tour's tab as a report's do ([[BPR-2443]]); Add tour stop goes to the tab at the new stop and exists only for authors (the answer that differs from the draft's recommendation); a private draft on a pull request the account did not open is kept on disk and shown nowhere. Cards [[BPR-2445]] to [[BPR-2453]]; amendments recorded on RFC-BPR-0039, 0085, 0100, 0106, 0112, 0128 and 0130.

## An agent's command line is an editable launch profile

| RFC | Title | Status | Depends on |
|---|---|---|---|
| [RFC-BPR-0134](RFC-BPR-0134-an-agents-command-line-is-an-editable-launch-profile.md) | An agent's command line is an editable launch profile, so a launcher's rule change is a setting and not a release | Auto-Verified | RFC-BPR-0011, RFC-BPR-0092, RFC-BPR-0104, RFC-BPR-0107, RFC-BPR-0131, RFC-BPR-0132 |

Drafted 2026-12-02 from the owner's mandate after [[BPR-2467]]: argument order and spelling for Claude and Codex agents, and the launchers that run them, become a per-agent launch profile rendered by one core function and checked by the existing core argument rules, with built-in Standards that need no configuration, a run-shaped Test this agent, a failure card that offers the change, and profiles shared in a Profile Settings file. It inventories 26 launcher and argument cards and says which a setting would have answered. The owner decided it in two attended reviews handed back on 2026-12-03. In `86704c210ea3044ee5c13c78e9e8b97e`: the setting is a **Launch Options** tab inside Edit agent; the editor is a parts list with a live argument list; a failed run offers a fix to try and then keep; Test this agent shows a table of the command lines tried; all eight questions accepted as recommended. In `13219bff8f0b04ee9555a217aa10e4fa`: the Agent tab is simple enough once its controls are the Settings pages' switch and segmented choice and MCP servers and Web search move to Launch Options; the parts editor is the tab; Antigravity works as Claude and Codex do, custom agents that speak its ACP included; tests always use the agent's own model. After Antigravity CLI (RFC-BPR-0131) and web search (RFC-BPR-0132) merged, the RFC says for every agent setting whether it is in the profile, keeps Web search a capability no profile can widen, and replaces a lock on Antigravity's arguments with a compiled check on what a launch says and a check at each start that catches a silent fallback. Adopted 2026-12-02 (owner: "yes" to implementing it): cards [[BPR-2479]]..[[BPR-2488]] in the [launch-profile-v1 plan](plans/launch-profile-v1/MILESTONES.md). Closed 2026-12-04 by [[BPR-2487]]: every criterion passes on [[BPR-2479]]..[[BPR-2488]] and [[BPR-2495]], the owner accepted the surfaces in attended reviews (BPR-2483's early look and `70b579ad105310bd95febac4d4ac53ef`), and the adopted documents are amended. [[BPR-2500]] and [[BPR-2501]] are follow-ups.

## The architecture gates are one Python checker

| RFC | Title | Status | Depends on |
|---|---|---|---|
| [RFC-BPR-0135](RFC-BPR-0135-architecture-gates-python-checker.md) | The architecture gates are one Python checker over a declared rule table | Auto-Verified | RFC-BPR-0001 |

Imported 2026-12-06 from the owner's draft after the CMake gates cost release time and CMake's regex engine overflowed the stack (`82db87257`). Both `cmake -P` boundary gates become one Python checker over a declared rule table, with a lexer that cannot crash on its input, each file read once, a required-literal prefilter and a fail-closed engine. The generic engine is the AgentSkills skill `cpp-architecture-rules`, consumed through a MASK dev-link while building and a pinned install before closeout; BPR's rules live under `scripts/architecture_boundaries/`. A faithful port is proved equal on both contracts and 40 history commits before the rows switch and the scripts are deleted; the comment and literal fix follows as its own change, and Python 3.13 becomes the floor. Every owner question was decided on 2026-12-06. Milestone plan: [architecture-gates-python-checker-v1](plans/architecture-gates-python-checker-v1/MILESTONES.md); cards [[BPR-2516]] to [[BPR-2524]].

## macOS test runs are deliberately hostile

| RFC | Title | Status | Depends on |
|---|---|---|---|
| [RFC-BPR-0136](RFC-BPR-0136-hostile-macos-test-runs.md) | macOS test runs are deliberately hostile, so cross-platform defects fail on the Mac first | Auto-Verified | RFC-BPR-0001 |

Drafted 2026-12-06 from the owner's approval after 0.5.5 qualification (builds 145–148) caught on Ubuntu and Windows what macOS runs had passed: a fixture racing a background SQLite store, an editor losing typed text on a rebuild, layout budgets fit to macOS fonts, and fixed waits on a slow disk. Proposes seeded test-only jitter in the host's effect and completion lanes and SQLite writes, one shared state-wait helper with a mechanical check, a Qt rule and test pattern for preserving user-held state across rebuilds, wide-font layout rows, a slow-host time scale, and a `hostile` macOS profile each feature's public-path course runs before merge. Adopted 2026-12-07 when the owner decided all four open questions as recommended ("Accept all four"): the profile is a pre-merge requirement for every feature with a public-path course, the wide font stretches the platform font, the sleeps and local waits are ratcheted while the end-to-end courses migrate, and jitter stays off in plain dev runs. Cards [[BPR-2535]] to [[BPR-2542]]. Closed 2026-12-08 by [BPR-2542](../issues/60-done/BPR-2542-close-rfc-0136.md): all seven criteria pass, and the full hostile run at seed 894544249 passed 278/278. Proposed Auto-Verified; the integrator confirms it on `main`. The nine `_wide` layout defects are carded as [[BPR-2546]] to [[BPR-2549]].

## Shared per-user CPM_SOURCE_CACHE across worktrees

| RFC | Title | Status | Depends on |
|---|---|---|---|
| [RFC-BPR-0137](RFC-BPR-0137-shared-per-user-cpm-source-cache.md) | Shared per-user CPM_SOURCE_CACHE across BetterPullReview worktrees | Auto-Verified | RFC-BPR-0001 |

Imported 2026-12-07 from `AgentSkills/docs/rfcs/assets/disk-hygiene-draft-v1/rfcs/RFC-DRAFT-0003-bpr-shared-cpm-source-cache.md` under settled decision D5 ("Implement both but 0003 needs to become a proper BetterPullReview RFC through its issue tracker."). Removes the hardcoded `${sourceDir}/build/.cpm-cache` from `CMakePresets.json`, resolves `CPM_SOURCE_CACHE` in `cmake/AitoCpm.cmake` via CLI cache variable > `ENV{CPM_SOURCE_CACHE}` > platform per-user `bpr-cpm-cache` root > `${CMAKE_BINARY_DIR}/_cpm-cache` fallback, audits all 20 `cmake/Bpr*Provider.cmake` providers (fixing missing `file(LOCK)` and build-dir staging in `cmake/BprReleaseArchiveProvider.cmake`), and documents sandbox allowlist and offline usage. Closed 2026-12-07 by [[BPR-2545]] on [[BPR-2544]] (`2df063acf`): all four criteria AC01–AC04 verified across two concurrent worktrees, sandboxed CTest contracts, and architecture/documentation gates.

## Babysit a pull request

| RFC | Title | Status | Depends on |
|---|---|---|---|
| [RFC-BPR-0138](RFC-BPR-0138-babysit-a-pull-request-from-home.md) | Babysit a pull request from Home: BPR watches it and tells me when it is my move | Auto-Verified | RFC-BPR-0010, RFC-BPR-0068, RFC-BPR-0069, RFC-BPR-0098 |
| [RFC-BPR-0139](RFC-BPR-0139-babysitting-reruns-a-check-and-merges-the-base-in.md) | Babysitting reruns a check that did not finish, and merges the base in when that is all that is left | Auto-Verified | RFC-BPR-0068, RFC-BPR-0069, RFC-BPR-0138 |
| [RFC-BPR-0140](RFC-BPR-0140-an-uninteresting-update-is-marked-seen-for-me.md) | An uninteresting update to a pull request I reviewed is marked seen for me | Auto-Verified | RFC-BPR-0007, RFC-BPR-0089, RFC-BPR-0116, RFC-BPR-0138 |
| [RFC-BPR-0141](RFC-BPR-0141-babysitting-has-an-agent-prepare-the-answer.md) | Babysitting has an agent prepare the answer I will want, under a budget | Auto-Verified | RFC-BPR-0101, RFC-BPR-0107, RFC-BPR-0116, RFC-BPR-0119, RFC-BPR-0123, RFC-BPR-0138, RFC-BPR-0140, RFC-BPR-0143 |
| [RFC-BPR-0142](RFC-BPR-0142-each-kind-of-preparation-runs-on-the-agent-model-and-effort-i-chose.md) | Each kind of preparation runs on the agent, model and effort I chose for it | Deferred | RFC-BPR-0107, RFC-BPR-0134, RFC-BPR-0141 |
| [RFC-BPR-0143](RFC-BPR-0143-a-check-question-can-use-the-tools-i-named.md) | A check question can use the tools I named, so it can read the build it asks about | Auto-Verified | RFC-BPR-0104, RFC-BPR-0119, RFC-BPR-0134 |
| [RFC-BPR-0144](RFC-BPR-0144-a-raise-comes-with-one-decision-and-one-button.md) | A raise comes with its status and one button: the write itself, or the decision that is waiting | Auto-Verified | RFC-BPR-0069, RFC-BPR-0115, RFC-BPR-0122, RFC-BPR-0138, RFC-BPR-0139, RFC-BPR-0141, RFC-BPR-0145 |
| [RFC-BPR-0145](RFC-BPR-0145-addressing-feedback-is-three-decisions.md) | Addressing feedback is three decisions: take it up, implement or iterate, then push and post | Auto-Verified | RFC-BPR-0114, RFC-BPR-0115, RFC-BPR-0122, RFC-BPR-0123, RFC-BPR-0124 |

Imported 2026-12-07 from the babysit-pr-v1 pack at the owner's request ("Import the pack ... Start with watch-and-raise or address-feedback"). BPR turns babysitting on per authored pull request from Home, decides quiet or raise in the core, may rerun a check or merge the base in only where allowed, marks uninteresting updates seen, prepares agent answers under a budget, and gives each raise one button. RFC-BPR-0142 (tiers) is Deferred by the owner, with no cards and in no milestone. RFC-BPR-0145 is not babysitting: it makes Address feedback a workflow of three decisions and published amendment A8 on RFC-BPR-0122 to 0124 and their plan. The owner accepted P19, P21, P22 and P24 to P27 on 2026-12-07, one question each; the other proposals remain unconfirmed. [Import](assets/babysit-pr-v1.LIVE_IMPORT.md); [plan](plans/babysit-pr-v1/MILESTONES.md), eight milestones; cards [[BPR-2551]] to [[BPR-2575]]. RFC-BPR-0138 closed 2026-12-08 by [BPR-2554](../issues/60-done/BPR-2554-close-rfc-0138.md): all ten criteria pass, Auto-Verified on `main`.

## Threads becomes a layout of Discuss

| RFC | Title | Status | Depends on |
|---|---|---|---|
| [RFC-BPR-0146](RFC-BPR-0146-threads-becomes-a-layout-of-discuss.md) | Threads becomes a layout of Discuss: one page, one bar, two layouts | Auto-Verified | RFC-BPR-0028, RFC-BPR-0052, RFC-BPR-0085, RFC-BPR-0127 |

Imported 2026-12-08 at the owner's request ("Implement the RFC"), from RFC-DRAFT-0031 r9. The Threads modality is removed; Discuss gets a List layout and a Cards layout under one bar of quick filters, in three stages that each end in the owner's look. It amends RFC-BPR-0028, RFC-BPR-0052 and the workbench specification as it is built. [Import](assets/discuss-absorbs-threads-v1.LIVE_IMPORT.md); [plan](plans/discuss-absorbs-threads-v1/MILESTONES.md), three milestones; cards [[BPR-2576]] to [[BPR-2579]].
