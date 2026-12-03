---
schema: "implement-rfc.card.v1"
id: "BPR-2474"
title: "Read retained selected-file bytes before probing the Git cache"
status: "Done"
rfcs: []
depends_on: []
priority: "P2"
platforms: ["mac", "win", "linux"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2473--BPR-2474--48a5b05a99d7.json"}
acceptance: [{"criterion":"AC-1","outcome":"pass","revision":"f8adb123c","evidence":{"kind":"command","detail":"application_epoch_host verified exact bytes with zero extra local Git materializations or remote fetches on both retained sides."}},{"criterion":"AC-2","outcome":"pass","revision":"f8adb123c","evidence":{"kind":"command","detail":"A smaller retained read respected its byte limit. Changing the selected grant during the disk miss stopped the old remote read. Complete-cache, stale-grant and fallback cases passed."}},{"criterion":"AC-3","outcome":"pass","revision":"f8adb123c","evidence":{"kind":"command","detail":"The application host and offscreen progressive, in-flight, failed-in-flight and file safety courses covered file opening."}}]
---

# Read retained selected-file bytes before probing the Git cache

Reopening a selected file currently asks Git for both blobs before looking
at verified bytes retained for the same authority.

## Acceptance

- Reopening a two-sided sparse file served from retained bytes needs zero Git materialization calls and zero remote reads.
- Preserve byte limits, exact path and side grants, revocation and the disk fallback on a miss.
- Exercise the application host and file-opening public paths.

## Verification

The selected-file test opens a cold two-sided text diff through the application
host and verifies the exact text returned on reopening each side. The two
reopens previously called Git cache materialization twice. They now call it
zero times and add zero remote requests. Requesting the retained bytes with a
smaller limit returns the size refusal without reading Git or copying the bytes.

The host checks the exact file and side before using retention, then checks the
grant and generation again before publication. A regression case reselects a
previously prepared file while Git is looking for the former selection's blob.
The disk miss completes and the former selection starts zero remote reads. The
existing grant revocation, replacement, cancellation, complete-cache and
per-side fallback cases passed.

One Debug run stopped at the existing assertion combining the number of remote
reads with a 20 ms timing bound. The assertions now report the two conditions
individually. On the repeat both passed, with zero remote reads and simulated
prepared open times of 11.2 and 11.6 ms.

The offscreen progressive PR open, successful and failed in-flight file opens,
and selected-file safety courses passed.
