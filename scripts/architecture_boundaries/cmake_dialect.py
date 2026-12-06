"""CMake's regular-expression dialect and list semantics, in Python (RFC-BPR-0135).

The boundary rules were written for CMake's ``string(REGEX ...)`` and
``if(... MATCHES ...)``. A pattern copied into Python ``re`` means something
else, so the faithful port compiles each CMake pattern through
:class:`Regex`, which keeps CMake's meaning:

* ``.`` and ``[^x]`` match a newline; ``$`` matches only at the end of the
  input; ``{`` and ``}`` are literals; a backslash inside ``[...]`` is a
  literal member; ``\\c`` outside brackets is the literal ``c`` (``\\n`` is
  ``n``, ``\\d`` is ``d``); a range inside brackets starts after the character
  written before its ``-``, as Henry Spencer's engine reads it.
* In ``MATCHALL`` and ``REPLACE``, ``^`` matches again where the previous
  non-empty match ended (policy CMP0186 unset, as in a ``cmake -P`` script).
  After an empty match one character is copied and the next search starts
  after it, where ``^`` does not match.
* Lists split on ``;`` outside square brackets; ``\\;`` is a literal ``;``.

Python string literals written exactly as the CMake quoted arguments were
(``"[ \\t\\r\\n]*\\\\("``) hold the same pattern text, so rules copy their
patterns verbatim. ``tests/scripts/cmake_dialect_tests.py`` checks all of this
against vectors the real ``cmake`` produced.

The patterns are run by Python's backtracking engine, not CMake's, so a pattern
that crashes CMake's recursion on a long input does not crash here; the
lexer-based views are the long-term fix (RFC-BPR-0135, the comment and literal
fix).
"""

from __future__ import annotations

import re
from collections.abc import Iterator
from dataclasses import dataclass
from functools import lru_cache


class CMakeRegexError(ValueError):
    """A pattern CMake's engine would refuse to compile."""


# ----------------------------------------------------------------------------
# Parsing


@dataclass(frozen=True, slots=True)
class _Literal:
    char: str


@dataclass(frozen=True, slots=True)
class _Any:
    pass


@dataclass(frozen=True, slots=True)
class _Bol:
    pass


@dataclass(frozen=True, slots=True)
class _Eol:
    pass


@dataclass(frozen=True, slots=True)
class _Class:
    negated: bool
    members: tuple[tuple[str, str], ...]  # inclusive (low, high) ranges


@dataclass(frozen=True, slots=True)
class _Group:
    branches: tuple[tuple["_Piece", ...], ...]


@dataclass(frozen=True, slots=True)
class _Piece:
    atom: object
    quantifier: str  # "", "*", "+" or "?"


_SPECIAL_AFTER_ATOM = "*+?"


class _Parser:
    def __init__(self, pattern: str):
        self.pattern = pattern
        self.position = 0
        self.groups = 0

    def fail(self, reason: str) -> CMakeRegexError:
        return CMakeRegexError(f"cannot compile CMake regex {self.pattern!r}: {reason}")

    def peek(self) -> str:
        return self.pattern[self.position] if self.position < len(self.pattern) else ""

    def parse(self) -> tuple[tuple[_Piece, ...], ...]:
        branches = self.alternation()
        if self.position != len(self.pattern):
            raise self.fail("unmatched parentheses")
        return branches

    def alternation(self) -> tuple[tuple[_Piece, ...], ...]:
        branches = [self.branch()]
        while self.peek() == "|":
            self.position += 1
            branches.append(self.branch())
        return tuple(branches)

    def branch(self) -> tuple[_Piece, ...]:
        pieces: list[_Piece] = []
        while self.peek() not in ("", "|", ")"):
            pieces.append(self.piece())
        return tuple(pieces)

    def piece(self) -> _Piece:
        atom = self.atom()
        quantifier = ""
        if self.peek() and self.peek() in _SPECIAL_AFTER_ATOM:
            quantifier = self.peek()
            self.position += 1
            if self.peek() and self.peek() in _SPECIAL_AFTER_ATOM:
                raise self.fail("nested *?+")
        return _Piece(atom, quantifier)

    def atom(self) -> object:
        character = self.peek()
        self.position += 1
        if character == "(":
            # CMake compiles any number of groups; only 1-9 are reported.
            self.groups += 1
            branches = self.alternation()
            if self.peek() != ")":
                raise self.fail("unmatched parentheses")
            self.position += 1
            return _Group(branches)
        if character in _SPECIAL_AFTER_ATOM:
            raise self.fail("?+* follows nothing")
        if character == "^":
            return _Bol()
        if character == "$":
            return _Eol()
        if character == ".":
            return _Any()
        if character == "[":
            return self.character_class()
        if character == "\\":
            if self.position >= len(self.pattern):
                raise self.fail("trailing \\")
            escaped = self.pattern[self.position]
            self.position += 1
            return _Literal(escaped)
        return _Literal(character)

    def character_class(self) -> _Class:
        pattern = self.pattern
        negated = False
        if self.peek() == "^":
            negated = True
            self.position += 1
        members: list[tuple[str, str]] = []
        if self.peek() in ("]", "-"):
            members.append((self.peek(), self.peek()))
            self.position += 1
        while self.position < len(pattern) and pattern[self.position] != "]":
            if pattern[self.position] == "-":
                self.position += 1
                if self.position >= len(pattern) or pattern[self.position] == "]":
                    members.append(("-", "-"))
                else:
                    # Spencer: the range starts after the character written
                    # just before the '-', which is already a member.
                    low = ord(pattern[self.position - 2]) + 1
                    high = ord(pattern[self.position])
                    if low > high + 1:
                        raise self.fail("invalid [] range")
                    if low <= high:
                        members.append((chr(low), chr(high)))
                    self.position += 1
            else:
                members.append((pattern[self.position], pattern[self.position]))
                self.position += 1
        if self.position >= len(pattern):
            raise self.fail("unmatched []")
        self.position += 1
        return _Class(negated, tuple(members))


# ----------------------------------------------------------------------------
# Translation

NATIVE = "native"  # ^ only at the start of the input: MATCHES and REGEX MATCH
AT_BASE = "at-base"  # ^ always true: tried only at the search's base
NEVER = "never"  # ^ never true: a search that does not start at a base


def _class_char(character: str) -> str:
    if character in "\\]^-[":
        return "\\" + character
    if character == "\n":
        return "\\n"
    return character


def _emit(branches: tuple[tuple[_Piece, ...], ...], caret: str) -> str:
    return "|".join("".join(_emit_piece(piece, caret) for piece in branch) for branch in branches)


def _emit_piece(piece: _Piece, caret: str) -> str:
    atom = piece.atom
    if isinstance(atom, _Literal):
        text = re.escape(atom.char)
    elif isinstance(atom, _Any):
        text = "."
    elif isinstance(atom, _Bol):
        text = {NATIVE: r"\A", AT_BASE: "(?:)", NEVER: "(?!)"}[caret]
    elif isinstance(atom, _Eol):
        text = r"\Z"
    elif isinstance(atom, _Class):
        parts = []
        for low, high in atom.members:
            parts.append(_class_char(low) if low == high else f"{_class_char(low)}-{_class_char(high)}")
        body = "".join(parts)
        text = f"[{'^' if atom.negated else ''}{body}]" if body else ("(?s:.)" if atom.negated else "(?!)")
    elif isinstance(atom, _Group):
        text = f"({_emit(atom.branches, caret)})"
    else:  # pragma: no cover - the parser makes no other node
        raise TypeError(atom)
    if piece.quantifier and not isinstance(atom, (_Group, _Class, _Literal, _Any)):
        text = f"(?:{text})"
    return text + piece.quantifier


def translate(pattern: str, caret: str = NATIVE) -> str:
    """The Python ``re`` source (to compile with ``re.DOTALL``) for a CMake pattern."""
    return _emit(_Parser(pattern).parse(), caret)


def _caret_only_at_start(branches: tuple[tuple[_Piece, ...], ...]) -> bool:
    """True when every ``^`` is met before anything is consumed on its path,
    so it can only be tested at the position a match starts."""

    def branch_ok(branch: tuple[_Piece, ...], at_start: bool) -> bool:
        for piece in branch:
            atom = piece.atom
            if isinstance(atom, _Bol):
                if not at_start or piece.quantifier:
                    return False
                continue
            if isinstance(atom, _Group):
                if piece.quantifier and _contains_caret(atom.branches):
                    return False
                if not all(branch_ok(inner, at_start) for inner in atom.branches):
                    return False
                if not all(_consumes_nothing(inner) for inner in atom.branches):
                    at_start = False
                continue
            if isinstance(atom, _Eol):
                continue
            at_start = False
        return True

    return all(branch_ok(branch, True) for branch in branches)


def _contains_caret(branches: tuple[tuple[_Piece, ...], ...]) -> bool:
    for branch in branches:
        for piece in branch:
            if isinstance(piece.atom, _Bol):
                return True
            if isinstance(piece.atom, _Group) and _contains_caret(piece.atom.branches):
                return True
    return False


def _consumes_nothing(branch: tuple[_Piece, ...]) -> bool:
    return all(isinstance(piece.atom, (_Bol, _Eol)) for piece in branch)


def _any_literals(branches: tuple[tuple[_Piece, ...], ...]) -> tuple[str, ...]:
    """Literals of which every match contains at least one, or () when no
    such set is known."""
    found: list[str] = []
    for branch in branches:
        options = _branch_any_literals(branch)
        if not options:
            return ()
        found.extend(options)
    return tuple(dict.fromkeys(found))


def _branch_any_literals(branch: tuple[_Piece, ...]) -> tuple[str, ...]:
    """The most selective set of literals one of which every match of
    ``branch`` contains: a run of literal characters, or the alternatives of
    a group the branch must match at least once."""
    candidates: list[tuple[str, ...]] = []
    run = ""
    for piece in branch:
        atom = piece.atom
        if isinstance(atom, _Literal) and piece.quantifier in ("", "+"):
            run += atom.char
            if piece.quantifier == "+":
                candidates.append((run,))
                run = ""
            continue
        if isinstance(atom, (_Bol, _Eol)) and not piece.quantifier:
            continue
        if run:
            candidates.append((run,))
            run = ""
        if isinstance(atom, _Group) and piece.quantifier in ("", "+"):
            inner = _any_literals(atom.branches)
            if inner:
                candidates.append(inner)
    if run:
        candidates.append((run,))
    if not candidates:
        return ()
    return max(candidates, key=lambda option: (min(len(literal) for literal in option), -len(option)))


def _required_literal(branches: tuple[tuple[_Piece, ...], ...]) -> str:
    """The longest run of characters every match must contain, or ''."""
    if len(branches) != 1:
        return ""
    best = ""
    run = ""
    for piece in branches[0]:
        atom = piece.atom
        if isinstance(atom, _Literal) and piece.quantifier in ("", "+"):
            run += atom.char
            if piece.quantifier == "+":
                best = max(best, run, key=len)
                run = ""
            continue
        if isinstance(atom, (_Bol, _Eol)) and not piece.quantifier:
            continue
        best = max(best, run, key=len)
        run = ""
        if isinstance(atom, _Group) and piece.quantifier in ("", "+"):
            best = max(best, _required_literal(atom.branches), key=len)
    return max(best, run, key=len)


# ----------------------------------------------------------------------------
# Matching


@dataclass(frozen=True, slots=True)
class Match:
    """One CMake match: the matched text and ``CMAKE_MATCH_0..9`` ('' when unset)."""

    start: int
    end: int
    groups: tuple[str, ...]

    def group(self, number: int = 0) -> str:
        return self.groups[number] if number < len(self.groups) and number <= 9 else ""


def _match(found: re.Match[str], offset: int = 0) -> Match:
    groups = tuple("" if value is None else value for value in (found.group(0), *found.groups()))
    return Match(found.start() + offset, found.end() + offset, groups)


class Regex:
    """A compiled CMake pattern.

    ``literal`` is a run every match must contain; when ``prefilter`` is on
    and the text lacks it, the pattern is not run, with the same result.
    """

    __slots__ = ("pattern", "native", "_at_base", "_never", "_caret", "_caret_simple", "_plain", "literal", "any_of")

    def __init__(self, pattern: str):
        branches = _Parser(pattern).parse()
        self.pattern = pattern
        self.native = re.compile(_emit(branches, NATIVE), re.DOTALL)
        self._caret = _contains_caret(branches)
        self._caret_simple = _caret_only_at_start(branches)
        self._at_base = re.compile(_emit(branches, AT_BASE), re.DOTALL)
        self._never = re.compile(_emit(branches, NEVER), re.DOTALL)
        self.literal = _required_literal(branches)
        self.any_of = _any_literals(branches)
        # With no ``^`` and no empty match, CMake's stepping from each match's
        # end is exactly Python's own iteration, so ``finditer`` and ``sub``
        # run it in C. (No other CMake atom looks at its context, and ``$`` is
        # true only at the end, so a pattern that cannot match "" cannot match
        # empty anywhere.)
        self._plain = not self._caret and self.native.fullmatch("") is None

    def __repr__(self) -> str:
        return f"Regex({self.pattern!r})"

    def absent(self, text: str, prefilter: bool) -> bool:
        """True when the prefilter shows no match is possible: the required
        literal is missing, or none of the literals one of which every match
        contains is present."""
        if not prefilter:
            return False
        if self.literal and self.literal not in text:
            return True
        return bool(self.any_of) and not any(literal in text for literal in self.any_of)

    def search(self, text: str, *, prefilter: bool = True) -> Match | None:
        """``if(text MATCHES pattern)`` and ``string(REGEX MATCH ...)``."""
        if self.absent(text, prefilter):
            return None
        found = self.native.search(text)
        return None if found is None else _match(found)

    def matches(self, text: str, *, prefilter: bool = True) -> bool:
        return self.search(text, prefilter=prefilter) is not None

    def _find(self, text: str, base: int, bol: bool) -> Match | None:
        if base == 0:
            found = self.native.search(text)
            return None if found is None else _match(found)
        if not self._caret or not bol:
            found = self._never.search(text, base) if self._caret else self.native.search(text, base)
            return None if found is None else _match(found)
        if self._caret_simple:
            found = self._at_base.match(text, base)
            if found is not None:
                return _match(found)
            found = self._never.search(text, base + 1)
            return None if found is None else _match(found)
        found = self.native.search(text[base:])
        return None if found is None else _match(found, base)

    def iterate(self, text: str, *, prefilter: bool = True) -> Iterator[Match]:
        """The matches ``MATCHALL`` and ``REPLACE`` find, in CMake's order."""
        if self.absent(text, prefilter):
            return
        if self._plain:
            for found in self.native.finditer(text):
                yield _match(found)
            return
        base = 0
        bol = True
        length = len(text)
        while base <= length:
            found = self._find(text, base, bol)
            if found is None:
                return
            yield found
            if found.end == found.start:
                base = found.end + 1
                bol = False
            else:
                base = found.end
                bol = True

    def matchall(self, text: str, *, prefilter: bool = True) -> str:
        """``string(REGEX MATCHALL ...)``: the matches joined with ``;``."""
        return ";".join(found.group(0) for found in self.iterate(text, prefilter=prefilter))

    def replace(self, text: str, replacement: str, *, prefilter: bool = True) -> str:
        """``string(REGEX REPLACE ...)``; ``replacement`` is CMake's, after
        CMake's own string unescaping (``\\1``, ``\\n``, ``\\\\``)."""
        pieces = _replacement(replacement)
        if self._plain:
            if self.absent(text, prefilter):
                return text
            return self.native.sub(_template(pieces, self.native.groups), text)
        output: list[str] = []
        position = 0
        length = len(text)
        for found in self.iterate(text, prefilter=prefilter):
            output.append(text[position : found.start])
            for piece in pieces:
                output.append(found.group(piece) if isinstance(piece, int) else piece)
            if found.end == found.start:
                if found.end < length:
                    output.append(text[found.end])
                position = min(found.end + 1, length)
            else:
                position = found.end
        output.append(text[position:])
        return "".join(output)


@lru_cache(maxsize=None)
def _replacement(replacement: str) -> tuple[str | int, ...]:
    pieces: list[str | int] = []
    literal: list[str] = []
    index = 0
    while index < len(replacement):
        character = replacement[index]
        if character == "\\" and index + 1 < len(replacement):
            following = replacement[index + 1]
            if following.isdigit():
                if literal:
                    pieces.append("".join(literal))
                    literal = []
                pieces.append(int(following))
                index += 2
                continue
            if following == "n":
                literal.append("\n")
                index += 2
                continue
            if following == "\\":
                literal.append("\\")
                index += 2
                continue
            raise CMakeRegexError(f"replace-expression {replacement!r} has \\ followed by {following!r}")
        literal.append(character)
        index += 1
    if literal:
        pieces.append("".join(literal))
    return tuple(pieces)


@lru_cache(maxsize=None)
def _template(pieces: tuple[str | int, ...], groups: int) -> str:
    """``pieces`` as an ``re.sub`` template. A reference past the pattern's
    groups is CMake's empty ``CMAKE_MATCH_n``; an unset group is empty in both."""
    parts = []
    for piece in pieces:
        if isinstance(piece, int):
            if piece <= groups:
                parts.append(f"\\g<{piece}>")
        else:
            parts.append(piece.replace("\\", "\\\\"))
    return "".join(parts)


@lru_cache(maxsize=None)
def compile(pattern: str) -> Regex:  # noqa: A001 - mirrors re.compile
    return Regex(pattern)


# ----------------------------------------------------------------------------
# Lists and strings


def expand_list(value: str, *, keep_empty: bool = False) -> list[str]:
    """Split a CMake list as ``cmExpandList`` does: on ``;`` outside square
    brackets, ``\\;`` read as ``;``. Unquoted ``${var}`` drops empty
    elements; ``foreach(... IN LISTS ...)`` and ``list()`` keep them."""
    items: list[str] = []
    current: list[str] = []
    nesting = 0
    index = 0
    length = len(value)
    if not value:
        return []
    while index < length:
        character = value[index]
        if character == "\\" and index + 1 < length and value[index + 1] == ";":
            current.append(";")
            index += 2
            continue
        if character == "[":
            nesting += 1
        elif character == "]":
            nesting -= 1
        elif character == ";" and nesting == 0:
            if current or keep_empty:
                items.append("".join(current))
            current = []
            index += 1
            continue
        current.append(character)
        index += 1
    if current or keep_empty:
        items.append("".join(current))
    return items


def join_message(*arguments: str) -> str:
    """What the gate's ``message(FATAL_ERROR ...)`` override records:
    ``string(JOIN "" said ${ARGN})``, so ``;`` outside brackets vanishes."""
    return "".join(expand_list(";".join(arguments)))


def file_strings(text: str) -> list[str]:
    """``file(STRINGS path var)`` then ``foreach(line IN LISTS var)``.

    CR is ignored; a newline ends a line (kept even when empty); any other
    character that is not printable ASCII or a tab ends a string, which is
    kept only when nonempty. ``;`` in a line is escaped, but the list is then
    split with square-bracket nesting, so a ``[`` can join lines.
    """
    strings: list[str] = []
    current: list[str] = []
    for character in text:
        if character == "\n":
            strings.append("".join(current))
            current = []
        elif character == "\r":
            continue
        elif " " <= character < "\x7f" or character == "\t":
            current.append(character)
        else:
            if current:
                strings.append("".join(current))
            current = []
    if current:
        strings.append("".join(current))
    encoded = ";".join(line.replace(";", "\\;") for line in strings)
    return expand_list(encoded, keep_empty=True)


def find_reverse(text: str, needle: str) -> int:
    """``string(FIND ... REVERSE)``."""
    return text.rfind(needle)


def to_upper(text: str) -> str:
    """``string(TOUPPER)``: ASCII letters only."""
    return text.translate(_UPPER)


_UPPER = str.maketrans("abcdefghijklmnopqrstuvwxyz", "ABCDEFGHIJKLMNOPQRSTUVWXYZ")


def to_lower(text: str) -> str:
    return text.translate(_LOWER)


_LOWER = str.maketrans("ABCDEFGHIJKLMNOPQRSTUVWXYZ", "abcdefghijklmnopqrstuvwxyz")


_SPACE = " \t\n\v\f\r"


def strip(text: str) -> str:
    """``string(STRIP)``: leading and trailing ASCII whitespace."""
    return text.strip(_SPACE)


def strip_block_comments(text: str) -> str:
    """The gate's legacy ``bpr_strip_block_comments``: each ``/*`` through the
    first ``*/`` after it becomes one space, searching from the left; an
    unterminated ``/*`` and everything after it stay. It cannot tell a comment
    from a string literal (RFC-BPR-0135, the comment and literal fix)."""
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
