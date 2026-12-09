#!/usr/bin/env python3
"""Writes the Babysitting Options design frames (invented pull requests) to html/.

Three candidate layouts of one sheet, each in light and dark, with both acts on
and both off, its keyboard order, and its fit on a 1920 x 1080 display at 100,
150 and 200 %. Render them with render.py. Nothing here runs the application.

The grant's words and the Rerun checks values are the core's. This script reads
them out of src/core/src/babysitting.cpp and refuses to build when a frame
would say anything else.
"""
import html
import sys
from pathlib import Path

HERE = Path(__file__).resolve().parent
OUT = HERE / "html"
CORE = HERE.parents[2] / "src/core/src/babysitting.cpp"
CORE_HEADER = HERE.parents[2] / "src/core/include/bpr/core/babysitting.hpp"
QT = HERE.parents[2] / "src/adapters/qt/src/home_babysitting_section.cpp"

# ---- the application's own words -------------------------------------------------
RERUN_LABEL = {"never": "Never", "did_not_finish": "Checks that did not finish", "any_failed": "Any failed check, once"}
RERUN_GRANT = {
    "did_not_finish": "BPR may rerun a required check that timed out, was cancelled or did not start on this pull request, once per check per commit.",
    "any_failed": "BPR may rerun a failed required check on this pull request, once per check per commit.",
}
MERGE_PARTS = ("BPR may merge ", " into this pull request's branch when being behind is the last thing in the way: never a rebase, at most once per commit of ", " times in 24 hours.")
MERGES = 6
READY = "Tell me when it is ready to merge"
WAITING = "Tell me when reviewers have not answered"
MERGE = "Merge the base in"
RERUN = "Rerun checks"
ALWAYS_LIST = "A failed required check, a conflict, a review that asks for changes and a pull request that cannot be read"
ALWAYS_TODAY = ALWAYS_LIST + " are always told."

# ---- words this round proposes (README, "Wording") --------------------------------
ACTS_HEADING = "Allow on GitHub without asking"
ALWAYS_NEW = "Always told: " + ALWAYS_LIST[0].lower() + ALWAYS_LIST[1:] + "."
AFTER = "after"
NOTHING = "Nothing. Babysitting only tells me."


def merge_grant(base: str) -> str:
    return f"{MERGE_PARTS[0]}{base}{MERGE_PARTS[1]}{base} and {MERGES}{MERGE_PARTS[2]}"


def check_words() -> None:
    core = CORE.read_text(encoding="utf-8")
    qt = QT.read_text(encoding="utf-8")
    wanted = [(core, f'"{words}"') for words in (*RERUN_LABEL.values(), *RERUN_GRANT.values())]
    wanted += [(core, f'"{part}"') for part in MERGE_PARTS]
    wanted += [(CORE_HEADER.read_text(encoding="utf-8"), f"maximum_babysat_merges       = {MERGES}U;")]
    wanted += [(qt, f'"{words}"') for words in (READY, WAITING, MERGE, RERUN, ALWAYS_TODAY, "After waiting", " days", "Waiting time")]
    missing = [needle for text, needle in wanted if needle not in text]
    if missing:
        sys.exit("The application no longer says: " + "; ".join(missing))


PRS = {
    # Both acts on, as the look's fixture holds #4037.
    "on": {"n": "#4037", "t": "Resize without dropping the retained frame", "base": "main", "rerun": "did_not_finish", "merge": True},
    # A newly babysat pull request: both acts off.
    "off": {"n": "#4033", "t": "Pool frames by size class", "base": "main", "rerun": "never", "merge": False},
    # The longest the sheet has to hold: a long title and a long base branch.
    "long": {"n": "#4052", "t": "Keep the review queue's discovery cache warm across restarts so one slow repository never holds back the rest",
             "base": "release/2026.12-stabilisation", "rerun": "did_not_finish", "merge": True},
}

e = html.escape


def key(number, on):
    return f'<b class="key">{number}</b>' if on else ""


def checkbox(text, checked, stop=None, keys=False):
    return f'<span class="cbw">{key(stop, keys)}<i class="cb{" on" if checked else ""}"></i></span><span>{e(text)}</span>'


def spin(stop=None, keys=False):
    return f'<span class="spin">{key(stop, keys)}<span class="f">3 days</span><i class="s"></i></span>'


def popup(value, stop=None, keys=False):
    return f'<span class="pop">{key(stop, keys)}{e(RERUN_LABEL[value])}<i></i></span>'


def buttons(keys=False):
    return f'<div class="btns"><span class="btn">{key(6, keys)}Cancel</span><span class="btn pri">{key(7, keys)}OK</span></div>'


def head(pr):
    return f'<div class="head"><b>Babysitting</b><span class="n">{pr["n"]}</span><span class="t">{e(pr["t"])}</span></div>'


def grants(pr):
    rerun = f'<p class="grant">{e(RERUN_GRANT[pr["rerun"]])}</p>' if pr["rerun"] != "never" else ""
    merge = f'<p class="grant">{e(merge_grant(pr["base"]))}</p>' if pr["merge"] else ""
    return rerun, merge


def sheet_a(pr, keys=False):
    """Form: one column; a rule parts being told from the acts; each grant under its control."""
    rerun, merge = grants(pr)
    return f'''<div class="sheet a" style="width:468px">
{head(pr)}
<div class="row">{checkbox(READY, True, 1, keys)}</div>
<div class="row">{checkbox(WAITING, True, 2, keys)}<span class="after">{AFTER}</span>{spin(3, keys)}</div>
<p class="always">{e(ALWAYS_NEW)}</p>
<hr>
<div class="acts"><div class="h">{e(ACTS_HEADING)}</div>
<div class="row"><span class="lbl">{RERUN}</span>{popup(pr["rerun"], 4, keys)}</div>{rerun}
<div class="row">{checkbox(MERGE, pr["merge"], 5, keys)}</div>{merge}</div>
{buttons(keys)}
</div>'''


def sheet_b(pr, keys=False):
    """Panels: Home's own section form; the first band names the pull request, the second the acts."""
    rerun, merge = grants(pr)
    return f'''<div class="sheet b" style="width:496px">
<div class="panel"><div class="band"><b>Babysitting</b><span class="n">{pr["n"]}</span><span class="t">{e(pr["t"])}</span></div>
<div class="pbody"><div class="row">{checkbox(READY, True, 1, keys)}</div>
<div class="row">{checkbox(WAITING, True, 2, keys)}<span class="sp"></span><span class="after">{AFTER}</span>{spin(3, keys)}</div></div>
<p class="foot">{e(ALWAYS_NEW)}</p></div>
<div class="panel"><div class="band"><b>{e(ACTS_HEADING)}</b></div>
<div class="act"><div class="row"><span class="lbl">{RERUN}</span><span class="sp"></span>{popup(pr["rerun"], 4, keys)}</div>{rerun}</div>
<div class="act"><div class="row">{checkbox(MERGE, pr["merge"], 5, keys)}</div>{merge}</div></div>
{buttons(keys)}
</div>'''


def sheet_c(pr, keys=False):
    """Statement: the choices in a tight column; what they amount to, in words, beside them."""
    rerun, merge = grants(pr)
    allowed = (rerun + merge) or f'<p class="none">{e(NOTHING)}</p>'
    return f'''<div class="sheet c" style="width:716px">
{head(pr)}
<div class="cols"><div class="left">
<div class="row">{checkbox(READY, True, 1, keys)}</div>
<div class="row">{checkbox(WAITING, True, 2, keys)}</div>
<div class="row sub"><span class="after">{AFTER}</span>{spin(3, keys)}</div>
<hr>
<div class="row"><span class="lbl">{RERUN}</span>{popup(pr["rerun"], 4, keys)}</div>
<div class="row" style="margin-top:6px">{checkbox(MERGE, pr["merge"], 5, keys)}</div>
</div>
<div class="read"><div class="rh">Always told</div><p class="told">{e(ALWAYS_LIST)}.</p>
<div class="rh">Allowed on GitHub without asking</div>{allowed}</div></div>
{buttons(keys)}
</div>'''


SHEETS = {"a": ("Form", sheet_a), "b": ("Panels", sheet_b), "c": ("Statement", sheet_c)}

NAMES = [
    (1, "Checkbox", READY, "Space"),
    (2, "Checkbox", WAITING, "Space"),
    (3, "Spin box", "Waiting time", "Up, Down, or type 1 to 30"),
    (4, "Pop-up", RERUN + ". Described by its grant's words while not Never.", "Space opens; Up, Down"),
    (5, "Checkbox", MERGE + ". Described by its grant's words while on.", "Space"),
    (6, "Button", "Cancel", "Space, or Escape anywhere"),
    (7, "Default button", "OK", "Space, or Return anywhere"),
]


def page(title, theme, body, body_class=""):
    return f'''<!doctype html>
<html lang="en" data-theme="{theme}"><head><meta charset="utf-8"><title>{e(title)}</title>
<link rel="stylesheet" href="../frames.css"></head>
<body class="{body_class}">{body}</body></html>
'''


def keys_frame(letter):
    name, build = SHEETS[letter]
    rows = "".join(f'<tr><td><b class="key">{n}</b></td><td>{e(kind)}</td><td>{e(words)}</td><td class="q">{e(how)}</td></tr>' for n, kind, words, how in NAMES)
    note = (f"Tab visits the stops in this order and Shift+Tab the reverse; focus opens on stop 1. Stops 4 and 5 sit in a group whose accessible name is "
            f"&ldquo;{e(ACTS_HEADING)}&rdquo;. Each grant is also plain text a screen reader can read in place.")
    table = f'<div><table class="names"><caption>{letter.upper()}, {name}: keyboard order and accessible names</caption><tr><th></th><th>Control</th><th>Name</th><th>Keys</th></tr>{rows}</table><p class="keynote">{note}</p></div>'
    return page(f"{letter.upper()} {name}: keyboard order", "light", f'<div class="stage"><div class="keyfig">{build(PRS["on"], keys=True)}{table}</div></div>')


HOME_LINES = [
    ("var(--returned)", "#4030", "Render retained frames before presenting", "Returned", "var(--returned)", "6 comments from alice", "now", ""),
    ("var(--signal)", "#4033", "Pool frames by size class", "Failing", "var(--failing)", "alice approved", "now", ""),
    ("var(--waiting)", "#4037", "Resize without dropping the retained frame", "Waiting", "var(--waiting)", "Still waiting on alice and cy after 3 d", "now", ""),
    ("transparent", "#4029", "Drop the legacy swapchain path", "Merged", "", "Log kept until 20 Dec", "2 d", " old"),
]


def home():
    lines = "".join(
        f'<div class="hl{old}"><i class="d" style="background:{dot}"></i><span class="nm"><span class="n">{n}</span>{e(t)}</span>'
        f'<span class="mv" style="color:{tone or "inherit"}">{move}</span><span class="nt">{e(note)}</span><span class="wh">{when}</span><span>Log</span></div>'
        for dot, n, t, move, tone, note, when, old in HOME_LINES)
    bars = [f'<div class="bar"><i style="width:{w}%"></i></div>' for w in (46, 31, 52, 38, 44, 29, 49, 35, 41, 55, 33, 47)]
    return f'''<div class="tb"><b>Home</b><span class="seg"><span class="on">Overview</span><span>Review</span><span>Discuss</span><span>Threads</span></span></div>
<div class="home"><div class="hp"><div class="band"><b>Babysitting</b><span class="cnt">3</span><span class="pz">Pause</span></div>{lines}</div>
<div class="hp"><div class="band" style="background:var(--bandneeds)"><b>Needs me</b><span class="cnt">1</span></div>{bars[0]}</div>
<div class="hp"><div class="band" style="background:var(--bandmine)"><b>My pull requests</b><span class="cnt">12</span></div>{"".join(bars)}</div></div>'''


def fit_frame(letter, percent):
    name, build = SHEETS[letter]
    width, height = round(1920 * 100 / percent), round(1080 * 100 / percent)
    pr = PRS["long"] if percent == 200 else PRS["on"]
    what = "the longest title and base branch" if percent == 200 else "both acts on"
    script = ('<script>const s=document.querySelector(".sheet").getBoundingClientRect();'
              'document.querySelector(".sz").textContent=Math.round(s.width)+" \\u00d7 "+Math.round(s.height);</script>')
    cap = f'<div class="cap">{letter.upper()}, {name}. A 1920 × 1080 display at {percent} % leaves {width} × {height} to lay out in. The sheet takes <span class="sz"></span>, with {what}.</div>'
    body = f'<div class="screen" style="width:{width}px;height:{height}px">{home()}<div class="scrim"></div>{build(pr)}{cap}</div>{script}'
    return page(f"{letter.upper()} {name}: fit at {percent} %", "light", body, "fit")


def piece(inner):
    return f'<div class="piece">{inner}</div>'


def wording_frames():
    off = PRS["off"]
    acts_rows = f'<div class="row"><span class="lbl">{RERUN}</span>{popup(off["rerun"])}</div><div class="row" style="margin-top:6px">{checkbox(MERGE, False)}</div>'
    waiting_today = f'<div class="row">{checkbox(WAITING, True)}</div><div class="row"><span class="lbl">After waiting</span>{spin()}</div>'
    frames = {
        "wording-acts-heading": (
            piece(waiting_today + f'<div style="height:8px"></div>' + acts_rows),
            piece(f'<div class="row">{checkbox(WAITING, True)}<span class="after">{AFTER}</span>{spin()}</div><hr><div class="h">{e(ACTS_HEADING)}</div>' + acts_rows)),
        "wording-after-waiting": (
            piece(waiting_today),
            piece(f'<div class="row">{checkbox(WAITING, True)}<span class="after">{AFTER}</span>{spin()}</div>')),
        "wording-always-told": (
            piece(f'<p class="old-note">{e(ALWAYS_TODAY)}</p><div class="row" style="margin-top:6px">{checkbox(READY, True)}</div><div class="row">{checkbox(WAITING, True)}</div>'),
            piece(f'<div class="row">{checkbox(READY, True)}</div><div class="row">{checkbox(WAITING, True)}</div><p class="always">{e(ALWAYS_NEW)}</p>')),
    }
    for stem, (today, proposed) in frames.items():
        body = f'<div class="stage tight"><div class="word"><div class="side"><span class="tag">Today</span>{today}</div><div class="side"><span class="tag">Proposed</span>{proposed}</div></div></div>'
        yield stem, page(stem, "light", body)


def main():
    check_words()
    OUT.mkdir(exist_ok=True)
    for stale in OUT.glob("*.html"):
        stale.unlink()
    written = {}
    for letter, (name, build) in SHEETS.items():
        for state in ("on", "off"):
            for theme in ("light", "dark"):
                written[f"{letter}-{state}-{theme}"] = page(f"{letter.upper()} {name}: acts {state}, {theme}", theme, f'<div class="stage">{build(PRS[state])}</div>')
        written[f"{letter}-keys"] = keys_frame(letter)
        for percent in (100, 150, 200):
            written[f"{letter}-fit-{percent}"] = fit_frame(letter, percent)
    written.update(wording_frames())
    for stem, text in written.items():
        (OUT / f"{stem}.html").write_text(text, encoding="utf-8")
    print(f"{len(written)} frames in {OUT}")


if __name__ == "__main__":
    main()
