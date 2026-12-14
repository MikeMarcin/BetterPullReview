Start with a short summary for the author: how many items, what most needs
them. Then end the answer with one block fenced `bpr-feedback-evaluation`
holding every verdict, as JSON:

```bpr-feedback-evaluation
{"items": [
  {"item": "thread:PRRT_kwDOAbc", "disposition": "fix",
   "reason": "The timeout is in seconds but the name says nothing of it.",
   "plan": "Rename timeout to timeoutSeconds in src/net/client.cpp and its two callers.",
   "references": [{"path": "src/net/client.cpp", "startLine": 40, "endLine": 42}]}
]}
```

- `item` is the item's identity exactly as the data gives it.
- `disposition` is one of that item's `dispositions`.
- `reason` is one or two sentences, addressed to the author.
- `plan` is given for `fix` only.
- `references` lists the candidate's lines the reason rests on; it may be
  empty.
- Give one entry per item. An item you could not evaluate is left out, and
  the author sees it as not evaluated.
