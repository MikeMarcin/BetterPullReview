"""Windows transport for the installed Antigravity qualification (BPR-2432).

Speak the shipped supervisor's version-2 launch protocol. The supervisor
creates its child suspended, assigns its kill-on-close Job Object, then
resumes it. This course uses disposable folders without a workspace lease.
Only the supervisor receives the lifetime and start-report handles.
"""

import ctypes
from ctypes import wintypes
import msvcrt
import os
from pathlib import Path
import struct
import subprocess
import time

kernel = ctypes.WinDLL("kernel32", use_last_error=True)


class ProcessEntry(ctypes.Structure):
    _fields_ = [
        ("size", wintypes.DWORD), ("usage", wintypes.DWORD), ("pid", wintypes.DWORD),
        ("heap", ctypes.c_size_t), ("module", wintypes.DWORD), ("threads", wintypes.DWORD),
        ("parent", wintypes.DWORD), ("priority", wintypes.LONG), ("flags", wintypes.DWORD),
        ("name", wintypes.WCHAR * 260),
    ]


def function(name, result, *arguments):
    api = getattr(kernel, name)
    api.argtypes = arguments
    api.restype = result
    return api


snapshot = function("CreateToolhelp32Snapshot", wintypes.HANDLE, wintypes.DWORD, wintypes.DWORD)
first = function("Process32FirstW", wintypes.BOOL, wintypes.HANDLE, ctypes.POINTER(ProcessEntry))
advance = function("Process32NextW", wintypes.BOOL, wintypes.HANDLE, ctypes.POINTER(ProcessEntry))
open_process = function("OpenProcess", wintypes.HANDLE, wintypes.DWORD, wintypes.BOOL, wintypes.DWORD)
wait = function("WaitForSingleObject", wintypes.DWORD, wintypes.HANDLE, wintypes.DWORD)
close = function("CloseHandle", wintypes.BOOL, wintypes.HANDLE)
times = function("GetProcessTimes", wintypes.BOOL, wintypes.HANDLE, *([ctypes.POINTER(wintypes.FILETIME)] * 4))
peek = function("PeekNamedPipe", wintypes.BOOL, wintypes.HANDLE, wintypes.LPVOID, wintypes.DWORD,
                wintypes.LPVOID, ctypes.POINTER(wintypes.DWORD), wintypes.LPVOID)


def started(pid: int) -> int | None:
    # Windows retains the numeric parent ID even after that parent exits.
    # Check the creation time before attributing an older process to a new
    # occupant of the same ID. Observe only, never signal a process by PID.
    handle = open_process(0x1000, False, pid)  # PROCESS_QUERY_LIMITED_INFORMATION
    if not handle:
        if ctypes.get_last_error() == 87:
            return None
        raise ctypes.WinError(ctypes.get_last_error())
    try:
        fields = [wintypes.FILETIME() for _ in range(4)]
        if not times(handle, *(ctypes.byref(field) for field in fields)):
            raise ctypes.WinError(ctypes.get_last_error())
        return (fields[0].dwHighDateTime << 32) | fields[0].dwLowDateTime
    finally:
        close(handle)


def children(parent: int) -> list[dict]:
    since = started(parent)
    if since is None:
        return []
    handle = snapshot(2, 0)  # TH32CS_SNAPPROCESS
    if handle == wintypes.HANDLE(-1).value:
        raise ctypes.WinError(ctypes.get_last_error())
    try:
        entry = ProcessEntry()
        entry.size = ctypes.sizeof(entry)
        more = first(handle, ctypes.byref(entry))
        found = []
        while more:
            if entry.parent == parent:
                birth = started(entry.pid)
                if birth is not None and birth >= since:
                    found.append({"pid": entry.pid, "name": entry.name[:64], "birth": birth})
            more = advance(handle, ctypes.byref(entry))
        if ctypes.get_last_error() != 18:  # ERROR_NO_MORE_FILES
            raise ctypes.WinError(ctypes.get_last_error())
        return found
    finally:
        close(handle)


def alive(entry: dict) -> bool:
    # os.kill(pid, 0) would terminate a Windows process.
    pid = entry["pid"]
    handle = open_process(0x00100000, False, pid)  # SYNCHRONIZE
    if not handle:
        return ctypes.get_last_error() != 87  # Only ERROR_INVALID_PARAMETER proves absence.
    try:
        return wait(handle, 0) != 0 and started(pid) == entry["birth"]
    finally:
        close(handle)


def specification(command: list[str], folder: Path) -> bytes:
    result = struct.pack("<III", 0x53525042, 2, 0)
    for field in (command[0], subprocess.list2cmdline(command), str(folder)):
        encoded = field.encode("utf-16-le")
        if not field or "\0" in field or len(encoded) > 2 * 32767:
            raise ValueError("invalid supervisor launch field")
        result += struct.pack("<I", len(encoded) // 2) + encoded
    return result


class Supervised:
    """Keep the owner's pipe open until Stop, quit or the course exits."""

    def __init__(self, supervisor: Path, command: list[str], folder: Path, environment: dict[str, str]):
        if not supervisor.is_absolute() or not supervisor.is_file() or not Path(command[0]).is_absolute():
            raise ValueError("absolute supervisor and agent paths are required")
        data = specification(command, folder)
        reader, writer = os.pipe()
        self.lifetime = os.fdopen(writer, "wb", buffering=0)
        try:
            with os.fdopen(reader, "rb", buffering=0) as owner:
                reader, writer = os.pipe()
                with os.fdopen(reader, "rb", buffering=0) as report:
                    with os.fdopen(writer, "wb", buffering=0) as child_report:
                        handles = [msvcrt.get_osfhandle(stream.fileno()) for stream in (owner, child_report)]
                        for handle in handles:
                            os.set_handle_inheritable(handle, True)
                        startup = subprocess.STARTUPINFO(lpAttributeList={"handle_list": handles})
                        self.process = subprocess.Popen(
                            [str(supervisor), "--workspace-owner", *(str(h) for h in handles)],
                            cwd=supervisor.parent, env=environment, startupinfo=startup, close_fds=True,
                            creationflags=subprocess.CREATE_NO_WINDOW, stdin=subprocess.PIPE,
                            stdout=subprocess.PIPE, stderr=subprocess.PIPE)
                    if self.lifetime.write(data) != len(data):
                        raise OSError("short supervisor specification")
                    deadline = time.monotonic() + 10
                    available = wintypes.DWORD()
                    pipe = msvcrt.get_osfhandle(report.fileno())
                    while True:
                        if not peek(pipe, None, 0, None, ctypes.byref(available), None):
                            raise OSError("supervisor did not acknowledge the launch")
                        if available.value >= 4:
                            break
                        if time.monotonic() >= deadline:
                            raise TimeoutError("supervisor start report timed out")
                        time.sleep(0.01)
                    error, = struct.unpack("<i", report.read(4))
                    if error:
                        raise ctypes.WinError(error)
        except BaseException:
            self.lifetime.close()
            if hasattr(self, "process"):
                self.process.wait(timeout=10)
            raise

    def stop(self) -> None:
        # The supervisor confirms an empty job before returning. No signals
        # are sent to numeric process IDs, which the OS could have reused.
        self.lifetime.close()
        self.process.wait(timeout=10)
