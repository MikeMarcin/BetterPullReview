#!/usr/bin/env python3
"""Regenerate tests/scripts/cmake_dialect_vectors.json from the real cmake.

    python3 tests/scripts/generate_cmake_dialect_vectors.py [--cmake PATH] [--check]

Each case's pattern, input and replacement are written to files and read by
one ``cmake -P`` script, so no CMake quoting stands between a case and what
CMake's own commands see. Each result comes back through ``string(HEX)``:
``file(WRITE)`` on Windows writes a newline as CRLF. The results are what
``tests/scripts/cmake_dialect_tests.py`` holds the Python translator
(``scripts/architecture_boundaries/cmake_dialect.py``) to. ``--check``
compares a fresh run with the committed file instead of writing it.
"""

from __future__ import annotations

import sys

# The tree's Python floor (BPR_PYTHON_MINIMUM_VERSION, RFC-BPR-0135). Keep this
# block free of syntax newer than the version it refuses, so an older
# interpreter reports the floor instead of failing partway through.
MINIMUM_PYTHON = (3, 13)

if sys.version_info < MINIMUM_PYTHON:
    sys.stderr.write(
        "generate_cmake_dialect_vectors.py requires Python {}.{} or newer; this is {}.{}.{} at {}.\n".format(
            MINIMUM_PYTHON[0],
            MINIMUM_PYTHON[1],
            sys.version_info[0],
            sys.version_info[1],
            sys.version_info[2],
            sys.executable,
        )
    )
    raise SystemExit(2)

import argparse
import json
import shutil
import subprocess
from pathlib import Path

REPOSITORY_ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(REPOSITORY_ROOT))
from scripts.contained_temporary_support import contained_temporary_directory  # noqa: E402

VECTORS = REPOSITORY_ROOT / "tests" / "scripts" / "cmake_dialect_vectors.json"
SEPARATOR = "\x1f"

# (operation, pattern, input, replacement). Operations:
# MATCHES   if(input MATCHES pattern): "1"/"0", then CMAKE_MATCH_0..9
# MATCH     string(REGEX MATCH)
# MATCHALL  string(REGEX MATCHALL), raw list value
# REPLACE   string(REGEX REPLACE)
# LIST      foreach(item IN LISTS input)
# ARGN      the gate's message override: string(JOIN "" said ${ARGN})
# LENGTH    list(LENGTH input)
# STRINGS   file(STRINGS) of the input's bytes, then foreach IN LISTS
# STRIP     string(STRIP)
# TOUPPER   string(TOUPPER)
# BLOCKS    the former gate's bpr_strip_block_comments (copied below verbatim),
#           now only the legacy-views control (boundary_legacy_views.py)
CASES: list[tuple[str, str, str, str]] = [
    # ^ matches again where the previous non-empty match ended.
    ("MATCHALL", "(^|[^a-z])fork[(]", "fork(fork(", ""),
    ("MATCHALL", "(^|[^A-Za-z0-9_.>:])(::)?fork[ \t\r\n]*\\(", "fork(fork( fork(", ""),
    ("MATCHALL", "^a", "aab", ""),
    ("MATCHALL", "^a", "aba", ""),
    ("MATCHALL", "^", "abc", ""),
    ("MATCHALL", "^a*", "aabaa", ""),
    ("MATCHALL", "a^b", "ab", ""),
    ("MATCHALL", "(x|^)a", "aaxa", ""),
    ("REPLACE", "^a", "aaba", "X"),
    ("REPLACE", "^", "abc", "<\\0>"),
    ("REPLACE", "^a*", "aab", "<\\0>"),
    ("REPLACE", "(^|[^A-Za-z0-9_])fs::", "fs::a fs::b(fs::c", "\\1std::filesystem::"),
    ("REPLACE", "(^|[^A-Za-z0-9_:])thread([^A-Za-z0-9_]|$)", "thread thread\nthread", "\\1std::thread\\2"),
    ("MATCHES", "(^|[^a-z])fork[(]", "xfork(", ""),
    ("MATCHES", "^fork", "xfork", ""),
    # Empty matches: one character is copied and ^ does not match after it.
    ("MATCHALL", "a*", "baaac", ""),
    ("MATCHALL", "a*", "baa", ""),
    ("MATCHALL", "x*", "abc", ""),
    ("MATCHALL", "x|", "ab", ""),
    ("MATCHALL", "b*$", "abb", ""),
    ("REPLACE", "a*", "baaac", "<\\0>"),
    ("REPLACE", "[ \t]*", "a b  c", "-"),
    ("REPLACE", "$", "ab", "<\\0>"),
    ("REPLACE", "[ \t\r\n]+", "a \t\nb\n", " "),
    # . and [^x] match a newline; $ only at the end of the input.
    ("MATCH", "a.b", "a\nb", ""),
    ("MATCH", "a[^x]b", "a\nb", ""),
    ("MATCH", "a$", "a\n", ""),
    ("MATCH", "a$", "a\nba", ""),
    ("MATCHES", "x[^;]*;", "x\n\n;", ""),
    # { and } are literals.
    ("MATCH", "a{2}", "aa a{2}", ""),
    ("MATCH", "\\{[^}]*\\}", "QFileInfo{path}.fileName()", ""),
    ("MATCH", "[{]", "a{", ""),
    # A backslash inside [...] is a literal member; \c outside is c.
    ("MATCH", "[\\]+", "x\\\\y", ""),
    ("MATCH", "[\\.]+", "a\\.\\b", ""),
    ("MATCH", "\\n", "xny\n", ""),
    ("MATCH", "\\d", "1d", ""),
    ("MATCH", "\\.", "a.b", ""),
    ("MATCH", "\\(\\)", "f()", ""),
    # Brackets: ] or - first is a member; ranges start after the previous char.
    ("MATCH", "[]a]+", "x]a]y", ""),
    ("MATCH", "[^]a]+", "]xy]", ""),
    ("MATCH", "[-a]+", "x-a-y", ""),
    ("MATCH", "[a-]+", "x-a-y", ""),
    ("MATCH", "[a-c-e]+", "xabcde-y", ""),
    ("MATCH", "[[]+", "a[[b", ""),
    ("MATCH", "[A-Za-z0-9_]+", "  word_1 ", ""),
    ("MATCH", "[&* \t\r\n]+", "a & *\tb", ""),
    # Alternation is leftmost-first, as Python's.
    ("MATCH", "a|ab", "ab", ""),
    ("MATCH", "(a|ab)(c|bcd)", "abcd", ""),
    ("MATCHES", "(QFile|QDir)([^A-Za-z0-9_]|$)", "QDirIterator QDir", ""),
    # Groups: unset groups are empty; CMAKE_MATCH_n after MATCHES.
    ("MATCHES", "^using[ \t\r\n]+([A-Za-z_][A-Za-z0-9_]*)[ \t]*=[ \t\r\n]*(.*)[ \t]*$",
     "using clock_alias = std::chrono::system_clock;", ""),
    ("MATCHES", "(a)|(b)", "b", ""),
    ("MATCHES", "(a(b)?)+", "aab", ""),
    ("MATCHES", "(a)(b)(c)(d)(e)(f)(g)(h)(i)(j)(k)(l)", "abcdefghijkl", ""),
    ("REPLACE", "(a)(b)(c)(d)(e)(f)(g)(h)(i)(j)(k)(l)", "abcdefghijkl", "\\9-\\1"),
    ("MATCHES", "", "abc", ""),
    ("MATCHALL", "", "ab", ""),
    ("REPLACE", "namespace[ \t]+([A-Za-z_][A-Za-z0-9_]*)[ \t]*=.*", "namespace fs = std::filesystem;", "\\1"),
    ("REPLACE", ".*=[ \t\r\n]*(::)?(std(::[A-Za-z_]+)?)[ \t]*$", "namespace ch = ::std::chrono", "\\2"),
    ("REPLACE", "(a)", "xay", "\\1\\n\\\\"),
    ("REPLACE", ".*::", "std::this_thread::sleep_for", ""),
    ("REPLACE", ".*[^A-Za-z0-9_]([A-Za-z_][A-Za-z0-9_]*)$", "std::ifstream& input", "\\1"),
    # Greedy repetition and backtracking.
    ("MATCH", "target_link_libraries[ \t]*\\([^)]*\\)", "target_link_libraries(a $<$<BOOL:ON>:fmt>) x)", ""),
    ("MATCHALL", "target_link_libraries[ \t]*\\([^)]*\\)", "target_link_libraries(a b)\ntarget_link_libraries( c\n d )", ""),
    ("MATCH", "\"([^\"\\\n]|\\.)*\"", "x \"a\\\"b\" y", ""),
    ("MATCHALL", "\"([^\"\\\n]|\\.)*\"", "\"a\" \"b;c\" \"d", ""),
    # Lists: ; outside brackets splits, \; is ;, brackets nest, empties kept by foreach.
    ("LIST", "", "a;b;;c", ""),
    ("LIST", "", "a\\;b;c", ""),
    ("LIST", "", "[a;b];c", ""),
    ("LIST", "", "a]b;c;d", ""),
    ("LIST", "", "[[a];b];c", ""),
    ("LIST", "", ";a;", ""),
    ("LIST", "", "", ""),
    ("LIST", "", "x\\y;z", ""),
    ("LENGTH", "", "a;b;;c", ""),
    ("LENGTH", "", "[x;y];z", ""),
    ("LENGTH", "", "", ""),
    ("LENGTH", "", ";", ""),
    ("ARGN", "", "pattern [^;{}]+ in;file", ""),
    ("ARGN", "", "a;b;;c", ""),
    ("ARGN", "", "unbalanced [ ; x", ""),
    # file(STRINGS): CR ignored, empty lines kept, control and non-ASCII
    # characters end a string, ; escaped, [ joins lines.
    ("STRINGS", "", "a;b\r\n\n  [x\ny]\n\tz\x01w\nét\nlast", ""),
    ("STRINGS", "", "if(APPLE)\n  x()\nendif()\n", ""),
    ("STRINGS", "", "one\n\n\ntwo", ""),
    ("STRINGS", "", "lone\rcr\n", ""),
    # string(STRIP) and string(TOUPPER).
    ("STRIP", "", " \t\n a b \r\n\v\f", ""),
    ("STRIP", "", "\x01x\x01", ""),
    ("TOUPPER", "", "abc_éz", ""),
    # The legacy block-comment view: leftmost /* to the first */ after it
    # becomes one space; an unterminated /* and everything after it stay.
    ("BLOCKS", "", "a /* b */ c /* d */e", ""),
    ("BLOCKS", "", "a /* b /* c */ d */ e", ""),
    ("BLOCKS", "", "x \"/*\" y */ z", ""),
    ("BLOCKS", "", "a /* unterminated", ""),
    ("BLOCKS", "", "a /* b */ c /* unterminated */ ok /* open", ""),
    ("BLOCKS", "", "/**/x/*/y*/", ""),
]

SCRIPT = r"""
function(bpr_strip_block_comments output_variable input)
    set(remaining "${input}")
    set(stripped "")
    while(TRUE)
        string(FIND "${remaining}" "/*" comment_start)
        if(comment_start EQUAL -1)
            break()
        endif()
        math(EXPR body_start "${comment_start} + 2")
        string(SUBSTRING "${remaining}" ${body_start} -1 body)
        string(FIND "${body}" "*/" body_end)
        if(body_end EQUAL -1)
            break()
        endif()
        string(SUBSTRING "${remaining}" 0 ${comment_start} code)
        string(APPEND stripped "${code} ")
        math(EXPR after_comment "${body_end} + 2")
        string(SUBSTRING "${body}" ${after_comment} -1 remaining)
    endwhile()
    string(APPEND stripped "${remaining}")
    set(${output_variable} "${stripped}" PARENT_SCOPE)
endfunction()
string(ASCII 31 sep)
file(STRINGS "${DIR}/count" count)
math(EXPR last "${count} - 1")
foreach(i RANGE 0 ${last})
    file(READ "${DIR}/${i}.op" op)
    file(READ "${DIR}/${i}.pattern" pattern)
    file(READ "${DIR}/${i}.input" input)
    file(READ "${DIR}/${i}.replacement" replacement)
    set(out "")
    if(op STREQUAL "MATCHES")
        foreach(n RANGE 0 9)
            unset(CMAKE_MATCH_${n})
        endforeach()
        if(input MATCHES "${pattern}")
            set(out "1")
        else()
            set(out "0")
        endif()
        foreach(n RANGE 0 9)
            string(APPEND out "${sep}${CMAKE_MATCH_${n}}")
        endforeach()
    elseif(op STREQUAL "MATCH")
        string(REGEX MATCH "${pattern}" out "${input}")
    elseif(op STREQUAL "MATCHALL")
        string(REGEX MATCHALL "${pattern}" out "${input}")
    elseif(op STREQUAL "REPLACE")
        string(REGEX REPLACE "${pattern}" "${replacement}" out "${input}")
    elseif(op STREQUAL "LIST")
        set(first TRUE)
        foreach(item IN LISTS input)
            if(first)
                set(out "${sep}")
                set(first FALSE)
            else()
                string(APPEND out "${sep}")
            endif()
            string(APPEND out "${item}")
        endforeach()
    elseif(op STREQUAL "ARGN")
        function(joiner)
            string(JOIN "" said ${ARGN})
            set(out "${said}" PARENT_SCOPE)
        endfunction()
        joiner("${input}")
    elseif(op STREQUAL "LENGTH")
        list(LENGTH input out)
    elseif(op STREQUAL "STRINGS")
        file(STRINGS "${DIR}/${i}.input" lines)
        set(first TRUE)
        foreach(item IN LISTS lines)
            if(first)
                set(out "${sep}")
                set(first FALSE)
            else()
                string(APPEND out "${sep}")
            endif()
            string(APPEND out "${item}")
        endforeach()
    elseif(op STREQUAL "STRIP")
        string(STRIP "${input}" out)
    elseif(op STREQUAL "TOUPPER")
        string(TOUPPER "${input}" out)
    elseif(op STREQUAL "BLOCKS")
        bpr_strip_block_comments(out "${input}")
    endif()
    string(HEX "${out}" out_hex)
    file(WRITE "${DIR}/${i}.out" "${out_hex}")
endforeach()
"""


def run_cmake(cmake: str) -> dict:
    version = subprocess.run([cmake, "--version"], check=True, capture_output=True, text=True).stdout.splitlines()[0]
    with contained_temporary_directory() as directory:
        base = Path(directory)
        (base / "count").write_text(str(len(CASES)), encoding="utf-8")
        for index, (operation, pattern, text, replacement) in enumerate(CASES):
            for suffix, value in (("op", operation), ("pattern", pattern), ("input", text), ("replacement", replacement)):
                (base / f"{index}.{suffix}").write_bytes(value.encode("utf-8"))
        script = base / "vectors.cmake"
        script.write_text(SCRIPT, encoding="utf-8")
        completed = subprocess.run([cmake, f"-DDIR={base}", "-P", str(script)], capture_output=True, text=True)
        if completed.returncode != 0:
            raise SystemExit(f"cmake failed:\n{completed.stdout}{completed.stderr}")
        vectors = []
        for index, (operation, pattern, text, replacement) in enumerate(CASES):
            output = bytes.fromhex((base / f"{index}.out").read_text(encoding="ascii")).decode(
                "utf-8", errors="surrogateescape"
            )
            vectors.append(
                {"operation": operation, "pattern": pattern, "input": text, "replacement": replacement, "output": output}
            )
    return {
        "schema": "bpr.cmake-dialect-vectors.v1",
        "generator": "tests/scripts/generate_cmake_dialect_vectors.py",
        "cmake": version,
        "separator": SEPARATOR,
        "vectors": vectors,
    }


def main(argv: list[str]) -> int:
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("--cmake", default=shutil.which("cmake") or "cmake")
    parser.add_argument("--check", action="store_true", help="compare with the committed vectors")
    arguments = parser.parse_args(argv)
    produced = run_cmake(arguments.cmake)
    text = json.dumps(produced, indent=1, ensure_ascii=True) + "\n"
    if arguments.check:
        committed = json.loads(VECTORS.read_text(encoding="utf-8"))
        if committed["vectors"] != produced["vectors"]:
            print(f"{VECTORS.relative_to(REPOSITORY_ROOT)} differs from {produced['cmake']}", file=sys.stderr)
            return 1
        print(f"vectors match {produced['cmake']}")
        return 0
    VECTORS.write_text(text, encoding="utf-8")
    print(f"wrote {len(produced['vectors'])} vectors from {produced['cmake']}")
    return 0


if __name__ == "__main__":
    raise SystemExit(main(sys.argv[1:]))
