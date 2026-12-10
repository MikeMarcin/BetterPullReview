---
schema: "implement-rfc.card.v1"
id: "BPR-2600"
title: "Windows: title row keeps mode names and keys at 1600 with the platform font"
status: "Backlog"
rfcs: ["RFC-BPR-0136"]
depends_on: []
priority: "P2"
platforms: ["win"]
metadata: {"reservation":"docs/issues/_reservations/BPR-2599--BPR-2600--b61d28453be9.json","origin":"BPR-2546 implementer report, 2026-12-09"}
acceptance: [{"criterion":"The Windows 0.5.5 title-row and review-bar failures pass on a Windows run, with the check widened by the platform font's measured width or the fold order accepted","outcome":"pass","revision":"86775024c","evidence":{"kind":"command","detail":"Windows station JaegAW (ssh aito-main-win), windows-qualification-release (Release), Qt 6.12.1 offscreen at the platform font, main 86775024c, each row's CTest command and environment run directly from the SSH session (the network sandbox cannot start a process there, BPR-2205): qt_workbench_title_row_scale_{100,125,200} and _wide 6 of 6 pass ('workbench-title-row:pass'; at 1600 the engine long-title row prints 'SWITCHER_FOLD:engine:long:1600:names and keys:405', and the 1728 and 1512 MacBook Pro widths keep names and keys); qt_workbench_window_scale_{100,125,200} and _wide 6 of 6 pass. Neither widening nor a fold-order decision is needed: the Windows Ctrl+N keys fit at 1600 at main. Logs C:\\bpr-winev\\a2581\\evidence\\d-title1, d-window1."}}]
---

# BPR-2600: Windows title row check at the platform font

BPR-2546's font_width helper widens only for the test stretch, so on Windows
the 1600 px check still runs with the wider Ctrl+1 keys. Run it on Windows and
either widen by the measured platform font or fold the keys first.

## Windows run (2026-12-10)

Station JaegAW (`ssh aito-main-win`), `windows-qualification-release`
(Release) at main `86775024c`, offscreen at the platform font. Each row ran
directly with its CTest environment from the SSH session; the network sandbox
cannot start a process there (BPR-2205).

| Rows | Result |
|---|---|
| `qt_workbench_title_row_scale_{100,125,200}` and `_wide` | 6 of 6 pass |
| `qt_workbench_window_scale_{100,125,200}` and `_wide` | 6 of 6 pass |

At 1600 the long-title `engine` row keeps every name and its `Ctrl+N` key
(`SWITCHER_FOLD:engine:long:1600:names and keys:405`), and the 1728 and 1512
widths do too. The 0.5.5 failures do not recur at main, so the check needs no
widening and no fold-order decision. Logs: `C:\bpr-winev\a2581\evidence\d-title1`,
`d-window1`.
