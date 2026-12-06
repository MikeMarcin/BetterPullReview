"""The architecture gate's former comment stripping, kept only as a control.

RFC-BPR-0135's comment and literal fix moved the gate's comment-stripping and
line-comment rules from the CMake script's text surgery to the engine's lexer
views. What the script did is kept here, and nowhere in the gate, so the
contract can prove its comment and literal cases tell the two apart:
``BPR_BOUNDARY_CHECKER=legacy-views`` (``boundary_checker_support.py``) runs
the contract with each lexer view replaced by the derivation below, and those
cases must then fail.

- ``code_compact``: ``bpr_strip_block_comments``, then ``//[^\\r\\n]*`` to a
  space, then every whitespace run to one space (the GitHub CLI runner and the
  kept-runner sweep).
- ``bare``: ``bpr_strip_block_comments``, ``//[^\\n]*`` to a space, then one-
  character literals and one-line string literals to a space (the Qt
  shadowed-member rule).
- ``code``: ``//[^\\n]*`` to a space, block comments kept (the desktop
  notification rule; the SQLite rule removed the same text without the space).

None of them can tell a comment from a literal: a ``/*`` or ``//`` inside a
string starts a comment, an unterminated ``/*`` and everything after it stay,
and a raw string is read as ordinary quotes.
"""

from __future__ import annotations

LEGACY_VIEWS = ("code", "code_compact", "bare")


def strip_block_comments(text: str) -> str:
    """The gate's legacy ``bpr_strip_block_comments``: each ``/*`` through the
    first ``*/`` after it becomes one space, searching from the left; an
    unterminated ``/*`` and everything after it stay. ``BLOCKS`` vectors in
    ``cmake_dialect_vectors.json`` hold it to the CMake function."""
    pieces: list[str] = []
    position = 0
    while True:
        start = text.find("/*", position)
        if start == -1:
            break
        end = text.find("*/", start + 2)
        if end == -1:
            break
        pieces.append(text[position:start])
        pieces.append(" ")
        position = end + 2
    pieces.append(text[position:])
    return "".join(pieces)


def legacy_view(raw: str, name: str) -> str:
    """What the CMake script derived from a file's ``raw`` text where the
    gate now reads lexer view ``name``."""
    from architecture_boundaries import cmake_dialect

    def replace(text: str, pattern: str, replacement: str) -> str:
        return cmake_dialect.compile(pattern).replace(text, replacement, prefilter=False)

    if name == "code":
        return replace(raw, "//[^\n]*", " ")
    if name == "code_compact":
        code = replace(strip_block_comments(raw), "//[^\r\n]*", " ")
        return replace(code, "[ \t\r\n]+", " ")
    if name == "bare":
        code = replace(strip_block_comments(raw), "//[^\n]*", " ")
        code = replace(code, "'([^'\\\\\n]|\\\\.)'", " ")
        return replace(code, "\"([^\"\\\\\n]|\\\\.)*\"", " ")
    raise ValueError(f"the gate never derived view {name!r} itself")
