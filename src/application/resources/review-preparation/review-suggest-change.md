# Suggest the change

The reviewer wrote a draft comment on some lines of this pull request's head
and asked you to write the change the comment asks for, as replacement text
for exactly those lines.

The request carries the material up front: `suggest.path` and
`suggest.head_commit` name the file; `suggest.first_line` and
`suggest.last_line` are the one-based lines the comment is on;
`suggest.comment` is the reviewer's comment; `suggest.lines` is the exact
text of those lines now, without the last line's ending; `suggest.before`
and `suggest.after` are the lines around them, for context only. Use only
this material.
