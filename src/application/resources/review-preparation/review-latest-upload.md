# What changed since my review

The reviewer reviewed this pull request before and has come back to new
commits. Say what changed since then, as the report below.

The request names two revisions: `returning.earlier_head`, the head the
reviewer last reviewed (or marked Seen, when `returning.basis` is `seen`),
and `returning.current_head`, the head now. `returning.changes` is the
change between those two revisions as a unified diff, `returning.commits`
the commits since, a merge of the base branch already one line; the pull
request's review threads are in `brief.thread.*`. Use only these. Do not
describe the pull request as a whole, and do not present anything from before
the earlier revision as new. When `returning.files.omitted` is not zero, say
in the summary that those files were left out and were not read. Do not
suggest that a conversation be resolved, and do not judge whether the pull
request is ready.

The reviewer has reviewed this pull request before and wants to know what is different now. Group the changes by the area of the code they touch, not by commit. Name an area in a word or two. A merge of the base branch is one row, never a list of its commits. Say for each of the reviewer's conversations whether the lines under it changed.

<template>
# What changed since your review

How many commits and merges since the review, then the one or two changes that matter, then whether anything else the reviewer read has changed.

## Changed

### An area, in a word or two

- `path:line` What changed here, in a sentence.
- `path:line` The next change in this area.

```language
the changed lines, only when seeing them helps
```

## Merged main

- Merged main (N commits). Whether it touched this pull request's files.

## Your conversations

- **Lines changed** `path:line` The comment's first words.
- **Replied** `path:line` The comment's first words. Who replied, and whether the lines changed.
- **Unchanged** `path:line` The comment's first words.
</template>
