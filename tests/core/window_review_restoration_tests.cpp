#include "bpr/core/epoch_transition.hpp"
#include "bpr/core/window_review_restoration.hpp"
#include <algorithm>
#include <cstdlib>
#include <iostream>

namespace {
	using namespace bpr::core;
	void expect(bool aCondition, const char* aMessage)
	{
		if (!aCondition) {
			std::cerr << aMessage << '\n';
			std::exit(1);
		}
	}
	auto context(std::uint64_t aId, std::uint64_t aGeneration = 2) -> bpr_window_context { return { default_bpr_profile_id, bpr_window_id{ aId }, bpr_window_generation{ aGeneration } }; }
	auto destination(github_access_mode aMode = github_access_mode::authenticated, std::string aHost = "github.com") -> window_review_destination
	{
		return { aMode, std::move(aHost), { "owner", "repo" }, pull_request_number{ 27 }, aMode == github_access_mode::authenticated ? github_account_id{ 11 } : github_account_id{ } };
	}
	template <typename T>
	auto identity(std::uint8_t aByte) -> T
	{
		std::array<std::uint8_t, 32> bytes{ };
		bytes[0] = aByte;
		return T{ bytes };
	}
	auto position() -> window_review_position
	{
		const auto scope       = identity<pull_request_authority_scope_id>(1);
		const auto incarnation = identity<epoch_catalog_incarnation_id>(2);
		return { .Comparison = {
					 .Left  = { { scope, incarnation, comparison_anchor_kind::epoch_base, epoch_ordinal{ 1 }, { } }, *parse_git_commit_oid("1111111111111111111111111111111111111111"), anchor_availability::available },
					 .Right = { { scope, incarnation, comparison_anchor_kind::epoch_head, epoch_ordinal{ 1 }, { } }, *parse_git_commit_oid("2222222222222222222222222222222222222222"), anchor_availability::available } },
				 .File      = identity<file_identity>(3),
				 .Selection = { } };
	}
	void test_reading_identity_and_replacement()
	{
		window_review_restoration policy{ default_bpr_profile_id, { context(1), context(2) }, { "github.com" } };
		const auto                saved = position();
		expect(valid(saved), "exact same-catalog position is valid");
		expect(!policy.accepted_position(context(1), destination(), saved), "position cannot invent a PR destination");
		expect(policy.accepted_read(context(1), destination()) && policy.accepted_position(context(1), destination(), saved), "accepted position attaches to exact destination");
		expect(!policy.accepted_position(context(1, 3), destination(), saved), "stale generation cannot save position");
		expect(!policy.accepted_read(context(1), destination()) && policy.records()[0].Position == saved, "same PR refresh preserves reading identity");
		auto other   = destination();
		other.Number = pull_request_number{ 28 };
		expect(!policy.accepted_position(context(1), other, saved), "different destination cannot save position");
		expect(policy.accepted_read(context(1), other) && !policy.records()[0].Position, "accepted replacement clears old reading identity");
		const auto actions = policy.load({ { bpr_window_id{ 2 }, destination(), saved } }, { { destination(), "Saved", 5, saved } });
		expect(actions.Startup.has_value(), "retained position participates in existing startup");
		static_cast<void>(policy.mark_window_ready(context(2)));
		expect(policy.complete_startup(actions.Startup->Request, window_review_authority{ github_access_mode::authenticated, "github.com" }).Opens.empty(), "[[BPR-0733]] startup alone opens nothing");
		expect(policy.recent().size() == 2 && policy.recent()[0].Destination == other
				   && policy.recent()[1].Destination == destination(),
			   "initial load keeps the two visits made before it");
		const auto opened = policy.open_recent(context(2), 1);
		expect(opened.Opens.size() == 1 && opened.Opens[0].Position == saved && opened.Opens[0].Destination == destination(), "exact recent payload carried to the asking ready window");
		auto invalid                                = saved;
		invalid.Comparison.Right.Identity.Authority = identity<pull_request_authority_scope_id>(9);
		expect(!valid(invalid), "cross-authority pair refused");
		invalid                                       = saved;
		invalid.Comparison.Right.Identity.Incarnation = identity<epoch_catalog_incarnation_id>(9);
		expect(!valid(invalid), "cross-incarnation pair refused");
		invalid           = saved;
		invalid.Selection = semantic_selection{ };
		expect(!valid(invalid), "invalid semantic digest refused");
	}
	void test_reading_course_refuses_substitution()
	{
		const auto                 saved = position();
		auto                       epoch = epoch_state{ };
		window_reading_restoration course{ saved };
		using enum window_reading_restore_action;
		expect(course.advance(epoch, { }) == wait, "reading waits for catalog");
		epoch.Authority        = pull_request_authority{ };
		epoch.Authority->Scope = saved.Comparison.Left.Identity.Authority;
		epoch.Catalog          = epoch_catalog_identity{ saved.Comparison.Left.Identity.Incarnation, epoch_catalog_revision{ 1 } };
		epoch.Status           = epoch_status::ready;
		expect(course.advance(epoch, { }) == select_comparison, "exact explicit comparison requested once");
		epoch.AcceptedComparison = saved.Comparison;
		expect(course.advance(epoch, { }) == wait, "accepted comparison waits for exact file observation");
		expect(course.advance(epoch, { .FilesReady = true, .FileAvailable = true }) == select_file, "accepted file selected once");
		expect(course.advance(epoch, { }) == wait, "file resolution alone is not computed diff evidence");
		expect(course.advance(epoch, { .DiffReady = true }) == complete, "computed exact file completes position without semantic anchor");
		window_reading_restoration wrongPair{ saved };
		static_cast<void>(wrongPair.advance(epoch, { }));
		std::swap(epoch.AcceptedComparison->Left, epoch.AcceptedComparison->Right);
		expect(wrongPair.advance(epoch, { }) == unavailable, "reversed or fallback comparison never substitutes");
		epoch.AcceptedComparison = saved.Comparison;
		window_reading_restoration missingFile{ saved };
		static_cast<void>(missingFile.advance(epoch, { }));
		expect(missingFile.advance(epoch, { .FilesReady = true }) == unavailable, "removed file never becomes neighboring file");
		window_reading_restoration wrongCatalog{ saved };
		epoch.Catalog->Incarnation = identity<epoch_catalog_incarnation_id>(8);
		expect(wrongCatalog.advance(epoch, { }) == unavailable, "recreated catalog does not reuse epoch ordinal");
	}
	/// [[BPR-1713]]. The reviewer's reading on the view being restored
	/// replaces the one it began with, at the stage reached.
	void test_reading_course_adopts_the_reviewers_selection()
	{
		using enum window_reading_restore_action;
		auto       remembered = position();
		const auto digest     = identity<file_comparison_digest>(4);
		remembered.Selection  = semantic_selection{ .Comparison = digest, .Kind = semantic_selection_kind::line, .PreferredLine = { .Comparison = digest, .Side = diff_side::right, .Line = 9U }, .Segment = std::nullopt, .Group = std::nullopt };
		expect(valid(remembered), "fixture: a remembered line is a valid position");
		auto epoch               = epoch_state{ };
		epoch.Authority          = pull_request_authority{ };
		epoch.Authority->Scope   = remembered.Comparison.Left.Identity.Authority;
		epoch.Catalog            = epoch_catalog_identity{ remembered.Comparison.Left.Identity.Incarnation, epoch_catalog_revision{ 1 } };
		epoch.Status             = epoch_status::ready;
		epoch.AcceptedComparison = remembered.Comparison;
		window_reading_restoration course{ remembered };
		expect(course.advance(epoch, { }) == select_comparison && course.advance(epoch, { .FilesReady = true, .FileAvailable = true }) == select_file,
			   "the restoration reaches its location stage");
		course.adopt_selection(std::nullopt);
		expect(!course.position().Selection && course.position().File == remembered.File && course.position().Comparison == remembered.Comparison,
			   "the reviewer's reading replaces the remembered line on the same file and pair");
		expect(course.advance(epoch, { .DiffReady = true }) == complete, "it continues from the stage reached and restores no remembered line");
		window_reading_restoration kept{ remembered };
		static_cast<void>(kept.advance(epoch, { }));
		static_cast<void>(kept.advance(epoch, { .FilesReady = true, .FileAvailable = true }));
		expect(kept.position() == remembered && kept.advance(epoch, { .DiffReady = true }) == unavailable,
			   "with nothing adopted the remembered line is still the one restored, and needs its semantic index");
	}
	void test_exact_comparison_cancellation()
	{
		auto epoch               = epoch_state{ };
		epoch.PendingComparison  = pending_comparison_resolution{ epoch_request_id{ 7 }, comparison_generation{ 3 } };
		epoch.Status             = epoch_status::resolving;
		const auto saved         = position();
		epoch.RequestedSelection = explicit_selection(saved.Comparison.Left.Identity, saved.Comparison.Right.Identity);
		static_cast<void>(transition(epoch, cancel_comparison_resolution_intent{ epoch_request_id{ 6 }, comparison_generation{ 3 } }));
		expect(epoch.PendingComparison.has_value(), "foreign cancellation cannot retire newer comparison");
		const auto retired = transition(epoch, cancel_comparison_resolution_intent{ epoch_request_id{ 7 }, comparison_generation{ 3 } });
		expect(!epoch.PendingComparison && retired.Requests.size() == 1 && std::holds_alternative<cancel_epoch_work_request>(retired.Requests[0]) && epoch.Status == epoch_status::cancelled,
			   "exact cancellation retires identity before advisory host work cancellation");
		expect(epoch.RequestedSelection == named_selection(named_comparison::whole_pr) && !epoch.AcceptedComparison, "cancelled saved pair cannot silently reapply on refresh or become accepted fallback");
		const auto duplicate = transition(epoch, cancel_comparison_resolution_intent{ epoch_request_id{ 7 }, comparison_generation{ 3 } });
		expect(duplicate.Requests.empty(), "duplicate cancellation produces no work");
	}
	void test_selection_and_exact_readiness()
	{
		window_review_restoration policy{ default_bpr_profile_id, { context(2), context(1), context(3, 1) }, { "github.com", "enterprise.example" } };
		auto                      actions = policy.load({ { bpr_window_id{ 1 }, destination(github_access_mode::public_preview) }, { bpr_window_id{ 2 }, destination() }, { bpr_window_id{ 3 }, destination() } }, { { destination(github_access_mode::public_preview), { }, 0, { } } });
		expect(actions.Startup && actions.Startup->Authority->Mode == github_access_mode::public_preview, "last retained MRU selects one shared public authority; fresh window ignored");
		expect(actions.Failures.size() == 1 && actions.Failures[0].Context == context(2), "conflicting authority remains unavailable");
		expect(policy.mark_window_ready(context(1)).Opens.empty(), "readiness alone cannot authorize read before session");
		expect(policy.complete_startup(request_id{ 99 }, window_review_authority{ github_access_mode::public_preview, "github.com" }).Opens.empty(), "foreign startup terminal ignored");
		expect(policy.open_recent(context(1), 0).Opens.empty(), "a gesture before the session settles waits behind startup");
		actions = policy.complete_startup(actions.Startup->Request, window_review_authority{ github_access_mode::public_preview, "github.com" });
		expect(actions.Opens.size() == 1 && actions.Opens[0].Context == context(1), "only the asking ready window opens, once the session exists");
		const auto request = actions.Opens[0];
		policy.cancel_restore(context(1));
		expect(!policy.current_restore(request.Context, request.Request) && policy.complete_restore(request.Context, request.Request, { }).Failures.empty(), "Home cancels exact late read terminal");
		expect(policy.records().size() == 3, "Home never deletes accepted destinations");
		expect(policy.open_recent(context(1), 0).Opens.size() == 1, "a later gesture supersedes the Home cancellation");
		expect(policy.open_recent(context(1), 1).Opens.empty() && policy.open_recent(context(9), 0).Opens.empty(), "no entry or no window: nothing opens");
	}
	void test_home_does_not_cancel_sibling_and_missing_host_no_fallback()
	{
		window_review_restoration policy{ default_bpr_profile_id, { context(1), context(2) }, { "github.com" } };
		policy.cancel_restore(context(1));
		auto actions = policy.load({ { bpr_window_id{ 1 }, destination() }, { bpr_window_id{ 2 }, destination() } }, { { destination(), { }, 0, { } } });
		expect(actions.Startup.has_value(), "one Home gesture does not suppress sibling authority selection");
		actions = policy.complete_startup(actions.Startup->Request, window_review_authority{ github_access_mode::authenticated, "github.com" });
		expect(actions.Opens.empty(), "accepted auth waits for window wiring");
		expect(policy.mark_window_ready(context(2)).Opens.empty(), "[[BPR-0733]] a ready sibling no longer restores by itself");
		expect(policy.open_recent(context(2), 0).Opens.size() == 1, "the ready sibling opens its chosen entry after the accepted session");
		window_review_restoration missing{ default_bpr_profile_id, { context(1) }, { "github.com" } };
		actions = missing.load({ { bpr_window_id{ 1 }, destination(github_access_mode::authenticated, "missing.example") } });
		expect(!actions.Startup && actions.Failures.size() == 1 && actions.Failures[0].Reason == window_review_failure::missing_server, "unconfigured saved host never fabricates normal sign-in fallback");
		window_review_restoration empty{ default_bpr_profile_id, { context(1) }, { "github.com" } };
		actions = empty.load({ });
		expect(actions.Startup && !actions.Startup->Authority, "no saved destination selects normal remembered startup explicitly");
	}
	void test_user_authority_and_persistence_scope()
	{
		window_review_restoration policy{ default_bpr_profile_id, { context(1) }, { "github.com" } };
		policy.cancel_startup();
		expect(!policy.load({ { bpr_window_id{ 1 }, destination() } }).Startup, "user authority activity suppresses delayed startup choice");
		auto chosen   = destination();
		chosen.Number = pull_request_number{ 42 };
		expect(policy.accepted_read(context(1), chosen), "trusted exact accepted read changes destination");
		expect(!policy.accepted_read(context(1, 3), destination()), "wrong generation cannot replace stored destination");
		expect(policy.close(context(1)) && policy.records().empty(), "exact close removes only its row");
		expect(!policy.attach(context(1)) && policy.attach(context(2, 1)), "retired identity cannot reattach; fresh monotonic identity accepted");
		auto invalid     = chosen;
		invalid.Hostname = "GitHub.com";
		expect(!valid(invalid), "noncanonical hostname rejected");
		expect(!valid_window_review_records({ { bpr_window_id{ 2 }, chosen }, { bpr_window_id{ 1 }, chosen } }), "unsorted storage records rejected");
	}
	void test_recently_viewed_list()
	{
		window_review_restoration policy{ default_bpr_profile_id, { context(1) }, { "github.com" } };
		const auto                saved = position();
		auto                      first = destination();
		expect(policy.load({ }, { { first, "Old", 0, saved } }).Startup.has_value(), "a stored list loads with normal startup");
		expect(policy.recent().size() == 1 && policy.recent()[0].Title == "Old", "stored entries are adopted");
		expect(!policy.accepted_read(context(1), first, -1), "a negative clock reading is refused");
		expect(policy.accepted_read(context(1), first, 10) && policy.recent().size() == 1 && policy.recent()[0].ViewedAt == 10 && policy.recent()[0].Title == "Old" && policy.recent()[0].Position == saved,
			   "viewing a listed destination bumps it and keeps its title and reading");
		expect(policy.accepted_title(first, "New title") && policy.recent()[0].Title == "New title" && !policy.accepted_title(first, "New title"), "a seen title is recorded once");
		expect(!policy.accepted_title(first, std::string(maximum_recent_review_title + 1U, 't')), "an overlong title is refused");
		// [[BPR-2605]]. The author a read names is kept with the entry, once,
		// and a revisit keeps it; nothing empty or overlong replaces it.
		expect(policy.recent()[0].Author.empty() && policy.accepted_author(first, "octocat") && policy.recent()[0].Author == "octocat"
				   && !policy.accepted_author(first, "octocat"),
			   "a named author is recorded once");
		expect(!policy.accepted_author(first, { }) && !policy.accepted_author(first, std::string(maximum_recent_review_author + 1U, 'a'))
				   && policy.recent()[0].Author == "octocat",
			   "an empty or overlong author is refused and the known one kept");
		auto unlisted   = destination();
		unlisted.Number = pull_request_number{ 4242 };
		expect(!policy.accepted_author(unlisted, "octocat"), "an author for an unlisted destination records nothing");
		expect(policy.accepted_read(context(1), unlisted, 11) && policy.recent()[0].Author.empty() && policy.accepted_read(context(1), first, 12)
				   && policy.recent()[0].Destination == first && policy.recent()[0].Author == "octocat",
			   "viewing again keeps the author, and another entry has none of its own");
		auto overlong   = window_recent_review{ first, { }, 0 };
		overlong.Author = std::string(maximum_recent_review_author + 1U, 'a');
		expect(!valid(overlong), "a stored entry with an overlong author is invalid");
		for (std::uint32_t number = 100; number < 100 + maximum_recent_reviews; ++number) {
			auto next   = destination();
			next.Number = pull_request_number{ number };
			expect(policy.accepted_read(context(1), next, 20 + number), "each new destination is accepted");
		}
		expect(policy.recent().size() == maximum_recent_reviews && policy.recent().front().Destination.Number.value() == 109 && std::ranges::none_of(policy.recent(), [&](const auto& aEntry) { return aEntry.Destination == first; }),
			   "the list is bounded, most recent first, and evicts the oldest");
		auto other   = destination();
		other.Number = pull_request_number{ 109 };
		expect(policy.accepted_position(context(1), other, saved) && policy.recent().front().Position == saved, "an accepted reading reaches the listed entry");
		expect(policy.close(context(1)) && policy.records().empty() && policy.recent().size() == maximum_recent_reviews, "closing a window keeps the list");
		auto removed   = destination();
		removed.Number = pull_request_number{ 105 };
		expect(policy.forget_recent(removed) && policy.recent().size() == maximum_recent_reviews - 1U
				   && std::ranges::none_of(policy.recent(), [&](const auto& aEntry) { return aEntry.Destination == removed; })
				   && policy.recent().front().Destination == other,
			   "a removed entry leaves the list and the rest keep their order");
		expect(!policy.forget_recent(removed), "removing an entry that is not listed changes nothing");
		expect(!valid_recent_reviews({ { first, { }, 0, { } }, { first, { }, 0, { } } }), "duplicate destinations are refused");
		expect(!valid_recent_reviews(std::vector<window_recent_review>(maximum_recent_reviews + 1U, window_recent_review{ first, { }, 0, { } })), "an overlong list is refused");
		window_review_restoration corrupt{ default_bpr_profile_id, { context(1) }, { "github.com" } };
		const auto                refused = corrupt.load({ }, { { first, { }, 0, { } }, { first, { }, 0, { } } });
		expect(!refused.Startup && refused.Failures.size() == 1 && refused.Failures[0].Reason == window_review_failure::corrupt, "a corrupt list fails the load");
	}
	void test_recent_reads_before_initial_load()
	{
		window_review_restoration policy{ default_bpr_profile_id, { context(1) }, { "github.com" } };
		const auto                opened = destination();
		auto                      older  = opened;
		older.Number                     = pull_request_number{ 42 };
		expect(policy.accepted_read(context(1), opened, 20) && policy.accepted_title(opened, "New title"),
			   "the first review may open before the store responds");
		auto stored   = window_recent_review{ opened, "Old title", 5, position() };
		stored.Author = "stored-author";
		static_cast<void>(policy.load({ }, { { older, "Older review", 10 }, stored }));
		expect(policy.recent().size() == 2 && policy.recent()[0].Destination == opened
				   && policy.recent()[0].Title == "New title" && policy.recent()[0].ViewedAt == 20
				   && policy.recent()[0].Position == position() && policy.recent()[0].Author == "stored-author" && policy.recent()[1].Destination == older,
			   "the initial load keeps the new visit and merges older stored entries, the stored author with them");
		window_review_restoration removed{ default_bpr_profile_id, { context(1) }, { "github.com" } };
		expect(removed.accepted_read(context(1), opened, 20) && removed.forget_recent(opened),
			   "the new visit can be removed before the store responds");
		static_cast<void>(removed.load({ }, { { opened, "Old title", 5 } }));
		expect(removed.recent().empty(), "the initial load does not restore a removed entry");
	}
	void test_recent_account_identity()
	{
		auto first           = destination();
		first.Account        = { };
		const auto authority = window_review_authority{ github_access_mode::authenticated, "github.com" };
		expect(!matches_review_authority(first, authority, github_account_id{ 11 }), "legacy unknown ownership cannot adopt the current account");
		first.Account  = github_account_id{ 11 };
		auto second    = first;
		second.Account = github_account_id{ 22 };
		expect(matches_review_authority(first, authority, first.Account), "exact authenticated authority admits its destination");
		expect(!matches_review_authority(first, authority, second.Account) && !matches_review_authority(first, authority, { }), "another or missing account is refused");
		expect(!matches_review_authority(first, { github_access_mode::authenticated, "other.example" }, first.Account)
				   && !matches_review_authority(first, { github_access_mode::public_preview, "github.com" }, first.Account),
			   "host and mode remain exact");
		auto preview = destination(github_access_mode::public_preview);
		expect(matches_review_authority(preview, { github_access_mode::public_preview, "github.com" }, { }), "anonymous destination remains available anonymously");
		preview.Account = first.Account;
		expect(!valid(preview), "anonymous row cannot hold an authenticated owner");
		window_review_restoration policy{ default_bpr_profile_id, { context(1) }, { "github.com" } };
		static_cast<void>(policy.load({ }));
		auto unknown    = first;
		unknown.Account = { };
		expect(!policy.accepted_read(context(1), unknown, 1), "new authenticated reads must carry accepted account identity");
		expect(policy.accepted_read(context(1), first, 1) && policy.accepted_title(first, "First account"), "first account records its title");
		expect(policy.accepted_draft(first, true), "accepted first account is a draft");
		expect(policy.accepted_position(context(1), first, position()), "first account retains its exact reading");
		expect(policy.accepted_read(context(1), second, 2) && policy.accepted_title(second, "Second account"), "same PR under second account gets a separate row");
		expect(!policy.recent()[0].Draft && policy.recent()[1].Draft == true, "another numeric account has no inherited status");
		expect(policy.accepted_draft(second, false) && !policy.accepted_draft(second, std::nullopt) && policy.recent()[0].Draft == false, "known ready and missing observations remain distinct");
		expect(policy.recent().size() == 2 && !policy.recent()[0].Position && policy.recent()[1].Position == position(), "second account cannot inherit first reading");
		expect(!policy.accepted_position(context(1), first, position()), "late first-account reading cannot update second-account window");
		expect(policy.accepted_read(context(1), first, 3) && policy.recent()[0].Title == "First account" && policy.recent()[0].Position == position(), "returning account preserves its own title and reading");
		expect(policy.recent()[0].Draft == true && policy.recent()[1].Draft == false, "each exact Recent destination keeps its own observed draft status");
	}
	/// [[BPR-1131]]. A window's document tabs travel with its reading: they are
	/// kept for its accepted destination and its recently viewed entry, carried
	/// to the window that resumes it, and dropped when the window moves on.
	void test_document_tabs_follow_the_reading()
	{
		const auto saved                      = position();
		auto       second                     = saved;
		second.File                           = identity<file_identity>(4);
		second.Comparison.Left.Identity.Epoch = epoch_ordinal{ 2 };
		const auto tabs                       = window_review_tabs{ .WindowComparison = saved.Comparison, .Tabs = { saved, second }, .Active = 1U };
		expect(valid(tabs), "two tabs of one pull request with an active one are valid");
		auto broken = tabs;
		broken.Active.reset();
		expect(!valid(broken), "tabs with no active one are refused");
		broken        = tabs;
		broken.Active = 2U;
		expect(!valid(broken), "an active index past the tabs is refused");
		broken                                             = tabs;
		broken.Tabs[1].Comparison.Left.Identity.Authority  = identity<pull_request_authority_scope_id>(9);
		broken.Tabs[1].Comparison.Right.Identity.Authority = identity<pull_request_authority_scope_id>(9);
		expect(!valid(broken), "a tab of another pull request is refused");
		broken = tabs;
		broken.Tabs.assign(maximum_document_tabs + 1U, saved);
		expect(!valid(broken), "a collection past the bound is refused");
		expect(valid(window_review_tabs{ .WindowComparison = saved.Comparison, .Tabs = { }, .Active = std::nullopt }),
			   "a pull request open with no tab is a valid collection");

		window_review_restoration policy{ default_bpr_profile_id, { context(1), context(2) }, { "github.com" } };
		const auto                actions = policy.load({ }, { });
		static_cast<void>(policy.mark_window_ready(context(2)));
		static_cast<void>(policy.complete_startup(actions.Startup->Request, window_review_authority{ github_access_mode::authenticated, "github.com" }));
		expect(!policy.accepted_tabs(context(1), destination(), tabs), "tabs cannot invent a destination");
		expect(policy.accepted_read(context(1), destination(), 5) && policy.accepted_tabs(context(1), destination(), tabs)
				   && policy.records()[0].Tabs == tabs && policy.recent()[0].Tabs == tabs,
			   "accepted tabs attach to the window's destination and its recently viewed entry");
		expect(!policy.accepted_tabs(context(1), destination(), tabs), "the same tabs again change nothing");
		expect(!policy.accepted_tabs(context(1), destination(), broken), "an invalid collection is refused");
		expect(!policy.accepted_tabs(context(1, 3), destination(), tabs), "a stale window generation cannot save tabs");
		const auto resumed = policy.open_recent(context(2), 0);
		expect(resumed.Opens.size() == 1 && resumed.Opens[0].Tabs == tabs, "Resume carries the tabs to the window that asked");
		auto other   = destination();
		other.Number = pull_request_number{ 28 };
		expect(policy.accepted_read(context(1), other, 6) && !policy.records()[0].Tabs && policy.recent()[1].Tabs == tabs,
			   "moving to another pull request drops the window's tabs and keeps the entry's");
	}
	/// RFC-BPR-0089 ([[BPR-1688]]). The window's commit and file filters are
	/// kept with its destination and its recently viewed entry, and Resume
	/// brings them back; what a hidden commit changes is never kept.
	void test_filters_follow_the_review()
	{
		auto filters = window_review_filters{ };
		filters.Commits.Hidden.push_back({ .Oid = *parse_git_commit_oid(std::string(40U, '3')), .Headline = "Follow-ups", .Author = "author", .Changes = std::nullopt });
		filters.Files.Hidden = { "gen/a.txt", "src/b.cpp" };
		expect(valid(filters), "hidden commits and filtered paths are valid filters");
		auto broken                      = filters;
		broken.Commits.Hidden[0].Changes = std::vector<filter_path_change>{ };
		expect(!valid(broken), "filters that keep what a hidden commit changes are refused");
		broken              = filters;
		broken.Files.Hidden = { "src/b.cpp", "gen/a.txt" };
		expect(!valid(broken), "unsorted file filters are refused");
		broken = filters;
		broken.Files.Hidden.assign(maximum_window_review_filter_paths + 1U, "a");
		expect(!valid(broken), "file filters past the bound are refused");

		window_review_restoration policy{ default_bpr_profile_id, { context(1), context(2) }, { "github.com" } };
		const auto                actions = policy.load({ }, { });
		static_cast<void>(policy.mark_window_ready(context(2)));
		static_cast<void>(policy.complete_startup(actions.Startup->Request, window_review_authority{ github_access_mode::authenticated, "github.com" }));
		expect(!policy.accepted_filters(context(1), destination(), filters), "filters cannot invent a destination");
		expect(policy.accepted_read(context(1), destination(), 5) && policy.accepted_filters(context(1), destination(), filters)
				   && policy.records()[0].Filters == filters && policy.recent()[0].Filters == filters,
			   "accepted filters attach to the window's destination and its recently viewed entry");
		expect(!policy.accepted_filters(context(1), destination(), filters), "the same filters again change nothing");
		broken                           = filters;
		broken.Commits.Hidden[0].Changes = std::vector<filter_path_change>{ };
		expect(!policy.accepted_filters(context(1), destination(), broken), "invalid filters are refused");
		expect(!policy.accepted_filters(context(1, 3), destination(), filters), "a stale window generation cannot save filters");
		auto other   = destination();
		other.Number = pull_request_number{ 28 };
		expect(!policy.accepted_filters(context(1), other, filters), "filters for another destination are refused");
		const auto resumed = policy.open_recent(context(2), 0);
		expect(resumed.Opens.size() == 1 && resumed.Opens[0].Filters == filters, "Resume carries the filters to the window that asked");
		expect(policy.accepted_read(context(1), other, 6) && !policy.records()[0].Filters && policy.recent()[1].Filters == filters,
			   "moving to another pull request drops the window's filters and keeps the entry's");
		expect(policy.accepted_read(context(1), destination(), 7) && policy.recent()[0].Filters == filters,
			   "viewing the entry again keeps its filters");
	}
}
int main()
{
	test_filters_follow_the_review();
	test_recently_viewed_list();
	test_recent_reads_before_initial_load();
	test_recent_account_identity();
	test_selection_and_exact_readiness();
	test_home_does_not_cancel_sibling_and_missing_host_no_fallback();
	test_user_authority_and_persistence_scope();
	test_reading_identity_and_replacement();
	test_reading_course_refuses_substitution();
	test_reading_course_adopts_the_reviewers_selection();
	test_exact_comparison_cancellation();
	test_document_tabs_follow_the_reading();
	std::cout << "window-review-restoration-tests:pass\n";
}
