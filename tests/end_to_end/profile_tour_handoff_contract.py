"""[[BPR-1062]]. The shipped CLI and a real desktop author work one live draft, in both directions."""
import argparse
import errno
import json
import os
from pathlib import Path
import subprocess
import sys
import time

sys.path.insert(0, str(Path(__file__).resolve().parents[2]))
sys.path.insert(0, str(Path(__file__).resolve().parent))
from bpr_narrow_owner_private import make_root_private  # noqa: E402
from scripts.contained_temporary_support import contained_temporary_directory  # noqa: E402
from profile_activation_contract import private_fixture_parent  # noqa: E402


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument("--application", required=True)
    parser.add_argument("--tour-application", required=True)
    args = parser.parse_args()
    with private_fixture_parent() as parent, contained_temporary_directory(prefix="tour-", parent=parent) as temporary:
        root = Path(temporary).resolve()
        make_root_private(root)
        log_path = root / "desktop.log"
        signal = root / "desktop.quit"
        log = log_path.open("w+", encoding="utf-8")
        desktop = subprocess.Popen([args.application, str(root), "1", str(signal)], stdout=log, stderr=subprocess.STDOUT, text=True)
        seen = 0

        def output():
            log.seek(0)
            return log.read().splitlines()

        def await_line(prefix, timeout=40):
            nonlocal seen
            deadline = time.monotonic() + timeout
            while time.monotonic() < deadline:
                lines = output()
                for index in range(seen, len(lines)):
                    if lines[index].startswith(prefix):
                        seen = index + 1
                        return lines[index]
                if desktop.poll() is not None:
                    raise AssertionError(f"desktop exited {desktop.returncode}: {lines}")
                time.sleep(0.02)
            raise AssertionError(f"missing {prefix}: {output()}")

        def ask(command, prefix):
            pending = root / "desktop.quit.command.tmp"
            pending.write_text(command, encoding="utf-8")
            os.replace(pending, root / "desktop.quit.command")
            return await_line(prefix)

        try:
            token = await_line("TOUR_LIVE ").split()[1]
            await_line("OWNER_READY")

            def bpr(*arguments, data=None):
                return subprocess.run([args.tour_application, "tour", *arguments, "--profile", "1", "--draft", token,
                                       "--json", "--data-root", str(root)], input=data, capture_output=True, timeout=60)

            def data(result):
                return json.loads(result.stdout)["data"]

            def code(result):
                return json.loads(result.stdout)["error"]["code"]

            def revision():
                return data(bpr("status"))["revision"]

            def edit(name, text, expected, request_id):
                return bpr("edit", name, "--expected-revision", expected, "--request-id", request_id, "--file", "-", data=text.encode())

            first = bpr("status")
            assert first.returncode == 0 and data(first)["draft_id"] == token, first.stdout
            start = data(first)["revision"]
            # [[BPR-2275]]. A tour is its stops ([[BPR-2274]]): the field typed live
            # into both presentations is the course's stop's text, and the field
            # beside it is that stop's title.
            typed_stop = data(first)["stops"][0]["stop_id"]
            body = f"stop:{typed_stop}:body"
            title = f"stop:{typed_stop}:title"
            typed_field = f"stop:{typed_stop}"
            # What the desktop author typed is what the CLI reads: nothing waits in a buffer.
            ask("type Hello", "TYPED")
            assert data(bpr("show", typed_field))["text"] == "Hello"
            assert int(revision()) > int(start)
            # A CLI edit reaches the open editor without moving the author's caret or taking focus.
            ask("caret 2", "CARET_SET")
            before = revision()
            written = edit(body, "Hello world", before, "cli-1")
            assert written.returncode == 0, written.stdout
            assert ask("problem", "PROBLEM ") == "PROBLEM Hello world"
            state = ask("state", "STATE ")
            assert "caret=2 anchor=2 focus=problem" in state, state
            # An input method holding preedit text is neither flushed nor read past.
            assert ask("compose 中", "COMPOSING") == "COMPOSING"
            busy = bpr("status")
            assert busy.returncode == 4 and code(busy) == "editor_busy", busy.stdout
            refused = edit(body, "must not land", before, "cli-busy")
            assert refused.returncode == 4 and code(refused) == "editor_busy", refused.stdout
            assert ask("problem", "PROBLEM ") == "PROBLEM Hello world"
            assert ask("commit 中", "COMMITTED") == "COMMITTED"
            settled = bpr("show", typed_field)
            assert settled.returncode == 0 and "中" in data(settled)["text"], settled.stdout
            committed = data(settled)["text"]
            # A stale CLI edit after the author kept typing keeps both texts and reports a conflict.
            stale = revision()
            ask("type !", "TYPED")
            conflict = edit(body, "stale candidate", stale, "cli-stale")
            assert conflict.returncode == 4 and code(conflict) == "revision_conflict", conflict.stdout
            assert ask("problem", "PROBLEM ") == "PROBLEM " + committed + "!"
            # Independent fields both proceed, and a duplicate projection does not apply twice.
            current = revision()
            solved = edit(title, "Retain a snapshot.", current, "cli-2")
            assert solved.returncode == 0, solved.stdout
            landed = data(solved)["revision"]
            assert ask("solution", "SOLUTION ") == "SOLUTION Retain a snapshot."
            assert ask("problem", "PROBLEM ") == "PROBLEM " + committed + "!"
            duplicate = edit(title, "Retain a snapshot.", current, "cli-2")
            assert duplicate.returncode == 0 and data(duplicate)["revision"] == landed, duplicate.stdout
            assert revision() == landed
            # One shared history: the CLI undoes the latest committed transaction, whoever made it.
            undone = bpr("undo", "--expected-revision", landed, "--request-id", "cli-undo")
            assert undone.returncode == 0 and data(undone)["transaction_label"], undone.stdout
            assert ask("solution", "SOLUTION") == "SOLUTION "
            assert ask("problem", "PROBLEM ") == "PROBLEM " + committed + "!"
            # Structure follows stable stop IDs across presentations: another presentation's reorder,
            # removal and undo change the route but not the author's selected stop or any ID.
            ids = ask("stops 3", "STOPS ").split()[1].split(",")
            assert len(ids) == 3, ids
            assert ask("outline", "OUTLINE ") == f"OUTLINE {','.join(ids)} selected={ids[0]}"
            moved = bpr("move", ids[1], "--before", ids[0], "--expected-revision", revision(), "--request-id", "cli-move")
            assert moved.returncode == 0, moved.stdout
            assert [stop["stop_id"] for stop in data(moved)["stops"]] == [ids[1], ids[0], ids[2]]
            assert ask("outline", "OUTLINE ") == f"OUTLINE {ids[1]},{ids[0]},{ids[2]} selected={ids[0]}"
            removed = bpr("remove", ids[2], "--expected-revision", data(moved)["revision"], "--request-id", "cli-remove")
            assert removed.returncode == 0, removed.stdout
            assert ask("outline", "OUTLINE ") == f"OUTLINE {ids[1]},{ids[0]} selected={ids[0]}"
            restored = bpr("undo", "--expected-revision", data(removed)["revision"], "--request-id", "cli-undo-remove")
            assert restored.returncode == 0, restored.stdout
            assert [stop["stop_id"] for stop in data(restored)["stops"]] == [ids[1], ids[0], ids[2]]
            after_undo = ask("outline", "OUTLINE ")
            assert after_undo.startswith(f"OUTLINE {ids[1]},{ids[0]},{ids[2]} "), after_undo
            # The active agent's request is served where the author is: context and answer both go
            # through the open window's draft, and never past uncommitted input-method text.
            def complete(ticket, replacement):
                answer = json.dumps({"schema": "bpr.review-preparation.result.v1", "kind": "rewrite", "status": "ok",
                                     "replacement_text": replacement, "notes": []})
                return bpr("assist", "complete", "--ticket", ticket, "--result", "-", data=answer.encode())
            hooks = subprocess.run([args.tour_application, "tour", "hooks", "show", "--profile", "1", "--json",
                                    "--data-root", str(root)], capture_output=True, timeout=60)
            assert hooks.returncode == 0, hooks.stdout
            listed = json.loads(hooks.stdout)["data"]["hooks"]
            assert [hook["name"] for hook in listed] == ["outline", "comment", "feedback", "enhance-stop",
                                                         "enhance-writing", "suggested-comment", "local-description",
                                                         "local-discussion", "local-commit-message", "review-latest-upload",
                                                         "review-proposed-fix", "review-explain-file",
                                                         "review-suggest-change", "local-run-check", "writing-style", "comment-labels",
                                                         "review-update-from-target", "reconcile-move", "review-check-failure",
                                                         "local-self-review"], hooks.stdout
            assert all(hook["active"] for hook in listed[:2]) and listed[2]["active"] is False, hooks.stdout
            assert listed[2]["version"] == "review-feedback-v4" and listed[2]["customized"] is False, hooks.stdout
            assert ask("compose 中", "COMPOSING") == "COMPOSING"
            busy = bpr("assist", "context", "--hook", "comment", "--field", typed_field, "--quote", "world")
            assert busy.returncode == 4 and code(busy) == "editor_busy", busy.stdout
            assert ask("commit 中", "COMMITTED") == "COMMITTED"
            before_text = data(bpr("show", typed_field))["text"]
            assert before_text.count("world") == 1, before_text
            ask("caret 2", "CARET_SET")
            issued = bpr("assist", "context", "--hook", "comment", "--field", typed_field, "--quote", "world")
            assert issued.returncode == 0, issued.stdout
            packet = data(issued)["assist"]
            assert packet["selection"]["text"] == "world" and packet["hook"]["name"] == "comment", packet
            applied = complete(packet["ticket"], "there")
            assert applied.returncode == 0 and data(applied)["assist"]["applied"] is True, applied.stdout
            expected_text = before_text.replace("world", "there")
            assert ask("problem", "PROBLEM ") == "PROBLEM " + expected_text
            state = ask("state", "STATE ")
            assert "focus=problem" in state and "saved=yes" in state, state
            # The author keeps typing while a request is outstanding: the answer is stale and both texts stay.
            outstanding = data(bpr("assist", "context", "--hook", "comment", "--field", typed_field))["assist"]["ticket"]
            ask("type ?", "TYPED")
            stale_answer = complete(outstanding, "late")
            assert stale_answer.returncode == 4 and code(stale_answer) == "stale", stale_answer.stdout
            assert ask("problem", "PROBLEM ") == "PROBLEM " + expected_text + "?"
            # Assist takes no source evidence from a running desktop.
            sourced = bpr("assist", "context", "--hook", "outline", "--sources", "src/a.cpp:1-3")
            assert sourced.returncode == 3 and code(sourced) == "interaction_required", sourced.stdout
            # [[BPR-1227]]. A stop from exact source: the window holding the pull request reads it, and
            # the CLI's stop names the same pinned range as the author's own gesture on lines 3-5.
            def status_of(request_id):
                return data(bpr("status", "--request-id", request_id))["operation_recorded"]

            listed = data(bpr("status"))["stops"]
            gesture = next(stop for stop in listed if stop["stop_id"] == ids[0])
            before = revision()
            added = bpr("add", "review.cpp:3-5", "--expected-revision", before, "--request-id", "cli-source-add",
                        "--file", "-", data=b"Read from the owner.\n")
            assert added.returncode == 0, added.stdout + added.stderr
            stops = data(added)["stops"]
            assert len(stops) == len(listed) + 1, stops
            new = stops[-1]
            assert new["source_binding"] == gesture["source_binding"], (new, gesture)
            assert new["title"] == "review.cpp", new
            assert status_of("cli-source-add")
            after_add = data(added)["revision"]
            shown = bpr("show", "stop:" + new["stop_id"], "--source")
            assert shown.returncode == 0, shown.stdout
            text = data(shown)["source"]["text"]
            assert text == bytes.fromhex(ask("pane 2 4", "PANE ").split()[1]).decode("utf-8"), text
            assert revision() == after_add, "a source read changes nothing"
            # Refused reads leave no partial draft and no record.
            missing = bpr("add", "missing.cpp:1-2", "--expected-revision", after_add, "--request-id", "cli-missing",
                          "--file", "-", data=b"never\n")
            assert missing.returncode == 5 and code(missing) == "source_unavailable", missing.stdout
            outside = bpr("add", "review.cpp:9000-9001", "--expected-revision", after_add, "--request-id", "cli-outside",
                          "--file", "-", data=b"never\n")
            assert outside.returncode == 2 and code(outside) == "source_range_unavailable", outside.stdout
            unpinned = bpr("add", "review.cpp:3-5", "--commit", "abc123", "--expected-revision", after_add,
                           "--request-id", "cli-unpinned", "--file", "-", data=b"never\n")
            assert unpinned.returncode == 2 and code(unpinned) == "invalid_source", unpinned.stdout
            oversized = bpr("add", "review.cpp:1-201", "--expected-revision", after_add, "--request-id", "cli-large",
                            "--file", "-", data=b"never\n")
            assert oversized.returncode == 2 and code(oversized) == "invalid_source", oversized.stdout
            for request_id in ("cli-missing", "cli-outside", "cli-unpinned", "cli-large"):
                assert not status_of(request_id), request_id
            assert revision() == after_add and len(data(bpr("status"))["stops"]) == len(stops)
            removed_source = bpr("remove", new["stop_id"], "--expected-revision", after_add, "--request-id", "cli-source-remove")
            assert removed_source.returncode == 0, removed_source.stdout
            # [[BPR-2014]] re-review finding 2. A stop whose text names a range in
            # a file is accepted only with the pull request's changed files: the
            # window showing it supplies them to a walk's forwarded Ready and to
            # its own Accept.
            def naming_stop(request_id):
                added = bpr("add", "review.cpp:3-5", "--expected-revision", revision(), "--request-id", request_id,
                            "--file", "-", data=b"Compare `review.cpp:1-2` with it.\n")
                assert added.returncode == 0, added.stdout + added.stderr
                return data(added)["stops"][-1]["stop_id"]

            def acceptance(stop_id):
                return next(stop for stop in data(bpr("status"))["stops"] if stop["stop_id"] == stop_id)["acceptance"]

            def walk(actions):
                import pty
                import select as readiness
                master, slave = pty.openpty()
                child = subprocess.Popen([args.tour_application, "tour", "walk", "--profile", "1", "--draft", token,
                                          "--data-root", str(root), "--no-color"], stdin=slave, stdout=slave, stderr=slave,
                                         env=dict(os.environ, COLUMNS="80", NO_COLOR="1"))
                os.close(slave)
                output, pending, prompted = bytearray(), list(actions), 0
                deadline = time.monotonic() + 60
                try:
                    while time.monotonic() < deadline and child.poll() is None:
                        if readiness.select([master], [], [], 0.05)[0]:
                            try:
                                part = os.read(master, 8192)
                            except OSError as error:
                                if error.errno == errno.EIO:
                                    break
                                raise
                            if not part:
                                break
                            output.extend(part)
                            if output.count(b"> ") > prompted and pending:
                                prompted = output.count(b"> ")
                                os.write(master, pending.pop(0).encode() + b"\n")
                    child.wait(timeout=10)
                finally:
                    if child.poll() is None:
                        child.kill()
                        child.wait(timeout=5)
                    os.close(master)
                assert not pending and child.returncode == 0, (child.returncode, bytes(output))
                assert b"Source unavailable" not in output, bytes(output)

            walked = naming_stop("cli-naming-walk")
            assert acceptance(walked) == "not_accepted"
            count = len(data(bpr("status"))["stops"])
            walk(["n"] * (count - 1) + ["r"])
            assert acceptance(walked) == "accepted", data(bpr("status"))["stops"]
            pressed = naming_stop("cli-naming-accept")
            assert ask("accept " + pressed, "ACCEPT ") == "ACCEPT pressed", "the window's Accept is offered"
            assert acceptance(pressed) == "accepted", data(bpr("status"))["stops"]
            for stop_id, request_id in ((walked, "cli-naming-remove-1"), (pressed, "cli-naming-remove-2")):
                assert bpr("remove", stop_id, "--expected-revision", revision(), "--request-id", request_id).returncode == 0
            final = data(bpr("show", typed_field))["text"]
            assert final == expected_text + "?", final
            saved = ask("state", "STATE ")
            assert "saved=yes" in saved, saved
            signal.touch()
            await_line("OWNER_RELEASED", 60)
            assert desktop.wait(timeout=60) == 0
            # After the desktop drained, the next command runs standalone and reads what it committed.
            standalone = bpr("show", typed_field)
            assert standalone.returncode == 0 and data(standalone)["text"] == final, standalone.stdout
        finally:
            if desktop.poll() is None:
                desktop.kill()
                desktop.wait(timeout=10)
            log.close()
    print("PROFILE_TOUR_HANDOFF_OK")


if __name__ == "__main__":
    main()
