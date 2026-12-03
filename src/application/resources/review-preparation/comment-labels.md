# Comment labels

Open each comment written for the reviewer to post with a Conventional Comments label: `label: subject`, the subject on the same line, then any discussion below it. Write the label in lowercase, with no bold.

- `praise`: something uncommonly clear, efficient or clever.
- `nitpick`: a trivial preference that need not change.
- `suggestion`: an improvement to code that works; say what and why.
- `issue`: a problem that must be fixed before merging.
- `todo`: a small change to make.
- `question`: something you need the author to answer.
- `thought`: an idea the comment raises, not a request.
- `chore`: a process step to do, such as a changelog entry.
- `note`: something to know, with nothing to do.
- `typo`: a spelling or wording mistake.
- `polish`: code that works and could read or run better now.

Choose the label that names what the comment is: a defect is an `issue` however small its fix, a small change to make is a `todo`, a process step is a `chore`, a wording mistake is a `typo`, a small quality improvement is `polish`, and a larger change of approach to code that works is a `suggestion`.

The label carries the weight: only `issue` blocks the merge; `todo`, `chore`, `typo`, `polish`, `suggestion`, `nitpick`, `thought`, `note` and `praise` do not; `question` carries none. Nothing blocks unless the pull request must not merge without it. Add `(blocking)` or `(non-blocking)` after the label only when the weight differs from the label's: `suggestion (blocking): ...` or `todo (blocking): ...` for a change that must happen before merging, `issue (non-blocking): ...` for a problem that can wait. Never write `issue (blocking)`, `todo (non-blocking)` or `suggestion (non-blocking)`.
