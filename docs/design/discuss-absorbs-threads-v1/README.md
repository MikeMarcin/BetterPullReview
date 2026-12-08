# Discuss with Threads inside it

A design candidate for
[RFC-DRAFT-0031](../../rfcs/assets/discuss-absorbs-threads-v1/RFC-DRAFT-0031-threads-becomes-a-layout-of-discuss.md),
2026-12-07. Nothing here is accepted yet.

[index.html](index.html) is one self-contained page: a working frame of the
merged Discuss page with a List layout (one row a thread, as the Threads
page has today) and a Cards layout (today's Discuss), and four arrangements of the one bar over them.

- **D, quick filters and one Filters menu**, is the owner's direction of
  2026-12-07 and what the RFC draft proposes: every filter in the menu, the
  pinned ones on the bar, a pill for any other that is on, and two rows when
  one does not fit. The Settings list under the frame is live.
- A (one row in three groups), B (a quiet bar and one Filters menu) and C
  (two rows) are the first round, kept for comparison.

The filters filter, the layouts share the selection, and the page's own
controls switch arrangement, window width (1440, 1100, 820) and theme. Drawn
with `frontend-design` on the product palette of
[discuss-busy-pr-v1](../discuss-busy-pr-v1/index.html).

The pull request, its people and its comments are made up. The frame is an
HTML reconstruction, not a render of the application, and is evidence of
nothing but the design.

## The owner's words, verbatim

> Should we merge threads into discuss? I know we had some good reasons them
> to be separate but I feel like there is a lot of feature overlap and perhaps
> threads is just better as a view toggle within discuss instead of a full on
> modality.

> Could we do something like filters menu but let you select quick filters
> which also show up in the one row bar, maybe as a settings option i think
> we may have done something similar in the past,
>
> I think some version of 2 rows is probably right when the window is too
> narrow.

> I think going from the threads view (list) to the cards view is not my
> favorite. There's probably a middle way where you can sit in list view and
> still expand just a single thread into cards instead of everything.
> Like i stil like cards view, but i just mean that little button on the row
> i dont like so much

So a row in the list opens where it is (its arrow, Space or Shift+Return),
one at a time (the owner, 2026-12-08: "One at a time"), and no button on a
row changes the layout.

> make sure that if i expand one thread and it collapses another that my
> screen doesn't go wild and move what i'm looking at underneath me

So the row pressed stays where it is: the list scrolls by exactly what
closed above it.

> Can't we just create temporary extra empty space for the scroll that
> ratchets down?

So where the list has nothing left to scroll, it puts empty space above its
first row instead. The space only shrinks: scrolling down uses it up before
any row moves, and it never comes back.

## Keys in the frame

A browser keeps ⌘J and ⌘3 for itself, so the frame uses `J` for Find and `L`
for the layout switch. Up and Down move, Return opens in Review, Space or
Shift+Return opens the thread under its row, Esc clears the search and then
goes back.
