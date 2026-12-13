---
id: "RFC-DRAFT-0001"
title: "Stacked comparison with the earlier file above the later file"
status: "Proposed"
---

# Stacked comparison

## Problem and current behavior

A wide line can require horizontal scrolling in both halves of a side-by-side
comparison. One pane gives the line more width, but interleaves both revisions.
A reviewer following two versions of a function may want the full width for
each and a stable place to look for each version.

The owner raised this option during [Suggest change, Q4](../../RFC-BPR-0090-in-pane-suggest-change-for-pull-requests.md)
and left it outside that RFC. The [workbench](../../../ux/workbench-specification.md)
has a one-pane toggle on the bar and in View. The
[comparison map](../../../ux/diff-link-map-and-alignment-space-scrolling.md)
connects vertical intervals across a center gap. Turning that gap sideways
would give the ribbons horizontal endpoints, even though a change spans lines.

## Proposed behavior and boundaries

**Choose the arrangement.** Offer Side by side and Stacked under View › Two
panes. Choosing either shows both files. Remember this choice with the
reviewer's layout preferences, starting with Side by side for existing and
new profiles. The bar button and the current One pane shortcut still switch
between one pane and the chosen pair. Show the current arrangement in the
button glyph and name the destination in its tooltip and accessible action.

**Read the pair.** Split the available comparison height equally. The upper
pane shows the earlier revision, normally the base. The lower pane shows the
later revision, normally the head. Label both with their actual versions,
including for commit comparisons. Each uses the full comparison width.
Opening the existing drawer reduces both widths equally. Line details stays
below the pair. Keep the current window minimum. When another surface takes
space, scroll the documents and keep the active line in view.

**Follow a change.** In Stacked, replace the center ribbons with paired
markers in a narrow strip along the left edge of each source viewport. A
replacement has the same change number beside its extent on each side. A
pure addition or deletion has a boundary mark at the corresponding gap in
the other file. Matching lines need no marks. Hovering or focusing a marker
emphasizes its partner. Activating it reveals the pair using the existing
change navigation. Screen readers announce the change number, side, range
or gap, and counterpart. Keep these marks available with line numbers off.
Never draw a ribbon across source text or pad either file with blank lines.

One vertical scrollbar spans the pair. Wheel input in either pane, keyboard
navigation, dragging the thumb and revealing a result all use the existing
comparison position. Resolve each origin against its own visible height.
Horizontal scrolling stays local. Preserve the active side, source line,
selection and draft across layout changes. A missing side keeps its own
explanation and has no fabricated source or targets.

**Suggest a change.** Edit eligible head lines in the lower pane. The upper
file stays readable. Preserve the current range restrictions, draft text,
drawer preview and Escape behavior. Switching to one pane during editing
shows the head alone as Q4 requires. Returning to Stacked restores the same
edit below. A layout change never expands comment eligibility or posts work.

This proposal answers [[BPR-1731]] at design scope. It awaits adoption
before implementation. The earlier Q4 answer applies to one pane only.

## Acceptance

- **AC01** Choose Stacked, toggle to one pane and back by key, then restart.
  The chosen pair returns, the menu and bar agree, and an untouched profile
  still opens side by side.
- **AC02** Compare long lines with the drawer and Line details open. Both
  files retain the same available width. Scroll one horizontally and the
  other keeps its position.
- **AC03** Navigate an unequal replacement, insertion and deletion by
  pointer and keyboard. Both origins follow one comparison position, matched
  markers identify the same change without color, and a gap offers no line.
- **AC04** Edit a head suggestion, change layouts twice and press Escape.
  The original anchor, edited text and reviewer prose survive. A base-only
  or unavailable line still refuses an ineligible suggestion.
