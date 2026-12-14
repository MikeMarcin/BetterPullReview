---
schema: "implement-rfc.card.v1"
id: "BPR-2614"
title: "Bind the Feedback push to the approved commit"
status: "Done"
rfcs: ["RFC-BPR-0124"]
depends_on: []
priority: "P1"
metadata: {"reservation":"docs/issues/_reservations/BPR-2610--BPR-2626--a84724a6da73.json","review":"75e0879dd","finding":"A5"}
acceptance: [{"criterion":"AC01","outcome":"pass","revision":"dfb5f2c4997132f36d2497f4e218f45125e9007d","evidence":{"kind":"command","detail":"macOS dev CTest passed core_feedback_response and application_feedback_response_desktop_public_path. The desktop course passed again with jitter seed 2614 and 125% font stretch. A real Git worktree gained an extra commit after a refused push. Resume returned to preview, the remote stayed unchanged and no reply was sent. An unchanged retry succeeded. core_local_changes verifies the exact refspec."}}]
---

# Bind the Feedback push to the approved commit

Review A5 at `75e0879dd`.

**Reproduced through the offscreen desktop workflow with real Git.** Let Push and post replies make its commit, then refuse the push by advancing the temporary bare remote. Put the remote back at its original tip. Make an unrelated commit adding `extra.txt` to the local branch from outside the app. Press Resume. The remote advanced to the extra commit, while the response record still identified the earlier approved commit. The change reached the bare remote before the PR observation ran.

## Acceptance

- **AC01** An extra commit made after approval cannot reach the remote through Resume. An unchanged attempt can still succeed.
