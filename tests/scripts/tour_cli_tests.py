"""Exercise the built terminal entry without display or test-only application modes."""
import errno
import json
import os
from pathlib import Path
import select
import signal
import subprocess
import sys
import time

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
sys.path.insert(0, str(Path(__file__).resolve().parent))
from scripts.contained_temporary_support import contained_temporary_directory  # noqa: E402

VAULT_REFUSED = "No unlocked Secret Service default collection is reachable"
VAULT_LOCKED = "The Secret Service default collection is locked"
NOTHING_REQUESTED = "Nothing was requested from GitHub."
DEVICE_UNREACHED = "The GitHub device sign-in could not reach GitHub or did not complete."


def terminal_connect(binary, environment, data_root, seconds=20):
    """`bpr tour connect` on a pseudo-terminal, as a person would type it; returns exit and output."""
    import pty
    master, slave = pty.openpty()
    child = subprocess.Popen([binary, "tour", "connect", "--host", "github.com", "--transport", "native",
                              "--data-root", str(data_root)], stdin=slave, stdout=slave, stderr=slave,
                             env=environment)
    os.close(slave)
    output = bytearray()
    deadline = time.monotonic() + seconds
    try:
        while child.poll() is None or select.select([master], [], [], 0)[0]:
            if time.monotonic() > deadline and child.poll() is None:
                child.send_signal(signal.SIGINT)
                deadline = time.monotonic() + 5
            if select.select([master], [], [], 0.05)[0]:
                try:
                    part = os.read(master, 8192)
                except OSError as error:
                    if error.errno == errno.EIO:
                        break
                    raise
                if not part:
                    break
                output.extend(part)
        child.wait(timeout=10)
    finally:
        os.close(master)
        if child.poll() is None:
            child.kill()
            child.wait()
    return child.returncode, output.decode("utf-8", "replace")


def linux_headless_sign_in(binary):
    """[[BPR-1068]] Native sign-in asks the Secret Service before it shows anyone a code.

    Before, a terminal with no reachable Secret Service started the device flow
    and only failed when it tried to store the grant, after a person had
    authorized it. Each case runs on a bus this test starts, never the user's.
    """
    import linux_secret_service_private_session as session
    with contained_temporary_directory(prefix="bpr-tour-vault-") as temporary:
        root = Path(temporary)

        def environment(name, extra):
            row = session.row_environment(root / name, extra)
            row.update(QT_QPA_PLATFORM="bpr-no-display", NO_COLOR="1")
            return row

        def refused(name, extra, expected):
            code, output = terminal_connect(binary, environment(name, extra), root / name / "data")
            assert code == 5, (name, code, output)
            assert expected in output and NOTHING_REQUESTED in output, (name, output)
            assert "login/device" not in output and "enter code" not in output, (name, output)

        # No bus at all: the address names a socket nobody listens on.
        refused("no-bus", {"DBUS_SESSION_BUS_ADDRESS": f"unix:path={root / 'absent-bus'}"}, VAULT_REFUSED)
        bus = session.PrivateBus(session.tool("dbus-daemon"), root / "bus")
        keyring = None
        try:
            # A live bus with no Secret Service on it, and nothing it could activate.
            refused("bus-without-keyring", {"DBUS_SESSION_BUS_ADDRESS": bus.address}, VAULT_REFUSED)
            keyring = session.start_keyring(session.tool("gnome-keyring-daemon"), session.tool("dbus-send"), bus,
                                            root / "keyring")
            # An unlocked default collection passes into the device flow, whose request
            # then meets the test's network boundary and fails: no code is shown and
            # nothing is sent. [[BPR-1302]] It used to look like a wait the test had to
            # interrupt (exit 130): the terminal waited on shutdown-only quiescence. It
            # now ends at once with the flow's own refusal.
            code, output = terminal_connect(binary, environment("unlocked", {"DBUS_SESSION_BUS_ADDRESS": bus.address}),
                                            root / "unlocked" / "data", seconds=5)
            assert code == 5 and VAULT_REFUSED not in output and VAULT_LOCKED not in output, (code, output)
            assert DEVICE_UNREACHED in output and "enter code" not in output, output
            # The same collection locked: refused with the unlock instruction.
            alias = session.bus_call(session.tool("dbus-send"), bus.address, session.SECRET_SERVICE,
                                     "/org/freedesktop/secrets", "org.freedesktop.Secret.Service.ReadAlias",
                                     "string:default")
            collection = alias.split('object path "', 1)[1].split('"', 1)[0]
            assert session.bus_call(session.tool("dbus-send"), bus.address, session.SECRET_SERVICE,
                                    "/org/freedesktop/secrets", "org.freedesktop.Secret.Service.Lock",
                                    f"array:objpath:{collection}") is not None
            refused("locked", {"DBUS_SESSION_BUS_ADDRESS": bus.address}, VAULT_LOCKED)
        finally:
            if keyring is not None:
                session.stop(keyring)
            assert not bus.stop(), "the test bus activated a service"
    print("tour-cli-headless-sign-in:pass")


def check_prompts(binary, environment):
    source = Path(__file__).resolve().parents[1] / "fixtures/agent-configuration/prompt-check.bprsettings"
    with contained_temporary_directory(prefix="bpr-prompts-") as temporary:
        area = Path(temporary).resolve()
        root = area / "data"
        mixed = area / "Team prompts.bprsettings"
        mixed.write_bytes(source.read_bytes())
        original = json.loads(mixed.read_bytes())
        original["prompts"] = original["prompts"][:1]
        original["prompt_pack"]["prompts"] = original["prompt_pack"]["prompts"][:1]
        good = area / "valid.bprsettings"
        good.write_text(json.dumps(original), encoding="utf-8")

        def files():
            return {p.relative_to(area): (p.stat().st_mode, p.stat().st_mtime_ns,
                    p.read_bytes() if p.is_file() else None) for p in area.rglob("*")}

        def run(path, code, *options):
            before = files()
            child = subprocess.run([binary, "prompts", "check", str(path), *options], env=environment,
                                   capture_output=True, text=True, encoding="utf-8", timeout=20)
            assert child.returncode == code, (child.returncode, child.stdout, child.stderr)
            assert before == files(), "the prompt check must leave the file and profile alone"
            return child.stdout.splitlines()

        options = ["--profile", "Default", "--data-root", str(root)]
        rows = run(mixed, 1)
        assert len(rows) == 7
        reasons = ["fixed Result", "unknown Result", "cannot carry", "placement", "unknown /bpr:"]
        denied = [r for r in rows if r.startswith("Refused\t")]
        assert len(denied) == 5 and all(reason in r for reason, r in zip(reasons, denied)), denied
        assert run(good, 0) == ["Valid\tflow.tour.stop-comment", "Valid\tReview comments"]
        assert not run(mixed, 2, *options) and not root.exists()
        assert not run(mixed, 2, "--profile", "--data-root", str(root))
        assert not run(mixed, 2, *options, "--profile", "Default")
        assert not run(mixed, 2, "--data-root", str(root))
        # The existing draft entry adopts Default before refusing this
        # unknown name. It opens no draft, agent or GitHub connection.
        setup = subprocess.run([binary, "draft", "open", str(area), "--profile", "Absent",
                                "--data-root", str(root), "--json"], env=environment,
                               capture_output=True, text=True, timeout=20)
        assert setup.returncode == 2 and (root / "state/v1/profile-registry.sqlite3").is_file(), setup
        compared = run(mixed, 1, *options)
        assert [r for r in compared if r.startswith("Refused\t")] == denied
        assert run(good, 0, *options) == ["Change\tflow.tour.stop-comment", "Add\tReview comments"]
        assert not run(good, 2, "--profile", "Unknown", "--data-root", str(root))
        malformed = area / "malformed.bprsettings"
        malformed.write_bytes(b"{")
        assert not run(malformed, 2)
        malformed.write_bytes(b" " * 1048577)
        assert not run(malformed, 2)


def main():
    binary = str(Path(sys.argv[1]).resolve())
    environment = dict(os.environ, QT_QPA_PLATFORM="bpr-no-display", NO_COLOR="1")
    environment.pop("DISPLAY", None)
    environment.pop("WAYLAND_DISPLAY", None)
    check_prompts(binary, environment)
    result = subprocess.run([binary, "tour", "capabilities", "--json"], env=environment,
                            capture_output=True, text=True, check=True, timeout=15)
    value = json.loads(result.stdout)
    assert set(value) == {"schema", "command", "request_id", "status", "data", "warnings", "error"}
    assert value["schema"] == "bpr.tour.cli-result.v1"
    assert value["data"]["gui_required"] is False
    assert value["data"]["ai_required"] is False
    assert value["status"] == "ok" and value["error"] is None
    human = subprocess.run([binary, "tour", "capabilities"], env=environment,
                           capture_output=True, text=True, check=True, timeout=15)
    assert human.stdout.startswith("bpr tour") and not human.stdout.startswith("{")
    # [[BPR-1068]] Discovery names its own platform and claims no qualification.
    platform = value["data"]["platform"]
    expected_os = "macos" if sys.platform == "darwin" else "windows" if sys.platform == "win32" else "linux"
    assert platform["os"] == expected_os, platform
    assert platform["qualification"] == "not yet qualified", platform
    assert platform["package"] == "development install; no release package", platform
    # [[BPR-1791]] gh is offered on all three; only macOS denies its file writes.
    assert platform["gh_transport"] == ("explicit opt-in" if expected_os == "macos" else "explicit opt-in; gh file writes not denied"), platform
    assert f"Platform: {expected_os}, not yet qualified." in human.stdout, human.stdout
    refused = subprocess.run([binary, "tour", "capabilities", "--yes", "--json"],
                             env=environment, capture_output=True, text=True, timeout=15)
    assert refused.returncode == 2 and json.loads(refused.stdout)["status"] == "error"
    # [[BPR-1437]] One strict reader: a value is never another option, and
    # `--name=value`, `--`, a single-dash word and a repeated option are refused.
    for words, code in ((["--data-root", "--json"], "unsupported_option"),
                        (["--data-root=/x", "--json"], "unsupported_option"),
                        (["--", "--json"], "unsupported_option"),
                        (["-j", "--json"], "unsupported_option"),
                        (["--json", "--json"], "invalid_input")):
        refused = subprocess.run([binary, "tour", "capabilities", *words],
                                 env=environment, capture_output=True, text=True, timeout=15)
        assert refused.returncode == 2, (words, refused.returncode, refused.stdout, refused.stderr)
        assert json.loads(refused.stdout)["error"]["code"] == code, (words, refused.stdout)
    if sys.platform.startswith("linux"):
        linux_headless_sign_in(binary)
    print("tour-cli-public-entry:pass")


if __name__ == "__main__":
    main()
