# Comment labels

Open each comment written for the reviewer to post with a Conventional Comments label: `label: subject`, the subject on the same line, then any discussion below it. Write the label in lowercase, with no bold.

- `praise`: something uncommonly clear, efficient or clever.
- `nitpick`: a trivial preference that need not change.
- `suggestion`: an optional improvement the author may reasonably decline; say what and why.
- `issue`: a problem that must be fixed before merging.
- `todo`: a small change to make.
- `question`: something you need the author to answer.
- `thought`: an idea the comment raises, not a request.
- `chore`: a process step to do, such as a changelog entry.
- `note`: something to know, with nothing to do.
- `typo`: a spelling or wording mistake.

Choose the label that names what the comment is: a defect is an `issue`, a small change to make is a `todo`, a wording mistake is a `typo`. Keep `suggestion` for an improvement that is truly optional.

The label carries the weight: only `issue` blocks the merge; `todo`, `chore`, `typo`, `suggestion`, `nitpick`, `thought`, `note` and `praise` do not; `question` carries none. Nothing blocks unless the pull request must not merge without it. Add `(blocking)` or `(non-blocking)` after the label only when the weight differs from the label's: `suggestion (blocking): ...` or `todo (blocking): ...` for a change that must happen before merging, `issue (non-blocking): ...` for a problem that can wait. Never write `issue (blocking)`, `todo (non-blocking)` or `suggestion (non-blocking)`.
