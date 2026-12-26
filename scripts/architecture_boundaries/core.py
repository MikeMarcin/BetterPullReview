"""The functional-core dependency gate (``core_dependency_boundary``).

Ported from the core gate's former CMake script (RFC-BPR-0135; Git history
keeps it): each source's text is
normalized by the same steps, every pattern is the script's own, and each
message is the script's, byte for byte. Under the owner's amendment D4
(RFC-BPR-0135, 2026-12-06: "Yes, add D4") the port reports every violation,
where the script stopped at its first, and reads each ``target_link_libraries``
call to its own closing parenthesis, where the script's pattern stopped at the
first ``)`` inside a generator expression.

The script used plain ``message(FATAL_ERROR)``, so its messages keep any
``;`` they hold (the architecture gate's override drops them).
"""

from __future__ import annotations

from collections.abc import Iterator

from cpp_architecture_rules.engine import RuleSet

from . import cmake_dialect
from .cmake_dialect import expand_list
from .gate import Gate, Registry

SCAN_ROOTS = ("src/core",)
CORE_CMAKE = "src/core/CMakeLists.txt"

CORE_SOURCE_GLOBS = tuple(
    f"src/core/*.{suffix}" for suffix in ("c", "cc", "cpp", "cxx", "h", "hh", "hpp", "hxx", "m", "mm")
)

FILESYSTEM_EFFECTS = "absolute|canonical|weakly_canonical|relative|proximate|current_path|temp_directory_path|exists|status|symlink_status|is_regular_file|is_directory|is_symlink|is_block_file|is_character_file|is_fifo|is_socket|is_other|is_empty|equivalent|file_size|hard_link_count|last_write_time|space|copy|copy_file|copy_symlink|create_directory|create_directories|create_hard_link|create_symlink|create_directory_symlink|read_symlink|remove|remove_all|rename|resize_file|permissions|directory_iterator|recursive_directory_iterator|directory_entry"
STANDARD_CLOCKS = "(system|steady|high_resolution|utc|tai|gps|file)_clock"
FILE_STREAM_TYPES = "(w?([io]?fstream|filebuf)|basic_([io]?fstream|filebuf)<[^;{}]+>)"
ACQUISITION_TYPES = "std::(j?thread|" + FILE_STREAM_TYPES + ")"

FORBIDDEN_PATTERNS = (
    "#[ \t]*include[ \t]*[<\"]Q",
    "#[ \t]*include[ \t]*[<\"]Qt",
    "#[ \t]*include[ \t]*[<\"]sqlite3",
    "#[ \t]*include[ \t]*[<\"]curl",
    "#[ \t]*include[ \t]*[<\"](asio|boost/asio)",
    "#[ \t]*include[ \t]*[<\"](nlohmann|rapidjson|boost/json)",
    "#[ \t]*include[ \t]*[<\"](sys/socket|winsock)",
    "#[ \t]*include[ \t]*[<\"](windows\\.h|bcrypt\\.h|CommonCrypto/)",
    "(^|[^A-Za-z0-9_])(BCrypt[A-Za-z0-9_]*|BCRYPT_[A-Za-z0-9_]*|CC_SHA[A-Za-z0-9_]*)([^A-Za-z0-9_]|$)",
    "std::filesystem::[ \t\r\n]*(" + FILESYSTEM_EFFECTS + ")([^A-Za-z0-9_]|$)",
    "(^|[^A-Za-z0-9_:])((std::chrono::)?" + STANDARD_CLOCKS + "|std::filesystem::file_time_type::clock)::now[ \t\r\n]*\\(",
    # Headers and value/reference declarations are not effects. These known
    # forms acquire a file/worker or invoke host scheduling. A nonempty
    # constructor is conservative: it can also move an existing handle.
    ACQUISITION_TYPES + "[ \t\r\n]*([A-Za-z_][A-Za-z0-9_]*[ \t\r\n]*(=[ \t\r\n]*)?)?[({][ \t\r\n]*[^ \t\r\n)}]",
    "std::async[ \t\r\n]*(<[^;{}]+>)?[ \t\r\n]*\\(",
    "std::this_thread::(sleep_for|sleep_until|yield|get_id)[ \t\r\n]*\\(",
    "std::(j?thread)::hardware_concurrency[ \t\r\n]*\\(",
    "(^|[^A-Za-z0-9_])(std::)?random_device([^A-Za-z0-9_]|$)",
    "(^|[^A-Za-z0-9_.>:])(std::|::)?(time|clock|clock_gettime|gettimeofday|timespec_get|GetSystemTime|QueryPerformanceCounter|GetTickCount(64)?)[ \t\r\n]*\\(",
    "(^|[^A-Za-z0-9_.>:])(std::|::)?(localtime(_[rs])?|mktime|ctime(_[rs])?|strftime|_?tzset)[ \t\r\n]*\\(",
    "(^|[^A-Za-z0-9_.>:])(std::|::)?(rand|srand|random|srandom)[ \t\r\n]*\\(",
    "(^|[^A-Za-z0-9_.>:])(std::|::)?getenv[ \t\r\n]*\\(",
    "(^|[^A-Za-z0-9_.>:])(std::|::)?system[ \t\r\n]*\\(",
    "(^|[^A-Za-z0-9_.>:])(std::|::)?(fopen|freopen)[ \t\r\n]*\\(",
    "(^|[^A-Za-z0-9_.>:])(::)?(popen|fork|execve|CreateProcess)[ \t\r\n]*\\(",
    "(^|[^A-Za-z0-9_.>:])(::)?(socket|connect|listen)[ \t\r\n]*\\(",
    "(^|[^A-Za-z0-9_])(SecItem|CredRead|CredWrite|CredDelete)",
    "(^|[^A-Za-z0-9_])(SecretService|libsecret|secret_password_)",
    # Anchored like every other identifier pattern here: without the
    # boundary it matched inside ordinary uppercase words (an include guard's
    # `QUEUE`).
    "(^|[^A-Za-z0-9_])Q[A-Z][A-Za-z0-9_]*",
)

# Approved dependency inventory, not a definition of semantic determinism.
# External determinism governs computation; adoption still needs owner approval.
# Source checks preserve effect ownership and private wrappers, not a full
# semantic/effect audit of upstream implementations.
# sha1collisiondetection and HACL*'s generated SHA-2 were approved 2026-10-13
# (RFC-BPR-0080 Q1 and Q2), and rapidfuzz-cpp and dtl through RFC-BPR-0082 Q2
# (dtl only for per-line intraline comparison and the Review Cycle suggestion
# hunks' line edit bounded at 512 changes; architecture_boundaries keeps it to
# those two sources).
# Owner, 2026-12-25: AWS-LC's pinned SHA-256 assembly ("Yes AWS-LC is fine to
# take as a dependency", RFC-BPR-0080 r6), its block functions only, called
# from one private wrapper. HACL* stays its fallback and test reference.
# Owner, 2026-10-18: Git xdiff may be privately called from core, but it
# stays its own dynamically linked shared library (BPR-1619).
# Owner, 2026-10-18: pinned RE2/Abseil may implement source matching with
# externally deterministic results and no worker creation (BPR-1618). Only
# the private production wrapper includes RE2; Abseil is transitive only.
CORE_ALLOWED_LINK_TARGETS = (
    "glaze::glaze",
    "BetterPullReview::ZLib",
    "BetterPullReview::UTF8Proc",
    "BetterPullReview::Fmt",
    "BetterPullReview::Sha1dc",
    "BetterPullReview::HaclSha2",
    "BetterPullReview::AwsLcSha256",
    "BetterPullReview::RapidFuzz",
    "BetterPullReview::Dtl",
    "BetterPullReview::Xdiff",
    "BetterPullReview::RE2",
    "bcrypt",
)

REGISTRY = Registry()
rule = REGISTRY.rule


def core_files(g: Gate) -> list[str]:
    return g.cached("core_files", lambda: g.glob(*CORE_SOURCE_GLOBS))


def normalized(g: Gate, path: str) -> str:
    """The text the script's checks read for one core source."""
    return g.cached(f"core_contents:{path}", lambda: _normalize(g, path))


def _normalize(g: Gate, core_file: str) -> str:
    contents = g.read(core_file)
    contents = g.replace(contents, "[ \t\r\n]*::[ \t\r\n]*", "::")
    contents = contents.replace("::std::", "std::")
    # Normalize simple namespace/type aliases for the capabilities checked
    # here, not arbitrary user types.
    alias_name = ""
    alias_target = ""
    namespace_aliases = g.matchall_items(
        contents,
        "namespace[ \t]+[A-Za-z_][A-Za-z0-9_]*[ \t]*=[ \t\r\n]*(::)?std(::(filesystem|chrono|this_thread))?[ \t]*;",
    )
    for namespace_alias in namespace_aliases:
        alias_name = g.replace(namespace_alias, "namespace[ \t]+([A-Za-z_][A-Za-z0-9_]*)[ \t]*=.*", "\\1")
        alias_target = g.replace(namespace_alias, ".*=[ \t\r\n]*(::)?(std(::[A-Za-z_]+)?)[ \t]*$", "\\2")
        contents = g.replace(contents, "(^|[^A-Za-z0-9_])" + alias_name + "::", "\\1" + alias_target + "::")
    capability_imports = g.matchall_items(
        contents,
        "using[ \t\r\n]+std::(async|j?thread|"
        + FILE_STREAM_TYPES
        + "|this_thread::(sleep_for|sleep_until|yield|get_id))[ \t]*;",
    )
    for capability_import in capability_imports:
        imported_name = g.replace(capability_import, "using[ \t\r\n]+(std::.*)[ \t]*$", "\\1")
        imported_name = cmake_dialect.strip(imported_name)
        local_name = g.replace(imported_name, ".*::", "")
        contents = g.replace(
            contents,
            "(^|[^A-Za-z0-9_:])" + local_name + "([^A-Za-z0-9_]|$)",
            "\\1" + imported_name + "\\2",
        )
    # Explicit deferred async creates lazy caller-owned state, not a worker.
    contents = g.replace(
        contents,
        "std::async[ \t\r\n]*\\([ \t\r\n]*std::launch::deferred[ \t\r\n]*,",
        "deferred_computation(",
    )
    alias_types = (
        "std::(chrono::"
        + STANDARD_CLOCKS
        + "|filesystem::file_time_type::clock|random_device|j?thread|"
        + FILE_STREAM_TYPES
        + ")"
    )
    type_aliases = g.matchall_items(
        contents,
        "using[ \t\r\n]+[A-Za-z_][A-Za-z0-9_]*[ \t]*=[ \t\r\n]*"
        + alias_types
        + "[ \t]*;|typedef[ \t\r\n]+"
        + alias_types
        + "[ \t\r\n]+[A-Za-z_][A-Za-z0-9_]*[ \t]*;",
    )
    for type_alias in type_aliases:
        # alias_name and alias_target keep their last values when neither
        # form matches (the empty items the list split leaves), as in CMake.
        found = g.m(type_alias, "^using[ \t\r\n]+([A-Za-z_][A-Za-z0-9_]*)[ \t]*=[ \t\r\n]*(.*)[ \t]*$")
        if found is not None:
            alias_name = found.group(1)
            alias_target = found.group(2)
        else:
            found = g.m(type_alias, "^typedef[ \t\r\n]+(.*)[ \t\r\n]+([A-Za-z_][A-Za-z0-9_]*)[ \t]*$")
            if found is not None:
                alias_name = found.group(2)
                alias_target = found.group(1)
        alias_target = cmake_dialect.strip(alias_target)
        contents = g.replace(
            contents,
            "(^|[^A-Za-z0-9_])" + alias_name + "([^A-Za-z0-9_]|$)",
            "\\1" + alias_target + "\\2",
        )
    return contents


def sha256_exempted(g: Gate, core_file: str) -> str:
    """The text after the approved platform SHA-256 wrappers' own names are removed."""
    contents = normalized(g, core_file)
    if core_file == "src/core/src/sha256_cng.cpp":
        contents = contents.replace("#include <windows.h>", "")
        contents = contents.replace("#include <bcrypt.h>", "")
        contents = g.replace(
            contents,
            "(BCrypt(CreateHash|DuplicateHash|HashData|FinishHash|DestroyHash)|BCRYPT_SHA256_ALG_HANDLE|BCRYPT_HASH_HANDLE)",
            "",
        )
    return contents


@rule("core.sources-present")
def sources_present(g: Gate) -> Iterator[str]:
    if not core_files(g):
        yield "No functional-core sources were found"


@rule("core.file-stream-open")
def file_stream_open(g: Gate) -> Iterator[str]:
    """A named standard file stream or buffer that is opened."""
    for core_file in core_files(g):
        contents = normalized(g, core_file)
        declarations = g.matchall_items(
            contents, "std::" + FILE_STREAM_TYPES + "[&* \t\r\n]+[A-Za-z_][A-Za-z0-9_]*"
        )
        for declaration in declarations:
            stream_name = g.replace(declaration, ".*[^A-Za-z0-9_]([A-Za-z_][A-Za-z0-9_]*)$", "\\1")
            if g.m(
                contents,
                "(^|[^A-Za-z0-9_])" + stream_name + "[ \t\r\n]*(\\.|->)[ \t\r\n]*open[ \t\r\n]*\\(",
            ):
                yield "Functional-core boundary violation: file stream acquisition in " + g.absolute(core_file)
                break


@rule("core.filesystem-namespace-import")
def filesystem_namespace_import(g: Gate) -> Iterator[str]:
    for core_file in core_files(g):
        contents = normalized(g, core_file)
        if g.m(contents, "using[ \t\r\n]+namespace[ \t\r\n]+std::filesystem[ \t]*;"):
            if g.m(contents, "(^|[^A-Za-z0-9_])(" + FILESYSTEM_EFFECTS + ")[ \t\r\n]*[({]"):
                yield "Functional-core boundary violation: filesystem effect through imported namespace"


@rule("core.re2-private-owner")
def re2_private_owner(g: Gate) -> Iterator[str]:
    for core_file in core_files(g):
        contents = sha256_exempted(g, core_file)
        if g.m(contents, "#[ \t]*include[ \t]*[<\"](re2/|absl/)") and (
            core_file != "src/core/src/source_regex_engine.cpp"
            or g.m(contents, "#[ \t]*include[ \t]*[<\"]absl/")
        ):
            yield (
                "Functional-core boundary violation: RE2 belongs only to the private source matcher; "
                "Abseil is transitive only"
            )


@rule("core.forbidden-patterns")
def forbidden_patterns(g: Gate) -> Iterator[str]:
    for core_file in core_files(g):
        contents = sha256_exempted(g, core_file)
        for pattern in FORBIDDEN_PATTERNS:
            if g.m(contents, pattern):
                yield f"Functional-core boundary violation in {core_file}: {pattern}"


@rule("core.bcrypt-windows-branch")
def bcrypt_windows_branch(g: Gate) -> Iterator[str]:
    """RFC-BPR-0080 r4: only the Windows SHA-256 source branch may link CNG."""
    if not g.exists(CORE_CMAKE):
        return
    core_cmake_contents = g.read(CORE_CMAKE)
    if g.m(core_cmake_contents, "target_link_libraries\\([^)]*bcrypt") and not g.m(
        core_cmake_contents,
        "elseif\\(WIN32\\)[ \t\r\n]+target_sources\\(better_pull_review_core PRIVATE src/sha256_cng.cpp\\)"
        "[ \t\r\n]+target_link_libraries\\(better_pull_review_core PRIVATE bcrypt\\)",
    ):
        yield "Functional-core boundary violation: bcrypt must belong to the Windows SHA-256 branch"


def link_calls(g: Gate, text: str) -> str:
    """``string(REGEX MATCHALL "target_link_libraries[ \\t]*\\([^)]*\\)" ...)``,
    except that each call runs to its own closing parenthesis (D4)."""
    opener = cmake_dialect.compile("target_link_libraries[ \t]*\\(")
    calls: list[str] = []
    position = 0
    while True:
        found = opener.native.search(text, position)
        if found is None:
            break
        depth = 1
        index = found.end()
        close = -1
        while index < len(text):
            character = text[index]
            if character == "(":
                depth += 1
            elif character == ")":
                depth -= 1
                if depth == 0:
                    close = index
                    break
            index += 1
        if close == -1:
            # Unbalanced: the script's own reading, to the first ')'.
            close = text.find(")", found.end())
            if close == -1:
                break
        calls.append(text[found.start() : close + 1])
        position = close + 1
    return ";".join(calls)


@rule("core.link-targets")
def link_targets(g: Gate) -> Iterator[str]:
    if not g.exists(CORE_CMAKE):
        return
    core_cmake_contents = g.read(CORE_CMAKE)
    for core_link in expand_list(link_calls(g, core_cmake_contents), keep_empty=True):
        core_items = g.replace(core_link, "^target_link_libraries[ \t]*\\(", "")
        core_items = g.replace(core_items, "\\)$", "")
        core_items = g.replace(core_items, "[ \t\r\n]+", ";")
        items = [item for item in expand_list(core_items, keep_empty=True) if item != ""]
        if not items:
            continue
        core_link_target, items = items[0], items[1:]
        if core_link_target != "better_pull_review_core":
            continue
        for core_item in items:
            if core_item == "" or g.m(core_item, "^(PUBLIC|PRIVATE|INTERFACE)$"):
                continue
            if core_item not in CORE_ALLOWED_LINK_TARGETS:
                yield (
                    "Functional-core boundary violation in src/core/CMakeLists.txt: "
                    f"{core_item} is not an owner-approved core library"
                )


def build() -> RuleSet:
    rules = RuleSet("core_dependency_boundary", SCAN_ROOTS)
    rules.extend(REGISTRY.rules)
    return rules
