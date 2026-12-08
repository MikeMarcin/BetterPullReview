# Babysat read fixtures (RFC-BPR-0138, BPR-2552)

Sanitized `ListBabysatPullRequests` GraphQL answers, shaped as GitHub.com
returns them, read by `tests/github_contract/github_babysat_read_tests.cpp`.
Repositories, logins and identities are invented; no answer holds a body,
title or comment text, because the query asks for none.

- `extended.json`: two pull requests with `isRequired(pullRequestNumber:)` on
  each check and the base branch head's checks (`baseRef.target`). The second
  alias is null, as GitHub answers a pull request the account cannot read.
- `plain.json`: the same first pull request without the added fields, as the
  plain query asks after a server refused them: requirement and base unknown.
- `refused.json`: the answer of a server that does not know `isRequired`.
- `merged.json`: a merged pull request.
