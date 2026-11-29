---
schema: "implement-rfc.card.v1"
id: "BPR-2213"
title: "The next release's notes carry the agent checkout settings security notice"
status: "Done"
rfcs: []
depends_on: []
priority: "P0"
platforms: ["mac", "win", "linux"]
metadata: {"kind":"release-obligation","reservation":"docs/issues/_reservations/BPR-2213--BPR-2214--32c543fd79d5.json","origin":"BPR-2119's owed release-note advisory, carded under the owner's decision of 2026-11-16 on the hygiene audit","related_cards":["BPR-2119"],"related_rfcs":["RFC-BPR-0104"],"first_release_with_fix":"the first release whose source contains 059e191fb; 0.4.2 (tag at 6efba00e1) does not"}
acceptance: [{"criterion":"AC1","outcome":"pass","revision":"0.5.0 (tag, build 76)","evidence":{"kind":"command","detail":"gh release view 0.5.0 -R MikeMarcin/BetterPullReview: body opens with the card's Security notice verbatim before the download table; ### Fixed lists 'The agent no longer loads a pull request's own agent settings ...'. 059e191fb is an ancestor of every 0.5.x tag. Prereleases build 61-72 lacked the notice; recorded on the card, superseded by 0.5.0."}},{"criterion":"AC2","outcome":"pass","revision":"0.5.0 (tag, build 76)","evidence":{"kind":"command","detail":"The stable release following the prereleases, 0.5.0, carries the notice and the Fixed entry; prereleases build 74 and 76 carry them too."}}]
---

# BPR-2213: The next release's notes carry the agent checkout settings security notice

## Why

[[BPR-2119]] (Done) put the guard on `main`: an agent launched in a
checkout BetterPullReview made from a pull request no longer loads that pull
request's own Claude Code or Codex settings. Every full package before it
did, so a hostile pull request could run code on the reviewer's computer the
first time the reviewer asked the agent about it, and Codex with a writable
sandbox also persisted `trust_level = "trusted"` for the checkout in
`~/.codex/config.toml`. Details:
[RFC-BPR-0104 ledger, release exposure](../../verification/RFC-BPR-0104.md#release-exposure-check-2026-11-11).

Release bodies are written once, at publication, from
`.agents/skills/publish-release/references/release-notes.md`; there is no
standing notes file to write the notice into now. The latest release, 0.4.2,
does not contain the fix (`059e191fb` is not an ancestor of its tag), so the
next release, prerelease or stable, is the first to ship it.

## The notice

Paste as the body's opening notice, before the download table (the template's
`Security` label), adjusting only the link to that release's exact records:

```markdown
**Security:** Earlier versions loaded a pull request's own Claude Code or Codex settings when you asked the agent about that pull request, so a hostile pull request could run code on your computer; this version ignores them. If you used Codex with `sandbox_mode = "workspace-write"`, remove the `trust_level = "trusted"` entries for BetterPullReview workspace paths from `~/.codex/config.toml`.
```

and, under `### Fixed`, one entry such as: "The agent no longer loads a pull
request's own agent settings (hooks, MCP servers, project trust) when it works
in a checkout BetterPullReview made."

## Acceptance

- AC1: The published body of the first release whose source contains
  `059e191fb` opens with the Security notice above (or the owner's revision
  of it) and lists the fix under Fixed.
- AC2: If a prerelease carries it first, the stable release that follows
  carries it too, since its change list is the one a stable reader sees.

## Validity check (2026-11-29)

Verdict: **already satisfied** by the 0.5.0 release. Nothing is written into
the 0.5.5 notes: 0.5.1 to 0.5.4 list changes since the release before them,
so the fix, which shipped in 0.5.0, is not new to 0.5.5 readers. No release
was published, tagged or edited for this check; bodies were read with
`gh release view TAG -R MikeMarcin/BetterPullReview`.

- `059e191fb` is an ancestor of `v0.5.0-build.61` (the first prerelease after
  0.4.2) and so of every later tag; `git tag --contains 059e191fb` lists
  0.5.0 to 0.5.4 and their prereleases.
- **AC1, AC2: pass for the stable release.** The body of 0.5.0 (stable,
  published 2026-11-22T00:00:24Z, build 76) opens with the card's Security
  notice word for word, before the download table, and its `### Fixed` list
  starts with "The agent no longer loads a pull request's own agent settings
  (hooks, MCP servers, project trust) when it works in a checkout
  BetterPullReview made." The 0.5.0 prereleases build 74 and build 76 carry
  the same notice and entry.
- **Gap, recorded and left alone:** the 0.5.0 prereleases build 61 to build 72
  (published 2026-11-16 to 2026-11-21) contain the fix but their bodies open
  with other notices and do not carry this one; build 61's `### Fixed` does not
  list it. Those prereleases are superseded by 0.5.0, whose body is the one a
  stable reader sees (AC2's intent). Editing them is outside this card's scope
  and was not done.
- 0.5.1, 0.5.2, 0.5.3 and 0.5.4 do not repeat the notice, as expected for
  "Changes since" bodies of releases that came after the fix shipped.
- No release-tooling check is added: the obligation was one-off and is met,
  and `.agents/skills/publish-release/references/release-notes.md` keeps no
  standing per-release notice to verify.
