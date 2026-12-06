"""Shared names for the architecture gate's rule modules.

The paths are the variables ``cmake/VerifyArchitectureBoundaries.cmake`` set
at its top, relative to the root; the comments that justified each are kept
in that script's history and in ``docs/architecture``.
"""

from __future__ import annotations

from collections.abc import Iterator

from .cmake_dialect import expand_list, strip, strip_block_comments
from .gate import Gate, Registry, ScriptStop, say

REGISTRY = Registry()
rule = REGISTRY.rule

__all__ = ["Gate", "REGISTRY", "expand_list", "rule", "say", "strip"]

GITHUB_ADAPTER_CMAKE = "src/adapters/github/CMakeLists.txt"
GIT_ADAPTER_CMAKE = "src/adapters/git/CMakeLists.txt"
ADAPTERS_CMAKE = "src/adapters/CMakeLists.txt"
CORE_CMAKE = "src/core/CMakeLists.txt"
DEPENDENCIES_CMAKE = "cmake/BprDependencies.cmake"
AGENT_ADAPTER_CMAKE = "src/adapters/agent/CMakeLists.txt"

GITHUB_PROCESS_RUNNER = "src/adapters/github/src/github_cli_process_runner.cpp"
GITHUB_PROCESS_INTERFACE = "src/adapters/github/src/github_cli_process.hpp"
GITHUB_PROCESS_RUNNER_INTERFACE = "src/adapters/github/src/github_cli_process_runner.hpp"
GITHUB_NATIVE_HTTPS = "src/adapters/github/src/native_https_transport.cpp"
# [[BPR-1846]] The GitHub CLI avatar helper: its own shipped program.
GITHUB_GH_AVATAR_HELPER = "src/adapters/github/src/gh_avatar_helper.cpp"
GITHUB_NATIVE_HTTPS_INTERFACE = "src/adapters/github/src/native_https_transport.hpp"
GITHUB_DESIGNATED_LIVE_OBSERVER = "src/adapters/github/src/designated_live_public_observer.cpp"
GITHUB_DESIGNATED_LIVE_OBSERVER_INTERFACE = "src/adapters/github/src/designated_live_public_observer.hpp"
APP_DESIGNATED_LIVE_SUPERVISOR = "src/app/src/designated_live_macos_supervisor.cpp"
APP_DESIGNATED_LIVE_SUPERVISOR_IDENTITY = "src/app/src/designated_live_macos_supervisor_identity.cpp"
APP_DESIGNATED_LIVE_SUPERVISOR_LAUNCH = "src/app/src/designated_live_macos_supervisor_launch.cpp"
DESIGNATED_LIVE_MACOS_CAPSULE_SCRIPT = "scripts/designated_live_macos_capsule.py"
DESIGNATED_LIVE_STAGE_ZERO_PRELOADER = "cmake/BprDesignatedLiveStageZero.cmake"
DESIGNATED_LIVE_TEST_ISOLATION = "cmake/BprTestIsolation.cmake"
APP_ENTRY_POINT = "src/app/main.cpp"
APP_DESIGNATED_LIVE_PROVENANCE = "src/app/src/designated_live_macos_provenance.cpp"
GITHUB_WIRE_VALIDATION = "src/adapters/github/src/github_wire_request_validation.cpp"
GITHUB_WIRE_VALIDATION_INTERFACE = "src/adapters/github/src/github_wire_request_validation.hpp"
GITHUB_CLI_TRANSPORT = "src/adapters/github/src/gh_cli_transport.cpp"
MACOS_KEYCHAIN = "src/adapters/github/src/macos_keychain.cpp"
WINDOWS_CREDENTIAL_MANAGER = "src/adapters/github/src/windows_credential_manager.cpp"
LINUX_SECRET_SERVICE = "src/adapters/github/src/linux_secret_service.cpp"
GIT_PROCESS_RUNNER = "src/adapters/git/src/installed_git_process.cpp"
# RFC-BPR-0114 as amended 2026-11-12: the author's own Git, a second runner.
AUTHOR_GIT_RUNNER = "src/adapters/git/src/installed_author_git.cpp"
# [[BPR-1436]] The QProcess supervision the gh and Git runners share.
PROCESS_SUPPORT_SOURCE = "src/adapters/process_support/src/process_supervision.cpp"
PROCESS_SUPPORT_HEADER = "src/adapters/process_support/include/bpr/adapters/process_support/process_supervision.hpp"
# Core names the safe environment vocabulary in immutable agent profiles.
AGENT_PROFILE_POLICY = "src/core/src/agent_profile.cpp"
# BPR-0175: the third designated process owner.
AGENT_PROCESS_RUNNER = "src/adapters/agent/src/agent_process_launcher.cpp"
AGENT_UNIX_SUPERVISOR = "src/adapters/agent/src/unix_agent_supervisor.cpp"
# [[BPR-0622]] The Windows counterpart of the Unix supervisor.
AGENT_WINDOWS_SUPERVISOR = "src/adapters/agent/src/windows_agent_supervisor.cpp"
AGENT_PROTOCOL_LOOP = "src/adapters/agent/src/agent_protocol_loop.cpp"
AGENT_WINDOWS_PROCESS = "src/adapters/agent/src/windows_agent_process.cpp"
GIT_PROCESS_PORT = "src/application/include/bpr/application/git_process_port.hpp"
GIT_PROCESS_FACTORY = "src/adapters/git/include/bpr/adapters/git/installed_git_process.hpp"


def github_cmake(g: Gate) -> str:
    return g.read(GITHUB_ADAPTER_CMAKE)


def github_cmake_compact(g: Gate) -> str:
    return g.cached("github_cmake_compact", lambda: g.replace(github_cmake(g), "[ \t\r\n]+", " "))


def git_cmake(g: Gate) -> str:
    return g.read(GIT_ADAPTER_CMAKE)


def agent_cmake(g: Gate) -> str:
    """The agent adapter's CMake text, or '' when it does not exist."""
    return g.read_if_exists(AGENT_ADAPTER_CMAKE)


def relative(path: str) -> str:
    """``file(RELATIVE_PATH relative_file "${BPR_ROOT}" ...)`` of a scanned path."""
    return path


def missing_fragments(text: str, fragments: tuple[str, ...]) -> Iterator[str]:
    """Each fragment ``string(FIND)`` does not find, in order."""
    for fragment in fragments:
        if fragment not in text:
            yield fragment


def present_fragments(text: str, fragments: tuple[str, ...]) -> Iterator[str]:
    for fragment in fragments:
        if fragment in text:
            yield fragment


def count(g: Gate, text: str, pattern: str) -> int:
    """``string(REGEX MATCHALL ...)`` then ``list(LENGTH ...)``."""
    return g.length(g.matchall(text, pattern))


def compact(g: Gate, text: str) -> str:
    """``string(REGEX REPLACE "[ \t\r\n]+" " " ...)``."""
    return g.replace(text, "[ \t\r\n]+", " ")


SOURCE_SUFFIXES = ("c", "cc", "cpp", "cxx", "h", "hh", "hpp", "hxx", "m", "mm")


def source_files(g: Gate) -> list[str]:
    """Every product source: ``src/*.{c,cc,cpp,cxx,h,hh,hpp,hxx,m,mm}``, recursively."""
    return g.cached("source_files", lambda: g.glob(*(f"src/*.{suffix}" for suffix in SOURCE_SUFFIXES)))


def app_cmake(g: Gate) -> str:
    return g.read_if_exists("src/app/CMakeLists.txt")


def core_cmake(g: Gate) -> str:
    return g.read_if_exists(CORE_CMAKE)


def platform_cmake(g: Gate) -> str:
    return g.read_if_exists("src/platform/CMakeLists.txt")


def substring(text: str, start: int, length: int) -> str:
    """``string(SUBSTRING)`` over UTF-8 bytes, as CMake counts. A begin
    outside the text or a length below -1 is the error that stopped the
    script; -1 or a length past the end takes the rest."""
    data = text.encode("utf-8", errors="surrogateescape")
    if start < 0 or start > len(data) or length < -1:
        raise ScriptStop(f"string(SUBSTRING) {start} {length} of {len(data)} bytes")
    piece = data[start:] if length == -1 else data[start : start + length]
    return piece.decode("utf-8", errors="surrogateescape")


def find(text: str, needle: str, *, reverse: bool = False) -> int:
    """``string(FIND [REVERSE])``: the first (last) UTF-8 byte offset of
    needle, or -1."""
    data = text.encode("utf-8", errors="surrogateescape")
    wanted = needle.encode("utf-8", errors="surrogateescape")
    return data.rfind(wanted) if reverse else data.find(wanted)


def code_compact(g: Gate, text: str) -> str:
    """``bpr_strip_block_comments``, then ``//`` comments to a space, then
    every whitespace run to one space."""
    code = g.replace(strip_block_comments(text), "//[^\r\n]*", " ")
    return compact(g, code)


def cmake_list(*items: str) -> list[str]:
    """``set(name item...)`` then ``foreach(x IN LISTS name)``: an item holding
    a ``;`` outside brackets becomes several, empty ones kept."""
    return expand_list(";".join(items), keep_empty=True)
