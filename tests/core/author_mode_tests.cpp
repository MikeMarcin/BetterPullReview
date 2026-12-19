/// \file
/// \brief [[BPR-2196]]. Author, the author's mode, without Qt or a provider:
/// whether it is offered (owned and not owned), the mode a window opens in
/// for each case, the handoff, and the checklist's marks.

#include "bpr/core/author_mode.hpp"
#include "bpr/core/local_changes.hpp"
#include "bpr/core/local_draft.hpp"
#include "bpr/core/local_draft_publication.hpp"
#include "bpr/core/workflow_action.hpp"
#include "bpr/core/workflow_configuration.hpp"

#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>

namespace {
	using namespace bpr;
	using core::author_case;
	using core::author_mode;
	using core::checklist_mark;

	void expect(const bool aCondition, const std::string_view aMessage)
	{
		if (!aCondition) {
			std::cerr << "FAILED: " << aMessage << '\n';
			std::exit(EXIT_FAILURE);
		}
	}

	template <typename T>
	auto ok(T aResult, const std::string_view aMessage)
	{
		expect(aResult.has_value(), aMessage);
		return std::move(*aResult);
	}

	auto commit(const char aDigit) -> core::git_commit_oid { return *core::parse_git_commit_oid(std::string(40U, aDigit)); }
	auto entry_oid(const char aDigit) -> core::git_entry_oid { return *core::parse_git_entry_oid(std::string(40U, aDigit)); }

	auto candidate(const char aHead) -> core::local_draft_candidate
	{
		return { .Head      = commit(aHead),
				 .TargetTip = commit('b'),
				 .Base      = commit('c'),
				 .Changes   = { { .Path   = "src/search.cpp",
								  .Change = core::draft_change::modified,
								  .Left   = core::draft_side{ .Mode = 0100644, .Object = entry_oid('2') },
								  .Right  = core::draft_side{ .Mode = 0100644, .Object = entry_oid('3') } } } };
	}

	auto make_draft() -> core::local_draft
	{
		return ok(core::create_local_draft({ }, { std::string(32U, '1') },
										   { .Location = "/work/search", .Repository = { .Volume = 1, .ObjectLow = 10 }, .Worktree = { .Volume = 1, .ObjectLow = 11 } }, "feature/search",
										   { .Target = { .Remote = "origin", .Repository = { .Host = "github.com", .Owner = "acme", .Name = "engine" }, .Branch = "main" } }, { },
										   candidate('a'), 100),
				  "a draft is created");
	}

	auto organization() -> core::workflow_configuration
	{
		const auto command = [](std::string aId, const core::workflow_slot aSlot, std::string aTask, const bool aRequired = false) {
			return core::workflow_action{ .Id          = std::move(aId),
										  .Slot        = aSlot,
										  .Task        = std::move(aTask),
										  .Binding     = core::workflow_binding::command,
										  .ProgramName = "org-companion",
										  .Arguments   = { "--request", "{request}", "--response", "{response}" },
										  .Effects     = { core::workflow_effect::read_context },
										  .Required    = aRequired };
		};
		return { .PortableId = "synthetic-org",
				 .Name       = "Synthetic Org pull request",
				 .Origin     = "Synthetic Org",
				 .Actions    = { command("context", core::workflow_slot::gather_context, "Gather ticket context"),
								 core::workflow_action{ .Id      = "describe",
														.Slot    = core::workflow_slot::propose_description,
														.Task    = "Draft the description",
														.Binding = core::workflow_binding::agent,
														.Agent   = "writer",
														.Prompt  = "Draft a description.",
														.Effects = { core::workflow_effect::write_proposal } },
								 command("template", core::workflow_slot::check_preparation, "Check the template", true),
								 command("publish", core::workflow_slot::publish_draft, "Create the pull request"),
								 command("follow", core::workflow_slot::finish_publication, "Link the ticket") } };
	}

	auto answer(const core::local_draft& aDraft, const std::string& aAction, const core::workflow_outcome aOutcome) -> core::workflow_response
	{
		return { .Invocation = core::find_record(*aDraft.Workflow, aAction)->Invocation, .Draft = aDraft.Id.Value, .Action = aAction, .Outcome = aOutcome };
	}

	auto row(const core::author_checklist& aList, const std::string_view aId) -> const core::checklist_row&
	{
		const auto found = std::ranges::find(aList.Rows, aId, &core::checklist_row::Id);
		expect(found != aList.Rows.end(), "the row is listed");
		return *found;
	}

	void test_author_is_offered_to_the_owner_alone()
	{
		const auto pull = [](const std::string_view aViewer, const bool aOpen, const bool aDraft) {
			return core::author_case_of({ .PullRequest = true, .Author = "octo-author", .Viewer = aViewer, .Open = aOpen, .Draft = aDraft });
		};
		expect(core::author_case_of({ .LocalDraft = true }) == std::optional{ author_case::local_draft }, "a local draft is always its author's");
		expect(core::author_case_of({ .LocalDraft = true, .Linked = true }) == std::optional{ author_case::draft_pull_request }, "a linked draft is a draft pull request");
		expect(pull("octo-author", true, true) == std::optional{ author_case::draft_pull_request }, "my draft pull request");
		expect(pull("OCTO-AUTHOR", true, false) == std::optional{ author_case::open_pull_request }, "my open pull request, logins without case");
		expect(!pull("octo-reviewer", true, false).has_value(), "anyone else's pull request has no Author");
		expect(!pull("", true, false).has_value(), "an anonymous read has no Author");
		expect(!pull("octo-author", false, false).has_value(), "a closed pull request has no Author");
		expect(!core::author_case_of({ }).has_value(), "nothing shown, nothing offered");
	}

	void test_the_opening_mode_per_case()
	{
		expect(core::opening_mode(author_case::local_draft, std::nullopt, author_mode::overview) == author_mode::author, "a local draft opens in Author");
		expect(core::opening_mode(author_case::draft_pull_request, std::nullopt, author_mode::overview) == author_mode::author, "a linked local draft opens in Author");
		expect(core::opening_mode(author_case::open_pull_request, std::nullopt, author_mode::overview) == author_mode::overview, "my open pull request opens on Overview");
		expect(core::opening_mode(std::nullopt, std::nullopt, author_mode::review) == author_mode::review, "anyone else's opens as the setting says");
		expect(core::opening_mode(author_case::open_pull_request, author_mode::author, author_mode::overview) == author_mode::author, "a window reopens in the mode it was left in");
		expect(core::opening_mode(author_case::local_draft, author_mode::review, author_mode::overview) == author_mode::review, "a draft left in Review reopens there");
		expect(core::opening_mode(std::nullopt, author_mode::author, author_mode::overview) == author_mode::overview, "Author left in, and no longer offered, is not reopened");
		expect(core::opening_mode(author_case::local_draft, author_mode::discuss, author_mode::overview) == author_mode::author, "a draft has no Discuss");
	}

	/// [[BPR-2689]]. A pull request read from GitHub opens as the setting
	/// says, mine or not: never in Author unless the setting is Author.
	void test_a_pull_request_opens_as_the_setting_says()
	{
		for (const auto shown : { std::optional{ author_case::draft_pull_request }, std::optional{ author_case::open_pull_request }, std::optional<author_case>{ } }) {
			expect(core::pull_request_opening_mode(shown, author_mode::overview) == author_mode::overview, "Overview set: my draft, my open pull request and anyone else's open on Overview");
			expect(core::pull_request_opening_mode(shown, author_mode::review) == author_mode::review, "Review set: each opens in Review");
		}
		expect(core::pull_request_opening_mode(author_case::draft_pull_request, author_mode::author) == author_mode::author, "Author set: my draft pull request opens in Author");
		expect(core::pull_request_opening_mode(author_case::open_pull_request, author_mode::author) == author_mode::author, "Author set: my open pull request opens in Author");
		expect(core::pull_request_opening_mode(std::nullopt, author_mode::author) == author_mode::overview, "Author set, not offered: Overview");
	}

	/// [[BPR-2652]]. Discuss is the pull request's conversation: a pull
	/// request offers it, and a local draft once its pull request exists and
	/// the window has read that pull request's conversation.
	void test_discuss_is_offered_where_a_conversation_is_read()
	{
		using core::discuss_refusal;
		expect(core::discuss_refusal_of({ }) == discuss_refusal::none, "a pull request window offers Discuss");
		const auto plain = make_draft();
		expect(core::discuss_refusal_of({ .Draft = &plain }) == discuss_refusal::no_pull_request, "a draft whose pull request does not exist has no Discuss");
		expect(core::discuss_refusal_of({ .Draft = &plain, .ReadOwner = "acme", .ReadRepository = "engine", .ReadNumber = 41U }) == discuss_refusal::no_pull_request,
			   "nor when another pull request of its repository was read");

		auto associated        = plain;
		associated.Association = core::local_draft_association{ .Host = "github.com", .Owner = "acme", .Name = "engine", .Number = 41U, .HeadRef = "feature/search" };
		expect(core::discuss_refusal_of({ .Draft = &associated }) == discuss_refusal::conversation_unread, "Address feedback's draft before its pull request is read waits for it");
		expect(core::discuss_refusal_of({ .Draft = &associated, .ReadOwner = "acme", .ReadRepository = "engine", .ReadNumber = 41U }) == discuss_refusal::none,
			   "Address feedback's draft, its pull request read, offers Discuss");
		expect(core::discuss_refusal_of({ .Draft = &associated, .ReadOwner = "ACME", .ReadRepository = "Engine", .ReadNumber = 41U }) == discuss_refusal::none,
			   "owner and repository compare without regard to ASCII case");
		expect(core::discuss_refusal_of({ .Draft = &associated, .ReadOwner = "acme", .ReadRepository = "engine", .ReadNumber = 42U }) == discuss_refusal::conversation_unread,
			   "another pull request's conversation is not the draft's");
		expect(core::discuss_refusal_of({ .Draft = &associated, .ReadOwner = "acme", .ReadRepository = "other", .ReadNumber = 41U }) == discuss_refusal::conversation_unread,
			   "nor is the same number in another repository");

		auto linked                       = plain;
		linked.Publication                = core::local_draft_publication{ };
		linked.Publication->Journal.Phase = core::local_publication_phase::linked;
		linked.Publication->Journal.Link  = core::local_publication_link{ .Number = 52U, .Draft = true };
		expect(core::discuss_refusal_of({ .Draft = &linked, .ReadOwner = "acme", .ReadRepository = "engine", .ReadNumber = 52U }) == discuss_refusal::none,
			   "a draft published here offers Discuss once its pull request is read, in the repository it targets");
		expect(core::stable_name(discuss_refusal::conversation_unread) == "conversation_unread" && core::stable_name(discuss_refusal::no_pull_request) == "no_pull_request",
			   "each refusal has a stable name");
	}

	/// [[BPR-2684]]. A pull request that is on GitHub is never a local draft,
	/// whatever worktree it has: the title row names it as its pull request,
	/// and only a draft with no pull request wears Local.
	void test_a_pull_request_on_github_is_never_a_local_draft()
	{
		using core::title_chip;
		using core::window_subject;
		expect(core::window_subject_of(nullptr) == window_subject::pull_request, "no draft: a pull request read from GitHub");
		const auto plain = make_draft();
		expect(core::window_subject_of(&plain) == window_subject::local_draft, "a draft with no pull request is a local draft");
		auto associated        = plain;
		associated.Association = core::local_draft_association{ .Host = "github.com", .Owner = "acme", .Name = "engine", .Number = 41U, .HeadRef = "feature/search" };
		expect(core::window_subject_of(&associated) == window_subject::pull_request_worktree, "a pull request opened into a worktree is its pull request's worktree, not a local draft");
		auto linked                       = plain;
		linked.Publication                = core::local_draft_publication{ };
		linked.Publication->Journal.Phase = core::local_publication_phase::linked;
		linked.Publication->Journal.Link  = core::local_publication_link{ .Number = 52U, .Draft = true };
		expect(core::window_subject_of(&linked) == window_subject::pull_request_worktree, "so is a draft published from here");

		auto identity = core::decide_title_identity({ .Draft = &plain });
		expect(identity.Subject == window_subject::local_draft && identity.Chip == title_chip::local && identity.Number == 0U && !identity.Read, "a local draft wears Local and has no number");
		identity = core::decide_title_identity({ .Draft = &plain, .ReadOwner = "acme", .ReadRepository = "engine", .ReadNumber = 41U, .ReadDraft = true });
		expect(identity.Chip == title_chip::local && !identity.Read, "a pull request read behind a local draft is not its own: it stays Local");

		identity = core::decide_title_identity({ .Draft = &associated });
		expect(identity.Subject == window_subject::pull_request_worktree && identity.Chip == title_chip::none && identity.Number == 41U && !identity.Read,
			   "a pull request's worktree is never Local, and is named by its number before its pull request is read");
		identity = core::decide_title_identity({ .Draft = &associated, .ReadOwner = "ACME", .ReadRepository = "Engine", .ReadNumber = 41U });
		expect(identity.Chip == title_chip::none && identity.Read, "read, an open pull request's worktree wears no chip");
		identity = core::decide_title_identity({ .Draft = &associated, .ReadOwner = "acme", .ReadRepository = "engine", .ReadNumber = 41U, .ReadDraft = true });
		expect(identity.Chip == title_chip::draft && identity.Read, "read, a draft pull request's worktree wears GitHub's Draft");
		identity = core::decide_title_identity({ .Draft = &associated, .ReadOwner = "acme", .ReadRepository = "engine", .ReadNumber = 42U, .ReadDraft = true });
		expect(identity.Chip == title_chip::none && !identity.Read && identity.Number == 41U, "another pull request's draft state is not this worktree's");
		identity = core::decide_title_identity({ .Draft = &linked, .ReadOwner = "acme", .ReadRepository = "engine", .ReadNumber = 52U });
		expect(identity.Subject == window_subject::pull_request_worktree && identity.Number == 52U && identity.Read && identity.Chip == title_chip::none, "a draft published from here is named by its pull request");

		identity = core::decide_title_identity({ .ReadOwner = "acme", .ReadRepository = "engine", .ReadNumber = 41U, .ReadDraft = true });
		expect(identity.Subject == window_subject::pull_request && identity.Chip == title_chip::draft && identity.Read, "a draft pull request read from GitHub wears Draft, as before");
		expect(core::decide_title_identity({ }).Chip == title_chip::none, "nothing read wears nothing");
		expect(core::stable_name(window_subject::pull_request_worktree) == "pull_request_worktree" && core::stable_name(title_chip::local) == "local", "each has a stable name");
	}

	/// [[BPR-2691]]. A pull request on GitHub is called a draft only when
	/// GitHub says so: in Workflow, by the author's case of the worktree, and
	/// in Home's In preparation rows, where only a draft with no pull request
	/// says Local.
	void test_a_published_pull_request_is_not_called_a_draft()
	{
		using core::title_chip;
		const auto plain = make_draft();
		expect(!core::draft_author_case({ }).has_value(), "no draft shown: no draft case");
		expect(core::draft_author_case({ .Draft = &plain }) == author_case::local_draft, "a draft with no pull request is the local draft case");

		auto associated        = plain;
		associated.Association = core::local_draft_association{ .Host = "github.com", .Owner = "acme", .Name = "engine", .Number = 418U, .HeadRef = "feature/search" };
		expect(core::draft_author_case({ .Draft = &associated, .ReadOwner = "acme", .ReadRepository = "engine", .ReadNumber = 418U }) == author_case::open_pull_request,
			   "the owner's case: an open pull request read from GitHub, on its worktree, is revised, not a draft");
		expect(core::draft_author_case({ .Draft = &associated, .ReadOwner = "acme", .ReadRepository = "engine", .ReadNumber = 418U, .ReadDraft = true }) == author_case::draft_pull_request,
			   "GitHub's draft flag, read, makes it the draft case");
		expect(core::draft_author_case({ .Draft = &associated }) == author_case::open_pull_request, "a pull request opened into a worktree and not read is not guessed a draft");
		expect(core::draft_author_case({ .Draft = &associated, .ReadOwner = "acme", .ReadRepository = "engine", .ReadNumber = 7U, .ReadDraft = true }) == author_case::open_pull_request,
			   "another pull request's draft flag is not this one's");

		auto linked                       = plain;
		linked.Publication                = core::local_draft_publication{ };
		linked.Publication->Journal.Phase = core::local_publication_phase::linked;
		linked.Publication->Journal.Link  = core::local_publication_link{ .Number = 52U, .Draft = true };
		expect(core::draft_author_case({ .Draft = &linked }) == author_case::draft_pull_request, "published from here as a draft and not read: the draft GitHub answered the creation with");
		expect(core::draft_author_case({ .Draft = &linked, .ReadOwner = "acme", .ReadRepository = "engine", .ReadNumber = 52U }) == author_case::open_pull_request,
			   "read since, and marked ready on GitHub: the read wins");
		linked.Publication->Journal.Link->Draft = false;
		expect(core::draft_author_case({ .Draft = &linked }) == author_case::open_pull_request, "published as an open pull request: not a draft");

		const auto checklist = core::decide_author_checklist({ .Case  = *core::draft_author_case({ .Draft = &associated, .ReadOwner = "acme", .ReadRepository = "engine", .ReadNumber = 418U }),
															   .Draft = &associated });
		expect(row(checklist, core::pull_request_checklist_row_id).Task == "The pull request is on GitHub", "Workflow's step does not call it a draft");
		expect(core::author_handoff_of(author_case::open_pull_request, core::workflow_publisher::built_in) == core::author_handoff::publish_update,
			   "and its handoff publishes an update, not Ready for review");

		const auto local = core::decide_preparation_row(plain);
		expect(local.Chip == title_chip::local && local.Words == "Local" && local.Description == "Local draft, not on GitHub", "Home: a local draft wears Local, in its chip");
		expect(local == core::preparation_row{ }, "and a row that says nothing else is a local draft's");
		const auto published = core::decide_preparation_row(linked);
		expect(published.Chip == title_chip::none && published.Words == "Pull request #52" && published.Description == "Pull request #52, on GitHub",
			   "Home: a draft published from here is named as its pull request, never Local or Draft");
		const auto opened = core::decide_preparation_row(associated);
		expect(opened.Chip == title_chip::none && opened.Words == "Pull request #418", "so is a pull request opened into its worktree");
	}

	/// [[BPR-2684]]. Per-file review progress is the pull request's: kept on
	/// its own surface and in its author's worktree once the window has read
	/// it, and not kept for a local draft that has no pull request.
	void test_review_progress_is_kept_where_a_pull_request_is()
	{
		using core::progress_refusal;
		expect(core::progress_refusal_of({ }) == progress_refusal::none, "a pull request window keeps progress");
		const auto plain = make_draft();
		expect(core::progress_refusal_of({ .Draft = &plain }) == progress_refusal::no_pull_request, "a local draft has no pull request to keep progress against");
		expect(core::progress_refusal_of({ .Draft = &plain, .ReadOwner = "acme", .ReadRepository = "engine", .ReadNumber = 41U }) == progress_refusal::no_pull_request,
			   "nor when some pull request was read behind it");
		auto associated        = plain;
		associated.Association = core::local_draft_association{ .Host = "github.com", .Owner = "acme", .Name = "engine", .Number = 41U, .HeadRef = "feature/search" };
		expect(core::progress_refusal_of({ .Draft = &associated }) == progress_refusal::pull_request_unread, "a pull request's worktree waits for its pull request to be read");
		expect(core::progress_refusal_of({ .Draft = &associated, .ReadOwner = "acme", .ReadRepository = "engine", .ReadNumber = 42U }) == progress_refusal::pull_request_unread,
			   "another pull request's progress is not this worktree's");
		expect(core::progress_refusal_of({ .Draft = &associated, .ReadOwner = "Acme", .ReadRepository = "ENGINE", .ReadNumber = 41U }) == progress_refusal::none,
			   "its pull request read, the worktree keeps the pull request's progress");

		// The bar's Seen, Read and Accept for the file in front.
		auto track = core::decide_file_progress({ });
		expect(track.Shown && track.Live && !track.Ask && track.Why.empty(), "a pull request's own surface: the track is as it always was");
		track = core::decide_file_progress({ .Refusal = progress_refusal::no_pull_request, .Worktree = true, .Listed = true, .Held = true });
		expect(!track.Shown && !track.Live && !track.Ask, "a local draft has no track, whatever receipt the window still holds");
		track = core::decide_file_progress({ .Refusal = progress_refusal::pull_request_unread, .Worktree = true, .Listed = true, .Held = true });
		expect(track.Shown && !track.Live && !track.Ask && track.Why.contains("until the pull request is read"), "an unread pull request's worktree: shown, resting, and saying why");
		track = core::decide_file_progress({ .Worktree = true, .Comparing = false, .Listed = true, .Held = true });
		expect(track.Shown && !track.Live && !track.Ask && !track.Why.empty(), "a document in front: no file to act on");
		track = core::decide_file_progress({ .Worktree = true });
		expect(track.Shown && !track.Live && !track.Ask && track.Why.contains("not in the pull request"), "a file not pushed yet: the pull request has no progress for it, and nothing is asked");
		track = core::decide_file_progress({ .Worktree = true, .Listed = true });
		expect(track.Shown && !track.Live && track.Ask && !track.Why.empty(), "the pull request's file, its receipt not held: asked for, resting meanwhile");
		track = core::decide_file_progress({ .Worktree = true, .Listed = true, .Held = true });
		expect(track.Shown && track.Live && !track.Ask && track.Why.empty(), "its receipt held: the steps act on the pull request's file");
		expect(core::stable_name(progress_refusal::pull_request_unread) == "pull_request_unread" && core::stable_name(progress_refusal::no_pull_request) == "no_pull_request",
			   "each refusal has a stable name");
	}

	/// [[BPR-2642]]. A local draft's code is read where the reader is.
	void test_a_drafts_code_is_read_where_the_reader_is()
	{
		expect(core::local_code_mode(author_mode::author, false) == author_mode::author, "a file asked for in Author is read in Author");
		expect(core::local_code_mode(author_mode::review, false) == author_mode::review, "a file asked for in Review is read in Review");
		expect(core::local_code_mode(author_mode::overview, false) == author_mode::review, "Overview shows no code: Review does");
		expect(core::local_code_mode(author_mode::discuss, false) == author_mode::review, "Discuss shows no code of a draft: Review does");
		expect(core::local_code_mode(author_mode::author, true) == author_mode::review, "a stop's place in the tour's tab is read in Review, as RFC-BPR-0133 has it");
		expect(core::local_code_mode(author_mode::review, true) == author_mode::review, "and in Review it stays there");
	}

	/// [[BPR-2642]]. Author has Files and Search beside This update.
	void test_the_left_drawers_tabs()
	{
		using core::left_drawer_tab;
		const auto reading = core::decide_left_drawer_tabs({ .Authoring = false, .Draft = true, .AuthorGit = true });
		expect(reading == core::left_drawer_tabs{ .Files = true, .Search = true, .Entry = left_drawer_tab::files }, "outside Author: Files and Search, opening on Files");
		expect(core::decide_left_drawer_tabs({ }) == reading, "and the same for a pull request read from GitHub");
		const auto author = core::decide_left_drawer_tabs({ .Authoring = true, .Draft = true, .AuthorGit = true });
		expect(author == core::left_drawer_tabs{ .Files = true, .Search = true, .ThisUpdate = true, .Entry = left_drawer_tab::this_update },
			   "Author with the author's worktree read: Files, Search and This update, opening on This update");
		expect(author.holds(left_drawer_tab::files) && author.holds(left_drawer_tab::search) && author.holds(left_drawer_tab::this_update) && !author.holds(left_drawer_tab::worktree),
			   "Author holds the reader's two tabs and its own");
		const auto unread = core::decide_left_drawer_tabs({ .Authoring = true, .Draft = true, .AuthorGit = false });
		expect(unread == core::left_drawer_tabs{ .Files = true, .Search = true, .Entry = left_drawer_tab::files }, "Author on a draft the author's Git has not read: Files and Search");
		const auto asking = core::decide_left_drawer_tabs({ .Authoring = true, .Draft = false, .AuthorGit = false });
		expect(asking == core::left_drawer_tabs{ .Worktree = true, .Entry = left_drawer_tab::worktree }, "Author on a pull request with no worktree: the request for one, alone");
		expect(core::stable_name(left_drawer_tab::this_update) == "this_update" && core::stable_name(left_drawer_tab::worktree) == "worktree", "the tabs are named");
	}

	void test_the_handoff()
	{
		expect(core::author_handoff_of(author_case::local_draft, core::workflow_publisher::built_in) == core::author_handoff::create_draft_pull_request, "Create Draft PR…");
		expect(core::author_handoff_of(author_case::local_draft, core::workflow_publisher::external) == core::author_handoff::hand_off_plan, "Hand Off Plan…");
		expect(core::author_handoff_of(author_case::draft_pull_request, core::workflow_publisher::external) == core::author_handoff::ready_for_review, "Ready for review");
		expect(core::author_handoff_of(author_case::open_pull_request, core::workflow_publisher::built_in) == core::author_handoff::publish_update, "Publish update…");
	}

	void test_the_checklist_marks()
	{
		auto plain = make_draft();
		auto list  = core::decide_author_checklist({ .Case = author_case::local_draft, .Draft = &plain });
		expect(list.Rows.size() == 2U && row(list, "branch").Mark == checklist_mark::not_yet && row(list, "create").Mark == checklist_mark::waiting
				   && row(list, "create").Wait == core::checklist_wait::push,
			   "without a workflow the list is the built-in steps; the creation waits for the push");
		list = core::decide_author_checklist({ .Case = author_case::local_draft, .Draft = &plain, .Branch = core::hosted_branch_state::matches });
		expect(row(list, "branch").Mark == checklist_mark::observed && row(list, "branch").Runner == core::checklist_runner::betterpullreview, "BetterPullReview saw the branch: filled");

		auto draft = ok(core::select_workflow(plain, plain.Version, organization(), 101), "the workflow is selected");
		list       = core::decide_author_checklist({ .Case = author_case::local_draft, .Draft = &draft });
		expect(list.RequiredUnmet == 1U && !list.Ready, "the required check is unmet before it runs");
		expect(row(list, "describe").Runner == core::checklist_runner::agent && row(list, "context").Runner == core::checklist_runner::companion, "who runs each row");
		expect(std::ranges::none_of(list.Rows, [](const core::checklist_row& aRow) { return aRow.Id == "publish"; }) && row(list, "create").Section == core::checklist_section::publish,
			   "the built-in publisher is a row; the workflow's is not while it is not chosen");
		expect(row(list, "follow").Mark == checklist_mark::waiting && row(list, "follow").Wait == core::checklist_wait::pull_request, "follow-up waits for the pull request");

		draft = ok(core::begin_action(draft, draft.Version, "context", { }, 102), "context handed off");
		list  = core::decide_author_checklist({ .Case = author_case::local_draft, .Draft = &draft });
		expect(row(list, "context").Mark == checklist_mark::in_hand, "handed off, no answer yet");
		draft = ok(core::admit_workflow_response(draft, draft.Version, answer(draft, "context", core::workflow_outcome::completed), 103), "it answers");
		list  = core::decide_author_checklist({ .Case = author_case::local_draft, .Draft = &draft });
		expect(row(list, "context").Mark == checklist_mark::reported, "a companion's answer is reported: outlined, never observed");

		draft          = ok(core::begin_action(draft, draft.Version, "template", { }, 104), "the check handed off");
		auto unmet     = answer(draft, "template", core::workflow_outcome::findings);
		unmet.Findings = { { .Check = "template", .State = core::workflow_finding_state::unmet, .Detail = "Testing is missing" } };
		draft          = ok(core::admit_workflow_response(draft, draft.Version, unmet, 105), "it reports not met");
		list           = core::decide_author_checklist({ .Case = author_case::local_draft, .Draft = &draft });
		expect(row(list, "template").Mark == checklist_mark::reported_unmet && row(list, "template").Required && list.RequiredUnmet == 1U, "reported not met");

		draft.Workflow->Publisher = core::workflow_publisher::external;
		list                      = core::decide_author_checklist({ .Case = author_case::local_draft, .Draft = &draft });
		expect(row(list, "publish").Mark == checklist_mark::waiting && row(list, "publish").Wait == core::checklist_wait::required_check, "the org's publisher waits for the required check");

		draft.Association = core::local_draft_association{ .Host = "github.com", .Owner = "acme", .Name = "engine", .Number = 7U, .HeadRef = "feature/search" };
		list              = core::decide_author_checklist({ .Case = author_case::draft_pull_request, .Draft = &draft });
		expect(row(list, "pull-request").Mark == checklist_mark::observed && row(list, "follow").Mark == checklist_mark::not_yet, "the pull request exists: follow-up is ready to run");
		expect(list.Drafted && list.PullRequest == 7U, "a draft backs the list, and its pull request's number heads it");
	}

	/// [[BPR-2460]]. A pull request read from GitHub (github.com or a GHES
	/// host: the checklist is told no host) with no worktree here: its
	/// worktree row waits, the pull request is on GitHub, and nothing offers
	/// to create it.
	void test_a_pull_request_without_a_worktree()
	{
		for (const auto shown : { author_case::draft_pull_request, author_case::open_pull_request }) {
			const auto list = core::decide_author_checklist({ .Case = shown, .PullRequest = 128U });
			expect(list.Rows.size() == 2U && !list.Drafted && list.PullRequest == 128U, "two rows, no draft behind them, the number read");
			const auto& worktree = row(list, core::worktree_checklist_row_id);
			expect(worktree.Task == "Your worktree" && worktree.Mark == checklist_mark::waiting && worktree.Wait == core::checklist_wait::worktree
					   && worktree.Section == core::checklist_section::prepare && worktree.Runner == core::checklist_runner::author,
				   "the worktree row waits for the author");
			const auto& hosted = row(list, core::pull_request_checklist_row_id);
			expect(hosted.Mark == checklist_mark::observed && hosted.Section == core::checklist_section::publish, "the pull request was read from GitHub: it is on GitHub");
			expect(hosted.Task == (shown == author_case::draft_pull_request ? "The draft pull request is on GitHub" : "The pull request is on GitHub"), "its row says which");
			expect(std::ranges::none_of(list.Rows, [](const core::checklist_row& aRow) { return aRow.Id == "create" || aRow.Id == "branch"; }),
				   "no row creates a pull request that exists");
			expect(!list.Ready, "nothing is ready to hand off without a worktree");
		}
		const auto set = core::decide_author_checklist({ .Case = author_case::draft_pull_request, .PullRequest = 128U, .WorktreeSetUp = true });
		expect(row(set, core::worktree_checklist_row_id).Mark == checklist_mark::observed && row(set, core::worktree_checklist_row_id).Wait == core::checklist_wait::none,
			   "a worktree already set up for it is seen, not waited for");
		// A local draft with no draft behind it (still opening) has no pull request to name.
		const auto opening = core::decide_author_checklist({ .Case = author_case::local_draft });
		expect(opening.Rows.size() == 1U && opening.PullRequest == 0U, "a local draft is not said to be on GitHub");
	}

	/// [[BPR-2507]]. One rule for "this draft is on GitHub": an association
	/// (a pull request opened from GitHub into this worktree) or a linked
	/// publication. Only the association alone hides the publish steps.
	void test_a_draft_on_github()
	{
		auto plain = make_draft();
		expect(!core::draft_on_github(plain) && core::draft_pull_request_number(plain) == 0U && !core::draft_associated_only(plain), "a plain local draft is not on GitHub");
		auto list = core::decide_author_checklist({ .Case = author_case::local_draft, .Draft = &plain });
		expect(list.Publishable && list.PullRequest == 0U, "an unpublished local draft keeps its publish steps");

		auto associated        = plain;
		associated.Association = core::local_draft_association{ .Host = "ghe.example.com", .Owner = "acme", .Name = "engine", .Number = 41U, .HeadRef = "feature/search" };
		expect(core::draft_on_github(associated) && core::draft_pull_request_number(associated) == 41U && core::draft_associated_only(associated), "an associated draft is on GitHub by number");
		for (const auto shown : { author_case::draft_pull_request, author_case::open_pull_request }) {
			list = core::decide_author_checklist({ .Case = shown, .Draft = &associated, .PullRequest = 41U });
			expect(list.Drafted && !list.Publishable && list.PullRequest == 41U, "an associated draft is drafted, on GitHub by number, and offered no publish steps");
			expect(row(list, core::pull_request_checklist_row_id).Mark == checklist_mark::observed, "its pull request row is seen on GitHub");
			expect(std::ranges::none_of(list.Rows, [](const core::checklist_row& aRow) { return aRow.Id == "create" || aRow.Id == "branch"; }), "nothing offers to create it");
		}

		auto linked                       = plain;
		linked.Publication                = core::local_draft_publication{ };
		linked.Publication->Journal.Phase = core::local_publication_phase::linked;
		linked.Publication->Journal.Link  = core::local_publication_link{ .Number = 52U, .Draft = true };
		expect(core::draft_on_github(linked) && core::draft_pull_request_number(linked) == 52U && !core::draft_associated_only(linked), "a linked publication is on GitHub by number");
		list = core::decide_author_checklist({ .Case = author_case::draft_pull_request, .Draft = &linked });
		expect(list.Publishable && list.PullRequest == 52U, "a draft BetterPullReview published keeps its linked view");

		linked.Association = associated.Association;
		expect(!core::draft_associated_only(linked) && core::draft_pull_request_number(linked) == 41U, "linked and associated: the linked view stays");
	}

	/// [[BPR-2508]]. The worktree's push state is one Workflow row on a pull
	/// request, offering Push only while commits wait; no row without the
	/// author's own worktree.
	void test_the_push_row()
	{
		auto draft        = make_draft();
		draft.Association = core::local_draft_association{ .Host = "github.com", .Owner = "acme", .Name = "engine", .Number = 7U, .HeadRef = "feature/search" };
		auto list         = core::decide_author_checklist({ .Case = author_case::draft_pull_request, .Draft = &draft });
		expect(std::ranges::none_of(list.Rows, [](const core::checklist_row& aRow) { return aRow.Id == core::push_checklist_row_id; }) && !list.Push && !list.PushOffered,
			   "no worktree read: no push row");
		list = core::decide_author_checklist({ .Case = author_case::draft_pull_request, .Draft = &draft, .Push = core::local_push_decision{ .State = core::local_push_state::up_to_date } });
		expect(row(list, core::push_checklist_row_id).Mark == checklist_mark::observed && !list.PushOffered && list.Push == core::local_push_state::up_to_date, "up to date: seen, nothing to push");
		list = core::decide_author_checklist(
			{ .Case = author_case::open_pull_request, .Draft = &draft, .Push = core::local_push_decision{ .State = core::local_push_state::ahead, .Offered = true } });
		expect(row(list, core::push_checklist_row_id).Mark == checklist_mark::not_yet && list.PushOffered, "commits ahead: Push is offered");
		expect(list.Rows.size() >= 2U && list.Rows[list.Rows.size() - 2U].Id == core::push_checklist_row_id && list.Rows.back().Id == core::pull_request_checklist_row_id,
			   "the push row sits before the pull request's");
		list = core::decide_author_checklist({ .Case = author_case::draft_pull_request, .Draft = &draft, .Push = core::local_push_decision{ .State = core::local_push_state::behind } });
		expect(!list.PushOffered && row(list, core::push_checklist_row_id).Mark == checklist_mark::not_yet, "behind: nothing is forced");
		list = core::decide_author_checklist({ .Case = author_case::local_draft, .Draft = &draft, .Push = core::local_push_decision{ .State = core::local_push_state::missing, .Offered = true } });
		expect(list.PushOffered && std::ranges::none_of(list.Rows, [](const core::checklist_row& aRow) { return aRow.Id == core::push_checklist_row_id; }),
			   "a local draft's branch row carries Push; it has no second push row");
	}

	/// [[BPR-2629]]. An unpublished draft's steps are said once, as rows: the
	/// push, the creation that waits for it, what stopped it, or the pull
	/// request already open, and the tour; and the headline's stage with them.
	void test_the_publish_steps()
	{
		using core::checklist_wait;
		using core::publish_stage;
		const auto plain = make_draft();
		const auto list  = [](const core::local_draft& aDraft, const core::hosted_branch_state aBranch, const core::checklist_publication& aRead, const core::push_run aRun = core::push_run::none) {
			return core::decide_author_checklist({ .Case = author_case::local_draft, .Draft = &aDraft, .Branch = aBranch, .Publication = aRead, .PushRun = aRun });
		};
		const auto has     = [](const core::author_checklist& aList, const std::string_view aId) { return std::ranges::contains(aList.Rows, aId, &core::checklist_row::Id); };
		const auto missing = core::checklist_publication{ .AccountAvailable = true, .Checked = true, .Refusal = core::local_publication_refusal::branch_missing };
		const auto planned = core::checklist_publication{ .AccountAvailable = true, .Checked = true, .Planned = true };

		// The push is the next step.
		auto shown = list(plain, core::hosted_branch_state::missing, missing);
		expect(row(shown, "branch").Task == "Push feature/search" && shown.Stage == publish_stage::not_on_github && !shown.CreateReady, "the step names the branch to push");
		expect(row(shown, "create").Mark == checklist_mark::waiting && row(shown, "create").Wait == checklist_wait::push, "the creation waits for the push");
		shown = list(plain, core::hosted_branch_state::missing, missing, core::push_run::running);
		expect(row(shown, "branch").Mark == checklist_mark::in_hand, "the push runs");
		shown = list(plain, core::hosted_branch_state::missing, missing, core::push_run::stopped);
		expect(row(shown, "branch").Mark == checklist_mark::stopped, "the push stopped, on its own row");

		// GitHub has the worktree's newer commits: the candidate is what is old.
		const auto behind = [&plain, &missing](const core::local_push_state aState, const core::hosted_branch_state aBranch) {
			const auto decided = core::decide_author_checklist({ .Case = author_case::local_draft, .Draft = &plain, .Branch = aBranch, .Publication = missing, .Push = core::local_push_decision{ .State = aState } });
			expect(decided.CandidateBehind == (row(decided, "branch").Task == "Refresh the candidate"), "the step is named for what it asks");
			return decided.CandidateBehind;
		};
		expect(behind(core::local_push_state::up_to_date, core::hosted_branch_state::differs), "up to date, and not this candidate: refresh comes next");
		expect(!behind(core::local_push_state::ahead, core::hosted_branch_state::differs) && !behind(core::local_push_state::up_to_date, core::hosted_branch_state::matches)
				   && !behind(core::local_push_state::up_to_date, core::hosted_branch_state::unobserved),
			   "commits to push, a match and an unread branch ask for no refresh");

		// Pushed and planned: nothing is left but Create.
		shown = list(plain, core::hosted_branch_state::matches, planned, core::push_run::stopped);
		expect(row(shown, "branch").Task == "Branch is on GitHub" && row(shown, "branch").Mark == checklist_mark::observed, "GitHub has the candidate, whatever an earlier push did");
		expect(row(shown, "create").Mark == checklist_mark::not_yet && shown.CreateReady && shown.Stage == publish_stage::ready, "ready to create");
		for (const auto& [refused, why] : { std::pair{ core::checklist_publication{ .Checked = true, .Planned = true }, "no account" },
											std::pair{ core::checklist_publication{ .AccountAvailable = true, .Checked = true }, "no plan" },
											std::pair{ core::checklist_publication{ .AccountAvailable = true, .Planned = true }, "not checked" },
											std::pair{ core::checklist_publication{ .AccountAvailable = true, .Checked = true, .Planned = true, .Refusal = core::local_publication_refusal::no_permission }, "refused" } }) {
			shown = list(plain, core::hosted_branch_state::matches, refused);
			expect(!shown.CreateReady && shown.Stage == publish_stage::not_on_github, std::string{ "not ready: " } + why);
		}
		auto creating     = planned;
		creating.Creating = true;
		shown             = list(plain, core::hosted_branch_state::matches, creating);
		expect(row(shown, "create").Mark == checklist_mark::in_hand && !shown.CreateReady, "it is being created: no second press");

		// What stopped it stays on its row until the push comes first again.
		auto refused                        = plain;
		refused.Publication                 = core::local_draft_publication{ };
		refused.Publication->Journal.Phase  = core::local_publication_phase::refused;
		refused.Publication->Journal.Create = core::local_step_state::failed;
		refused.Publication->Journal.Reason = "GitHub refused it (HTTP 403).";
		shown                               = list(refused, core::hosted_branch_state::matches, planned);
		expect(row(shown, "create").Mark == checklist_mark::stopped && !shown.CreateReady && shown.Stage == publish_stage::not_on_github, "refused: it stopped, and nothing is created");
		expect(row(list(refused, core::hosted_branch_state::unobserved, { }), "create").Mark == checklist_mark::stopped, "and after a restart");
		expect(row(list(refused, core::hosted_branch_state::differs, missing), "create").Mark == checklist_mark::waiting, "a newer candidate is pushed first");
		auto unsent                        = refused;
		unsent.Publication->Journal.Phase  = core::local_publication_phase::prepared;
		unsent.Publication->Journal.Create = core::local_step_state::not_sent;
		expect(row(list(unsent, core::hosted_branch_state::matches, planned), "create").Mark == checklist_mark::stopped, "not sent: it stopped too");
		auto lost                       = unsent;
		lost.Publication->Journal.Phase = core::local_publication_phase::uncertain;
		for (const auto branch : { core::hosted_branch_state::matches, core::hosted_branch_state::differs, core::hosted_branch_state::unobserved }) {
			shown = list(lost, branch, creating);
			expect(row(shown, "create").Mark == checklist_mark::stopped && shown.Stage == publish_stage::unknown && !shown.CreateReady, "a lost answer stands until GitHub is read for it");
		}

		// One is open already: it is linked instead of creating another.
		auto open        = planned;
		open.Refusal     = core::local_publication_refusal::pull_request_exists;
		open.OpenAlready = 41U;
		shown            = list(plain, core::hosted_branch_state::matches, open);
		expect(row(shown, "link").Task == "Link #41 to this draft" && !has(shown, "create") && shown.Stage == publish_stage::open_already && shown.OpenAlready == 41U, "the creation becomes the link");
		open.Creating = true;
		expect(row(list(plain, core::hosted_branch_state::matches, open), "link").Mark == checklist_mark::in_hand, "linking");

		// The tour goes with it, and waits for it.
		expect(!has(list(plain, core::hosted_branch_state::matches, planned), "publish-tour"), "no stops: no tour step");
		auto toured = plain;
		toured.Preparation.Tour.Stops.emplace_back();
		shown = list(toured, core::hosted_branch_state::matches, planned);
		expect(shown.Rows.back().Id == "publish-tour" && shown.Rows.back().Mark == checklist_mark::waiting && shown.Rows.back().Wait == checklist_wait::pull_request, "the tour waits for the pull request");

		// A workflow's own publisher keeps its row; it is ready only with its checks met.
		auto handed                = ok(core::select_workflow(plain, plain.Version, organization(), 101), "the workflow is selected");
		handed.Workflow->Publisher = core::workflow_publisher::external;
		shown                      = list(handed, core::hosted_branch_state::matches, open);
		expect(has(shown, "publish") && has(shown, "link") && !has(shown, "create"), "its row stays beside the link to one already open");
		shown = list(handed, core::hosted_branch_state::matches, planned);
		expect(!shown.CreateReady && shown.Stage == publish_stage::not_on_github && row(shown, "publish").Wait == checklist_wait::required_check, "its required check comes first");

		// On GitHub, nothing of this is left.
		auto associated        = plain;
		associated.Association = core::local_draft_association{ .Host = "github.com", .Owner = "acme", .Name = "engine", .Number = 7U, .HeadRef = "feature/search" };
		shown                  = core::decide_author_checklist({ .Case = author_case::draft_pull_request, .Draft = &associated, .Publication = open });
		expect(shown.Stage == publish_stage::none && shown.OpenAlready == 0U && !shown.CreateReady, "a pull request has no publish stage");
	}

	/// [[BPR-2602]], owner 2026-12-09. Update from target with agent is an
	/// agent row of Author's checklist, before the push row whose Push sends
	/// its merge; absent where the host does not offer it.
	void test_the_update_row()
	{
		auto draft        = make_draft();
		draft.Association = core::local_draft_association{ .Host = "github.com", .Owner = "acme", .Name = "engine", .Number = 7U, .HeadRef = "feature/search" };
		const auto ahead  = core::local_push_decision{ .State = core::local_push_state::ahead, .Offered = true };
		auto       list   = core::decide_author_checklist({ .Case = author_case::open_pull_request, .Draft = &draft, .Push = ahead });
		expect(std::ranges::none_of(list.Rows, [](const core::checklist_row& aRow) { return aRow.Id == core::update_checklist_row_id; }), "not offered: no update row");
		list               = core::decide_author_checklist({ .Case = author_case::open_pull_request, .Draft = &draft, .Push = ahead, .UpdateTarget = std::string{ "main" } });
		const auto& update = row(list, core::update_checklist_row_id);
		expect(update.Task == "Update from main" && update.Runner == core::checklist_runner::agent && update.Mark == checklist_mark::not_yet && update.Section == core::checklist_section::publish,
			   "offered: an agent row naming the target");
		const auto at   = std::ranges::find(list.Rows, std::string{ core::update_checklist_row_id }, &core::checklist_row::Id);
		const auto push = std::ranges::find(list.Rows, std::string{ core::push_checklist_row_id }, &core::checklist_row::Id);
		expect(at != list.Rows.end() && push != list.Rows.end() && at + 1 == push, "it sits just before the push row");
		list = core::decide_author_checklist({ .Case = author_case::open_pull_request, .Draft = &draft, .Push = ahead, .UpdateTarget = std::string{ "main" }, .UpdateRunning = true });
		expect(row(list, core::update_checklist_row_id).Mark == checklist_mark::in_hand, "running: in hand");
		list = core::decide_author_checklist({ .Case = author_case::local_draft, .Draft = &draft, .UpdateTarget = std::string{ "main" } });
		expect(std::ranges::none_of(list.Rows, [](const core::checklist_row& aRow) { return aRow.Id == core::update_checklist_row_id; }), "a local draft with no pull request has none");
		list = core::decide_author_checklist({ .Case = author_case::open_pull_request, .UpdateTarget = std::string{ "main" } });
		expect(std::ranges::none_of(list.Rows, [](const core::checklist_row& aRow) { return aRow.Id == core::update_checklist_row_id; }), "a pull request with no worktree here has none");
	}
} // namespace

auto main() -> int
{
	test_author_is_offered_to_the_owner_alone();
	test_the_opening_mode_per_case();
	test_a_pull_request_opens_as_the_setting_says();
	test_discuss_is_offered_where_a_conversation_is_read();
	test_a_pull_request_on_github_is_never_a_local_draft();
	test_a_published_pull_request_is_not_called_a_draft();
	test_review_progress_is_kept_where_a_pull_request_is();
	test_a_drafts_code_is_read_where_the_reader_is();
	test_the_left_drawers_tabs();
	test_the_handoff();
	test_the_checklist_marks();
	test_a_pull_request_without_a_worktree();
	test_a_draft_on_github();
	test_the_push_row();
	test_the_publish_steps();
	test_the_update_row();
	std::cout << "author-mode-tests:pass\n";
	return EXIT_SUCCESS;
}
