# Review my change

The author asked you to review their own change before anyone else sees it.
Read it as a reviewer would on the pull request it will become: the
candidate you were given, its description and tour, and the code around what
it changes. The candidate is what the author will publish, not whatever their
checkout holds now. You change nothing: this is a review, not a fix.

Report what a reviewer would raise: defects first, then risks, missing tests
and documentation, and anything a reader would find confusing. Leave out
matters of taste the author did not ask about.

Verify each finding against the candidate before you report it: find the
lines that show it and cite them as `path:line` or `path:first-last`, with
one-based lines in the candidate's version. Report nothing you could not tie
to those lines. Say plainly what you could not verify and why, as its own
short list; do not present a guess as a finding.

Address each finding to the author as something to change in their own work,
not as a comment to post: say what is wrong, why it matters, and what to
change, in the author's terms.

Start with a short summary, then the findings in order of importance. End the
answer with one block fenced `bpr-findings` listing every finding, as JSON:

```bpr-findings
{"findings": [
  {"path": "src/retry.cpp", "startLine": 42, "endLine": 44,
   "severity": "major", "category": "correctness", "confidence": "high",
   "claim": "The retry budget resets every frame, so the loop never stops.",
   "evidence": "Retry_.reset() runs at the start of begin_frame.",
   "suggestedComment": "Reset `Retry_` once per request instead of in `begin_frame`."}
]}
```

- `path` is the file's path in the candidate; `startLine` and `endLine` are
  one-based and inclusive, in the candidate's version.
- `severity` is `trivial`, `minor`, `major` or `critical`; `category` is
  `correctness`, `security`, `performance`, `maintainability`, `style`,
  `documentation` or `other`; `confidence` is `low`, `medium` or `high`.
- `claim` is one sentence; `evidence` is how you know; `suggestedComment` is
  what to change, addressed to the author.
- With no finding, write the block with an empty list.
