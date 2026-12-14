# Insights

Open Insights from BetterPullReview › Insights… on macOS, or Help › Insights…
on Windows and Linux. The shortcut is Command–Option–Shift–I on macOS and
Ctrl–Alt–Shift–I elsewhere. Each profile has one window. Escape closes it.

The content is fixed at 900 × 542 logical pixels and clamped to the opening
screen’s available geometry with an 18 px margin. All seven tabs keep that size.
Only bounded ledgers inside a page scroll. The window follows the profile’s font
and appearance. Centered tabs and two icon actions share the native title-bar
row, using Qt's expanded client area and the workbench's macOS title suppression;
the title/status header beneath keeps its own height. Summary uses
compact cards with space below them, rather than stretching them to fill
the page. Storage pairs budget meters with a breakdown of measured bytes.

The first RFC-BPR-0086 milestone supplies the shell, Summary’s Local data and
Background work tiles, and Storage. The GitHub budget milestone adds the Summary
budget bar and Problems tile and the GitHub tab. Reviews supplies lifetime and
ranged activity, its local-day calendar and both Summary activity tiles. Energy
now supplies native process measurements and the idle-cost tile, with the child
measurement limit below. Work shows event-loop stalls and latency, diff work
limits and slow paths, syntax cache figures, and source-search timings.
Agents ([RFC-BPR-0121](../rfcs/RFC-BPR-0121-insights-shows-what-the-agents-did-and-what-was-kept.md))
counts what the agents did and which of their suggestions were kept.

The Core budget bar uses the lowest remaining response in the current reset
window, subtracting this profile’s persisted BPR requests to estimate other
clients. Both used counts say “about”. Restart preserves the counts; an expired
or missing reading shows an explicit state. Insights never fetches a reading.
GraphQL and Search show their own remaining budget, reset and BPR request count;
GraphQL has no other-client split because its quota charges query cost.

GitHub’s hour/day chart puts BPR requests per minute above Core remaining, with
separate scales and maxima, interval event bars, a filled budget area, gaps and
reset rules. The tall framed chart sits beside the bounded detail tables, with
its range control centered above it and color swatches below. Hover picks the
nearest sample across midpoints and shows a dated label/value card near the
pointer, flipping horizontally and vertically inside the edges. Changing
range clears hover. The chart follows the profile’s accepted/unread color roles
and exposes its name and range description. Bounded tables show requests by the
closed operation categories, gh launches and observed failures, quarantines,
abandoned children, slowest call and timestamped secondary/Retry-After events.
Problems counts failed operations for 24 hours even when diagnostic recording
is off. Collection is local to the profile and numeric account partition;
repository names, addresses, credentials and response bodies are not retained
in this history.

While visible, local snapshots refresh every five seconds when the app is
active, and every thirty seconds otherwise. A refresh already in progress is
skipped. Storage is measured off the UI thread at most once a minute, only
when Summary or Storage is selected. Hiding or closing the window stops both
refresh and status-age timers. Refresh makes no provider request, Git operation
or process launch.

Storage groups each SQLite file in `state/v1` with its WAL, SHM and journal
sidecars, lists diagnostic logs, Review Cycle publication objects and the
clones BetterPullReview keeps for agent questions ([[BPR-1879]], measured
whole as `agent-clones-v1` and removed by profile purge), and uses
the Git adapter’s existing inventory walk for each repository cache. It shows
128 MiB for Markdown images, 768 MiB for the Review Cycles store, 50 MiB for
logs and 64 GiB per repository cache. There is no aggregate Git cache quota.
The ring beside the table groups measured bytes into agent workspaces,
scratch folders, the Git cache and other local data. Hover over a segment
or its legend to see its share. Repository detail rows are already in the
Git cache total. Each component counts once. An unreadable or linked entry is unavailable, rather than zero.
Repository names learned from accepted reads stay local; an older unnamed
cache uses its abbreviated cache identity until it is opened again.

Two rows measure what agents leave outside the profile root ([[BPR-2101]]):
Agent workspaces, the checkouts RFC-BPR-0096 retains for native conversations,
and Agent scratch folders (RFC-BPR-0104). Each is walked on the same refresh,
never following a link (a link counts nothing), and the walk stops after
262,144 entries. A walk that stops early, or meets an entry it cannot read,
shows what it counted as “At least …, measure cut short”, and the total then
reads “at least”. A folder not yet made holds nothing. Settings › Agents &
context removes retained workspaces (BPR-2293) and clears scratch folders
(BPR-2007); this window still removes nothing.

In Settings › Agents & context you can choose when to remove a pull
request’s idle workspaces and scratch folders. Merged, Closed without
merging and Removed from Home by me start off. If GitHub reports only that
a pull request closed, both closure options must be on. A missing search
result or lost sign-in does nothing. The transcript remains readable after
cleanup. Choose New session to continue.

The separate defaults are 256 MiB per scratch folder, 30 days unused for
scratch folders, 7 days unused for workspaces and 20 GB across workspaces.
The cap reclaims the oldest eligible workspaces first. A busy, modified or
unverifiable tree can keep usage above that target.

Reveal data folder opens this profile’s root. Manage cached repositories…
opens the existing Storage & privacy controls. Export anonymized diagnostics…
opens the existing frozen-preview flow, whose Insights section contains only
last-measured byte totals. Export does not start a storage scan. The identifying
export adds no Insights section. This window introduces no deletion action.

`insights.sqlite3` is profile state: profile purge and Clear local data with
**Insights statistics** checked remove it and its sidecars. Clear local
diagnostics, cache deletion or pruning, and
the other Clear local data checkboxes keep it. The first launch creates
its metadata; lifetime review counts and retained measurement history stay in
the same private store.


Energy samples process CPU every30 seconds while the app is active and every60
seconds otherwise, including when no window is open. An activation change splits
the interval before changing its foreground/background attribution; shutdown saves
the final partial interval. macOS supplies package-idle plus interrupt wakeups.
Other platforms leave wakeups absent and show “Not reported on this platform”.
No measurement is taken by a chart or by a snapshot refresh.

The three leading Energy tiles show background measurements only. CPU seconds
per background hour are compared with the2-second budget, and wakeups per minute
with the6-wakeup budget. A measured zero remains zero; no samples remain an empty
state. Over-budget ranges are named in the tiles. The Summary idle tile always
uses the last hour. Every fact row pairs foreground and background, including
CPU, wakeups, each child family, sample count, wall time and peak CPU load.

The hour/day chart shares one measured duration for its foreground/background
CPU stack and gives wakeups their own lane. The dashed CPU budget line accounts for each interval’s measured background
share, so it stays comparable to the stack when both states share an interval.
The wakeup lane marks6 wakeups per minute. Unsampled spans remain gaps.
The3m calendar uses local days, dot size for total application CPU, and color for
background cost relative to its budget. History keeps2 hours raw,48 hours in
five-minute rollups and93 days in daily buckets, with measured sums and peak load
kept separately for each state.

A child retains its launch state through completion. Supported exact child
counters stay separate from application CPU. Ordinary Windows child handles
have an implementation; native Windows qualification is unmeasured. The official
Qt Unix reap discards per-child resource usage, and supervised Git cannot report
its helper's CPU as Git CPU. Those counters show “Not reported”, including totals
with any unmeasured children. Measured zero and “No children” remain distinct.
Owner amendment r2 retains official pinned Qt binaries and defers unsupported
exact child CPU without blocking Energy or pack closeout. There is no Qt fork,
launch wrapper, sampling estimate or process-wide child delta.


Work shows observations for1h or1d. Its leading figures are stalls over100ms,
files actually computed, and median source-search wall time (acquisition and
matching). The fact table pairs event-loop p95 with the100ms target and names
move-detection work, segment and approximate-alignment counts separately. Syntax
hit rate is hits divided by hits plus submitted classifications; coalesced
requests are not extra lookups. Evictions include the panes, rendered Markdown
and Review Cycle syntax caches. Cached diffs add no computation or timing.
The five slowest local file paths are ordered by each path's longest observed
computation; paths stay on this computer and never enter export.

Qt observes busy event-loop turns, excluding dispatcher sleep and nested modal
waits. It installs no polling timer. Ordinary latency bins have1ms resolution;
stalls retain measured microseconds. Batches flush on the next dispatcher
boundary after30seconds, before a snapshot, and at shutdown. Work history keeps
five-minute buckets through48hours and daily buckets through93days, preserving
weighted duration distributions for percentiles and medians. The snapshot reads
only the retained facts on the Insights worker lane. With no observations, it
names what will populate each figure rather than displaying a measured zero.


Agents shows This week, 30 days and All time, with the date counting started
(“Counted on this computer since …”). Three totals lead: agent runs, reported
spend and suggestions kept. The table has one row per agent feature, in core's
closed order: Agent tab, AI review findings, Explain this file, What changed
and Was this addressed?, Enhance, Suggest the change, Tours, Local drafts,
Local draft checks and Follow-up chats. Each
row shows runs and how they ended (answered, failed, stopped) and spend. Spend
sums the costs the agents reported; a run that reported none is “Not reported”
and adds nothing, so a row reads “$2.48 + 1 not reported”, or “Not reported”
when no run reported a cost, never $0.00. AI review (finding cards), Enhance and
Tours (tour proposals) also show offered, kept, dismissed and neither; the other
rows show a dash there. Each suggestion is offered once and decided once:
keeping then dismissing or removing it subtracts nothing, and a decision on
one offered before counting started is not counted. Kept is a finding drafted
or kept as a local comment, an enhanced text used, or a tour proposal accepted.
The note under the table says what it is: a record of what was kept, not of
what was right. Agent setup's checks are not counted.

Counts are taken when the event happens, on the Insights lane, and kept by day
in `insights.sqlite3` (schema 6) with the suggestions' private identities.
Counting starts the first time a build with the section runs; nothing is
backfilled. Purge and reset follow the review stats. The anonymized export
adds an `insights_agents` section of all-time counts and sums per feature,
with no repository, pull request, path, prompt, identity or output.

The available macOS implementation is verified under owner amendments r2 and r3.
Official pinned Qt binaries remain in use; unsupported exact child CPU stays
“Not reported”. The full signed-in, no-window macOS idle hour is deferred until
later release qualification by explicit owner allowance. No measured pass of
its 2 CPU seconds per background hour / 6 wakeups per minute budgets is claimed.
Windows and Linux native UI, containment and metrics qualification remain
unmeasured. See the [verification ledger](../verification/RFC-BPR-0086.md).
