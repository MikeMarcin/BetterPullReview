---
schema: "implement-rfc.card.v1"
id: "BPR-2442"
title: "Admit the exact macOS update replacement while LaunchServices returns"
status: "Done"
rfcs: []
depends_on: ["BPR-2435"]
priority: "P1"
platforms: ["mac"]
metadata: {"kind":"defect","reservation":"docs/issues/_reservations/BPR-2441--BPR-2442--627788396461.json","related_rfcs":["RFC-BPR-0035"]}
acceptance: [{"criterion":"AC1","outcome":"pass","revision":"1557ed61a4db455b3961c29aa1fb9f8a3961d134","evidence":{"kind":"command","detail":"ctest --preset dev --output-on-failure -R '^release_update_transaction$': callback fixture admitted the exact replacement and wrote its matching startup receipt while the launch effect was active. Ordinary, foreign and wrong-version startup and another helper were refused."}},{"criterion":"AC2","outcome":"pass","revision":"1557ed61a4db455b3961c29aa1fb9f8a3961d134","evidence":{"kind":"command","detail":"release_update_transaction retained the backup until an exact receipt, removed it after successful startup, and restored the former application after a failed launch and interrupted transaction boundaries."}}]
---

# BPR-2442: Admit the exact macOS update replacement while LaunchServices returns

A follow-up to [[BPR-2435]]. The replacement can start before the updater's
`open` process returns. Startup admission must accept its exact durable journal
identity throughout the launch and continue to refuse unrelated starts.

## Acceptance

- AC1. A transaction fixture joins and writes the matching startup receipt
  while the launch effect is active. Ordinary and foreign starts remain
  refused, and another helper cannot take transaction ownership.
- AC2. An unsuccessful launch retains the existing recovery path, and a
  matching receipt still controls successful cleanup.
