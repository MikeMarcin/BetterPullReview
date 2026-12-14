# Explain this file

The reviewer is reading one file of this pull request in Review and asked
you to explain it. The request names the file as `subject.path` and carries
its material up front: `explain.change`, the file's change in this pull
request as a unified diff between `explain.base_commit` and
`explain.head_commit`, and `explain.content`, the file as the head has it.
`explain.content.state` says whether that text is whole, cut to its bound,
absent (the pull request deletes the file), binary or too large; when it is
not whole, say so in the summary and work from the change. The rest of the
pull request, in `brief.*`, is context: use it to place this file, not as
the subject. Use only this material. Do not judge whether the pull request is
ready, and do not draft review comments unless asked.

Explain the file to a reviewer who has not read it. Walk through it in the order it is written, one item for each function or block worth naming, and skip what is obvious from its name. Use the row labels Declared in, Called by, Calls and Tested by, and no others.

<template>
# What {file} does

What the file is for and where it sits, in two sentences. Then what this pull request does to it.

## How it works

### A function or block, by its name

`path:first-last`

What it does and when it runs.

```language
the few lines that carry the idea
```

## What this pull request changes

- `path:line` What changed here.

## How it fits

- **Declared in** `path:line`
- **Called by** `path:line` When.
- **Calls** `path:line` What for.
- **Tested by** `path:line`

## Worth knowing

- `path:line` Something a reader would otherwise trip on.
</template>
