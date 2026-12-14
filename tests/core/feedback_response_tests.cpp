/// \file
/// \brief RFC-BPR-0124 as amended by A8 ([[BPR-2112]]) without Qt, Git or
/// GitHub: the plan (the commit of exactly the run's files with the others
/// named as left out, the push, every reply with the commit named on a fixed
/// item's, held back replies shown and not sent, no resolution unless ticked,
/// Re-request review ticked for reviewers who requested changes), its identity
/// changing with any edit, the steps of one press in order, a failed commit,
/// push or observation posting nothing, a failed reply leaving earlier ones
/// posted and later ones unsent, a lost answer read before anything is sent
/// again, resuming only the remainder, a reply changed since the press
/// needing a new press, Done items, and the record on the draft.

#include "bpr/core/feedback_response.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

namespace {
	using namespace bpr;
	using core::response_outcome;
	using core::response_step_kind;
	using core::response_step_state;

	void expect(const bool aCondition, const std::string_view aMessage)
	{
		if (!aCondition) {
			std::cerr << "FAILED: " << aMessage << '\n';
			std::exit(EXIT_FAILURE);
		}
	}

	constexpr const char* head = "hhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhhh";
	constexpr const char* made = "1234567890abcdef1234567890abcdef12345678";

	auto source() -> core::feedback_source
	{
		auto read    = core::feedback_source{ .Repository = "octo/app", .Number = 7U, .Viewer = "me", .Head = head, .ThreadsRead = true };
		read.Threads = {
			{ .Id = "T1", .Path = "src/a.cpp", .Line = 3U, .OriginalLine = 3U, .Posts = { { .Id = "c1", .Author = "rev", .Body = "Rename this." } } },
			{ .Id = "T2", .Path = "src/a.cpp", .Line = 9U, .OriginalLine = 9U, .Posts = { { .Id = "c2", .Author = "rev", .Body = "Why a loop here?" } } },
			{ .Id = "T3", .Path = "src/b.cpp", .Line = 1U, .OriginalLine = 1U, .Posts = { { .Id = "c3", .Author = "other", .Body = "Should this be public?" } } },
		};
		// rev asked for changes; other asked, then approved; late only commented.
		read.Reviews = {
			{ .Id = "R1", .Author = "rev", .Body = "Please split this.", .Kind = core::feedback_review_kind::changes_requested },
			{ .Id = "R2", .Author = "other", .Body = "Not like this.", .Kind = core::feedback_review_kind::changes_requested },
			{ .Id = "R3", .Author = "other", .Body = "", .Kind = core::feedback_review_kind::other },
			{ .Id = "R4", .Author = "rev", .Body = "One more thing.", .Kind = core::feedback_review_kind::commented },
			{ .Id = "R5", .Author = "late", .Body = "Looks odd.", .Kind = core::feedback_review_kind::commented },
		};
		return read;
	}

	auto draft() -> core::local_draft
	{
		auto created = core::create_local_draft({ }, { std::string(32U, '1') }, { .Location = "/work/feature", .Repository = { .Volume = 1, .ObjectLow = 10 }, .Worktree = { .Volume = 1, .ObjectLow = 11 } },
												"feature/search", { .Target = { .Remote = "origin", .Repository = { .Host = "github.com", .Owner = "octo", .Name = "app" }, .Branch = "main" } }, { },
												{ .Head = *core::parse_git_commit_oid(std::string(40U, 'a')), .TargetTip = *core::parse_git_commit_oid(std::string(40U, 'b')), .Base = *core::parse_git_commit_oid(std::string(40U, 'c')), .Changes = { { .Path = "a.txt", .Change = core::draft_change::added, .Right = core::draft_side{ .Mode = 0100644, .Object = *core::parse_git_entry_oid(std::string(40U, '1')) } } } },
												100);
		expect(created.has_value(), "a draft is created");
		auto d = *created;
		for (const auto& [item, disposition, seen] : { std::tuple{ "thread:T1", core::feedback_disposition::fix, "c1" }, std::tuple{ "thread:T2", core::feedback_disposition::fix, "c2" },
													   std::tuple{ "thread:T3", core::feedback_disposition::reply_only, "c3" } }) {
			auto next = core::set_feedback_disposition(d, d.Version, item, disposition, seen, 200);
			expect(next.has_value(), "a disposition is set");
			d = std::move(*next);
		}
		// The run changed files for T1 and could not fix T2.
		d.FeedbackFix = core::feedback_fix_record{ .Run   = 1U,
												   .Items = { { .Item = "thread:T1", .Outcome = core::feedback_fix_outcome::changed, .Run = 1U, .Files = { "src/a.cpp" }, .Summary = "Renamed." },
															  { .Item = "thread:T2", .Outcome = core::feedback_fix_outcome::could_not, .Run = 1U, .Summary = "Needs a design." } } };
		return d;
	}

	struct facts_holder
	{
		core::feedback_source                   Source = source();
		core::local_draft                       Draft  = draft();
		core::feedback_list                     List   = core::select_feedback_items(Source, Draft.Feedback);
		std::vector<core::response_reply_input> Replies{
			{ .Thread = "T1", .Draft = 11U, .Revision = 3U, .Body = "Renamed it.\n" },
			{ .Thread = "T2", .Draft = 12U, .Revision = 1U, .Body = "I could not; it needs a design." },
			{ .Thread = "T3", .Draft = 13U, .Revision = 2U, .Body = "Kept private.", .HeldBack = true },
		};
		std::vector<std::string> RunFiles{ "src/a.cpp", "src/gone.cpp" };
		std::vector<std::string> Uncommitted{ "notes.txt", "src/a.cpp", "src/a.cpp" };
		std::vector<std::string> Resolve;

		[[nodiscard]] auto facts(const std::vector<std::string>* aRerequest = nullptr) const -> core::response_facts
		{
			return { .Source      = &Source,
					 .List        = &List,
					 .Draft       = &Draft,
					 .Replies     = Replies,
					 .Subject     = "Rename the counter",
					 .Description = "As asked in review.",
					 .RunFiles    = RunFiles,
					 .Uncommitted = Uncommitted,
					 .Branch      = "feature/search",
					 .Unpushed    = 0U,
					 .Resolve     = Resolve,
					 .Rerequest   = aRerequest };
		}
	};

	void plan_is_exact()
	{
		const auto held = facts_holder{ };
		const auto plan = core::plan_feedback_response(held.facts());
		// AC03: exactly the run's files still uncommitted; the others named.
		expect(plan.Commit.has_value(), "a commit is planned");
		expect(plan.Commit->Files == std::vector<std::string>{ "src/a.cpp" }, "the commit takes exactly the run's uncommitted file");
		expect(plan.Commit->LeftOut == std::vector<std::string>{ "notes.txt" }, "every other change is named as left out");
		expect(plan.Commit->Subject == "Rename the counter" && plan.Commit->Description == "As asked in review.", "the message shown is the message made");
		expect(core::response_pushes(plan) && core::response_sends(plan), "a commit to make is pushed");
		// Every reply, a fixed item's ending with the commit.
		expect(plan.Replies.size() == 3U, "every unsent reply is shown");
		expect(plan.Replies[0].Item == "thread:T1" && plan.Replies[0].Fixed && plan.Replies[0].Seen == "c1", "T1's reply is to a fixed item");
		expect(!plan.Replies[1].Fixed, "a reply to an item the run could not fix names no commit");
		expect(plan.Replies[2].HeldBack, "a held back reply is shown as held back");
		// AC05: no resolution unless ticked; Re-request ticked for changes requested.
		expect(plan.Resolve.size() == 3U && std::ranges::none_of(plan.Resolve, &core::response_choice::Ticked), "no conversation is ticked to resolve");
		expect(core::default_rerequest(held.Source) == std::vector<std::string>{ "rev" }, "only a reviewer whose latest review requested changes is asked by default");
		expect(plan.Rerequest.size() == 3U, "every reviewer has a box");
		expect(plan.Rerequest[0].Name == "rev" && plan.Rerequest[0].Ticked, "rev, who requested changes, is ticked");
		expect(!plan.Rerequest[1].Ticked && !plan.Rerequest[2].Ticked, "a reviewer who approved since, or only commented, is not ticked");

		// Nothing the runs changed left uncommitted and nothing unpushed: Post replies.
		auto none        = facts_holder{ };
		none.Uncommitted = { "notes.txt" };
		const auto post  = core::plan_feedback_response(none.facts());
		expect(!post.Commit && !core::response_pushes(post) && core::response_sends(post), "with nothing to push the press only posts");
		auto ahead         = none.facts();
		ahead.Unpushed     = 2U;
		const auto pushing = core::plan_feedback_response(ahead);
		expect(!pushing.Commit && core::response_pushes(pushing), "commits GitHub lacks are pushed without a commit");
	}

	void identity_binds_the_press()
	{
		auto       held     = facts_holder{ };
		const auto plan     = core::plan_feedback_response(held.facts());
		const auto identity = core::feedback_response_identity(plan);
		expect(identity.size() == 64U, "the identity is a digest");
		expect(identity == core::feedback_response_identity(core::plan_feedback_response(held.facts())), "equal facts give an equal identity");

		const auto differs     = [&identity](const core::response_plan& aPlan, const std::string_view aWhat) { expect(core::feedback_response_identity(aPlan) != identity, aWhat); };
		auto       changedHead = plan;
		changedHead.Head       = made;
		differs(changedHead, "the approved local tip changes the plan");
		auto changedThread                 = plan;
		changedThread.Replies.front().Seen = "a-new-comment";
		differs(changedThread, "a later reviewer comment changes the plan");
		auto edited                = held;
		edited.Replies[0].Body     = "Renamed it to count.";
		edited.Replies[0].Revision = 4U;
		differs(core::plan_feedback_response(edited.facts()), "an edited reply needs a new press");
		auto heldBack                = held;
		heldBack.Replies[1].HeldBack = true;
		differs(core::plan_feedback_response(heldBack.facts()), "a reply held back needs a new press");
		auto resolved    = held;
		resolved.Resolve = { "T3" };
		const auto tick  = core::plan_feedback_response(resolved.facts());
		expect(tick.Resolve[2].Ticked, "a ticked conversation is ticked");
		differs(tick, "a tick needs a new press");
		const auto nobody = std::vector<std::string>{ };
		differs(core::plan_feedback_response(held.facts(&nobody)), "an untick needs a new press");
		auto files     = held;
		files.RunFiles = { "src/a.cpp", "notes.txt" };
		differs(core::plan_feedback_response(files.facts()), "another file in the commit needs a new press");
	}

	auto pressed() -> core::feedback_response_record
	{
		auto held    = facts_holder{ };
		held.Resolve = { "T1" };
		return core::begin_feedback_response(core::plan_feedback_response(held.facts()), 500);
	}

	auto kinds(const core::feedback_response_record& aRecord) -> std::vector<response_step_kind>
	{
		auto out = std::vector<response_step_kind>{ };
		for (const auto& step : aRecord.Steps) {
			out.push_back(step.Kind);
		}
		return out;
	}

	auto run(core::feedback_response_record aRecord, const std::size_t aCount) -> core::feedback_response_record
	{
		for (std::size_t done = 0U; done < aCount; ++done) {
			const auto next = core::next_response_step(aRecord);
			expect(next.has_value(), "a step is next");
			aRecord = core::start_response_step(std::move(aRecord), *next);
			expect(core::next_response_step(aRecord) == std::nullopt, "nothing else starts while a step runs");
			const auto commit = aRecord.Steps[*next].Kind == response_step_kind::commit;
			aRecord           = core::settle_response_step(std::move(aRecord), *next, response_outcome::done, { }, commit ? made : "");
		}
		return aRecord;
	}

	void steps_in_order()
	{
		auto record = pressed();
		// AC02, AC03, AC05: commit, push, observe, the replies not held back,
		// the ticked resolution, the ticked request.
		expect(kinds(record)
				   == std::vector{ response_step_kind::commit, response_step_kind::push, response_step_kind::observe, response_step_kind::reply, response_step_kind::reply,
								   response_step_kind::resolve, response_step_kind::request_review },
			   "the press runs commit, push, observe, replies, resolutions, then requests");
		expect(record.Steps[3].Subject == "thread:T1" && record.Steps[4].Subject == "thread:T2", "the replies go in the view's order");
		expect(std::ranges::none_of(record.Steps, [](const core::response_step& aStep) { return aStep.Subject == "thread:T3"; }), "a held back reply is not posted");
		expect(record.Steps[5].Subject == "T1" && record.Steps[6].Subject == "rev", "only what was ticked is resolved or requested");
		expect(core::response_standing_of(record) == core::response_standing::running, "a pressed response runs");
		expect(core::next_response_step(record) == std::optional<std::size_t>{ 0U }, "the commit is first");

		record = run(std::move(record), 7U);
		expect(core::response_standing_of(record) == core::response_standing::published, "every step done is published");
		expect(record.Made == made, "the commit made is kept");
		// The fixed item's reply ends with the commit this press made.
		const auto& t1 = record.Steps[3];
		expect(core::response_reply_text(t1.Text, t1.Fixed, record.Made) == std::string{ "Renamed it.\n\nFixed in " } + made + ".", "the core adds the commit to a fixed item's reply");
		expect(core::response_reply_text(record.Steps[4].Text, record.Steps[4].Fixed, record.Made) == "I could not; it needs a design.", "another reply is posted as written");
	}

	void replies_follow_only_the_approved_revision()
	{
		auto record = core::start_response_step(run(pressed(), 2U), 2U);
		expect(!core::response_holds_reread(record), "observing the push requires a fresh read");
		for (auto step = std::size_t{ 3U }; step < 7U; ++step) {
			const auto posting = core::start_response_step(run(pressed(), step), step);
			expect(core::response_holds_reread(posting), "a background reread cannot retire a publication in progress");
			expect(!core::response_holds_reread(core::settle_response_step(posting, step, response_outcome::failed, "refused")), "a stopped response releases the read");
		}
		expect(!core::response_holds_reread(run(pressed(), 7U)), "a completed response releases the read");
		const auto initial = record;
		const auto moves   = std::array{ core::thread_reply_carry{ 11U, 3U, 21U }, core::thread_reply_carry{ 12U, 2U, 22U } };
		core::follow_response_replies(record, head, moves);
		expect(record == initial, "a different head carries no authority");
		core::follow_response_replies(record, made, moves);
		auto expected              = initial;
		expected.Steps[3].Draft    = 21U;
		expected.Steps[3].Revision = 1U;
		expect(record == expected, "the approved revision alone follows the carry, never a later edit");
		const auto recovered = core::decode_feedback_response(core::encode_feedback_response(record));
		expect(recovered && recovered->Steps[2].State == response_step_state::failed && recovered->Steps[2].Unknown
				   && recovered->Steps[3] == expected.Steps[3] && recovered->Steps[4] == expected.Steps[4],
			   "after interruption the read needs confirmation and the journal keeps the approved reply identities");
		auto       finished  = run(pressed(), 7U);
		const auto published = finished;
		core::follow_response_replies(finished, made, moves);
		expect(finished == published, "a later restore never rewrites completed replies");
	}

	void failures_stop_in_order()
	{
		// A refused commit or hook posts nothing.
		for (const auto at : { std::size_t{ 0U }, std::size_t{ 1U }, std::size_t{ 2U } }) {
			auto record = run(pressed(), at);
			record      = core::start_response_step(std::move(record), at);
			record      = core::settle_response_step(std::move(record), at, response_outcome::failed, "hook refused: no TODO");
			expect(core::response_standing_of(record) == core::response_standing::stopped, "a failure stops the response");
			expect(record.Steps[at].State == response_step_state::failed && record.Steps[at].Why == "hook refused: no TODO", "the failed step says why");
			for (auto later = at + 1U; later < record.Steps.size(); ++later) {
				expect(record.Steps[later].State == response_step_state::not_run, "every later step, every reply included, is not run");
			}
			expect(core::next_response_step(record) == std::nullopt, "nothing runs after a failure");
		}

		// A reply that fails leaves earlier replies posted and later ones unsent.
		auto record = run(pressed(), 4U);
		record      = core::start_response_step(std::move(record), 4U);
		record      = core::settle_response_step(std::move(record), 4U, response_outcome::failed, "GitHub refused");
		expect(record.Steps[3].State == response_step_state::done && record.Steps[4].State == response_step_state::failed, "the earlier reply stays posted");
		expect(record.Steps[5].State == response_step_state::not_run && record.Steps[6].State == response_step_state::not_run, "later steps are not run");
		expect(!core::response_needs_read(record), "a known failure needs no read");

		// Resuming sends only the remainder.
		auto observed = core::response_observed{ .PullRequestHead = made, .Drafts = { { .Thread = "T2", .Draft = 12U, .Revision = 9U, .Body = "I could not; it needs a design." } } };
		auto resumed  = core::resume_feedback_response(record, observed);
		expect(resumed.has_value(), "a stopped response resumes");
		expect(resumed->Steps[3].State == response_step_state::done && resumed->Steps[0].State == response_step_state::done, "what was done stays done");
		expect(core::next_response_step(*resumed) == std::optional<std::size_t>{ 4U }, "resuming starts at the failed reply");
		expect(core::response_standing_of(run(std::move(*resumed), 3U)) == core::response_standing::published, "the remainder completes the response");
	}

	void lost_answer_reads_first()
	{
		auto record = run(pressed(), 3U);
		record      = core::start_response_step(std::move(record), 3U);
		record      = core::settle_response_step(std::move(record), 3U, response_outcome::unknown, "the answer was lost");
		expect(record.Steps[3].Unknown && core::response_needs_read(record), "a lost answer must be read");
		expect(core::resume_feedback_response(record, std::nullopt).error() == core::response_resume_refusal::read_first, "nothing is sent again before GitHub is read");

		const auto& step  = record.Steps[3];
		auto        read  = source();
		auto&       posts = read.Threads.front().Posts;
		const auto  sent  = core::response_reply_text(step.Text, step.Fixed, record.Made);
		posts.insert(posts.begin(), core::feedback_post_input{ .Id = "old", .Author = "me", .Body = sent });
		expect(core::response_thread_current(step, read.Threads) && !core::observed_response_reply(step, read.Threads, "me", made), "earlier identical words do not acknowledge a later attempt");
		posts.push_back({ .Id = "next", .Author = "me", .Body = step.Text });
		expect(!core::response_thread_current(step, read.Threads) && !core::observed_response_reply(step, read.Threads, "me", made), "a fixed reply must include its authorized commit");
		posts.back().Body = sent;
		expect(core::observed_response_reply(step, read.Threads, "me", made) && !core::observed_response_reply(step, read.Threads, "other", made), "only a new matching comment by the viewer counts");
		auto waiting  = step;
		waiting.State = response_step_state::not_run;
		expect(!core::observed_response_reply(waiting, read.Threads, "me", made), "an unattempted reply is never settled by a read");
		posts.back().Deleted = true;
		expect(!core::observed_response_reply(step, read.Threads, "me", made), "deleted comments cannot settle an attempt");
		// GitHub has it: it is done and not sent twice.
		const auto drafts = std::vector<core::response_reply_input>{ { .Thread = "T1", .Draft = 11U, .Revision = 9U, .Body = "Renamed it.\n" }, { .Thread = "T2", .Draft = 12U, .Revision = 9U, .Body = "I could not; it needs a design." } };
		auto       had    = core::resume_feedback_response(record, core::response_observed{ .PullRequestHead = made, .Replied = { "thread:T1" }, .Drafts = drafts });
		expect(had.has_value() && had->Steps[3].State == response_step_state::done, "a reply GitHub has is done");
		expect(core::next_response_step(*had) == std::optional<std::size_t>{ 4U }, "and the next reply is the next to send");
		auto moved = core::resume_feedback_response(record, core::response_observed{ .PullRequestHead = head, .Replied = { "thread:T1", "thread:T2" }, .Drafts = drafts });
		expect(moved && core::next_response_step(*moved) == 2U && moved->Steps[4].State == response_step_state::waiting, "a different PR tip requires observation and a historical match cannot skip an unattempted reply");
		// GitHub does not have it: it is sent once more.
		auto lacked = core::resume_feedback_response(record, core::response_observed{ .PullRequestHead = made, .Drafts = drafts });
		expect(lacked.has_value() && core::next_response_step(*lacked) == std::optional<std::size_t>{ 3U }, "a reply GitHub lacks is sent");

		auto updated         = drafts;
		updated.front().Body = sent;
		const auto retry     = core::resume_feedback_response(record, core::response_observed{ .PullRequestHead = made, .Drafts = updated });
		expect(retry && retry->Steps[3].Revision == 9U && core::response_reply_text(retry->Steps[3].Text, retry->Steps[3].Fixed, made) == sent, "retry binds the current revision without duplicating the suffix");
		updated.front().HeldBack = true;
		expect(!core::resume_feedback_response(record, core::response_observed{ .PullRequestHead = made, .Drafts = updated }), "a reply held back since approval stays unsent");
		auto unsent             = record;
		unsent.Steps[3].Unknown = false;
		updated                 = drafts;
		updated.front().Body    = "edited now";
		expect(!core::resume_feedback_response(unsent, core::response_observed{ .PullRequestHead = made, .Replied = { "thread:T1" }, .Drafts = updated }), "an older matching comment cannot settle an edited unsent draft");
		// A reply edited since the press needs a new press.
		const auto edited = core::resume_feedback_response(record, core::response_observed{ .PullRequestHead = made, .Drafts = { { .Thread = "T1", .Draft = 11U, .Revision = 9U, .Body = "Renamed it to count." }, { .Thread = "T2", .Draft = 12U, .Revision = 9U, .Body = "I could not; it needs a design." } } });
		expect(!edited && edited.error() == core::response_resume_refusal::changed, "an edit after the press needs a new press");
		expect(core::resume_feedback_response(pressed(), std::nullopt).error() == core::response_resume_refusal::nothing, "a running response is not resumed");
	}

	void done_items_and_the_record()
	{
		auto held   = facts_holder{ };
		auto record = run(pressed(), 7U);
		auto next   = core::record_feedback_response(held.Draft, held.Draft.Version, record, 600);
		expect(next.has_value(), "the response is kept on the draft");
		expect(!core::record_feedback_response(held.Draft, held.Draft.Version + 1U, record, 600), "a stale version is refused");
		const auto& kept = *next;

		// AC06: a posted reply's item is Done; the reviewer's new comment brings it back.
		const auto list = core::apply_feedback_response(held.List, kept);
		expect(std::ranges::find(list.Done, "thread:T1", &core::feedback_item::Id) != list.Done.end(), "T1, whose reply was posted, is Done");
		expect(std::ranges::find(list.Items, "thread:T1", &core::feedback_item::Id) == list.Items.end(), "and not an item");
		expect(std::ranges::find(list.Items, "thread:T3", &core::feedback_item::Id) != list.Items.end(), "T3, held back, is still an item");
		// Read again after posting, the conversation ends with my reply: it waits
		// on the reviewer, and is still Done.
		auto posted = held.Source;
		posted.Threads[0].Posts.push_back({ .Id = "c9", .Author = "me", .Body = "Renamed it." });
		const auto reread = core::apply_feedback_response(core::select_feedback_items(posted, kept.Feedback), kept);
		expect(std::ranges::find(reread.Done, "thread:T1", &core::feedback_item::Id) != reread.Done.end()
				   && std::ranges::find(reread.Awaiting, "thread:T1", &core::feedback_item::Id) == reread.Awaiting.end(),
			   "read again, T1 ends with my reply and is Done");
		auto again = held.Source;
		again.Threads[0].Posts.push_back({ .Id = "c9", .Author = "me", .Body = "Renamed it." });
		again.Threads[0].Posts.push_back({ .Id = "c10", .Author = "rev", .Body = "Not quite." });
		const auto back = core::apply_feedback_response(core::select_feedback_items(again, kept.Feedback), kept);
		expect(std::ranges::find(back.Items, "thread:T1", &core::feedback_item::Id) != back.Items.end(), "the reviewer commenting again makes it an item");

		// The record survives the draft's codec; a step cut off reads as unknown.
		const auto decoded = core::decode_local_draft(core::encode_local_draft(kept));
		expect(decoded.has_value() && decoded->FeedbackResponse == kept.FeedbackResponse, "the response round-trips with the draft");
		for (auto count = std::size_t{ 0U }; count < 7U; ++count) {
			const auto partial  = run(pressed(), count);
			const auto reopened = core::decode_feedback_response(core::encode_feedback_response(partial));
			expect(reopened && core::response_standing_of(*reopened) == core::response_standing::stopped && !core::next_response_step(*reopened)
					   && reopened->Steps[count].State == response_step_state::failed && !reopened->Steps[count].Unknown,
				   "a saved prefix requires explicit resume, with the next step known unsent");
			const auto resumed = core::resume_feedback_response(*reopened, core::response_observed{ .PullRequestHead = count >= 3U ? made : head, .Drafts = { { .Thread = "T1", .Draft = 11U, .Revision = 9U, .Body = "Renamed it.\n" }, { .Thread = "T2", .Draft = 12U, .Revision = 9U, .Body = "I could not; it needs a design." } } });
			expect(resumed && core::next_response_step(*resumed) == count, "resume preserves the completed prefix");
		}
		auto cut      = core::start_response_step(pressed(), 0U);
		auto cutDraft = core::record_feedback_response(held.Draft, held.Draft.Version, cut, 600);
		expect(cutDraft.has_value(), "a running response is kept");
		const auto restarted = core::decode_local_draft(core::encode_local_draft(*cutDraft));
		expect(restarted.has_value() && restarted->FeedbackResponse->Steps[0].State == response_step_state::failed && restarted->FeedbackResponse->Steps[0].Unknown,
			   "a step running when the draft was written is read back as an unknown answer");
		expect(core::decode_feedback_response("{\"plan\":\"x\",\"steps\":[{\"kind\":\"merge\",\"state\":\"done\"}]}") == std::nullopt, "an unknown step is refused");
		expect(core::stable_name(response_step_kind::request_review) == "request_review" && core::stable_name(response_step_state::not_run) == "not_run", "stable names");
	}
} // namespace

auto main() -> int
{
	plan_is_exact();
	identity_binds_the_press();
	steps_in_order();
	replies_follow_only_the_approved_revision();
	failures_stop_in_order();
	lost_answer_reads_first();
	done_items_and_the_record();
	std::cout << "feedback-response-tests:pass\n";
	return EXIT_SUCCESS;
}
