---
schema: "implement-rfc.card.v1"
id: "BPR-2646"
title: "qt_prompts_page expects English digit grouping and fails under Ubuntu's C.UTF-8 locale"
status: "Done"
rfcs: []
depends_on: []
priority: "P1"
platforms: ["linux"]
metadata: {"kind":"defect","reservation":"docs/issues/_reservations/BPR-2646--BPR-2651--e4ed9a37173c.json","found_by":"0.6.0 release build 168, Ubuntu 26.04 (WSL2) qualification-release (GCC 15.2 -O3, Qt 6.12.1 offscreen), source f79cfcad1, reproduced alone","related_cards":["BPR-2223"],"related_rfcs":["RFC-BPR-0129"]}
acceptance: [{"criterion":"AC1","outcome":"pass","revision":"cd995c145","evidence":{"kind":"command","detail":"Root cause: the unchanged build 168 binary fails under the box's LANG=C.UTF-8 and passes with LC_ALL=en_US.UTF-8. QLocale's C locale omits group separators, so the label reads 24576 and 8388608."}},{"criterion":"AC2","outcome":"pass","revision":"cd995c145","evidence":{"kind":"command","detail":"Fixed course passes on Ubuntu 26.04 under C.UTF-8 and on macOS dev (ctest -R qt_prompts_page)."}}]
---

# BPR-2646: the prompts page's size check assumes English digit grouping

## What is wrong

`qt_prompts_page` ([[BPR-2223]], RFC-BPR-0129 AC04) checks the "Also sent"
size label for the literal strings `24,576` and `8,388,608`. The page formats
the numbers with `QLocale{ }`, the reader's own locale, which is correct. The
Ubuntu 26.04 qualification box runs with `LANG=C.UTF-8`. Qt's C locale omits
group separators, so the label reads `24576` and `8388608` and the course
fails "class 8 by field name, class 9 where it is documented, the size
against both bounds". On macOS the locale is English, so the course passed.

## Fix

The course formats both bounds (`core::maximum_system_prompt_argument_bytes`,
`application::maximum_agent_input_bytes`) with `QLocale{ }`, the same way the
page does, and looks for those strings. Product code is unchanged.
