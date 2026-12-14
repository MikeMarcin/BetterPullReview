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
