---
schema: "implement-rfc.card.v1"
id: "BPR-2647"
title: "qt_document_tab_face reads antialiased DejaVu Sans as a grey ink and fails in Light on Ubuntu"
status: "Done"
rfcs: []
depends_on: []
priority: "P1"
platforms: ["linux"]
metadata: {"kind":"defect","reservation":"docs/issues/_reservations/BPR-2646--BPR-2651--e4ed9a37173c.json","found_by":"0.6.0 release build 168, Ubuntu 26.04 (WSL2) qualification-release (GCC 15.2 -O3, Qt 6.12.1 offscreen, windows style), source f79cfcad1, reproduced alone","related_cards":["BPR-2211"],"related_rfcs":["RFC-BPR-0120"]}
acceptance: [{"criterion":"AC1","outcome":"pass","revision":"a1f3ce3c2","evidence":{"kind":"command","detail":"Root cause: on the unchanged build 168 binary the strip's renders (BPR_DOCUMENT_TAB_RENDER_DIR) draw the tabs in the profile's inks, but the course's reading of the words, the drawn pixel furthest from the face, found #838588 and #837d7b. Antialiased DejaVu Sans at the default size never covers a whole pixel with a stem, so no pixel reaches the ink. In front, the shorter frame.cpp's darkest pixel lost to the red close mark, so the two front tabs read in different inks."}},{"criterion":"AC2","outcome":"pass","revision":"a1f3ce3c2","evidence":{"kind":"command","detail":"Fixed course passes on Ubuntu 26.04 (ctest -R qt_document_tab_face, windows style, 8 strips) and on macOS dev."}}]
---

# BPR-2647: the document tab course reads DejaVu's antialiasing as the ink

## What is wrong

`qt_document_tab_face` ([[BPR-2211]]) draws a strip with two file tabs and a
report's tab and reads each tab's face and words from its pixels. The words
are the drawn colour furthest from the face. On Ubuntu 26.04 the offscreen
platform draws DejaVu Sans antialiased. At the strip's size a stem never
covers a whole pixel, so no pixel of a word reaches its ink:

- The Light tabs behind read `#838588` and `#837d7b`, lightness just over
  0.5. The check "its words dark" failed.
- In front, the darkest pixel of `frame.cpp` was lighter than the tab's red
  close mark, so the file tab's "words" were the red. The check "the report's
  tab in front ... its words in the same ink" failed.

The renders show the strip drawn correctly in the profile's colours. On
macOS the system font's stems reach the ink, so the course passed there.

## Fix

The course draws its strip without antialiasing (`QFont::NoAntialias` on the
host's font), so every pixel of a letter is the ink. Its checks are
unchanged. Product code is unchanged.
