---
schema: "implement-rfc.card.v1"
id: "BPR-2257"
title: "Agent host policies exist only for host IDs 1 and 2, so an Enterprise server given another host ID refuses every agent for good"
status: "Done"
rfcs: []
depends_on: []
priority: "P2"
platforms: ["mac", "win", "linux"]
metadata: {"kind":"defect","reservation":"docs/issues/_reservations/BPR-2257--BPR-2257--5648cc8479b2.json","origin":"BPR-2256's Out of scope asked whether it can happen; the coordinator asked for a card if it can (2026-11-18)","related_cards":["BPR-1749","BPR-2256"],"related_rfcs":["RFC-BPR-0092"]}
acceptance: [{"criterion":"AC1","outcome":"pass","revision":"43b710e19","evidence":{"kind":"command","detail":"core_agent_profile (test_each_host_takes_the_policy_of_its_kind_whatever_its_number) and application_agent_policy_second_enterprise_public_path: hosts 2 and 3 hold exactly the Enterprise policy, host 1 the github.com one, the window decides by the profile's own source"}},{"criterion":"AC2","outcome":"pass","revision":"43b710e19","evidence":{"kind":"command","detail":"application_agent_policy_second_enterprise_public_path: two Enterprise servers composed, the served one at host 3; every setup choice permitted, no 'aren't allowed'/'Not allowed' text, the fixture agent answers a question, no real agent started. Fails with the old fixed host 1/2 list (Fixture agent-host_not_mapped)."}},{"criterion":"AC3","outcome":"pass","revision":"43b710e19","evidence":{"kind":"command","detail":"core_agent_profile: hosts 0, 4, 5 (both kinds) and 8 have no policy and are refused host_not_mapped; the course: a host past the review's is refused host_not_mapped; decide_agent_invocation unchanged"}}]
---

# BPR-2257: Agent host policies exist only for host IDs 1 and 2, so an Enterprise server given another host ID refuses every agent for good

## Finding

It can happen. Read at `963ef198b`; not reproduced in a running app.

1. The window states its agent policies once, by host ID:
   `built_in_agent_policy(git_host_id{ 1U }, github_com)` and
   `built_in_agent_policy(git_host_id{ 2U }, explicit_ghes)`
   (`src/app/src/github_application/window_construction.cpp`,
   `agentPolicies`, given to the launch host, the chat host, quick asks and
   agent setup). `core::policy_for_host` finds a policy only by that ID; any
   other ID gets none, and `core::decide_agent_invocation` then refuses every
   profile with `host_not_mapped` ("An unmapped host permits nothing at
   all").
2. Host IDs are not fixed at 1 and 2. They are allocated as the next free ID:
   - A server added in the account setup gets
     `max(LastHostId + 1, every profile's host + 1)` unless a profile already
     has its hostname (`window_sign_in.cpp`, the `SavedServers` loop, around
     line 766).
   - A `gh` CLI account on a hostname no profile has gets the same
     (`window_sign_in.cpp`, around line 421).
   - At start, a profile with no remembered row is renumbered with
     `++nextHost` once the remembered connections hold a `LastHostId`
     (`profile_runtime_construction.cpp`, around line 494).
3. So with github.com at host 1, the first Enterprise server added gets 2
   and is mapped (the owner's case in [[BPR-2256]]). A second Enterprise
   server gets 3. So does a `gh` account on another Enterprise hostname while
   a native Enterprise profile holds 2. Every agent on that server is then
   refused for good: setup shows "Agents aren't allowed for this pull
   request's server.", and the launch, chat and quick-ask hosts refuse too.
4. The reverse also holds: whichever server holds ID 2 gets the Enterprise
   policy and ID 1 the github.com one, by number, not by what the server is.
   Restored saved servers at start are all given host ID 2
   (`profile_runtime_construction.cpp`, around line 478).

## Direction (not decided)

Derive each host's policy from its profile's server contract (github.com
or GHES), for every profile the window composes, rather than from two fixed
IDs. Keep `decide_agent_invocation`'s rule that a host with no policy permits
nothing.

## Acceptance

- AC1. Every host the window can review has the built-in policy of its kind,
  whatever ID it was allocated.
- AC2. A test composes two Enterprise servers (or an Enterprise `gh`
  account beside a native Enterprise profile) and shows each one's agents
  decided by the Enterprise policy.
- AC3. A host with no policy still permits nothing.

## Validity check (2026-11-29)

Still true on main `0525c4172`: `window_construction.cpp` stated
`built_in_agent_policy(git_host_id{ 1U }, github_com)` and
`built_in_agent_policy(git_host_id{ 2U }, explicit_ghes)` only. The new
course, run with that list restored, fails: "review host 3, mapped 1 2", and
setup shows `Fixture agent-host_not_mapped` on step "Set up an agent".

## Change

- Core: `core::agent_host_class` (a host and its built-in kind) and
  `core::built_in_agent_policies(hosts)`: one policy per distinct host, in host
  order, each exactly `built_in_agent_policy` of its kind. The zero host and a
  host named as both kinds get none.
- Application: `application::agent_host_policy_source`, a mutex-guarded list
  the hosts read when they decide. `agent_invocation_host` and
  `agent_chat_session_host` gain a constructor taking it; their vector
  constructors wrap a fixed source, so every existing caller is unchanged.
- App: the profile runtime holds one source (`AgentHostPolicies`) and
  `refresh_agent_host_policies()` restates it from its host profiles
  (`agent_host_classes`: github.com contract → github.com, GHES contract →
  explicit GHES) after construction and after each of the four places a host
  profile is added at run time (native device adoption, a `gh` account, a
  copied profile, a saved server). Every window's launch, chat, tour,
  follow-up and review-runtime hosts and its setup read that one source.
- Tests-only: `EarlierEnterpriseServer` serves the GHES fixture as the second
  of two Enterprise servers (the earlier, unserved one at host 2, the served
  one at host 3); `github_application_fixture_access::agent_host_policies`
  reports the review's host and the window's policies.
- Host-ID allocation (Finding 2, 4) is unchanged; policy no longer depends on
  it.

## Why this grants nothing new

- Each mapped host gets exactly the built-in policy of its kind, the same
  list hosts 1 and 2 had. No policy is widened, and since [[BPR-2305]] both
  kinds allow the same profiles anyway.
- A host is mapped only if a host profile the profile runtime validated and
  registered names it. A host no profile names, the zero host and a host
  named as both kinds stay unmapped, and `decide_agent_invocation` (unchanged)
  refuses them `host_not_mapped`.
- Host 1 and 2 are no longer mapped by number: a host 2 that no profile
  holds now has no policy, which is narrower than before.
- Profiles are only appended. Appending one can map its host, or unmap a
  host it names with the other kind (both kinds, so not mapped). Either way a
  host mapped afterwards still has exactly its kind's built-in policy. A
  missed restatement keeps the previous list, so it can leave a new host
  unmapped (refused) or leave a host mapped that the new list unmaps; the
  latter needs a github.com profile and an Enterprise profile on one host ID,
  which no allocator produces (a host ID is reused only for the same
  hostname). It cannot give any host more than its kind's policy.
- (Review round, 2026-11-29.) Each restatement now also tells every window,
  which decides its setup rows (`observe_setup_policy`) and its launch host's
  offered profiles (`agent_invocation_host::refresh_offerings`) again, so
  those snapshots follow a change. The launch, chat and review-runtime hosts
  read the source at each decision.

## Evidence (2026-11-29, macOS, Debug dev tree)

- AC1. `core_agent_profile`
  (`test_each_host_takes_the_policy_of_its_kind_whatever_its_number`): hosts
  1 (github.com), 2, 3, 7 (Enterprise) each get exactly their kind's policy,
  whatever the order they are named in; the Enterprise host at 3 allows every
  built-in profile. `application_agent_policy_second_enterprise_public_path`:
  the served Enterprise pull request is on host 3, the window decides by the
  profile's own source, and hosts 2 and 3 both hold exactly the Enterprise
  policy.
- AC2. The same course composes two Enterprise servers through the real
  application (fixture agent only, `FixtureAgentSession`): on host 3 every
  setup choice is permitted, the step text holds neither "aren't allowed" nor
  "Not allowed", the fixture agent is ready and chosen, a question about a
  changed line is answered by the fixture agent, no send is refused, and no
  real `claude` or `codex` first on `PATH` ran. With the old fixed list it
  fails as recorded above.
- AC3. `core_agent_profile`: hosts 0, 4, 5 (named as both kinds) and 8 have
  no policy and are refused `host_not_mapped`; no hosts named, none mapped.
  The course: the host past the review's has no policy and is refused
  `host_not_mapped`.
- Also passed: `core_agent_setup`, `core_agent_entry`,
  `core_agent_chat_scope`, `application_agent_invocation_host`,
  `application_agent_setup_host`, `application_private_review_host`,
  `application_follow_up_host`, `application_tour_agent_conversation`,
  `sqlite_agent_setup_storage`, `qt_claude_process_wrapper`,
  `qt_custom_agent_check`, `qt_sandbox_wrapper`,
  `qt_review_tour_agent_setup_call`,
  `application_agent_setup_host_policy_public_path`,
  `application_fixture_agent_guard_public_path`,
  `application_agent_queue_windows_public_path`,
  `application_agent_chat_helpers_public_path`,
  `application_agent_chat_composition_contract`,
  `application_agent_invocation_composition_contract`,
  `application_setup_destination_public_path`,
  `application_remembered_connection_public_path`,
  `architecture_boundaries`, `test_network_isolation_manifest`,
  `qualification_case_inventory_contract`; the full dev tree builds;
  clang-format 22 check on every touched C++ file; clang-tidy 22 clean on
  every touched translation unit; the documentation gate.
- Review round (2026-11-29). The course gains the owner's [[BPR-2256]]
  case: a first Enterprise server added at run time through the account
  setup (`SetupUnconfiguredEnterprise`). At start only host 1 is mapped;
  Continue adds the server and maps host 2 with exactly the Enterprise
  policy; its pull request opens on host 2, every setup choice is permitted
  and no refusal is shown. With `synchronize_setup_servers`' restatement
  removed the course fails: "adding the server maps its host with the
  Enterprise policy: review host none, mapped 1", and with that check also
  skipped, "every agent is allowed on the server added at run time: decided:
  Fixture agent-host_not_mapped". The other three run-time
  restatements (native device adoption, a `gh` account, a copied profile)
  share `refresh_agent_host_policies` but have no course of their own.
- `application_review_round_trip_composition_contract`: the production app
  manifest digest moved (`0eb1e80c…` to `98f2531d…`) and is resealed with a
  BPR-2257 note; the full application and mutation-branch digests are
  unchanged. The case inventories did not move. The review round moved it
  again (`98f2531d…` to `3d316702…`), resealed with its own note.
- Review round reruns passed: the course above, `core_agent_profile`,
  `application_agent_invocation_host`, `application_agent_setup_host`,
  `application_private_review_host`, `application_follow_up_host`,
  `application_tour_agent_conversation`,
  `application_agent_setup_host_policy_public_path`,
  `application_fixture_agent_guard_public_path`,
  `application_agent_queue_windows_public_path`,
  `application_agent_chat_helpers_public_path`,
  `application_agent_chat_composition_contract`,
  `application_agent_invocation_composition_contract`,
  `application_review_round_trip_composition_contract`,
  `application_setup_destination_public_path`,
  `application_remembered_connection_public_path`,
  `architecture_boundaries`, `test_network_isolation_manifest`,
  `qualification_case_inventory_contract`; full dev build; clang-format 22
  and clang-tidy 22 on the files this round touched; the documentation gate.
