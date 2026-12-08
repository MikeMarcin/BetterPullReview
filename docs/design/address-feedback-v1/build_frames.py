#!/usr/bin/env python3
"""Writes the BPR-2570 design frames (invented content) to html/.

Render them with render.sh. Nothing here runs the application or an agent.
"""
from pathlib import Path

HERE = Path(__file__).resolve().parent
OUT = HERE / "html"

PEOPLE = {
    "dana": ("DO", "#b4572e", "Dana Okafor"),
    "priya": ("PR", "#2f6db5", "Priya Raman"),
    "lint": ("lb", None, "lint-bot"),
    "ci": ("!", None, "macos-release"),
}

# Twelve items: (who, where, what they said, disposition, agent reason, plan)
ITEMS = [
    ("dana", "src/core/config_cache.cpp:41", "`cfg` is a vague name now that there are two caches.", "fix", "A fair point; the second cache arrived in this pull request.", "Rename to `parsed_config` in the cache and its two callers."),
    ("dana", "src/core/config_cache.cpp:58", "This dereferences `entry` before the lookup can fail.", "fix", "A real bug: a missing worktree returns end().", "Return the empty result before dereferencing; add a test for a missing worktree."),
    ("priya", "src/core/config_cache.cpp:22", "Why a mutex here? Isn't the cache only touched from the completion lane?", "ans", "The lane is serial, but the preview reads from the UI thread.", "No change; reply with the reason."),
    ("priya", "src/core/config_cache.hpp", "Could we split this into its own library while we're here?", "dec", "Out of scope; the split touches the build graph.", "No change; suggest a follow-up."),
    ("dana", "src/core/config_cache.cpp:73", "How does this invalidate when the config file changes on disk?", "ans", "Needs a careful explanation of the stamp check.", "No change; explain the stamp and when it is read."),
    ("dana", "Review summary", "Looks close. Two real issues inline, the rest are nits.", "ans", "The summary asks for no change of its own.", "Reply on the pull request, listing what was fixed."),
    ("lint", "src/core/config_cache.cpp:12", "include order: <mutex> should precede <string>", "fix", "Mechanical.", "Reorder the includes."),
    ("priya", "tests/core/config_cache_tests.cpp", "A test for two worktrees sharing one config would be nice.", "fix", "Cheap and covers the shared case.", "Add the test."),
    ("priya", "src/core/config_cache.cpp:90", "nit: `get_or_parse` reads better than `fetch`.", "ans", "Reasonable, but `fetch` matches the other caches.", "No change; reply with the convention."),
    ("dana", "src/core/config_cache.cpp:101", "Should this use the new arena allocator?", "dec", "The arena is not merged yet.", "No change; say it can follow the arena."),
    ("dana", "docs/config.md:14", "typo: \"recieved\"", "fix", "Typo.", "Fix it."),
    ("ci", "Check · macos-release", "ConfigCacheTests.SharedWorktree failed: expected 1 parse, got 2", "fix", "The shared case parses twice; the key ignores the canonical path.", "Key the cache on the canonical path."),
    ("priya", "src/core/config.hpp:30", "Removing `cfg` breaks the plugin that reads it.", "ans", "", ""),
]

DISP = {
    "fix": ("Fix", "d-fix"),
    "ans": ("Answer", "d-ans"),
    "dec": ("Decline", "d-dec"),
    "need": ("Needs your answer", "d-need"),
}

# Twelve drafted replies for the replies view, varied as the card asks.
# (item index, reply text, flags)
REPLIES = [
    (0, "Renamed to `parsed_config` here and in both callers.", {"fixed": True}),
    (1, "Good catch. It now returns the empty result before touching `entry`, and there is a test for a missing worktree.", {"fixed": True}),
    (2, "The completion lane is serial, but the import preview reads the cache from the UI thread, so the lock stays. I added a comment saying so.", {}),
    (3, "I'd rather not move the build graph in this one. Happy to do the split as a follow-up once the arena lands.", {}),
    (4, "On every read the cache compares the file's modification stamp and size with the ones it parsed. A change to either drops the entry and parses again; the stamp is read with the same `stat` as the existence check, so there is no window where a stale entry is served after the file was replaced. Renaming a file over the config counts as a change because the inode differs, which is the case the editor-save path hits. There is a test for each of the three.", {"long": True}),
    (5, "Thanks Dana. Fixed: the early dereference, the include order, the typo and the missing shared-worktree test. Answered inline: the mutex and invalidation. Declined two as out of scope.", {"summary": True}),
    (6, "Reordered.", {"fixed": True, "held": True}),
    (7, "Added `SharedWorktreeParsesOnce`.", {"fixed": True, "edited": True}),
    (8, "`fetch` matches `diff_cache::fetch` and `blob_cache::fetch`, so I kept it for consistency.", {}),
    (9, "The arena isn't merged yet; this can move to it when it is.", {}),
    (10, "Fixed.", {"fixed": True}),
    (12, "I'll keep the old `cfg` alias until 0.6 so the plugin doesn't break.", {"byme": True}),
]

SNIPS = {
    0: [("40", "auto it = cache_.find(key);"), ("41", "const auto& cfg = it->second;", True)],
    1: [("57", "auto entry = cache_.find(root);"), ("58", "auto& slot = entry->second;", True)],
    2: [("22", "std::mutex mutex_;", True)],
    4: [("73", "if (stamp != entry.stamp) {", True), ("74", "    cache_.erase(root);")],
    6: [("11", "#include <string>"), ("12", "#include <mutex>", True)],
    8: [("90", "auto fetch(path root) -> result;", True)],
    9: [("101", "auto buffer = std::vector<char>(size);", True)],
    10: [("14", "Settings are recieved from the root.", True)],
}


def av(who):
    ini, color, _ = PEOPLE[who]
    if who == "lint":
        return '<span class="av bot">lb</span>'
    if who == "ci":
        return '<span class="av check">!</span>'
    return f'<span class="av" style="background:{color}">{ini}</span>'


def name(who):
    return PEOPLE[who][2]


def md(text):
    out, code = [], False
    for part in text.split("`"):
        out.append(f"<code>{part}</code>" if code else part)
        code = not code
    return "".join(out)


def chrome(theme, body, extra_head=""):
    return f"""<!doctype html><html data-theme="{theme}"><head><meta charset="utf-8">
<link rel="stylesheet" href="../frames.css">{extra_head}</head><body><div class="win">
<div class="tb1"><span class="lights"><i></i><i></i><i></i></span>
<span class="loc">BPR-Test</span><span class="ttl"><b>#212</b> Cache the parsed config per worktree</span>
<span class="seg">{{TABS}}</span></div>
{body}
<div class="status"><span>claude/config-cache · worktree ~/src/bpr-test-212</span><span>Agent: Fixture agent</span></div>
</div></body></html>"""


def tabs(on):
    names = [("Files", "14"), ("Discuss", "11"), ("Feedback", "12")]
    return "".join(f'<span class="{"on" if n == on else ""}">{n}<i>{c}</i></span>' for n, c in names)


def strip(stage, buttons):
    stages = ["The feedback", "The proposal", "Changes and replies", "Published"]
    parts = []
    for i, s in enumerate(stages):
        cls = "done" if i < stage else ("here" if i == stage else "")
        dot = "✓" if i < stage else ""
        if i:
            parts.append(f'<span class="link {"done" if i <= stage else ""}"></span>')
        parts.append(f'<span class="st {cls}"><span class="dot">{dot}</span>{s}</span>')
    return f'<div class="strip">{"".join(parts)}<span class="sp"></span>{buttons}</div>'


def item_row(i, mode, sel=False, changed=False):
    who, where, said, disp, why, plan = ITEMS[i]
    label, cls = DISP[disp]
    extra = ""
    pill = ""
    if mode == "feedback":
        pill = '<span class="disp d-none">Not yet evaluated</span>' if i == 3 else ""
    elif mode == "proposal":
        pill = f'<span class="disp {cls}">{label}</span>'
        chg = '<span class="chg">Changed</span>' if changed else ""
        extra = f'<div class="prop"><div class="why">{md(why)}{chg}</div><div class="plan">{md(plan)}</div></div>'
    return f"""<div class="item{' sel' if sel else ''}">{av(who)}<div><div class="ihead"><span class="who">{name(who)}</span><span class="where">{where}</span></div>
<div class="said">{md(said)}</div></div>{pill}{extra}</div>"""


def need_row():
    return f"""<div class="item">{av("dana")}<div><div class="ihead"><span class="who">Dana Okafor</span><span class="where">src/core/config_cache.cpp:118</span></div>
<div class="said">Should the cache survive a branch switch, or drop everything?</div></div><span class="disp d-need">Needs your answer</span>
<div class="ask"><div class="q">The agent asks: keep entries across a branch switch when the config file is unchanged?</div>
<div class="ans">Answer in a sentence, or leave it open</div></div></div>"""


def frame_feedback(theme):
    body = strip(0, '<span class="btn agent split"><span class="spark"></span>Address feedback<span class="caret">▼</span></span>')
    rows = "".join(item_row(i, "feedback") for i in [0, 1, 2, 4, 5, 3, 6, 7, 11])
    body += f"""<div class="body"><div class="main"><div class="col">
<p class="h">12 items from 2 reviewers, a bot and a failed check</p>
<p class="sub">Since your push on Monday. Nothing has been proposed yet.</p>
{rows}<div class="notyet">and 3 more</div></div></div></div>"""
    return chrome(theme, body).replace("{TABS}", tabs("Feedback"))


def frame_proposal(theme):
    body = strip(1, '<span class="btn quiet">Iterate…</span><span class="btn primary">Implement</span>')
    body += """<div class="iter"><span class="spark" style="color:var(--agent)"></span><span class="field">Answer the naming nit instead of renaming; Dana is fine either way<span class="caretline"></span></span><span class="scope">About the 1 selected item · Return to send</span></div>"""
    rows = item_row(0, "proposal", sel=True) + item_row(1, "proposal") + need_row() + item_row(11, "proposal", changed=True) + item_row(2, "proposal") + item_row(3, "proposal")
    side = """<div class="side"><p class="h" style="font-size:13px">If you implement this</p>
<div class="kv"><span>Fix</span><b>6</b></div><div class="kv"><span>Answer</span><b>4</b></div><div class="kv"><span>Decline</span><b>2</b></div><div class="kv"><span>Waiting for you</span><b>1</b></div>
<div class="sec" style="margin-top:14px">Round 2<span class="n">of the proposal</span></div>
<div class="muted" style="font-size:12.5px">Your words last round: “The failed check is the same bug as the shared test, fix them together.” One item changed.</div>
<div class="sec">One run, then replies</div><div class="muted" style="font-size:12.5px">Implement fixes the 6, drafts a reply for all 12 and a commit message. Nothing is posted until you press Push and post replies.</div></div>"""
    body += f"""<div class="body"><div class="main"><div class="col">
<p class="h">The agent's proposal</p><p class="sub">Each item with what the agent would do and why. Change any disposition; it stays as you set it.</p>
{rows}</div></div>{side}</div>"""
    return chrome(theme, body).replace("{TABS}", tabs("Feedback"))


def reply_card(idx, edit_here=True, compact=False, show_snip=True):
    i, text, flags = REPLIES[idx]
    who, where, said, disp, _, _ = ITEMS[i]
    label, cls = DISP[disp]
    if flags.get("summary"):
        where = "Review summary · posts as a pull request comment"
    snip = ""
    if show_snip and i in SNIPS:
        lines = "".join(f'<div class="{"hl" if len(l) > 2 else ""}"><span class="ln">{l[0]}</span>{l[1].replace('<','&lt;').replace('>','&gt;')}</div>' for l in SNIPS[i])
        snip = f'<div class="snip">{lines}</div>'
    if flags.get("byme"):
        by = '<span class="byme">Written by you</span>'
    elif flags.get("edited"):
        by = '<span class="byme">Drafted by the agent, edited by you</span>'
    else:
        by = '<span class="by">Drafted by the agent</span>'
    held = '<span class="heldtag">Held back</span>' if flags.get("held") else ""
    ref = ' <span class="commitref">Fixed in the commit this push makes.</span>' if flags.get("fixed") else ""
    actions = '<a>Send with the rest</a>' if flags.get("held") else '<a>Hold back</a><a>Discard</a>'
    clamp = " clamp" if compact and flags.get("long") else ""
    agentmade = "" if flags.get("byme") or flags.get("edited") else " agentmade"
    return f"""<div class="rep{' held' if flags.get('held') else ''}"><div class="rq">{av(who)}<div><div class="ihead"><span class="who">{name(who)}</span><span class="where">{where}</span></div>
<div class="quote">{md(said)}</div></div><span class="disp {cls}">{label}</span></div>{snip}
<div class="draft{agentmade}"><div class="dmeta">{by}{held}<span class="sp"></span>{actions}</div><div class="dtext{clamp}">{md(text)}{ref}</div></div></div>"""


def side_publish():
    return """<div class="side"><p class="h" style="font-size:13px">Push and post replies will</p>
<div class="sec" style="margin-top:8px">Commit<span class="n">from 3 files</span></div>
<div class="box"><b>Fix config cache review feedback</b><div class="muted" style="margin-top:3px">Rename cfg, guard the missing-worktree lookup, key on the canonical path, add the shared test.</div></div>
<div class="file" style="margin-top:6px"><span class="p">src/core/config_cache.cpp</span><span class="plus">+18</span><span class="minus">−7</span></div>
<div class="file"><span class="p">tests/core/config_cache_tests.cpp</span><span class="plus">+41</span></div>
<div class="file"><span class="p">docs/config.md</span><span class="plus">+1</span><span class="minus">−1</span></div>
<div class="muted" style="font-size:12px">Not included: notes.txt, changed by you</div>
<div class="sec">Push<span class="n">2 commits to claude/config-cache</span></div>
<div class="sec">Post<span class="n">11 replies, 1 held back</span></div>
<div class="sec">Resolve</div>
<div class="tick"><span class="cb"></span>6 fixed conversations</div>
<div class="sec">Ask again</div>
<div class="tick"><span class="cb on">✓</span>Dana Okafor, who requested changes</div>
<div class="tick"><span class="cb"></span>Priya Raman</div></div>"""


def frame_result(theme):
    body = strip(2, '<span class="btn quiet">Iterate…</span><span class="btn primary">Push and post replies</span>')
    changes = """<div class="sec">The changes<span class="n">3 files · keep or revert any; none needs a press</span></div>
<div class="item" style="grid-template-columns:minmax(0,1fr) auto"><div><div class="file"><span class="p mono">src/core/config_cache.cpp</span><span class="plus">+18</span><span class="minus">−7</span></div>
<div class="att" style="padding-left:0">For: the vague name, the early dereference, include order, the failed check</div>
<div class="file"><span class="p mono">tests/core/config_cache_tests.cpp</span><span class="plus">+41</span></div><div class="att" style="padding-left:0">For: the shared-worktree test, the missing-worktree test</div>
<div class="file"><span class="p mono">docs/config.md</span><span class="plus">+1</span><span class="minus">−1</span></div><div class="att" style="padding-left:0">For: the typo</div></div></div>"""
    notdone = """<div class="sec">What was not done<span class="n">1</span></div>
<div class="item" style="grid-template-columns:22px minmax(0,1fr)">""" + av("dana") + """<div><b>Keep entries across a branch switch?</b> <span class="muted">Waiting for your answer; left open, no reply drafted.</span></div></div>"""
    replies = '<div class="sec">The replies<span class="n">12 drafts · read them together</span><span class="sp"></span><span class="btn" style="height:22px;font-weight:400">Open all replies</span></div>' + reply_card(1, compact=True, show_snip=False) + reply_card(4, compact=True, show_snip=False)
    body += f"""<div class="body"><div class="main"><div class="col">
<p class="h">What the run did</p><p class="sub">This page is what one press sends. Round 1.</p>
{changes}{replies}{notdone}</div></div>{side_publish()}</div>"""
    return chrome(theme, body).replace("{TABS}", tabs("Feedback"))


def frame_published(theme):
    body = strip(3, '<span class="btn quiet">Iterate…</span>')
    body += """<div class="body"><div class="main"><div class="col">
<div class="done-h"><span class="okmark">✓</span>Published to GitHub at 14:32</div>
<p class="sub" style="margin-top:4px">If a reviewer answers, the new comments open a new round here.</p>
<div class="ledger">
<div class="lrow"><span class="k">Commit</span><span><b>Fix config cache review feedback</b> <span class="mono muted">3f9c2e1</span></span></div>
<div class="lrow"><span class="k">Pushed</span><span>2 commits to claude/config-cache; GitHub shows 3f9c2e1 as the head</span></div>
<div class="lrow"><span class="k">Replies</span><span>11 posted · <span class="ext">1 held back stays a draft</span></span></div>
<div class="lrow"><span class="k">Resolved</span><span class="muted">None</span></div>
<div class="lrow"><span class="k">Asked to look again</span><span>Dana Okafor</span></div>
<div class="lrow"><span class="k">Still open</span><span>Keep entries across a branch switch? No reply was posted.</span></div>
</div></div></div></div>"""
    return chrome(theme, body).replace("{TABS}", tabs("Feedback"))


def frame_replies_discuss(theme):
    band = """<div class="band"><span class="chip">Unread</span><span class="chip">Unresolved <span class="c">9</span></span><span class="chip">Bots</span><span class="chip">Replies to me</span><span class="chip">Mine</span>
<span class="chip on">Draft replies <span class="c">12</span></span><span class="sp"></span><span class="hint">11 will be sent · 1 held back</span><span class="btn primary">Push and post replies</span></div>"""
    cards = "".join(reply_card(k, compact=True) for k in range(12))
    body = band + f"""<div class="body"><div class="main"><div class="col">{cards}</div></div></div>"""
    return chrome(theme, body).replace("{TABS}", tabs("Discuss"))


def frame_replies_sheet(theme):
    base = strip(2, '<span class="btn quiet">Iterate…</span><span class="btn primary">Push and post replies</span>')
    base += '<div class="body"><div class="main"><div class="col"><p class="h">What the run did</p></div></div></div>'
    cards = "".join(reply_card(k, compact=True) for k in [0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11])
    sheet = f"""<div class="scrim"></div><div class="sheet"><div class="sheethead"><p class="h" style="margin:0">Replies</p><span class="muted">12 drafts on #212 · 11 will be sent, 1 held back</span><span style="flex:1"></span><span class="btn">Done</span></div>
<div class="sheetbody">{cards}</div></div>"""
    return chrome(theme, base + sheet).replace("{TABS}", tabs("Feedback"))


FRAMES = {
    "stage-1-feedback": frame_feedback,
    "stage-2-proposal": frame_proposal,
    "stage-3-changes-and-replies": frame_result,
    "stage-4-published": frame_published,
    "replies-a-discuss-filter": frame_replies_discuss,
    "replies-b-feedback-sheet": frame_replies_sheet,
}

if __name__ == "__main__":
    OUT.mkdir(exist_ok=True)
    for stem, fn in FRAMES.items():
        for theme in ("light", "dark"):
            (OUT / f"{stem}-{theme}.html").write_text(fn(theme), encoding="utf-8")
    print("\n".join(sorted(p.name for p in OUT.iterdir())))
