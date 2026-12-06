"""Architecture gate, part 8: the Qt adapter, logging, notifications, the
workspace snapshot, the fixture agent and SQLite schema changes
(``VerifyArchitectureBoundaries.cmake`` lines 6458-6682)."""

from __future__ import annotations

from collections.abc import Iterator

from .arch_common import Gate, app_cmake, count, find, rule, say, substring
from .cmake_dialect import strip_block_comments, to_upper

QT_SHADOWED_MEMBERS = ("data", "d_ptr")


@rule("arch.qt-shadowed-members")
def qt_shadowed_members(g: Gate) -> Iterator[str]:
    """[[BPR-1343]] A Qt adapter local, parameter or capture named after a Qt
    base class data member hides it, which MSVC refuses as C4458."""
    for source in g.glob("src/adapters/qt/*.cpp", "src/adapters/qt/*.hpp"):
        code = strip_block_comments(g.read(source))
        code = g.replace(code, "//[^\n]*", " ")
        code = g.replace(code, "'([^'\\\\\n]|\\\\.)'", " ")
        code = g.replace(code, "\"([^\"\\\\\n]|\\\\.)*\"", " ")
        code = g.replace(code, "(^|[^A-Za-z0-9_])(return|throw|co_return|co_yield|case|else|delete)[ \t]+", "\\1; ")
        for member in QT_SHADOWED_MEMBERS:
            probe = code.replace(f"{member}::", "qualified_name::")
            if g.m(probe, f"[A-Za-z0-9_>&*][ \t\n]+[&*]*{member}[ \t]*[=;,){{:]") or g.m(
                probe, f"[[,][ \t]*[&=]?[ \t]*{member}[ \t]*[],=]"
            ):
                yield say(
                    "Qt adapter declaration hides a Qt base class data member: ",
                    f"{source} names a local, parameter or capture ",
                    f"`{member}`, which MSVC reports as C4458 and the Windows ",
                    "build refuses. Rename it (see src/adapters/qt/AGENTS.md).",
                )


@rule("arch.quill-logging-adapter")
def quill_logging_adapter(g: Gate) -> Iterator[str]:
    for source in g.glob("src/*.cpp", "src/*.hpp"):
        where = g.absolute(source)
        if g.m(g.read(source), "#[ \t]*include[ \t]*[<\"]quill/") and not g.m(where, "/src/adapters/logging/"):
            yield say(f"Quill effects belong exclusively to the logging adapter: {where}")


@rule("arch.desktop-notification")
def desktop_notification(g: Gate) -> Iterator[str]:
    """[[BPR-1850]] Every desktop notification goes through
    bpr::qt::show_desktop_notification."""
    for source in g.glob("src/*.cpp", "src/*.hpp", "src/*.mm"):
        if g.m(g.absolute(source), "/src/adapters/qt/src/system_tray_notification_sink\\.cpp$"):
            continue
        contents = g.read(source).replace("statusBar()->showMessage", "status_bar_message")
        contents = g.replace(contents, "//[^\n]*", " ")
        if g.m(contents, "[.>]showMessage[ \t]*\\("):
            yield say(
                "Desktop notification submitted outside show_desktop_notification: ",
                f"{source} calls showMessage. Use bpr::qt::show_desktop_notification ",
                "so macOS keeps the notification in Notification Center ([[BPR-1850]]).",
            )


REMOVED_SNAPSHOT_SURFACES = (
    "acquire_workspace_snapshot",
    "git_workspace_snapshot",
    "workspace_snapshot_request",
    "clone_content::snapshot",
    "acquire_snapshot",
)
CLONE_COMPILER = "src/adapters/github/src/gh_cli_transport.cpp"


@rule("arch.workspace-snapshot-removed")
def workspace_snapshot_removed(g: Gate) -> Iterator[str]:
    """[[BPR-1873]] The agent workspace's head snapshot download is removed."""
    revision_clone_sources: list[str] = []
    for source in g.glob("src/*.cpp", "src/*.hpp", "src/*.mm"):
        contents = g.read(source)
        for surface in REMOVED_SNAPSHOT_SURFACES:
            if surface in contents:
                yield say(
                    f"{source} names {surface}: the agent workspace's head snapshot ",
                    "download is removed. A sparse review's agent borrows the linked clone and fetches ",
                    "only what it lacks ([[BPR-1873]]).",
                )
        if g.m(contents, "\"--revision=") or g.m(contents, "\"--depth="):
            revision_clone_sources.append(source)
    found = ";".join(revision_clone_sources)
    if found != CLONE_COMPILER:
        yield say(
            "An exact-revision or depth-limited clone is compiled only by compile_gh_cli_git_clone_request ",
            f"in {CLONE_COMPILER} ([[BPR-1873]]); found: {found}",
        )
    code = g.read(CLONE_COMPILER)
    flat = g.replace(code, "[ \t\r\n]+", " ")
    if count(g, code, "\"--depth=") != 1 or (
        'arguments.emplace_back("--depth=" + std::to_string(aDepth)); arguments.emplace_back("--filter=blob:none");'
        not in flat
    ):
        yield say(
            "compile_gh_cli_git_clone_request must emit --depth only immediately followed, unconditionally, by ",
            "--filter=blob:none: a depth-limited clone of a head's blobs is the removed head snapshot download ",
            "([[BPR-1873]]).",
        )


QT_FILES = ("src/adapters/qt/*.cpp", "src/adapters/qt/*.hpp", "src/adapters/qt/*.h", "src/adapters/qt/*.mm")


@rule("arch.qt-resource-denying-readers")
def qt_resource_denying_readers(g: Gate) -> Iterator[str]:
    """Agent-written and GitHub-written text is read only over a document
    that denies every resource load."""
    for source in g.glob(*QT_FILES):
        where = g.absolute(source)
        contents = g.read(source)
        if g.m(contents, "QTextBrowser"):
            yield say(f"{where}: QTextBrowser loads what its document names; read over detail::markdown_document instead")
        if (
            g.m(contents, "(setHtml|setMarkdown|insertHtml|insertMarkdown)[ \t\r\n]*\\(")
            and not g.m(contents, "markdown_document")
            and source != "src/adapters/qt/src/markdown_github.cpp"
        ):
            yield say(f"{where}: rich text is set outside the Markdown readers' resource-denying document")


@rule("arch.qt-filesystem-effects")
def qt_filesystem_effects(g: Gate) -> Iterator[str]:
    """The Qt adapter performs no filesystem effect; path text helpers and the
    system's file dialogs are allowed."""
    for source in g.glob(*QT_FILES):
        contents = g.read(source)
        contents = g.replace(contents, "#[ \t]*include[ \t]*<(QDir|QFileInfo|QFileDialog)>", "")
        contents = g.replace(contents, "QFileDialog", "")
        contents = g.replace(
            contents,
            "QDir::(toNativeSeparators|fromNativeSeparators|separator|homePath|rootPath|isAbsolutePath|isRelativePath|cleanPath)",
            "",
        )
        contents = g.replace(
            contents,
            "QFileInfo[ \t]*\\{[^}]*\\}\\.(fileName|suffix|completeSuffix|baseName|completeBaseName)\\(\\)",
            "",
        )
        if g.m(
            contents,
            "(^|[^A-Za-z0-9_])(QFile|QDir|QFileInfo|QSaveFile|QLockFile|QTemporaryFile|QTemporaryDir|QDirIterator)([^A-Za-z0-9_]|$)|std::filesystem|(^|[^A-Za-z0-9_])(fopen|freopen)[ \t]*\\(",
        ):
            yield say(f"{g.absolute(source)}: the Qt adapter performs a filesystem effect; the host owns files")


@rule("arch.fixture-agent-testing-only")
def fixture_agent_testing_only(g: Gate) -> Iterator[str]:
    """The fixture agent is built only when testing is on."""
    cmake = app_cmake(g)
    at = find(cmake, "add_executable(bpr_fixture_agent")
    if at == -1:
        yield say("src/app/CMakeLists.txt must define the fixture agent (bpr_fixture_agent)")
        return
    before = substring(cmake, 0, at)
    testing = find(before, "if(BUILD_TESTING)", reverse=True)
    if testing == -1:
        yield say("the fixture agent must be built only inside if(BUILD_TESTING)")
        return
    block = substring(before, testing, -1)
    opened = count(g, block, "(^|[\r\n])[ \t]*if[ \t]*\\(")
    closed = count(g, block, "(^|[\r\n])[ \t]*endif[ \t]*\\(")
    if opened - closed != 1:
        yield say("the fixture agent must be built only inside if(BUILD_TESTING)")


# Stores opened without SQLITE_PREPARE_NO_VTAB, with their reasons; none is.
SQLITE_ADD_COLUMN_EXEMPT_SOURCES: tuple[str, ...] = ()


@rule("arch.sqlite-add-column")
def sqlite_add_column(g: Gate) -> Iterator[str]:
    """[[BPR-2254]] No store adds a column with ALTER TABLE."""
    for source in g.glob("src/adapters/sqlite/src/*.cpp", "src/adapters/sqlite/src/*.hpp"):
        if source in SQLITE_ADD_COLUMN_EXEMPT_SOURCES:
            continue
        contents = to_upper(g.replace(g.read(source), "//[^\r\n]*", ""))
        if g.m(contents, "(^|[^A-Z0-9_])ADD[ \t\r\n\"]+COLUMN([^A-Z0-9_]|$)") or g.m(
            contents, "(^|[^A-Z0-9_])ALTER[ \t\r\n\"]+TABLE[^;]*[^A-Z0-9_]ADD[^A-Z0-9_]"
        ):
            yield say(
                f"{source}: ALTER TABLE ... ADD COLUMN always fails on the hardened SQLite ",
                "connection (SQLITE_PREPARE_NO_VTAB refuses the pragma_quick_check it runs on a STRICT table), so ",
                "rebuild the table in one transaction instead as detail::prepare in sqlite_connection.cpp says",
            )
