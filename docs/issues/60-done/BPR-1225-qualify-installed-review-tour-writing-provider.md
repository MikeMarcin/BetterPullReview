---
schema: "implement-rfc.card.v1"
id: "BPR-1225"
title: "Qualify the installed review-tour writing provider"
status: "Done"
rfcs: []
depends_on: ["BPR-1013"]
metadata: {"standalone_follow_up":true,"owner_amendment":"r2-20260927-close-implemented-scope","originating_pack":"bpr-review-tour-v1","originating_rfcs":["RFC-BPR-0039","RFC-BPR-0040","RFC-BPR-0041","RFC-BPR-0042","RFC-BPR-0043"],"original_criteria":["AC43-10"],"source_card":"BPR-1013","excluded_from_terminal_scope":true,"owner_answers":{"2026-10-09":{"bpr1225-provider":"Claude code, sonnet-5-5, my account, yes\nCodex cli, gpt-6.1-sol , my account, yes","source":"wizard bpr-owner-inputs-20261009-v001, session 10567d12-3a30-44d5-ab84-ebbd3af1b500, revision 2"}},"milestone_plan":{"id":"bpr-1225-installed-tour-writing","path":"docs/rfcs/plans/bpr-1225-installed-tour-writing/milestone-plan.json"}}
acceptance: [{"criterion":"AC43-10","outcome":"pass","revision":"4611eeb10b31283dff7d5ae6a1c935ca21806900","evidence":{"kind":"observation","detail":"The owner accepted the five installed Claude Code 2.1.345 Sonnet 5.5 samples in session bf7528895dd82f938da8e39cab97abdb. The real editor covered selection, undo, redo, stale deliveries, Settings Test and an empty stop. The separate fixture checks at 0cc4db059 cover the corrected redo caret. No Codex or removed outline capability is claimed."}}]
---

# BPR-1225: Qualify the installed review-tour writing provider

## Owner amendment and retained obligation

Standalone follow-up under the owner's 2026-09-27 instruction: “Just close and land it on main anyways, can file the GHE stuff as blocked follow-ups.” The [r2 mandate](../../verification/RFC-BPR-0039-0043.owner-closeout-r2.md) accepts only the verified implementation. This card stays open; no external qualification is passed by that scope change.

## Required course and blocker

Use an approved installed restricted provider, exact model/account and explicit inference authority. Observe actual provider compliance with the existing no-tools/MCP/hooks/writes/credentials boundary and actual Problem, Solution, outline and stop-writing quality, uncertainty and faithful meaning on approved synthetic context. Exercise exact selection/whole/empty scope, native undo/redo, settings, cancellation/staleness and delivery. Retain fixture evidence for policy/protocol correctness separately. No approved installed provider/model/account or inference authority has been supplied; no model-quality or installed-enforcement pass is inferred from RFC closeout.

Use the [existing qualification course](../../verification/RFC-BPR-0039-0043.manual-course.md) and preserve the [candidate/evidence ledger](../../verification/RFC-BPR-0039-0043.md). No live mutation, inference, platform activation or unrelated predecessor work is authorized by this card alone.

## Original criteria retained verbatim

- **AC43-10:** End-to-end native editor tests exercise the real undo path, profile settings and agent delivery seam; canned response tests are not represented as quality evidence for an untested model.

These original criteria require the direct evidence described above for this card's host/platform/provider slice. Shared criterion IDs on the GitHub.com and GHES cards partition host scope; neither card closes the other.

## Completion evidence

Record exact candidate, environment/host/provider identities, command or observed action, result and relevant human verdict. Unsupported/not-run rows retain their limitations; do not generalize fixture or historical evidence. This card starts with no passing qualification record.

## Owner session prepared, 2026-10-09 (main, Mac)

The missing input (an approved installed provider, model and account, and inference authority) is the second step of wizard `bpr-owner-inputs-20261009-v001` (session `10567d12-3a30-44d5-ab84-ebbd3af1b500`, state `/Users/jaeger/.mask/wizard/bpr-owner-inputs-20261009-v001`). The answer is a named provider, model, account and a yes, or 'not now'. No inference ran.

## Owner answer, 2026-10-09: two providers

The owner answered the wizard's second step (`bpr1225-provider`, session
`10567d12-3a30-44d5-ab84-ebbd3af1b500`, event revision 2, actor human) with,
verbatim (two lines):

```text
Claude code, sonnet-5-5, my account, yes
Codex cli, gpt-6.1-sol , my account, yes
```

Read as two approved installed providers, each with explicit inference
authority on the owner's own account:

| Provider | Model as the owner wrote it | Model id used | Account | Inference authority |
|---|---|---|---|---|
| Claude Code (installed `claude`) | `sonnet-5-5` | `claude-sonnet-5-5` | owner's own | yes |
| Codex CLI (installed `codex`) | `gpt-6.1-sol ` (trailing space as written) | `gpt-6.1-sol` | owner's own | yes |

This supplies the missing input; the blocker `installed-provider-model-evidence`
is lifted and the card is unblocked for the qualification run. The wizard
host was stopped after recording.

## Qualification run, 2026-10-09 (main `dab108c97`, Mac): no model output

Claimed and run for both providers through the product's own provider path,
on the synthetic public-path PR, with the new `--installed-writing` course.
Full rows, commands and identities are in the
[ledger](../../verification/RFC-BPR-0039-0043.md#bpr-1225-installed-provider-qualification--2026-10-09).

- **Claude Code 2.1.278.** Every writing request reached the installed
  `claude` with the exact restricted argv; its init frame reported no tools,
  no MCP servers, no slash commands and no API key source, and the child got
  only allowlisted environment names. Every request answered `Not logged in ·
  Please run /login`, and BetterPullReview left the text and history
  unchanged. Two causes: the installed CLI is not signed in outside the
  desktop app (`claude auth status`: `loggedIn: false`), and the writing
  launch's `--bare` never reads a Claude account sign-in anyway
  ([BPR-1375](BPR-1375-tool-free-writing-cannot-use-a-signed-in-claude-account.md)).
  The owner's model `claude-sonnet-5-5` was passed by a wrapper; the CLI logged
  it as `unrecognized_model` but no request reached the API to confirm or
  refuse it.
- **Codex CLI 0.155.1.** BetterPullReview refuses tool-free writing for
  Codex before any process starts. Directly, `codex exec -m gpt-6.1-sol`
  failed with: `The 'gpt-6.1-sol' model is not supported when using Codex
  with a ChatGPT account.` (HTTP 400). No other model was substituted.

No quality, uncertainty or faithfulness verdict is possible, so no attended
session was opened. AC43-10 stays open. Structural invariants (exact
recovery, untouched text and history on failure, cancellation by typing and
by leaving, unready stops, Settings Test and outline leaving the draft
unchanged, Codex refusal, no remote mutation) held on every row.

### Next action

Blocked on owner input:

1. Decide BPR-1375 (how tool-free writing authenticates Claude), then sign in
   the installed `claude` CLI the chosen way in a terminal. Sign-in is the
   owner's own step; no agent enters credentials.
2. For Codex, name a model the ChatGPT account accepts. Codex writing also
   needs a tool-free protocol that BetterPullReview can enforce, which does
   not exist yet.

Then rerun `QT_QPA_PLATFORM=offscreen build/dev/tests/end_to_end/review_tour_composition_public_path --installed-writing /opt/homebrew/bin WRAPPER-OR-DASH`
and put the outputs before the owner as one Accept/Reject item per provider.

## Chosen design, 2026-10-09: the CLIs on the owner's own sign-in

The owner decided how tool-free writing authenticates (chat, 2026-10-09,
relayed by the coordinator), verbatim: "no claude should use -p or the
equivalent, the free version cli api same as codex". Writing runs the
installed CLIs non-interactively on the owner's own subscription sign-in
(Claude account for `claude -p`, ChatGPT account for Codex's non-interactive
mode), never a paid API key. The work is
[BPR-1375](BPR-1375-tool-free-writing-cannot-use-a-signed-in-claude-account.md);
this card's qualification course reruns on its result.

## Rerun after BPR-1375, 2026-10-09: Claude answers, the result is refused

Minimal run at the owner's request, one writing request per provider; rows
in the [ledger](../../verification/RFC-BPR-0039-0043.md#bpr-1225-rerun-after-bpr-1375--2026-10-09).

- **Claude Code 2.1.296, `claude-sonnet-5-5`, owner's Claude account.** The
  shipped path ran one Problem request: signed in, init frame with no tools,
  MCP servers, plugins or memory, in a fresh empty folder; `Finished:
  success`. The product refused the answer ("invalid, unsupported or stale
  result"), text and history unchanged. The captured answer was a good
  rewrite whose one `recovered` note cited no supplied source
  (`source_refs: []`), which the result contract does not allow.
- **Codex.** Not run through the product: Codex has no tool-free writing mode
  BetterPullReview can enforce (BPR-1375). `gpt-6.1-sol` now answers on the
  ChatGPT account (Codex CLI 0.162.1).

No product output exists, so no attended quality session was opened; AC43-10
stays open. Blocked again, now on the result contract: either the model's
notes meet it or the owner changes what a note on the person's own text may
cite. Codex is blocked on a Codex mode with no tools.

## Owner decision, 2026-10-09: a note may cite no source

Asked "may Claude's notes cite no source?", the owner answered (chat,
2026-10-09, relayed by the coordinator), verbatim: "Sure". A writing note
about the person's own text may now carry an empty `source_refs`. Only a
cited note counts as evidence for an empty field; every other check is
unchanged. The change is `07f8814f2` (`decode_writing_result` in
`src/application/src/agent_launch.cpp`); `writing_delivery` failed on an
uncited `recovered` note before the change and passes after it.

## Rerun at `07f8814f2`, 2026-10-09: Claude's writing is accepted

The installed-writing course ran once with Claude Code 2.1.296,
`claude-sonnet-5-5`, on the owner's Claude sign-in. Rows are in the
[ledger](../../verification/RFC-BPR-0039-0043.md#bpr-1225-rerun-at-07f8814f2--2026-10-09).
The product accepted the Problem and Solution whole-field rewrites
(`Finished: success`, text updated, Undo restores it, nothing published).
The selection, injection, empty-stop, Settings Test and outline requests
ended `Finished: protocol_failure` with text and draft unchanged. That
status comes from the agent stream, not from the result contract, and its
cause has not been diagnosed.

Parked on human review: attended session `277c896b9d7199e5866fa8b4f1f8227c`
(state `/Users/jaeger/.mask/bpr-1225-claude-writing-20261009-v001`, checkout
`/Users/jaeger/bpr-wt/bpr-1375`), one Accept/Reject item
`BPR-1225-claude-writing-quality` on the quality of Claude's two rewrites.
AC43-10 stays open until the owner decides. The undiagnosed
`protocol_failure` rows and Codex (no tool-free mode) remain open either way.

## Owner verdict — Claude writing quality, 2026-10-09

Session `277c896b9d7199e5866fa8b4f1f8227c`, candidate
`BPR-1225-claude-writing-quality`: **Accept**, no note (decision `ca72b1be-f453-45a4-ad4b-ea5905799e71`,
handed back at event 5). Claude Code with `claude-sonnet-5-5` on the owner's
sign-in passes the quality look for whole-field Problem and Solution rewrites.
Still open on this card: the five requests that ended `protocol_failure`
(selection, injection, empty stop, Settings Test, outline; cause unknown) and
Codex, which has no tool-free mode.

## Hygiene audit 2026-11-15

Verdict: **STILL-VALID**. Claude's writing quality was accepted (2026-10-09). Still open: the five `protocol_failure` rows and Codex, which has no tool-free mode. Re-check against the current Claude launch and tool-free mode, since both have changed since.
This is a read-only tracker audit: it changes no status, folder or metadata.

## Current editor and qualification driver on 2026-12-13

The installed course still treated a stop comment as two separate fields,
tried to recover the description into them before making a stop, and
selected a missing agent row. A fixture replay failed at the first save
with zero launches. [[BPR-2274]] retired the two fields and [[BPR-2013]]
removed Suggest an outline. The October handback still covers only the
two actual rewrites that the owner saw.

At `2766d4a84` the qualification driver adds a pinned stop and keeps the
configured program and model selected through source navigation. It uses
the restricted one-shot writing hook. The ordinary Enhance action on
existing prose now goes to a proposal in chat. It must not silently expand
the scope of this run. The outline observation checks absence of the old
button. The Codex case selects the current app-server entry and verifies
the explicit refusal, the unchanged draft and zero process starts.

The registered dev test
`application_review_tour_writing_qualification_fixture` replays the course
against the isolated writing stub. It passed the whole comment and exact
selection, native Undo and Redo, hostile text, two cancellations, empty
stop with an inferred source note and the Settings test. Three rewrites
preserved selection on Undo and started no new process on Redo. A fixture
answer without source notes failed the empty stop check. The corrected
stub cites `stop-source`. Five synthetic answers and two cancelled runs
changed no remote counters. The same test and the existing writing and
wrapper tests passed under jitter seed 1225, time scale 3, two contenders
and font stretch 125. The isolation manifest passed on macOS after the
new registration was recorded.

On JaegAW at `96fc84153`, the Windows x64 Release fixture passed
in 59.8379 s. Under AppContainer the same image refused the private
data root in 0.266912 s. The [paired observation](../../verification/release-v050-windows-containment.md#home-reopen-and-tour-writing-at-96fc84153)
records all four image digests and the containment exception. A separate
serial selection passed 14/14, including writing in 65.7162 s, the
fixture in 46.8245 s and the wrapper in 39.5241 s. The fixture runs
outside AppContainer on Windows.

## Installed run and quality review on 2026-12-13

The [installed course](../../verification/RFC-BPR-0039-0043.md#installed-stop-writing-on-2026-12-13)
records five Claude responses, two cancellations before inference and
the refusal of unsupported Codex writing. Selection, quoted instructions,
empty input and Settings Test reached their expected outcomes. The
current stop editor has no outline action. At handoff AC43-10 awaited the owner's
judgment of the saved examples on `writing-quality`.

Session `bf7528895dd82f938da8e39cab97abdb` opened at sequence 3.
Its external state is `/Users/jaeger/.attended-review-state/bpr-claude-writing-20261213.ked2et_m/state`.

## Redo caret on 2026-12-13

The installed run preserved the replacement bytes but Qt warned that
position 228 was out of range. I reproduced the warning with the same
three outputs through a local fixture. The new regression exposed the
visible consequence. Typing after Redo could insert text at the start
of the stop or past the punctuation. A command in the native undo
block now separates later typing without formatting the selection.
The [redo checks](../../verification/RFC-BPR-0039-0043.md#bpr-1225-redo-caret-on-2026-12-13)
passed. The writing samples are unchanged.

## Owner decisions on 2026-12-13

The owner accepted the following on `4611eeb10` in session
`bf7528895dd82f938da8e39cab97abdb`. I verified the decisions against the
reviewed content and fingerprints at sequence 6. Review ended
at sequence 7. The server stopped and the protected paths were
released.

- `writing-quality` accepted in `d0806ecb-4d35-4d8b-93d3-4e08949fbef4`.

AC43-10 passes for the current stop editor and the installed Claude
Code 2.1.345 subscription with Sonnet 5.5. The five saved responses
matched the course output. The owner also accepted the earlier Problem
and Solution examples in October. The current stop editor offers
neither those fields nor the outline action. The current selection,
quoted instruction, empty stop and Settings Test all completed. This
leaves the original October failures on record. Codex refuses this
tool-free operation before launch and has no quality verdict.
The later caret correction used the recorded rewrites with no further
inference.
