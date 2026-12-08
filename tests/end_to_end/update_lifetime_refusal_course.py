"""[[BPR-2043]] and [[BPR-2044]]. A start the update lifetime refuses, through
the shipped entry point.

The registered application bundle is cloned, inside an owner-private scratch
root this course makes, to a folder whose bundle is named
`BetterPullReview.app`, and run offscreen outside the automated-test boundary,
so it takes the update lifetime exactly as an installed copy does. Every run
uses the github-com fixture on its own `--epoch-fixture-root`, and every
refused run answers with `--profile-recovery-answer quit`:

1. An ordinary start opens and leaves its update control folder beside the
   bundle (the negative control: nothing is refused).
2. A separate process holds the control folder's admission lock: the start is
   refused as busy, says so, names the folder, offers Quit alone and never
   the profile recovery dialog.
3. The control folder is sealed (files 0400, folder 0500), as a frozen build
   sealed after its first launch: an ordinary start opens on the read-only
   path ([[BPR-2044]]).
4. The sealed folder with an update transaction to finish: refused as
   read-only, naming the folder.
5. Unsealed, an update transaction with no journal: refused as interrupted.
6. An update instruction to a bundle not named `BetterPullReview.app` (the
   registered build itself): refused as unusable, naming no folder.

Usage: update_lifetime_refusal_course.py APPLICATION
Prints UPDATE_LIFETIME_REFUSAL_COURSE_OK on success. Permissions change only
on the course's own clone; the registered build is never touched.
"""

import fcntl
import os
from pathlib import Path
import shutil
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
sys.path.insert(0, str(Path(__file__).resolve().parent))
from bpr_narrow_owner_private import make_root_private  # noqa: E402
from scripts.contained_temporary_support import make_contained_temporary_directory  # noqa: E402

TRANSACTION = "0f5c1e2a-6b7d-4c8e-9f10-112233445566"
RESET_WORDS = ("Clear caches", "Reset everything")


def time_scale():
    """BPR_TEST_TIME_SCALE, never below 1 (tests/support/wait_for_state.hpp)."""
    try:
        return max(1.0, float(os.environ.get("BPR_TEST_TIME_SCALE", "1")))
    except ValueError:
        return 1.0


def fail(message, log=""):
    print(f"UPDATE_LIFETIME_REFUSAL_COURSE_FAILED: {message}")
    if log:
        print(log[-4000:])
    sys.exit(1)


def run(executable, root, *extra):
    environment = {key: value for key, value in os.environ.items() if key != "BPR_AUTOMATED_TEST_BOUNDARY"}
    environment["QT_QPA_PLATFORM"] = "offscreen"
    make_root_private(root)
    # RFC-BPR-0136 ([[BPR-2541]]): the run's own budget, not the 8 s default a
    # jittered or slow host overruns, scaled as the course's ceilings are.
    command = [str(executable), "--self-test", "--github-fixture", "github-com", "--epoch-fixture-root", str(root),
               "--epoch-fixture-phase", "single", "--automated-run-budget-ms", str(int(60_000 * time_scale())), *extra]
    result = subprocess.run(command, cwd=str(root), env=environment, capture_output=True, text=True,
                            timeout=120 * time_scale(), check=False)
    return result.returncode, result.stdout + result.stderr


def control_folder(install_parent):
    found = [entry for entry in install_parent.iterdir() if entry.name.startswith(".bpr-update-")]
    return found[0] if len(found) == 1 else None


def seal(control, sealed):
    for entry in control.iterdir():
        if entry.is_file() and not entry.is_symlink():
            entry.chmod(0o400 if sealed else 0o600)
    control.chmod(0o500 if sealed else 0o700)


def lines(log, prefix):
    return [line[len(prefix):] for line in log.splitlines() if line.startswith(prefix)]


def expect_refusal(log, code, reason, control, step):
    if code == 0 or "STARTUP_FAILED" not in log:
        fail(f"{step}: the start is refused", log)
    if lines(log, "UPDATE_LIFETIME_REFUSAL_OFFERED:") != [reason]:
        fail(f"{step}: the refusal is told as {reason}", log)
    if "PROFILE_RECOVERY_OFFERED" in log or any(word in log for word in RESET_WORDS):
        fail(f"{step}: no profile reset is offered", log)
    if lines(log, "UPDATE_LIFETIME_REFUSAL_CHOICES:") != ["Quit"]:
        fail(f"{step}: Quit is the only choice", log)
    text = lines(log, "UPDATE_LIFETIME_REFUSAL_TEXT:")
    if len(text) != 3 or not text[2].startswith("Your profile wasn’t opened or changed"):
        fail(f"{step}: the dialog says what happened, what to do, and that the profile is not the cause", log)
    folder = lines(log, "UPDATE_LIFETIME_REFUSAL_FOLDER:")
    expected = [f"Update folder: {control}"] if control else []
    if folder != expected:
        fail(f"{step}: the folder named is {expected}", log)
    print(f"{step}: {reason}")
    for line in text + folder:
        print(f"  {line}")
    return text


def main():
    if len(sys.argv) != 2:
        fail("usage: update_lifetime_refusal_course.py APPLICATION")
    if sys.platform != "darwin":
        print("UPDATE_LIFETIME_REFUSAL_COURSE_OK (the update lifetime is macOS-only)")
        return
    bundle = Path(sys.argv[1]).resolve().parents[2]
    if bundle.suffix != ".app":
        fail(f"the application is not inside a bundle: {bundle}")
    scratch = Path(make_contained_temporary_directory(prefix="bpr-update-lifetime-")).resolve()
    control = None
    try:
        make_root_private(scratch)
        install_parent = scratch / "install"
        install_parent.mkdir(mode=0o700)
        installed = install_parent / "BetterPullReview.app"
        # An APFS clone: the bundle's bytes, without copying them.
        if subprocess.run(["/bin/cp", "-cR", str(bundle), str(installed)], check=False).returncode != 0:
            shutil.copytree(bundle, installed, symlinks=True)
        executable = installed / "Contents" / "MacOS" / Path(sys.argv[1]).name

        code, log = run(executable, scratch / "ordinary")
        control = control_folder(install_parent)
        if code != 0 or "PUBLIC_PATH_OK" not in log or "UPDATE_LIFETIME_REFUSAL" in log:
            fail("an ordinary start opens and is refused nothing", log)
        if control is None or not (control / "admission.lock").is_file():
            fail("the ordinary start joined the update lifetime beside the bundle", log)

        # Another process, from the application's side: this course holds the lock.
        holder = os.open(control / "admission.lock", os.O_RDWR | os.O_NOFOLLOW | os.O_CLOEXEC)
        try:
            fcntl.flock(holder, fcntl.LOCK_EX | fcntl.LOCK_NB)
            code, log = run(executable, scratch / "busy", "--profile-recovery-answer", "quit")
        finally:
            os.close(holder)
        text = expect_refusal(log, code, "busy", control, "held lock")
        if not text[0].startswith("Another copy of BetterPullReview"):
            fail("a held lock says another copy or an update is using the folder", log)

        seal(control, True)
        before = sorted(entry.name for entry in control.iterdir())
        code, log = run(executable, scratch / "sealed")
        if code != 0 or "PUBLIC_PATH_OK" not in log or "UPDATE_LIFETIME_REFUSAL" in log:
            fail("a sealed control folder starts on the read-only path", log)
        if sorted(entry.name for entry in control.iterdir()) != before:
            fail("a read-only start writes nothing into the sealed folder")

        code, log = run(executable, scratch / "sealed-update", "--bpr-update-transaction", TRANSACTION,
                        "--profile-recovery-answer", "quit")
        text = expect_refusal(log, code, "read_only", control, "sealed update")
        if "can’t write to its update folder" not in text[0]:
            fail("a sealed folder with an update to finish says it cannot be written", log)
        seal(control, False)

        code, log = run(executable, scratch / "interrupted", "--bpr-update-transaction", TRANSACTION,
                        "--profile-recovery-answer", "quit")
        text = expect_refusal(log, code, "interrupted", control, "no journal")
        if "If an installation is interrupted" not in text[1]:
            fail("an interrupted update points at the recovery instructions", log)

        # The registered bundle is not named BetterPullReview.app, so an update
        # instruction to it is refused before anything beside it is read.
        code, log = run(Path(sys.argv[1]).resolve(), scratch / "instruction", "--bpr-update-transaction", TRANSACTION,
                        "--profile-recovery-answer", "quit")
        text = expect_refusal(log, code, "invalid_instruction", None, "unusable instruction")
        if "update instruction it can’t use" not in text[0]:
            fail("an unusable update instruction says so", log)
        if any(entry.name.startswith(".bpr-update-") for entry in bundle.parent.iterdir()):
            fail("the registered build gained no update control folder", log)
    finally:
        if control is not None and control.exists():
            seal(control, False)
        shutil.rmtree(scratch, ignore_errors=True)
    print("UPDATE_LIFETIME_REFUSAL_COURSE_OK")


if __name__ == "__main__":
    main()
