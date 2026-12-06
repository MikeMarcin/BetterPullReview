"""What the ported rules read through: the CMake script's commands, in Python.

The architecture and core gates were CMake scripts. Their faithful port
(RFC-BPR-0135) keeps each rule's logic, patterns and messages, so a rule
reads like the block it came from: ``g.read(path)`` is ``file(READ)``,
``g.glob(...)`` is ``file(GLOB_RECURSE)``, ``g.m(text, pattern)`` is
``if(text MATCHES pattern)`` and ``say(...)`` is the gate's
``message(FATAL_ERROR ...)`` override. A rule that reads code without its
comments or literals takes the engine's lexer views through ``g.view``; the
script's own comment stripping is gone (RFC-BPR-0135, the comment and literal
fix). Every read goes through the engine's
context, so each file is read once per run and an unreadable file fails the
run closed.

A rule is registered with :meth:`Registry.rule`. ``g.read`` of a missing
file is what stopped the whole CMake script; here the missing file is recorded
once as a violation and the rule that read it stops there, keeping what it
already said, while every other rule still runs (declared difference D2). A
file that exists but cannot be read is the engine's recorded failure, so the
run is incomplete (exit 2), never a pass.
"""

from __future__ import annotations

from collections.abc import Callable, Iterable, Iterator
from pathlib import Path
from typing import Any

from cpp_architecture_rules.engine import Context
from cpp_architecture_rules.rules import Procedure, Rule

from . import cmake_dialect
from .cmake_dialect import Match, expand_list, join_message


class MissingFile(Exception):
    """``file(READ)`` of a missing file: CMake stopped the script here."""

    def __init__(self, path: str):
        super().__init__(path)
        self.path = path


class UnreadableFile(Exception):
    """A file that exists but could not be read; the engine recorded why."""


class ScriptStop(Exception):
    """A CMake command error, such as ``string(SUBSTRING)`` out of range, that
    stopped the script. The rule stops there, keeping what it already said;
    a rule that had said nothing yet fails the run (exit 2), as the script's
    error failed it."""


def say(*parts: str) -> str:
    """The message ``message(FATAL_ERROR part...)`` records."""
    return join_message(*parts)


class Gate:
    """One run's CMake-script state over the engine's context."""

    def __init__(self, context: Context):
        self.context = context
        self.prefilter = context.prefilter
        self._cache: dict[str, Any] = {}
        self._replaced: dict[tuple[str, str, str], str] = {}
        self.reported_missing: set[str] = set()
        root = getattr(context.tree, "root", None)
        self.root = context.tree.describe() if root is None else Path(root).as_posix()

    # -- files ---------------------------------------------------------------

    def exists(self, path: str) -> bool:
        """``if(EXISTS "${BPR_ROOT}/path")`` for a file."""
        return self.context.exists(path)

    def read(self, path: str) -> str:
        """``file(READ "${BPR_ROOT}/path" contents)``."""
        return self.view(path, "raw")

    def view(self, path: str, name: str) -> str:
        """One file through an engine view: ``raw``, ``compact``, ``code``
        (comments removed), ``code_compact``, ``bare`` (comments removed,
        literals emptied) or ``bare_compact``. The non-raw views come from the
        engine's C++ lexer, so a ``/*`` or ``//`` inside a literal is not a
        comment and an unterminated comment runs to the end of the file."""
        text = self.context.read_view(path, name)
        if text is None:
            if self.context.exists(path):
                raise UnreadableFile(path)
            raise MissingFile(path)
        return text

    def read_if_exists(self, path: str, default: str = "") -> str:
        return self.read(path) if self.exists(path) else default

    def strings(self, path: str) -> list[str]:
        """``file(STRINGS path lines)`` then ``foreach(line IN LISTS lines)``."""
        return cmake_dialect.file_strings(self.read(path))

    def glob(self, *patterns: str) -> list[str]:
        """``file(GLOB_RECURSE out LIST_DIRECTORIES false "${BPR_ROOT}/<pattern>" ...)``:
        the last component matched in every directory below the rest, sorted."""
        globs = []
        for pattern in patterns:
            directory, _, name = pattern.rpartition("/")
            if directory:
                globs.append(f"{directory}/**/{name}")
            else:
                # Below the root, the tree lists only the scan roots (no scan
                # starts at the root); the root's own file is named.
                globs.extend((name, f"**/{name}"))
        return list(self.context.scope(tuple(globs)))

    def glob_flat(self, *patterns: str) -> list[str]:
        """``file(GLOB out LIST_DIRECTORIES false "${BPR_ROOT}/<pattern>" ...)``."""
        return list(self.context.scope(tuple(patterns)))

    def sha256(self, path: str) -> str:
        """``file(SHA256 path out)``: over the file's exact bytes."""
        source = self.context.source(path)
        if source is None:
            if self.context.exists(path):
                raise UnreadableFile(path)
            raise MissingFile(path)
        return source.sha256

    def absolute(self, path: str) -> str:
        """``${BPR_ROOT}/path`` as the CMake script spelled it."""
        return f"{self.root}/{path}"

    def cached(self, key: str, compute: Callable[[], Any]) -> Any:
        """A value several blocks of the script computed once and shared."""
        if key not in self._cache:
            self._cache[key] = compute()
        return self._cache[key]

    # -- strings -------------------------------------------------------------

    def m(self, text: str, pattern: str) -> Match | None:
        """``if(text MATCHES pattern)``; the match carries ``CMAKE_MATCH_n``."""
        return cmake_dialect.compile(pattern).search(text, prefilter=self.prefilter)

    def match(self, text: str, pattern: str) -> str:
        """``string(REGEX MATCH pattern out text)``."""
        found = self.m(text, pattern)
        return "" if found is None else found.group(0)

    def matchall(self, text: str, pattern: str) -> str:
        """``string(REGEX MATCHALL pattern out text)``: the raw list value."""
        return cmake_dialect.compile(pattern).matchall(text, prefilter=self.prefilter)

    def matchall_items(self, text: str, pattern: str) -> list[str]:
        """``foreach(item IN LISTS out)`` over a ``MATCHALL`` result."""
        return expand_list(self.matchall(text, pattern), keep_empty=True)

    def length(self, value: str) -> int:
        """``list(LENGTH value n)``."""
        return len(expand_list(value, keep_empty=True))

    def replace(self, text: str, pattern: str, replacement: str) -> str:
        """``string(REGEX REPLACE pattern replacement out text)``. Many rules
        compact the same file the same way, so each result is kept for the run."""
        key = (pattern, replacement, text)
        replaced = self._replaced.get(key)
        if replaced is None:
            replaced = cmake_dialect.compile(pattern).replace(text, replacement, prefilter=self.prefilter)
            self._replaced[key] = replaced
        return replaced


def gate(context: Context) -> Gate:
    """The run's :class:`Gate`, made once per engine context."""
    existing = getattr(context, "_bpr_gate", None)
    if existing is None:
        existing = Gate(context)
        context._bpr_gate = existing  # type: ignore[attr-defined]
    return existing


Body = Callable[[Gate], Iterator[str]]


class Registry:
    """The rules of one gate, in the order the CMake script ran them."""

    def __init__(self) -> None:
        self.rules: list[Procedure] = []

    def add(self, declared: Rule) -> Rule:
        """A rule of one of the engine's declared kinds."""
        self.rules.append(declared)
        return declared

    def rule(self, rule_id: str, *, needs: Iterable[str] = ()) -> Callable[[Body], Body]:
        def register(body: Body) -> Body:
            def function(context: Context, _rule: Procedure) -> Iterator[str]:
                state = gate(context)
                said = 0
                try:
                    for message in body(state):
                        said += 1
                        yield message
                except MissingFile as missing:
                    if missing.path not in state.reported_missing:
                        state.reported_missing.add(missing.path)
                        yield context.ruleset.missing_message.format(path=missing.path)
                except UnreadableFile:
                    return
                except ScriptStop:
                    if not said:
                        # CMake's run failed here; a rule that has said
                        # nothing must not pass, so the check is incomplete.
                        raise
                    return

            function.__name__ = body.__name__
            function.__doc__ = body.__doc__
            self.rules.append(Procedure(id=rule_id, function=function, needs=tuple(needs)))
            return body

        return register
