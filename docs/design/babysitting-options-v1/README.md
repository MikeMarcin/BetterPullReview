# Babysitting Options: design round (BPR-2557)

Design pass for the window [RFC-BPR-0139](../../rfcs/RFC-BPR-0139-babysitting-reruns-a-check-and-merges-the-base-in.md)
AC12 asks the owner to accept, after its first look was rejected: "This window
is ugly. it needs some frontend design and maybe a look from a fable deep
worker to do the ux." The brief is in
[BPR-2557](../../issues/30-in-progress/BPR-2557-close-rfc-0139.md).

`frontend-design:frontend-design` was loaded first. The frames in `html/` are
drawings with invented pull requests, built by `build_frames.py` and rendered
headless to `png/` by `render.py` (Chrome on a throwaway profile; nothing
captured from a desktop). No product code changed and the application did not
run. `build_frames.py` reads the grant's words, the Rerun checks values and the
control labels out of the source and refuses to build a frame that says
anything else.

## What is wrong with the window today

Read from `babysitting_options_dialog` and `babysitting_options_form`
(`src/adapters/qt/src/home_babysitting_section.cpp`) and from an offscreen
render of the lane's build (302 × 266 with both acts off).

- **Hierarchy.** Nothing has rank. The heading is body text. The first thing
  read is a grey caveat. The two acts, the only things here that write to
  GitHub, come last and are marked least. `present()` calls `QDialog::open()`,
  which on macOS shows a sheet, so the title "Babysitting Options" is probably
  not on screen at all (not confirmed on the frozen build; every candidate
  works with or without a title bar).
- **Grouping.** Being told and letting BPR act are one undivided run, parted
  by 8 pixels. "After waiting" is a sibling of the checkbox it depends on, so
  it reads as a third choice.
- **Wording.** The always-told sentence holds its point for 20 words. No word
  says that the acts write to GitHub, that they act without a press, or that
  they are off unless turned on here. The spin box says "1 days".
- **Density.** No width was chosen: the window is as wide as its widest
  control, so three sentences wrap to three or four lines each and outweigh
  four controls. The window changes height as grants appear.
- **Alignment.** Two form layouts are stacked, each with its own label column
  and its own stretched fields (a two-digit spin box as wide as the pop-up).
  Under the macOS style a form layout also right-aligns labels and centres
  itself, by Qt's documented defaults, so the two halves need not share an
  edge there (not seen: the only render at hand is offscreen).
- **The acts and their grants.** The two acts use different controls and
  different grammar: a label with a pop-up, then a bare checkbox. Each grant
  is what the owner consents to, and it is drawn as a help caption in the
  theme's muted ink (`PlaceholderText`). That ink is tuned for the Base
  ground; on the dialog's Window ground it measured 3.9 to 1 in the offscreen
  render, under the 4.5 to 1 body text needs. Three grey paragraphs with three
  different jobs look the same.

## The candidates

Each is one sheet with the same five controls, the same words and the same
keyboard order. What differs is how being told is parted from acting, and
where a grant's words stand.

| | A: Form | B: Panels | C: Statement |
|---|---|---|---|
| Both acts on | [light](png/a-on-light.png) · [dark](png/a-on-dark.png) | [light](png/b-on-light.png) · [dark](png/b-on-dark.png) | [light](png/c-on-light.png) · [dark](png/c-on-dark.png) |
| Both acts off | [light](png/a-off-light.png) · [dark](png/a-off-dark.png) | [light](png/b-off-light.png) · [dark](png/b-off-dark.png) | [light](png/c-off-light.png) · [dark](png/c-off-dark.png) |
| Keyboard order and names | [frame](png/a-keys.png) | [frame](png/b-keys.png) | [frame](png/c-keys.png) |
| 1920 × 1080 at 100, 150, 200 % | [100](png/a-fit-100.png) · [150](png/a-fit-150.png) · [200](png/a-fit-200.png) | [100](png/b-fit-100.png) · [150](png/b-fit-150.png) · [200](png/b-fit-200.png) | [100](png/c-fit-100.png) · [150](png/c-fit-150.png) · [200](png/c-fit-200.png) |
| Size, acts off / on / longest | 468 × 288 / 378 / 394 | 496 × 314 / 406 / 406 | 716 × 336 / 336 / 351 |

- **A: Form.** One column. A rule parts being told from the acts, the acts
  get a heading, and each grant stands under the control that gives it, in the
  primary ink with the palette's Highlight at its edge (the edge Home's Active
  review card wears). The smallest of the three and the least new chrome; the
  nearest to a native macOS form. The sheet grows as a grant appears.
- **B: Panels.** Two bordered panels in the form of Home's sections. The
  first band names the pull request as Home's header names the section, and
  holds what I am told; the second band names the acts. The strongest parting
  of the two kinds, and the sheet looks like the Home it drops over. The
  tallest, with the most chrome.
- **C: Statement.** The choices in a tight column on the left; on the right,
  in words, what they amount to: what is always told, and what is allowed
  without asking (or "Nothing. Babysitting only tells me."). The consent
  reads as one statement and no control moves when a grant appears. The
  widest, and a grant is not beside the control that gives it.

Recommended: **A**. It answers each fault above with the least added, and
keeps the owner's standing rule for babysitting: compact, and no row of its
own for what fits on a line. B is the choice if the sheet should look like
Home; C if a steady size and one readable statement matter more than size.

## What every candidate keeps

- RFC-BPR-0139 AC01: both acts start off; turning one on shows the grant's
  words from `core::babysat_grant_words` and `core::babysat_merge_grant_words`,
  unchanged; off shows none. In C the grant labels live in the statement.
- What is always told stays said. Being told and acting on GitHub read as two
  different things.
- Controls, object names and accessors are unchanged: `babysittingRaiseReady`,
  `babysittingRaiseStillWaiting`, `babysittingWaitDays`, `babysittingRerun`
  (a combo box), `babysittingMergeBase` (a checkbox), `babysittingRerunGrant`,
  `babysittingMergeGrant`, `babysittingOptionsOk`.
- Keyboard order: Ready, Still waiting, Waiting time, Rerun checks, Merge the
  base in, Cancel, OK. Return is OK and Escape is Cancel.
- Accessible names: each control's own words, and "Waiting time" for the spin
  box, as today. Proposed with every candidate: the two act controls sit in a
  group named by the acts heading, and each act control takes its grant's
  words as its accessible description while on, so a screen reader hears what
  was just allowed without leaving the control.
- Fit: the tallest sheet is 406 and the widest 716, inside the 960 × 540 a
  1920 × 1080 display leaves at 200 %, with the longest title (elided on one
  line, whole in a tooltip) and a long base branch.
- Light and dark, from the palette and no style sheet. OK stays OK, as in the
  application's other OK and Cancel dialogs.

## Wording

The controls and the grants say what the application says today. The frames
change three things, each asked separately; a rejected one falls back to
today's words in the chosen layout.

| | Today | Proposed | Frame |
|---|---|---|---|
| Acts heading | none | "Allow on GitHub without asking" (C: "Allowed on GitHub without asking", over the grants) | [frame](png/wording-acts-heading.png) |
| Waiting time | a row of its own, "After waiting" | on the checkbox's line, "after" | [frame](png/wording-after-waiting.png) |
| Always told | "A failed required check, … are always told.", first in the window | "Always told: a failed required check, …", under the choices | [frame](png/wording-always-told.png) |

Also in the frames, and not asked:

- The heading reads "Babysitting #4037 Resize without dropping the retained
  frame", so a sheet without a title bar still says what it is.
- C alone adds "Nothing. Babysitting only tells me." where no act is on, and
  "Always told" as a heading over the list.
- "1 days" should read "1 day"; a defect, not a design choice.

## Notes for the build

- The waiting time moves inside `babysitting_options_form`, so Settings, Home
  & queue shows the same line. The always-told sentence is the dialog's own;
  the Settings lead is not changed here.
- Give the sheet a fixed content width and let its height follow the layout
  (`QLayout::SetFixedSize`), so a grant never squeezes or scrolls.
- Draw a grant in `WindowText`, never the muted ink. The always-told note
  stays muted; B and C stand it on a Base ground, where the theme's muted ink
  is readable, and A stands it on the Window ground, where it must be checked
  (`core::readable_muted_ink` takes the grounds it is read on).
- B draws its panels as Home's sections are drawn; whether that painter can be
  shared was not examined.

## Limits of these frames

They are HTML, not Qt: control drawing approximates the macOS style, the inks
are the accepted Home mock's tokens and not the theme's computed ones, and the
fit frames show geometry only (Windows and Linux draw their own controls).
Nothing was read with VoiceOver. The built window needs its own offscreen
render, its `application_babysitting_public_path` run and the owner's look.

## Owner review

Attended-review session `35c8634830ab8e6a6f2c456bb05fc420`, state
`~/.mask/attended-review/bpr2557-options-design-v001`: one question choosing
among A, B and C, and one Accept or Reject for each wording change. Open, not
yet answered, when this was written.

## Regenerate

```sh
python3 docs/design/babysitting-options-v1/build_frames.py
python3 docs/design/babysitting-options-v1/render.py
```
