// [[BPR-1779]]. The owner, 2026-10-27: "to me the review is just a bundle of
// comments posted together and what really matters is the comments themselves
// on the files and lines". The decisions only: which reviews take a row, how a
// review's comments are grouped under it, the reading order, what the filters
// act on and what the counts count.
#include "bpr/core/conversation_timeline.hpp"

#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

namespace {
	using namespace bpr::core;

	int  Failures = 0;
	auto Scenario = std::string_view{ };

	void expect(const bool aCondition, const std::string_view aMessage)
	{
		if (!aCondition) {
			std::cerr << "FAILED: [" << Scenario << "] " << aMessage << '\n';
			++Failures;
		}
	}

	[[nodiscard]] auto review(std::string aId, std::string aAuthor, std::string aAt, const timeline_verdict aVerdict, const bool aBody) -> timeline_item
	{
		return { .Id = aId, .Kind = timeline_item_kind::review, .Review = aId, .Author = std::move(aAuthor), .CreatedAt = std::move(aAt), .Verdict = aVerdict, .HasBody = aBody };
	}

	[[nodiscard]] auto thread(std::string aId, std::string aReview, std::string aAt, std::string aPath, const std::uint32_t aLine) -> timeline_item
	{
		return { .Id = std::move(aId), .Kind = timeline_item_kind::thread, .Review = std::move(aReview), .CreatedAt = std::move(aAt), .Path = std::move(aPath), .Line = aLine };
	}

	[[nodiscard]] auto comment(std::string aId, std::string aAt) -> timeline_item
	{
		return { .Id = std::move(aId), .Kind = timeline_item_kind::pull_request_comment, .CreatedAt = std::move(aAt) };
	}

	[[nodiscard]] auto ids(const conversation_timeline& aTimeline) -> std::vector<std::string>
	{
		auto result = std::vector<std::string>{ };
		for (const auto& row : aTimeline.Rows) {
			const auto prefix = row.Kind == timeline_row_kind::bundle ? "bundle:" : row.Kind == timeline_row_kind::verdict ? "verdict:"
																														   : "";
			result.push_back(prefix + row.Id);
		}
		return result;
	}

	/// The owner's #186: a no-body review with two file comments, two
	/// body-less Commented reviews, two approvals.
	[[nodiscard]] auto owner_186() -> std::vector<timeline_item>
	{
		return {
			review("r-dos", "dosullivan", "2026-10-20T10:00:00Z", timeline_verdict::commented, false),
			thread("t-cpp", "r-dos", "2026-10-20T10:00:00Z", "Client/AppCore/src/Instance.cpp", 40U),
			thread("t-h", "r-dos", "2026-10-20T10:00:00Z", "Client/AppCore/include/AppCore/Instance.h", 12U),
			review("r-fzhu", "fzhu", "2026-10-21T09:00:00Z", timeline_verdict::commented, false),
			review("r-dos2", "dosullivan", "2026-10-21T11:00:00Z", timeline_verdict::commented, false),
			review("r-csw", "cswiedler", "2026-10-22T08:00:00Z", timeline_verdict::approved, false),
			review("r-sau", "saustin", "2026-10-23T08:00:00Z", timeline_verdict::approved, false),
		};
	}

	void bundles()
	{
		Scenario        = "bundles";
		const auto rows = arrange_conversation_timeline(owner_186());
		expect(ids(rows) == std::vector<std::string>{ "bundle:r-dos", "t-h", "t-cpp", "verdict:r-csw", "verdict:r-sau" },
			   "the no-body review's comments sit under its line, in file order; the Commented reviews with nothing add no row; the approvals stay");
		expect(rows.Rows[0].Verdict == timeline_verdict::none && rows.Rows[0].Author == "dosullivan" && rows.Rows[0].CreatedAt == "2026-10-20T10:00:00Z",
			   "a Commented bundle's line names who and when, not the verdict");
		expect(rows.Rows[1].Review == "r-dos" && rows.Rows[1].Item == timeline_item_kind::thread, "a thread names the review it was posted in");
		expect(rows.Rows[3].Verdict == timeline_verdict::approved && rows.Rows[3].Author == "cswiedler", "a verdict line names who gave it");
		expect(rows.Comments == 2U && rows.Threads == 2U && rows.Verdicts == 2U, "the counts count the two comments, not the six reviews");
	}

	void bodies()
	{
		Scenario   = "bodies";
		auto items = std::vector<timeline_item>{
			comment("c-late", "2026-10-25T00:00:00Z"),
			review("r-body", "jiayin", "2026-10-24T00:00:00Z", timeline_verdict::changes_requested, true),
			thread("t-b", "r-body", "2026-10-24T00:00:00Z", "b.cpp", 3U),
			thread("t-a", "r-body", "2026-10-24T00:00:00Z", "a.cpp", 9U),
			comment("c-early", "2026-10-23T00:00:00Z"),
			review("r-said", "tbutler", "2026-10-26T00:00:00Z", timeline_verdict::commented, true),
		};
		const auto rows = arrange_conversation_timeline(items);
		expect(ids(rows) == std::vector<std::string>{ "c-early", "bundle:r-body", "r-body", "t-a", "t-b", "c-late", "bundle:r-said", "r-said" },
			   "time order; a review's body is the first comment of its bundle, its threads follow in file order");
		expect(rows.Rows[1].Verdict == timeline_verdict::changes_requested, "Changes requested is named on its bundle's line");
		expect(rows.Rows[6].Verdict == timeline_verdict::none, "a Commented review with a body names no verdict");
		expect(rows.Comments == 6U && rows.Threads == 2U && rows.Verdicts == 0U, "the body counts as a comment");
	}

	void lone()
	{
		Scenario   = "lone";
		auto items = std::vector<timeline_item>{
			thread("t-orphan", "r-absent", "2026-10-02T00:00:00Z", "z.cpp", 1U),
			thread("t-none", "", "", "y.cpp", 1U),
			comment("c", "2026-10-01T00:00:00Z"),
			review("r-dismissed", "x", "2026-10-03T00:00:00Z", timeline_verdict::dismissed, false),
			review("r-changes", "y", "2026-10-04T00:00:00Z", timeline_verdict::changes_requested, false),
		};
		const auto rows = arrange_conversation_timeline(items);
		expect(ids(rows) == std::vector<std::string>{ "t-none", "c", "t-orphan", "verdict:r-changes" },
			   "a thread whose review is absent stands alone at its own time; a legacy one without a time comes first; a dismissed review with nothing shows nothing");
		expect(rows.Rows[0].Review.empty(), "a lone thread belongs to no bundle");
		expect(arrange_conversation_timeline(items) == rows, "equal items arrange equally");
		auto legacy = std::vector<timeline_item>{
			thread("t-z", "", "", "z.cpp", 9U),
			thread("t-a3", "", "", "a.cpp", 3U),
			comment("c", ""),
			thread("t-a1", "", "", "a.cpp", 1U),
		};
		expect(ids(arrange_conversation_timeline(legacy)) == std::vector<std::string>{ "c", "t-a1", "t-a3", "t-z" },
			   "without times, what is not on a file comes first, then file and line order");
	}

	void filters()
	{
		Scenario          = "filters";
		auto items        = owner_186();
		items[1].Unread   = true;
		items[2].Resolved = true;
		items.push_back(review("r-body", "jiayin", "2026-10-24T00:00:00Z", timeline_verdict::approved, true));
		const auto unread = arrange_conversation_timeline(items, { .UnreadOnly = true });
		expect(ids(unread) == std::vector<std::string>{ "bundle:r-dos", "t-cpp" },
			   "Unread keeps the unread comment under its review's line; verdict lines and read comments go");
		expect(unread.Comments == 1U && unread.Unread == 1U && unread.Verdicts == 0U, "the filtered counts count comments");
		const auto unresolved = arrange_conversation_timeline(items, { .UnresolvedOnly = true });
		expect(ids(unresolved) == std::vector<std::string>{ "bundle:r-dos", "t-cpp", "bundle:r-body", "r-body" },
			   "Hide resolved hides the resolved thread, keeps a review body (it is never resolved) and drops the verdict lines");
		items[2].Kept   = true;
		const auto kept = arrange_conversation_timeline(items, { .UnreadOnly = true });
		expect(ids(kept) == std::vector<std::string>{ "bundle:r-dos", "t-h", "t-cpp" }, "a kept thread (the open one) is never filtered out");
		const auto listed = arrange_conversation_timeline(owner_186(), { .Listed = std::set<std::string>{ "t-h" } });
		expect(ids(listed) == std::vector<std::string>{ "bundle:r-dos", "t-h" }, "a drill-down lists exactly its comments, under their review's line");
		items[1].Unread = false;
		items[2].Kept   = false;
		const auto none = arrange_conversation_timeline(items, { .UnreadOnly = true });
		expect(none.Rows.empty() && none.Comments == 0U, "with nothing unread, no review line is left standing alone");

		// Replies to you: only the comments holding a reply to me that waits.
		auto waiting           = owner_186();
		waiting[2].RepliesToMe = true;
		waiting[2].Unread      = true;
		waiting.push_back(review("r-body", "jiayin", "2026-10-24T00:00:00Z", timeline_verdict::approved, true));
		const auto replies = arrange_conversation_timeline(waiting, { .RepliesToMe = true });
		expect(ids(replies) == std::vector<std::string>{ "bundle:r-dos", "t-h" } && replies.Comments == 1U && replies.Verdicts == 0U,
			   "Replies to you lists the thread holding one under its review's line, and no verdict line");
		expect(ids(arrange_conversation_timeline(waiting, { .UnreadOnly = true, .UnresolvedOnly = true, .RepliesToMe = true })) == ids(replies),
			   "Only new and Hide resolved cannot hide a reply that waits: it is unread and its thread is not resolved");
		waiting[1].Kept = true;
		expect(ids(arrange_conversation_timeline(waiting, { .RepliesToMe = true })) == std::vector<std::string>{ "bundle:r-dos", "t-h", "t-cpp" },
			   "the open thread is kept beside them");
		expect(arrange_conversation_timeline(owner_186(), { .RepliesToMe = true }).Rows.empty(), "with no reply waiting nothing is listed");
		expect(summarize_conversation_timeline(owner_186(), { .RepliesToMe = true }).Empty == timeline_empty::no_replies_to_me
				   && summarize_conversation_timeline(waiting, { .RepliesToMe = true }).Empty == timeline_empty::none,
			   "and the summary says why: no reply to me waits");
	}

	/// [[BPR-2471]]. Threads you're in: the comments I posted in, whatever
	/// else is true of them, and why such a list is empty.
	void threads_im_in()
	{
		Scenario   = "threads I'm in";
		auto items = owner_186();
		items.push_back(comment("c-mine", "2026-10-24T00:00:00Z"));
		items.push_back(comment("c-other", "2026-10-25T00:00:00Z"));
		// t-cpp: mine, read, outdated or not, nothing new; t-h: not mine;
		// c-mine: my pull request comment.
		items[1].Mine   = true;
		items[7].Mine   = true;
		const auto mine = arrange_conversation_timeline(items, { .Mine = true });
		expect(ids(mine) == std::vector<std::string>{ "bundle:r-dos", "t-cpp", "c-mine" } && mine.Comments == 2U && mine.Verdicts == 0U,
			   "Threads you're in lists my thread and my comment, read and with nothing new, and no verdict line");
		expect(ids(arrange_conversation_timeline(items, { .UnreadOnly = true, .Mine = true })).empty(), "with Only new as well, a thread of mine with nothing new is not listed");
		items[1].Resolved = true;
		expect(ids(arrange_conversation_timeline(items, { .Mine = true })) == ids(mine), "a resolved thread of mine is listed while Hide resolved is off");
		expect(ids(arrange_conversation_timeline(items, { .UnresolvedOnly = true, .Mine = true })) == std::vector<std::string>{ "c-mine" }, "and Hide resolved takes it out");
		items[2].Kept = true;
		expect(ids(arrange_conversation_timeline(items, { .Mine = true })) == std::vector<std::string>{ "bundle:r-dos", "t-h", "t-cpp", "c-mine" }, "the open thread is kept beside them");
		items[2].Kept = false;

		const auto summary = summarize_conversation_timeline(items, { .Mine = true });
		expect(summary.Mine == 2U && summary.Shown == 2U && summary.Empty == timeline_empty::none, "the summary counts the comments I am in");
		expect(summarize_conversation_timeline(owner_186(), { .Mine = true }).Empty == timeline_empty::no_mine, "I am in none: no_mine");
		auto resolved      = items;
		resolved[7].Mine   = false;
		const auto allDone = summarize_conversation_timeline(resolved, { .UnresolvedOnly = true, .Mine = true });
		expect(allDone.Shown == 0U && allDone.Empty == timeline_empty::no_mine_unresolved, "every thread I am in is resolved: no_mine_unresolved");
		expect(summarize_conversation_timeline(items, { .UnreadOnly = true, .Mine = true }).Empty == timeline_empty::no_mine_new, "nothing new in what I am in: no_mine_new");
		expect(summarize_conversation_timeline(items, { .UnreadOnly = true, .UnresolvedOnly = true, .Mine = true }).Empty == timeline_empty::no_mine_new,
			   "my unresolved comment has nothing new: no_mine_new");
		expect(arrange_conversation_timeline(items, { .Mine = true }) == arrange_conversation_timeline(items, { .Mine = true }), "equal items and filters arrange equally");
	}

	/// [[BPR-1808]]. Overview's Comments counts the whole conversation and
	/// says why a filtered list is empty.
	void filter_summary()
	{
		Scenario   = "filter summary";
		auto items = owner_186();
		// t-cpp new and open; t-h resolved and read.
		items[1].Unread   = true;
		items[2].Resolved = true;
		items.push_back(comment("c-new", "2026-10-25T00:00:00Z"));
		items.back().Unread = true;
		const auto whole    = summarize_conversation_timeline(items);
		expect(whole.Comments == 3U && whole.Unread == 2U && whole.Resolved == 1U && whole.Shown == 3U && whole.Empty == timeline_empty::none,
			   "with no filter the summary counts every comment, its new and resolved ones, and lists them all");
		const auto fresh = summarize_conversation_timeline(items, { .UnreadOnly = true });
		expect(fresh.Comments == 3U && fresh.Unread == 2U && fresh.Shown == 2U && fresh.Empty == timeline_empty::none,
			   "Only new shows the two new comments; the totals stay the whole conversation's");
		const auto open = summarize_conversation_timeline(items, { .UnresolvedOnly = true });
		expect(open.Shown == 2U && open.Resolved == 1U && open.Empty == timeline_empty::none, "Hide resolved leaves the two comments that are not resolved");

		auto read = items;
		for (auto& item : read) {
			item.Unread = false;
		}
		expect(summarize_conversation_timeline(read, { .UnreadOnly = true }).Empty == timeline_empty::no_new, "nothing new: No new replies");
		expect(summarize_conversation_timeline(read, { .UnreadOnly = true, .UnresolvedOnly = true }).Empty == timeline_empty::no_new,
			   "nothing new at all with both on is still No new replies");
		auto resolvedNew      = read;
		resolvedNew[2].Unread = true;
		const auto both       = summarize_conversation_timeline(resolvedNew, { .UnreadOnly = true, .UnresolvedOnly = true });
		expect(both.Shown == 0U && both.Unread == 1U && both.Empty == timeline_empty::no_new_unresolved,
			   "the only new reply is on a resolved thread: no new replies on unresolved comments");
		auto allResolved        = std::vector<timeline_item>{ thread("t-1", "", "2026-10-20T00:00:00Z", "a.cpp", 1U), thread("t-2", "", "2026-10-21T00:00:00Z", "b.cpp", 2U) };
		allResolved[0].Resolved = true;
		allResolved[1].Resolved = true;
		expect(summarize_conversation_timeline(allResolved, { .UnresolvedOnly = true }).Empty == timeline_empty::no_unresolved, "every comment resolved: none unresolved");
		auto keptOpen    = allResolved;
		keptOpen[0].Kept = true;
		const auto kept  = summarize_conversation_timeline(keptOpen, { .UnresolvedOnly = true });
		expect(kept.Shown == 1U && kept.Empty == timeline_empty::none, "the open thread is kept, so the list is not empty");
		expect(summarize_conversation_timeline(items, { .Listed = std::set<std::string>{ "gone" } }).Empty == timeline_empty::no_match, "a list naming nothing held matches nothing");

		const auto nothing = summarize_conversation_timeline(std::vector<timeline_item>{ }, { .UnreadOnly = true });
		expect(nothing == timeline_filter_summary{ }, "an empty conversation is not a filter's doing");
		const auto verdictOnly = std::vector<timeline_item>{ review("r-ok", "jiayin", "2026-10-24T00:00:00Z", timeline_verdict::approved, false) };
		const auto approvals   = summarize_conversation_timeline(verdictOnly, { .UnreadOnly = true });
		expect(approvals.Comments == 0U && approvals.Empty == timeline_empty::none, "an approval alone is no comment, so no filter emptied the list");
		auto repeated             = std::vector{ thread("t-repeat", "", "2026-10-21T00:00:00Z", "a.cpp", 1U), thread("t-repeat", "", "2026-10-20T00:00:00Z", "a.cpp", 1U) };
		repeated.front().Resolved = true;
		repeated.back().Unread    = true;
		const auto overlap        = summarize_conversation_timeline(repeated);
		expect(overlap.Comments == 2U && overlap.Shown == 2U && overlap.Unread == 1U && overlap.Resolved == 2U,
			   "each repeated row contributes its own unread state and the first observation's resolution");
		expect(summarize_conversation_timeline(items, { .UnreadOnly = true }) == summarize_conversation_timeline(items, { .UnreadOnly = true }), "equal inputs give equal summaries");
	}

	/// [[BPR-2171]]. Each file once over its threads; resolved threads and
	/// bot runs fold.
	[[nodiscard]] auto rows_of(const conversation_timeline& aTimeline) -> std::vector<std::string>
	{
		auto result = std::vector<std::string>{ };
		for (const auto& row : aTimeline.Rows) {
			switch (row.Kind) {
			case timeline_row_kind::bundle:  result.push_back("bundle:" + row.Id); break;
			case timeline_row_kind::verdict: result.push_back("verdict:" + row.Id); break;
			case timeline_row_kind::file:    result.push_back("file:" + row.Path + (row.Members.empty() ? "" : "+" + std::to_string(row.Members.size())) + (row.Open ? "(open)" : "")); break;
			case timeline_row_kind::bots:    result.push_back("bots:" + std::to_string(row.Members.size()) + (row.Open ? "(open)" : "")); break;
			case timeline_row_kind::comment: result.push_back(row.Id); break;
			case timeline_row_kind::note:    result.push_back("note:" + row.Id); break;
			}
		}
		return result;
	}

	void files_and_folds()
	{
		Scenario   = "files and folds";
		auto items = std::vector<timeline_item>{
			comment("c-1", "2026-10-20T00:00:00Z"),
			review("r-j", "jiayin", "2026-10-21T00:00:00Z", timeline_verdict::changes_requested, true),
			thread("t-a1", "r-j", "2026-10-21T00:00:00Z", "a.cpp", 1U),
			thread("t-a5", "r-j", "2026-10-21T00:00:00Z", "a.cpp", 5U),
			thread("t-b2", "r-j", "2026-10-21T00:00:00Z", "b.cpp", 2U),
			thread("t-lone-c3", "", "2026-10-22T00:00:00Z", "c.cpp", 3U),
			thread("t-lone-c9", "", "2026-10-22T01:00:00Z", "c.cpp", 9U),
			comment("c-ci", "2026-10-23T00:00:00Z"),
			comment("c-cov", "2026-10-23T01:00:00Z"),
			comment("c-2", "2026-10-24T00:00:00Z"),
		};
		items[0].Author   = "fixture-author";
		items[7].Author   = "github-actions[bot]";
		items[7].Bot      = true;
		items[8].Author   = "codecov[bot]";
		items[8].Bot      = true;
		items[3].Resolved = true;
		items[4].Resolved = true;
		const auto plain  = arrange_conversation_timeline(items);
		expect(std::ranges::none_of(plain.Rows, [](const timeline_row& aRow) { return aRow.Kind == timeline_row_kind::file || aRow.Kind == timeline_row_kind::bots; }),
			   "without Files nothing new is listed");
		const auto files = arrange_conversation_timeline(items, { .Files = true });
		expect(rows_of(files) == std::vector<std::string>{ "c-1", "bundle:r-j", "r-j", "file:a.cpp", "t-a1", "t-a5", "file:b.cpp", "t-b2", "file:c.cpp", "t-lone-c3", "t-lone-c9", "c-ci", "c-cov", "c-2" },
			   "a file is named once over the threads that follow one another on it, in a bundle and as lone threads in a row");
		expect(files.Comments == plain.Comments && files.Folded == 0U, "naming files lists every comment still");
		const auto folded = arrange_conversation_timeline(items, { .Files = true, .FoldResolved = true });
		expect(rows_of(folded) == std::vector<std::string>{ "c-1", "bundle:r-j", "r-j", "file:a.cpp+1", "t-a1", "file:b.cpp+1", "file:c.cpp", "t-lone-c3", "t-lone-c9", "c-ci", "c-cov", "c-2" },
			   "a file's resolved threads fold into its row's count; a file whose every thread folded keeps its row");
		expect(folded.Folded == 2U && folded.Comments == plain.Comments - 2U, "folded comments are counted apart");
		const auto& aRow = folded.Rows[3];
		expect(aRow.Fold == "file:t-a1" && aRow.Members == std::vector<std::string>{ "t-a5" } && !aRow.Open, "the fold is keyed by its file's first thread and names what it holds");
		const auto opened = arrange_conversation_timeline(items, { .Files = true, .FoldResolved = true, .Unfolded = { "file:t-a1" } });
		expect(rows_of(opened)[3] == "file:a.cpp+1(open)" && rows_of(opened)[5] == "t-a5" && opened.Folded == 1U, "an opened fold lists its threads after its row");
		auto unread      = items;
		unread[4].Unread = true;
		expect(rows_of(arrange_conversation_timeline(unread, { .Files = true, .FoldResolved = true }))[6] == "t-b2", "a resolved thread with a post I have not read never folds");
		const auto bots = arrange_conversation_timeline(items, { .Files = true, .FoldBots = true });
		expect(rows_of(bots) == std::vector<std::string>{ "c-1", "bundle:r-j", "r-j", "file:a.cpp", "t-a1", "t-a5", "file:b.cpp", "t-b2", "file:c.cpp", "t-lone-c3", "t-lone-c9", "bots:2", "c-2" },
			   "a run of bot comments folds to one row");
		const auto botRow = std::ranges::find(bots.Rows, timeline_row_kind::bots, &timeline_row::Kind);
		expect(botRow->Authors == std::vector<std::string>{ "github-actions[bot]", "codecov[bot]" } && botRow->Fold == "bots:c-ci" && bots.Folded == 2U, "the bots row names whose comments it holds");
		const auto botsOpen = arrange_conversation_timeline(items, { .FoldBots = true, .Unfolded = { "bots:c-ci" } });
		expect(rows_of(botsOpen) == std::vector<std::string>{ "c-1", "bundle:r-j", "r-j", "t-a1", "t-a5", "t-b2", "t-lone-c3", "t-lone-c9", "bots:2(open)", "c-ci", "c-cov", "c-2" }, "an opened bots row lists its comments");
		auto kept    = items;
		kept[8].Kept = true;
		expect(rows_of(arrange_conversation_timeline(kept, { .FoldBots = true })) == std::vector<std::string>{ "c-1", "bundle:r-j", "r-j", "t-a1", "t-a5", "t-b2", "t-lone-c3", "t-lone-c9", "bots:1", "c-cov", "c-2" },
			   "a kept bot comment never folds and ends the run");
		// A bot's comment that holds a reply to me is listed by Replies to
		// you, never folded with the run: the count is what the list shows.
		auto asked           = items;
		asked[8].RepliesToMe = true;
		expect(rows_of(arrange_conversation_timeline(asked, { .RepliesToMe = true, .FoldBots = true })) == std::vector<std::string>{ "c-cov" }, "Replies to you lists a waiting reply a bots row would hold");
		expect(rows_of(arrange_conversation_timeline(asked, { .FoldBots = true })).size() == rows_of(arrange_conversation_timeline(items, { .FoldBots = true })).size(),
			   "with the filter off it folds as before");
		// [[BPR-2471]]. Threads you're in lists my resolved threads rather
		// than folding them, and my bots' threads rather than folding the run.
		auto mine    = items;
		mine[4].Mine = true;
		mine[8].Mine = true;
		mine[2].Mine = true;
		expect(rows_of(arrange_conversation_timeline(mine, { .Mine = true, .Files = true, .FoldResolved = true, .FoldBots = true }))
				   == std::vector<std::string>{ "bundle:r-j", "file:a.cpp", "t-a1", "file:b.cpp", "t-b2", "c-cov" },
			   "Threads you're in lists my threads, a resolved one and a bot's included, and folds none");
		expect(rows_of(arrange_conversation_timeline(mine, { .UnresolvedOnly = true, .Mine = true, .Files = true, .FoldResolved = true, .FoldBots = true }))
				   == std::vector<std::string>{ "bundle:r-j", "file:a.cpp", "t-a1", "c-cov" },
			   "Hide resolved, still its own control, takes my resolved thread out");
		const auto onlyNew = arrange_conversation_timeline(items, { .UnreadOnly = true, .Files = true, .FoldResolved = true, .FoldBots = true });
		expect(onlyNew.Rows.empty(), "folding acts after the filters");
		expect(arrange_conversation_timeline(items, { .Files = true, .FoldResolved = true, .FoldBots = true }) == arrange_conversation_timeline(items, { .Files = true, .FoldResolved = true, .FoldBots = true }),
			   "equal items and filters arrange equally");
	}

	/// A review's body is a comment only with a visible character; one that
	/// is not is never unread content.
	void body_is_comment()
	{
		Scenario = "body is comment";
		expect(!review_body_is_comment("") && !review_body_is_comment(" \t\r\n "), "an empty or blank body is no comment");
		expect(review_body_is_comment("LGTM") && review_body_is_comment("\n x\n"), "any visible character makes the body a comment");
		static_assert(!review_body_is_comment(""));
	}
}

auto main() -> int
{
	bundles();
	bodies();
	lone();
	filters();
	filter_summary();
	threads_im_in();
	body_is_comment();
	files_and_folds();
	if (Failures != 0) {
		std::cerr << Failures << " expectation(s) failed\n";
		return EXIT_FAILURE;
	}
	std::cout << "CONVERSATION_TIMELINE_OK\n";
	return EXIT_SUCCESS;
}
