---
schema: "implement-rfc.card.v1"
id: "BPR-2555"
title: "The babysitting grant and one rerun of a check"
status: "Done"
rfcs: ["RFC-BPR-0139"]
depends_on: ["BPR-2551", "BPR-2552", "BPR-2553"]
metadata: {"criteria":["AC01","AC02","AC03","AC04","AC08","AC09","AC10"],"milestone_plan":{"id":"babysit-pr-v1","path":"docs/rfcs/plans/babysit-pr-v1/milestone-plan.json"},"reservation":"docs/issues/_reservations/BPR-2551--BPR-2575--383fe83d58fc.json","imported_from":"docs/rfcs/assets/babysit-pr-v1/cards/DRAFT-0005-the-babysitting-grant-and-one-rerun-of-a-check.md"}
acceptance: [{"criterion":"AC01","outcome":"pass","revision":"5fcd2e2ff","evidence":{"kind":"command","detail":"`core_babysitting_acts`: both acts off when babysitting starts, the grant's words, end on turning off, Stop, the end or another account, and Pause blocks; `application_babysitting_host` `test_no_act_when_paused_stopped_or_under_another_account` (paused before and between the read and the send, Stop, another account); `application_babysitting_public_path`: Babysitting Options… starts both off with no words, shows each grant's words when turned on, and OK gives and Off ends the grants."}},{"criterion":"AC02","outcome":"pass","revision":"f03c4778e","evidence":{"kind":"command","detail":"`core_babysitting_acts`: with Checks that did not finish a timed-out required check is rerun once and not raised while it reruns, a failing conclusion is raised and not rerun, Never reruns nothing; `application_babysitting_host` `test_a_rerun_is_read_for_recorded_and_sent_once`."}},{"criterion":"AC03","outcome":"pass","revision":"f03c4778e","evidence":{"kind":"command","detail":"`core_babysitting_acts`: failing again after a rerun is raised (\"failed again after a rerun\") and not rerun on that commit; a check also failing on the base is never rerun."}},{"criterion":"AC04","outcome":"pass","revision":"907b008b8","evidence":{"kind":"command","detail":"`core_babysitting_acts`: no handle (\"GitHub offers no rerun for it\") and no write permission (\"the account may not rerun checks here\") send nothing and raise the failure with the reason; `github_babysat_read`: only a GitHub Actions run names its job, viewerPermission WRITE/MAINTAIN/ADMIN may rerun, READ may not."}},{"criterion":"AC08","outcome":"pass","revision":"907b008b8","evidence":{"kind":"command","detail":"`application_babysitting_host` `test_a_lost_answer_is_read_back_and_never_resent` (a read follows the lost answer and nothing is sent again) and the record written before the send (`RecordedFirst`); `sqlite_babysitting_store` keeps the acts across a relaunch; `core_babysitting_acts` lost answers for both acts."}},{"criterion":"AC09","outcome":"pass","revision":"907b008b8","evidence":{"kind":"command","detail":"`core_babysitting_acts`: every act logged with what and why; the host records one Standard diagnostic per act (`github.babysitting_rerun`, `github.babysitting_merge_base`) carrying operation, outcome and HTTP status only; `application_operation_diagnostics`, `application_logging*` pass with the two names added."}},{"criterion":"AC10","outcome":"pass","revision":"937cf6de7","evidence":{"kind":"command","detail":"`application_review_mutation_application_host`: a babysitting grant for either act is refused by the review-mutation host before any effect; `github_mutation_contract` `test_babysitting_acts_go_by_rest_exactly`: babysitting compiles only the job rerun and the update-branch merge naming the expected head, a body adding a rebase fails outbound validation."}}]
---

# The babysitting grant and one rerun of a check

## Scope and acceptance

Authoritative requirements: [RFC-BPR-0139](../../rfcs/RFC-BPR-0139-babysitting-reruns-a-check-and-merges-the-base-in.md), criteria `AC01`, `AC02`, `AC03`, `AC04`, `AC08`, `AC09`, `AC10`.

The babysitting grant in the review-mutation host, beside the one-shot grant, bound to a pull request, an account and one act; its end with the option, babysitting or the account; the refusal of every other operation under it. Core's decision that a rerun is due and its once-per-check-per-commit memory. The rerun mutation in the GitHub adapter, read-before-send and read-back after a lost answer, as the auto-merge control does it. The option's three values and the grant's words in Babysitting options…. The log entry and the diagnostic event. Establish, do not assume: which provider request reruns the failed jobs of a check for a signed-in person, for GitHub Actions and for other check producers, on GitHub.com and GitHub Enterprise Server, and how the account's permission to use it is read beforehand. Load `frontend-design:frontend-design` before the Qt work and say so in the report.

## Intended verification

Core tests for when a rerun is due. GitHub contract fixtures for the request, a refusal and a lost answer. Host tests that no act is sent when paused, stopped, ended or under a changed account, and that the never-list operations are refused under a babysitting grant. The live rerun of AC11 belongs to the closeout.

## Draft boundary

This is proposed work, not a live claim or acceptance record. No baseline,
implementation revision or passing result has been assigned. Follow the
[implementation entrypoint](../../rfcs/assets/babysit-pr-v1/IMPLEMENTATION_PROMPT.md).
