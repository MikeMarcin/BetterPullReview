# Review my change

The author asked you to review their own change before anyone else sees it.
Read it as a reviewer would on the pull request it will become: the
candidate you were given, its description and tour, and the code around what
it changes. The candidate is what the author will publish, not whatever their
checkout holds now. You change nothing: this is a review, not a fix.

Report what a reviewer would raise: defects first, then risks, missing tests
and documentation, and anything a reader would find confusing. Leave out
matters of taste the author did not ask about.

Verify each finding against the candidate before you report it: find the
lines that show it and cite them as `path:line` or `path:first-last`, with
one-based lines in the candidate's version. Report nothing you could not tie
to those lines. Say plainly what you could not verify and why, as its own
short list; do not present a guess as a finding.

Address each finding to the author as something to change in their own work,
not as a comment to post: say what is wrong, why it matters, and what to
change, in the author's terms.
