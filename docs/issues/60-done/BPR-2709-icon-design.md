---
schema: "implement-rfc.card.v1"
id: "BPR-2709"
title: "Keep the wave icon dark at small Finder sizes"
status: "Done"
rfcs: []
depends_on: []
metadata: {"criterion_coverage":["AC01","AC02"]}
acceptance: [{"criterion":"AC01","outcome":"pass","revision":"9278b8cec548780e6c20b2fd4d43e60a4ff29e7d","evidence":{"kind":"observation","detail":"Kept the canonical SVG digest, Windows frames and PNG size set. The generator reproduced all 12 outputs with --check. Five app icon tests passed. The Windows resource compiled with Zig rc."}},{"criterion":"AC02","outcome":"pass","revision":"9278b8cec548780e6c20b2fd4d43e60a4ff29e7d","evidence":{"kind":"observation","detail":"Compared the built Mac bundle resource with the generated ICNS and inspected the native Icon Services output. All 28 renders passed the dark tile check on macOS 27.3.1, including the formerly framed 32 pt 1x rendering. The documentation gate and 88 documentation tests passed."}}]
---

# Keep the wave icon dark at small Finder sizes

- AC01. Keep the reviewed SVG and other platform sizes intact. Derive the Mac bundle asset from the SVG without the small entries that cause a gray plate.
- AC02. Check icon bindings and the packaged icon at standard and Retina resolutions.
