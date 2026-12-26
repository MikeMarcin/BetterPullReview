#include "bpr/application/pull_request_overview.hpp"

#include "bpr/core/diff_model.hpp"
#include "bpr/core/epoch_model.hpp"
#include "bpr/core/file_progress_mark.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {
	using namespace bpr;

	auto expect(const bool aCondition, const std::string_view aMessage) -> void
	{
		if (!aCondition) {
			std::cerr << "FAILED: " << aMessage << '\n';
			std::exit(EXIT_FAILURE);
		}
	}

	template <typename Identity>
	[[nodiscard]] auto identity(const std::uint8_t aSeed) -> Identity
	{
		std::array<std::uint8_t, 32> bytes{ };
		bytes.front() = aSeed;
		bytes.back()  = static_cast<std::uint8_t>(aSeed ^ 0xa5U);
		return Identity{ bytes };
	}

	[[nodiscard]] auto commit(const char aDigit) -> core::git_commit_oid
	{
		const auto parsed = core::parse_git_commit_oid(std::string(40U, aDigit));
		expect(parsed.has_value(), "fixture commit OID parses");
		return *parsed;
	}

	[[nodiscard]] auto actor(const std::string& aLogin, const std::uint64_t aId)
		-> application::github_actor_record
	{
		return application::github_actor_record{
			.Actor = application::github_actor_id{ std::to_string(aId) },
			.Login = aLogin,
		};
	}

	[[nodiscard]] auto comment(
		const std::string&                                   aLogin,
		const std::uint64_t                                  aId,
		const std::string&                                   aPath,
		const std::optional<application::github_comment_id>& aReplyTo = std::nullopt)
		-> application::github_review_comment_record
	{
		return application::github_review_comment_record{
			.Comment = application::github_comment_id{ std::to_string(aId) },
			.ReplyTo = aReplyTo,
			.Author  = actor(aLogin, aId),
			.Body    = "body",
			.Path    = aPath,
			.Line    = 4U,
		};
	}

	[[nodiscard]] auto update(const std::int64_t aOrdinal, const char aHead)
		-> application::epoch_row_projection
	{
		return application::epoch_row_projection{
			.Id = core::review_epoch_id{
				.Authority   = identity<core::pull_request_authority_scope_id>(1U),
				.Incarnation = identity<core::epoch_catalog_incarnation_id>(2U),
				.Ordinal     = core::epoch_ordinal{ aOrdinal },
			},
			.Base       = commit('a'),
			.Head       = commit(aHead),
			.ObservedAt = core::observed_utc_milliseconds{ 1'000 * aOrdinal },
		};
	}

	[[nodiscard]] auto snapshot() -> application::github_pull_request_snapshot
	{
		auto snapshot       = application::github_pull_request_snapshot{ };
		snapshot.Viewer     = actor("mike", 1U);
		snapshot.Repository = application::github_repository_record{
			.Repository = core::repository_id{ 7U },
			.Owner      = "EpicGames",
			.Name       = "UnrealEngine",
		};
		snapshot.PullRequest = application::github_pull_request_record{
			.PullRequest = core::pull_request_id{ 9U },
			.Repository  = core::repository_id{ 7U },
			.Number      = core::pull_request_number{ 14366U },
			.Title       = "Hair strand lighting fixes",
			.Body        = "Fixes three crashes.",
			.Author      = actor("jiayin", 2U),
			.BaseRef     = "release",
			.HeadRef     = "hair-strand",
		};
		snapshot.Files = {
			application::github_file_record{
				.Path      = "Engine/Renderer/HairStrandsLighting.cpp",
				.Change    = application::github_file_change::modified,
				.Additions = 212U,
				.Deletions = 48U,
			},
			application::github_file_record{
				.Path      = "Engine/Shaders/HairStrandsDeepShadow.usf",
				.Change    = application::github_file_change::added,
				.Additions = 19U,
			},
			application::github_file_record{
				.Path      = "Engine/Renderer/HairStrandsVoxelization.cpp",
				.Change    = application::github_file_change::modified,
				.Additions = 88U,
				.Deletions = 20U,
			},
			application::github_file_record{
				.Path      = "README.md",
				.Change    = application::github_file_change::removed,
				.Deletions = 3U,
			},
		};
		snapshot.Commits = { { }, { }, { } };
		snapshot.Reviews = {
			application::github_review_record{
				.Author = actor("mike", 1U),
				.State  = application::github_review_state::changes_requested,
			},
			application::github_review_record{
				.Author = actor("rcaloca", 3U),
				.State  = application::github_review_state::commented,
			},
			application::github_review_record{
				.Author = actor("rcaloca", 3U),
				.State  = application::github_review_state::approved,
			},
			// The author's own review comment does not make them a reviewer.
			application::github_review_record{
				.Author = actor("jiayin", 2U),
				.State  = application::github_review_state::commented,
			},
		};
		snapshot.ReviewThreadsAvailability
			= application::github_collection_availability::available;
		snapshot.ReviewThreads = {
			application::github_review_thread_record{
				.Path     = "Engine/Renderer/HairStrandsVoxelization.cpp",
				.Resolved = false,
				.Comments = {
					comment("mike", 10U, "Engine/Renderer/HairStrandsVoxelization.cpp"),
					comment("jiayin", 11U, "Engine/Renderer/HairStrandsVoxelization.cpp",
							application::github_comment_id{ "10" }),
					comment("tbutler", 12U, "Engine/Renderer/HairStrandsVoxelization.cpp",
							application::github_comment_id{ "10" }),
				},
			},
			application::github_review_thread_record{
				.Path     = "Engine/Renderer/HairStrandsVoxelization.cpp",
				.Resolved = true,
				.Comments = { comment("rcaloca", 13U, "Engine/Renderer/HairStrandsVoxelization.cpp") },
			},
			application::github_review_thread_record{
				.Path     = "Engine/Renderer/HairStrandsLighting.cpp",
				.Resolved = false,
				.Comments = { comment("jiayin", 14U, "Engine/Renderer/HairStrandsLighting.cpp") },
			},
		};
		snapshot.Checks = {
			application::github_check_record{ .Name = "build", .Status = application::github_check_status::completed, .Conclusion = application::github_check_conclusion::success },
			application::github_check_record{ .Name = "test", .Status = application::github_check_status::completed, .Conclusion = application::github_check_conclusion::success },
			application::github_check_record{ .Name = "lint", .Status = application::github_check_status::completed, .Conclusion = application::github_check_conclusion::skipped },
			application::github_check_record{ .Name = "deploy", .Status = application::github_check_status::in_progress },
		};
		return snapshot;
	}

	[[nodiscard]] auto receipt(const std::string& aPath, const core::file_read_state aRead)
		-> core::file_receipt
	{
		return core::file_receipt{
			.File     = core::file_identity_of(aPath),
			.Material = identity<core::file_material_id>(9U),
			.Read     = aRead,
		};
	}

	[[nodiscard]] auto row_named(
		const application::pull_request_overview_projection& aProjection,
		const std::string_view                               aPath)
		-> const application::overview_file_row&
	{
		for (const auto& row : aProjection.Files) {
			if (row.Path == aPath) {
				return row;
			}
		}
		expect(false, "row exists");
		std::abort();
	}

	auto test_first_visit_starts_at_the_first_file() -> void
	{
		const auto projection = application::project_pull_request_overview(
			snapshot(), application::overview_context{ });
		expect(projection.Title == "Hair strand lighting fixes"
				   && projection.AuthorLogin == "jiayin" && projection.BaseRef == "release"
				   && projection.HeadRef == "hair-strand" && projection.CommitCount == 3U
				   && projection.Number == core::pull_request_number{ 14366U },
			   "the header carries title, author, branches and the commit count");
		auto reported                            = snapshot();
		reported.PullRequest.ReportedCommitCount = 9'311U;
		const auto partial                       = application::project_pull_request_overview(
			reported, application::overview_context{ });
		expect(partial.CommitCount == 9'311U && partial.ReturnedCommitCount == 3U,
			   "overview preserves the reported total separately from returned records");
		expect(projection.Files.size() == 4U
				   && projection.Files[0].Folder.empty() && projection.Files[0].Name == "README.md"
				   && projection.Files[1].Folder == "Engine/Renderer"
				   && projection.Files[1].Name == "HairStrandsLighting.cpp"
				   && projection.Files[2].Name == "HairStrandsVoxelization.cpp"
				   && projection.Files[3].Folder == "Engine/Shaders",
			   "rows come in folder order, ready to group");
		const auto& voxel = row_named(projection, "Engine/Renderer/HairStrandsVoxelization.cpp");
		expect(voxel.Operation == application::overview_file_operation::modified
				   && voxel.Additions == 88U && voxel.Deletions == 20U
				   && voxel.ThreadCount == 2U && voxel.UnresolvedThreadCount == 1U
				   && !voxel.UnreadCount.has_value() && !voxel.Read.has_value()
				   && voxel.Changed == application::overview_change_since_review::unchanged,
			   "a row carries operation, counts, threads, and no read state without a receipt");
		expect(row_named(projection, "README.md").Operation
				   == application::overview_file_operation::removed,
			   "a removed file says so");
		expect(projection.Participants.size() == 4U
				   && projection.Participants[0].Login == "jiayin"
				   && projection.Participants[0].Role == application::overview_participant_role::author
				   && projection.Participants[0].Signoff == application::overview_signoff::uploaded
				   && projection.Participants[1].Login == "mike"
				   && projection.Participants[1].Viewer
				   && projection.Participants[1].Role == application::overview_participant_role::reviewer
				   && projection.Participants[1].Signoff == application::overview_signoff::changes_requested
				   && projection.Participants[2].Login == "tbutler"
				   && projection.Participants[2].Role == application::overview_participant_role::observer
				   && projection.Participants[2].Signoff == application::overview_signoff::commented
				   && projection.Participants[3].Login == "rcaloca"
				   && projection.Participants[3].Role == application::overview_participant_role::reviewer
				   && projection.Participants[3].Signoff == application::overview_signoff::approved,
			   "participants: the author first, reviewers by their latest review, commenters as observers");
		expect(projection.Checks.Passed == 2U && projection.Checks.Skipped == 1U
				   && projection.Checks.Pending == 1U && projection.Checks.Failed == 0U,
			   "checks are summed by outcome");
		expect(!projection.SinceLastReview.Known
				   && !projection.SinceLastReview.Uploads.has_value()
				   && !projection.SinceLastReview.FilesChanged.has_value()
				   && !projection.SinceLastReview.NewComments.has_value()
				   && projection.SinceLastReview.RepliesToMe == 2U
				   && projection.SinceLastReview.MyUnresolvedThreads == 1U,
			   "without a last review the since-summary is unknown, while my threads count");
		expect(projection.Progress.FilesRead == 0U && projection.Progress.FilesTotal == 4U
				   && projection.Progress.PrivateNotes == 0U
				   && !projection.Progress.DraftedComments.has_value(),
			   "progress counts the files");
		expect(projection.Entry == application::overview_entry_kind::start_review
				   && projection.EntryPath == std::optional<std::string>{ "README.md" },
			   "a first visit starts at the first file");
	}

	auto test_continue_lands_on_the_first_changed_then_unread_file() -> void
	{
		auto context     = application::overview_context{ };
		context.Receipts = {
			receipt("README.md", core::file_read_state::read),
			receipt("Engine/Renderer/HairStrandsLighting.cpp", core::file_read_state::seen),
			receipt("Engine/Renderer/HairStrandsVoxelization.cpp", core::file_read_state::read),
		};
		auto note       = application::local_comment_record{ };
		note.Attachment = application::local_comment_attachment{ .File = core::file_identity_of("Engine/Renderer/HairStrandsVoxelization.cpp"), .Comparison = { } };
		note.Body       = "Re-read the atomic move";
		context.Private = application::private_ledger_observation{
			.LocalComments    = { note },
			.LastReviewedHead = commit('c'),
		};
		context.Updates         = { update(3, 'd'), update(1, 'b'), update(2, 'c'), update(4, 'e') };
		context.Head            = commit('e');
		context.DraftedComments = 1U;

		// The change set unresolved: the column is unknown, the count absent.
		auto projection = application::project_pull_request_overview(snapshot(), context);
		expect(projection.SinceLastReview.Known
				   && projection.SinceLastReview.ReviewedAt == std::optional{ core::observed_utc_milliseconds{ 2'000 } }
				   && projection.SinceLastReview.Uploads == std::optional<std::size_t>{ 2U }
				   && !projection.SinceLastReview.FilesChanged.has_value(),
			   "the last review is dated by its update and the uploads after it are counted");
		expect(row_named(projection, "README.md").Changed
				   == application::overview_change_since_review::unknown,
			   "an unresolved change set is unknown, never unchanged");
		expect(row_named(projection, "README.md").Read == std::optional{ core::file_read_state::read }
				   && row_named(projection, "Engine/Renderer/HairStrandsLighting.cpp").Read
					   == std::optional{ core::file_read_state::seen },
			   "receipts reach their rows");
		expect(projection.Progress.FilesRead == 2U && projection.Progress.PrivateNotes == 1U
				   && projection.Progress.DraftedComments == std::optional<std::size_t>{ 1U },
			   "progress counts read files, notes and drafts");
		expect(projection.Entry == application::overview_entry_kind::continue_review
				   && projection.EntryPath == std::optional<std::string>{ "Engine/Renderer/HairStrandsLighting.cpp" },
			   "with the change set unknown, continue lands on the first file not read");

		// The change set resolved: changed files lead, a new one is "new".
		context.ChangedSinceReviewPaths = std::vector<std::string>{
			"Engine/Shaders/HairStrandsDeepShadow.usf",
			"Engine/Renderer/HairStrandsVoxelization.cpp",
		};
		projection = application::project_pull_request_overview(snapshot(), context);
		expect(projection.SinceLastReview.FilesChanged == std::optional<std::size_t>{ 2U }
				   && row_named(projection, "Engine/Renderer/HairStrandsVoxelization.cpp").Changed
					   == application::overview_change_since_review::changed
				   && row_named(projection, "Engine/Shaders/HairStrandsDeepShadow.usf").Changed
					   == application::overview_change_since_review::added
				   && row_named(projection, "README.md").Changed
					   == application::overview_change_since_review::unchanged,
			   "a resolved change set marks changed and new files and counts them");
		expect(projection.EntryPath == std::optional<std::string>{ "Engine/Renderer/HairStrandsVoxelization.cpp" },
			   "continue lands on the first changed file even when it was read");

		// A note is private file state even when no receipt has been stored.
		auto notesOnly = context;
		notesOnly.Receipts.clear();
		const auto noteProjection = application::project_pull_request_overview(snapshot(), notesOnly);
		// RFC-BPR-0127 ([[BPR-2159]]). A Local comment is counted, not put
		// on a row: Overview has no Note column.
		expect(noteProjection.Progress.PrivateNotes == 1U
				   && !row_named(noteProjection, "Engine/Renderer/HairStrandsVoxelization.cpp").Read
				   && noteProjection.Progress.FilesRead == 0U,
			   "a Local comment is counted without a receipt population");

		// The head I reviewed is the head: nothing changed since.
		context.Head = commit('c');
		context.ChangedSinceReviewPaths.reset();
		projection = application::project_pull_request_overview(snapshot(), context);
		expect(projection.SinceLastReview.FilesChanged == std::optional<std::size_t>{ 0U }
				   && row_named(projection, "README.md").Changed
					   == application::overview_change_since_review::unchanged,
			   "a head I already reviewed has no changes since");
	}

	auto test_comment_groups_stand_in_for_threads_when_signed_out() -> void
	{
		auto snap                      = snapshot();
		snap.ReviewThreadsAvailability = application::github_collection_availability::unavailable;
		snap.ReviewThreads.clear();
		snap.ReviewCommentsAvailability = application::github_collection_availability::available;
		snap.ReviewCommentGroups        = {
			application::github_review_comment_group_record{
				.Root    = comment("mike", 10U, "README.md"),
				.Replies = { comment("jiayin", 11U, "README.md", application::github_comment_id{ "10" }) },
			},
		};
		const auto projection = application::project_pull_request_overview(
			snap, application::overview_context{ });
		expect(row_named(projection, "README.md").ThreadCount == 1U
				   && row_named(projection, "README.md").UnresolvedThreadCount == 0U
				   && projection.SinceLastReview.RepliesToMe == 1U
				   && projection.SinceLastReview.MyUnresolvedThreads == 0U,
			   "a signed-out read counts groups without claiming resolution");
	}

	auto test_epoch_row_ledger_keeps_the_published_rows() -> void
	{
		auto       ledger  = application::epoch_row_ledger{ };
		const auto catalog = core::epoch_catalog_identity{
			.Incarnation = identity<core::epoch_catalog_incarnation_id>(2U),
			.Revision    = core::epoch_catalog_revision{ 1 },
		};
		ledger.apply(application::epoch_catalog_projection{
			.Catalog = catalog,
			.Replace = true,
			.Changes = {
				{ .Kind = application::epoch_row_change_kind::insert, .Index = 0U, .Id = update(2, 'c').Id, .Row = update(2, 'c') },
				{ .Kind = application::epoch_row_change_kind::insert, .Index = 1U, .Id = update(1, 'b').Id, .Row = update(1, 'b') },
			},
		});
		expect(ledger.rows().size() == 2U && ledger.rows()[0].Head == commit('c'),
			   "inserts land at their index");
		ledger.apply(application::epoch_catalog_projection{
			.Changes = {
				{ .Kind = application::epoch_row_change_kind::insert, .Index = 0U, .Id = update(3, 'd').Id, .Row = update(3, 'd') },
				{ .Kind = application::epoch_row_change_kind::remove, .Id = update(1, 'b').Id },
				{ .Kind = application::epoch_row_change_kind::update, .Id = update(2, 'c').Id, .Row = update(2, 'f') },
			},
		});
		expect(ledger.rows().size() == 2U && ledger.rows()[0].Head == commit('d')
				   && ledger.rows()[1].Head == commit('f'),
			   "removes and updates apply by identity");
		auto page    = application::epoch_history_page_projection{ };
		page.Phase   = core::epoch_history_page_phase::loaded;
		page.Catalog = catalog;
		page.Rows    = { update(5, '9'), update(3, 'd') };
		ledger.apply(application::epoch_catalog_projection{ .HistoryPage = page });
		expect(ledger.rows().size() == 2U && ledger.rows()[0].Head == commit('9')
				   && ledger.rows()[1].Head == commit('d'),
			   "a loaded page reconciles the rows to the page");
		ledger.clear();
		expect(ledger.rows().empty(), "clear empties the ledger");
	}
	// [[BPR-0972]]. Receipt changes applied one file at a time decide exactly
	// what projecting the whole overview again decides, touch only their own
	// rows, and refuse a file the projection does not hold.
	// [[BPR-1841]]. A resolve moves its thread's counts in place exactly as
	// projecting again with the viewer's change would.
	void test_a_resolution_moves_the_counts_as_a_projection_would()
	{
		auto snap = snapshot();
		for (std::size_t index = 0U; index < snap.ReviewThreads.size(); ++index) {
			snap.ReviewThreads[index].Thread = application::github_thread_id{ "T" + std::to_string(index) };
		}
		const auto read    = application::project_pull_request_overview(snap, application::overview_context{ });
		auto       context = application::overview_context{ };
		context.ProjectedResolutions.emplace("T0", true);
		const auto projected = application::project_pull_request_overview(snap, context);
		expect(row_named(projected, "Engine/Renderer/HairStrandsVoxelization.cpp").UnresolvedThreadCount == 0U
				   && projected.SinceLastReview.MyUnresolvedThreads == 0U,
			   "a projected resolution counts as resolved, in the file and in mine");
		auto moved = read;
		expect(application::apply_thread_resolution(moved, snap, snap.ReviewThreads[0], false, true) && moved == projected,
			   "resolving in place equals projecting again");
		expect(!application::apply_thread_resolution(moved, snap, snap.ReviewThreads[0], true, true) && moved == projected,
			   "an unchanged state moves nothing");
		expect(application::apply_thread_resolution(moved, snap, snap.ReviewThreads[0], true, false) && moved == read,
			   "reopening in place restores the read's counts");
		auto other = read;
		expect(application::apply_thread_resolution(other, snap, snap.ReviewThreads[2], false, true)
				   && row_named(other, "Engine/Renderer/HairStrandsLighting.cpp").UnresolvedThreadCount == 0U
				   && other.SinceLastReview.MyUnresolvedThreads == read.SinceLastReview.MyUnresolvedThreads,
			   "someone else's thread moves only its file");
		auto groups                      = snap;
		groups.ReviewThreadsAvailability = application::github_collection_availability::unavailable;
		auto untouched                   = read;
		expect(!application::apply_thread_resolution(untouched, groups, snap.ReviewThreads[0], false, true) && untouched == read,
			   "without threads read there is no resolution to count");
	}

	void test_receipt_readoption_keeps_exact_current_paths()
	{
		auto index = application::overview_receipt_index{ };
		for (const auto& paths : std::vector<std::vector<std::string>>{
				 { "src/a.cpp", "src/b.cpp", "src/a.cpp" },
				 { "src/a.cpp", "src/b.cpp", "src/a.cpp" },
				 { "src/b.cpp", "src/a.cpp", "src/a.cpp" },
				 { "src/A.cpp", "src/b.cpp" },
				 { "src/renamed.cpp", "src/b.cpp" },
				 { },
				 { "src/a.cpp" } }) {
			auto projection = application::pull_request_overview_projection{ };
			for (const auto& path : paths) {
				auto row = application::overview_file_row{ };
				row.Path = path;
				projection.Files.push_back(std::move(row));
			}
			index.adopt(projection, false, false);
			// A cleared index answers nothing until a projection is adopted,
			// the same paths' or others', and then answers as before.
			index.clear();
			expect(!index.apply(projection, std::vector{ receipt("src/a.cpp", core::file_read_state::read) }), "a cleared index takes no receipt");
			index.adopt(projection, false, false);
			if (paths.empty()) {
				expect(!index.apply(projection, std::vector{ receipt("src/a.cpp", core::file_read_state::read) }),
					   "an empty readoption forgets removed paths");
				continue;
			}
			const auto changed = receipt(paths.front(), core::file_read_state::read);
			const auto update  = index.apply(projection, std::vector{ changed });
			expect(update.has_value(), "a readopted path receives its receipt");
			for (const auto& row : projection.Files) {
				expect(row.Read.has_value() == (row.Path == paths.front()),
					   "receipts update exactly the matching current paths, including duplicates and case");
			}
			const auto unread = std::ranges::find_if(projection.Files, [](const auto& aRow) { return !aRow.Read; });
			expect(projection.EntryPath == std::optional{ unread == projection.Files.end() ? paths.front() : unread->Path },
				   "readoption rebuilds progress and the next unread row");
			if (std::ranges::find(paths, "src/a.cpp") == paths.end()) {
				expect(!index.apply(projection, std::vector{ receipt("src/a.cpp", core::file_read_state::read) }),
					   "a case-changed or renamed path refuses the retired identity");
			}
		}
		index.clear();
		auto projection = application::pull_request_overview_projection{ };
		expect(!index.apply(projection, { }), "clear retires receipt authority until another adoption");
		projection.Files.emplace_back();
		projection.Files.back().Path = "src/a.cpp";
		index.adopt(projection, false, false);
		expect(index.apply(projection, std::vector{ receipt("src/a.cpp", core::file_read_state::read) }).has_value(),
			   "clear permits a new adoption of the same path without a stale empty index");
	}

	void test_receipt_updates_match_a_complete_projection()
	{
		for (const auto withLastReview : { false, true }) {
			for (const auto count : { 32U, 4096U }) {
				auto review = snapshot();
				review.Files.clear();
				for (unsigned index = 0; index < count; ++index) {
					review.Files.push_back(application::github_file_record{
						.Path      = "src/part" + std::to_string(index % 7U) + "/file" + std::to_string(index) + ".cpp",
						.Change    = application::github_file_change::modified,
						.Additions = index,
					});
				}
				auto context = application::overview_context{ };
				if (withLastReview) {
					context.Private = application::private_ledger_observation{ .LastReviewedHead = commit('b') };
					context.Head    = commit('b');
				}
				auto projection = application::project_pull_request_overview(review, context);
				auto index      = application::overview_receipt_index{ };
				index.adopt(projection, withLastReview, false);
				const auto steps = std::vector<std::pair<unsigned, core::file_read_state>>{
					{ 3U, core::file_read_state::read },
					{ count - 1U, core::file_read_state::unread },
					{ 0U, core::file_read_state::read },
					{ 3U, core::file_read_state::unread },
					{ count / 2U, core::file_read_state::read },
				};
				for (const auto& [position, read] : steps) {
					const auto changed = receipt(review.Files[position].Path, read);
					std::erase_if(context.Receipts, [&changed](const core::file_receipt& aReceipt) { return aReceipt.File == changed.File; });
					context.Receipts.push_back(changed);
					const auto update = index.apply(projection, std::vector{ changed });
					expect(update.has_value() && update->Rows.size() <= 1U, "one receipt changes at most its own row");
					expect(projection == application::project_pull_request_overview(review, context),
						   "an applied receipt decides what a complete projection decides");
				}
				std::cout << "overview-receipt-update files=" << count << " last_review=" << withLastReview << " steps=" << steps.size() << " rows_per_step<=1\n";
				expect(!index.apply(projection, std::vector{ receipt("elsewhere/unknown.cpp", core::file_read_state::read) }).has_value(),
					   "a file outside the projection refuses the update");
			}
		}
	}

	// [[BPR-1339]]. The owner, 2026-10-08: "Accepted is stronger than read or
	// unread". An accepted row shows accepted whatever its read state, counts
	// as done, and is not where Continue review lands; an Accept that leaves
	// the read state alone still moves the row.
	void test_an_accepted_file_shows_accepted_and_counts_as_done()
	{
		auto review = snapshot();
		review.Files.clear();
		for (unsigned index = 0; index < 4U; ++index) {
			review.Files.push_back(application::github_file_record{
				.Path   = "src/file" + std::to_string(index) + ".cpp",
				.Change = application::github_file_change::modified,
			});
		}
		const auto path    = [&review](const unsigned aIndex) { return review.Files[aIndex].Path; };
		auto       context = application::overview_context{ };
		context.Receipts.push_back(receipt(path(0U), core::file_read_state::seen));
		auto projection = application::project_pull_request_overview(review, context);
		auto index      = application::overview_receipt_index{ };
		index.adopt(projection, false, true);
		expect(row_named(projection, path(0U)).Mark == std::optional{ core::file_progress_mark::seen } && !row_named(projection, path(1U)).Mark.has_value(),
			   "a row carries its receipt's mark, and none without a receipt");
		expect(projection.Progress.FilesRead == 0U && projection.EntryPath == std::optional{ path(0U) }, "a seen file is not done");

		const auto step = [&](const unsigned aIndex, const core::file_read_state aRead, const bool aAccepted, const bool aExcluded, const char* const aMessage) {
			auto changed     = receipt(path(aIndex), aRead);
			changed.Accepted = aAccepted;
			changed.Excluded = aExcluded;
			std::erase_if(context.Receipts, [&changed](const core::file_receipt& aReceipt) { return aReceipt.File == changed.File; });
			context.Receipts.push_back(changed);
			const auto update = index.apply(projection, std::vector{ changed });
			expect(update.has_value() && update->Rows.size() == 1U && update->Rows.front().Path == path(aIndex), aMessage);
			expect(projection == application::project_pull_request_overview(review, context), "an applied receipt decides what a complete projection decides");
		};
		step(0U, core::file_read_state::seen, true, false, "accepting a seen file moves its row though its read state did not move");
		expect(row_named(projection, path(0U)).Mark == std::optional{ core::file_progress_mark::accepted }
				   && row_named(projection, path(0U)).Read == std::optional{ core::file_read_state::seen },
			   "the accepted row shows accepted and keeps its read state");
		expect(projection.Progress.FilesRead == 1U && projection.EntryPath == std::optional{ path(1U) },
			   "the accepted file counts as done and Continue review moves past it");
		step(1U, core::file_read_state::read, false, false, "a read file moves its row");
		expect(projection.Progress.FilesRead == 2U && projection.EntryPath == std::optional{ path(2U) }, "a read file counts as done");
		step(1U, core::file_read_state::read, true, false, "accepting a read file moves its row");
		expect(row_named(projection, path(1U)).Mark == std::optional{ core::file_progress_mark::accepted } && projection.Progress.FilesRead == 2U,
			   "accepting a read file shows accepted and counts it once");
		step(2U, core::file_read_state::unread, false, true, "excluding a file moves its row");
		expect(row_named(projection, path(2U)).Mark == std::optional{ core::file_progress_mark::excluded } && projection.Progress.FilesRead == 2U,
			   "an excluded unread file shows excluded and is not done");
		step(0U, core::file_read_state::seen, false, false, "revoking acceptance moves the row back");
		expect(row_named(projection, path(0U)).Mark == std::optional{ core::file_progress_mark::seen } && projection.Progress.FilesRead == 1U
				   && projection.EntryPath == std::optional{ path(0U) },
			   "a revoked file shows its read state again and is not done");
	}

	void test_history_header_matches_complete_projection()
	{
		for (const auto count : { 32U, 4096U }) {
			auto review = snapshot();
			while (review.Files.size() < count) {
				review.Files.push_back({ .Path = "src/file" + std::to_string(review.Files.size()) + ".cpp", .Change = application::github_file_change::modified });
			}
			auto context    = application::overview_context{ };
			context.Private = application::private_ledger_observation{ .LastReviewedHead = commit('b') };
			context.Head    = commit('b');
			auto retained   = application::project_pull_request_overview(review, context);
			for (const auto& history : { std::vector{ update(3, 'c'), update(1, 'b'), update(2, 'b') }, std::vector{ update(3, 'c') }, std::vector<application::epoch_row_projection>{ } }) {
				context.Updates                     = history;
				const auto header                   = application::project_overview_history(history, commit('b'));
				retained.SinceLastReview.Known      = header.Known;
				retained.SinceLastReview.ReviewedAt = header.ReviewedAt;
				retained.SinceLastReview.Uploads    = header.Uploads;
				expect(retained == application::project_pull_request_overview(review, context), "catalogue-only header update equals full projection for unsorted repeated-head, pruned and empty history");
			}
			expect(!application::project_overview_history(context.Updates, std::nullopt).Known, "no reviewed head remains unknown");
		}
	}
	void test_merge_evidence_boundaries()
	{
		auto review                                = snapshot();
		review.StatusesAvailability                = application::github_collection_availability::available;
		review.Merge.Availability                  = application::github_observation_availability::available;
		review.Merge.Assessment                    = application::github_merge_assessment::blocked;
		review.Merge.Review                        = application::github_review_decision::required;
		review.BranchPolicy.RulesAvailability      = application::github_observation_availability::available;
		review.BranchPolicy.ProtectionAvailability = application::github_observation_availability::available;
		review.ReviewRequestsAvailability          = application::github_observation_availability::available;
		auto rule                                  = application::github_branch_requirement{ };
		rule.Type                                  = "pull_request";
		rule.Source                                = "EpicGames";
		rule.SourceKind                            = "Organization";
		rule.RulesetId                             = 42;
		rule.ApprovalMinimum                       = 2;
		rule.CodeOwners                            = true;
		rule.Checks                                = { { "CI", 17 } };
		review.BranchPolicy.Rules.push_back(rule);
		auto check            = application::github_check_record{ };
		check.Check           = application::github_check_id{ "optional" };
		check.Name            = "CI";
		check.AppId           = 18;
		check.Status          = application::github_check_status::completed;
		check.Conclusion      = application::github_check_conclusion::failure;
		review.Checks         = { check };
		auto requested        = application::github_review_request_record{ };
		requested.Request     = "request";
		requested.Actor       = std::string{ actor("rcaloca", 3).Actor.value() };
		requested.Login       = "rcaloca";
		requested.Kind        = application::github_requested_actor_kind::user;
		requested.AsCodeOwner = false;
		review.ReviewRequests.push_back(requested);
		auto projected = application::project_pull_request_overview(review, { });
		expect(projected.ReviewRequests.size() == 1 && projected.ReviewRequests.front().Name == "rcaloca" && !projected.ReviewRequests.front().CodeOwner && projected.ReviewRequestsNote.empty() && std::ranges::any_of(projected.Participants, [](const auto& aPerson) { return aPerson.Login == "rcaloca" && aPerson.Signoff == application::overview_signoff::approved; }), "re-requested approval remains both history and current request");
		expect(projected.CheckRows.front().Requirement == "Optional" && projected.CheckRows.size() == 2 && projected.CheckRows.back().Outcome == "Waiting for check result" && projected.Checks.Failed == 1 && projected.Checks.Pending == 0, "wrong-app failure stays optional; expected required result is separate from observed totals");
		expect(projected.MergeState == "Review required, and 1 more requirement" && projected.MergeTone == application::overview_merge_tone::blocked && projected.MergeConditions == std::vector<std::string>{ "Review required, minimum 2 approvals", "CI failed (optional)", "CI has not reported" }, "the heading names what blocks it; one short line per unmet condition, failures before missing results");
		expect(projected.RequirementDetails.find("Configured approval minimum: 2. Remaining approvals are not established") != std::string::npos && projected.RequirementDetails.find("Auto-merge state unavailable") != std::string::npos, "historical approvals and requested count cannot infer remaining approvals or auto-merge");

		const auto appId = review.Checks.front().AppId;
		review.Checks.front().AppId.reset();
		projected = application::project_pull_request_overview(review, { });
		expect(projected.CheckRows.front().Requirement.find("app identity unavailable") != std::string::npos, "a status with unknown app identity cannot be classified optional against an app-restricted requirement");
		review.Checks.front().AppId = appId;
		review.StatusesAvailability = application::github_collection_availability::unavailable;
		projected                   = application::project_pull_request_overview(review, { });
		expect(projected.CheckRows.back().Outcome == "Result unavailable" && std::ranges::contains(projected.MergeConditions, std::string{ "CI result unavailable" }), "an unread result collection cannot claim that the server is waiting for a missing result");
		review.StatusesAvailability = application::github_collection_availability::available;
		review.ReviewRequests.clear();
		review.Reviews.back().State = application::github_review_state::pending;
		projected                   = application::project_pull_request_overview(review, { });
		expect(projected.ReviewRequests.empty() && projected.ReviewRequestsNote.empty(), "submitted/pending history cannot manufacture an outstanding request after removal");
		review.Merge.AutoMerge           = true;
		review.Merge.Assessment          = application::github_merge_assessment::clean;
		review.Merge.Review              = application::github_review_decision::approved;
		review.Checks.front().Conclusion = application::github_check_conclusion::success;
		projected                        = application::project_pull_request_overview(review, { });
		expect(projected.RequirementDetails.find("Auto-merge is enabled; the visible conditions still apply") != std::string::npos && projected.MergeState == "Mergeable" && projected.MergeTone == application::overview_merge_tone::mergeable && projected.MergeConditions == std::vector<std::string>{ "CI has not reported" } && projected.RequirementDetails.find("Your merge permission is not established") != std::string::npos, "positive server assessment grants no viewer authority or unconditional merge promise");
		review.BranchPolicy.RulesAvailability = application::github_observation_availability::permission;
		review.BranchPolicy.Rules.clear();
		review.Merge.Assessment = application::github_merge_assessment::blocked;
		projected               = application::project_pull_request_overview(review, { });
		expect(projected.MergeState == "Blocked" && projected.RequirementDetails.find("merging is blocked") != std::string::npos && projected.CheckRows.front().Requirement == "Requirement unknown" && projected.RequirementDetails.find("access denied") != std::string::npos, "unavailable policy cannot erase known merge block or classify an unobserved gate");
	}

	/// [[BPR-2327]]. A conflict names its base, its files when a local check
	/// supplied them, and how to resolve it; a waiting required check is not
	/// a conflict; auto-merge and the queue are said apart.
	void test_merge_names_the_conflict_and_what_else_blocks()
	{
		auto review                                = snapshot();
		review.StatusesAvailability                = application::github_collection_availability::available;
		review.Merge.Availability                  = application::github_observation_availability::available;
		review.Merge.Assessment                    = application::github_merge_assessment::conflicts;
		review.Merge.Review                        = application::github_review_decision::approved;
		review.BranchPolicy.RulesAvailability      = application::github_observation_availability::available;
		review.BranchPolicy.ProtectionAvailability = application::github_observation_availability::available;
		auto rule                                  = application::github_branch_requirement{ };
		rule.Type                                  = "required_status_checks";
		rule.Source                                = "fixture-org";
		rule.SourceKind                            = "Organization";
		rule.Checks                                = { { "queue/required-integration-check", std::nullopt } };
		review.BranchPolicy.Rules.push_back(rule);
		review.Checks.clear();

		// Without file data: the conflict, its base, and the commands.
		auto conflicting = application::project_pull_request_overview(review, { });
		expect(conflicting.MergeState == "Conflicts with " + review.PullRequest.BaseRef + ", and 1 more requirement" && conflicting.MergeTone == application::overview_merge_tone::blocked,
			   "the heading names the conflict and its base first, then counts the rest");
		expect(conflicting.MergeConflict && conflicting.MergeConflict->Base == review.PullRequest.BaseRef && !conflicting.MergeConflict->Files,
			   "with no local merge check the files are not reported, not empty");
		expect(conflicting.MergeConflict->CommandHint == "git fetch origin\ngit switch " + review.PullRequest.HeadRef + "\ngit merge origin/" + review.PullRequest.BaseRef,
			   "the command-line hint merges the base into the head");
		expect(conflicting.Status.OpenConditions == std::vector<std::string>{ "queue/required-integration-check has not reported" }, "the waiting check is listed apart from the conflict");
		expect(conflicting.MergeNotes.empty(), "auto-merge off and no queue say nothing");

		// With file data: the paths a local merge check supplied.
		auto context             = application::overview_context{ };
		context.ConflictingPaths = std::vector<std::string>{ "src/alpha.cpp", "docs/beta.md" };
		const auto withFiles     = application::project_pull_request_overview(review, context);
		expect(withFiles.MergeConflict && withFiles.MergeConflict->Files == context.ConflictingPaths, "the supplied paths are the conflict's files");

		// A waiting required check alone is not called a conflict.
		review.Merge.Assessment = application::github_merge_assessment::blocked;
		const auto waiting      = application::project_pull_request_overview(review, context);
		expect(waiting.MergeState == "Waiting for 1 required check" && !waiting.MergeConflict, "a merge-queue check that has not reported is waited for, not a conflict");

		// Auto-merge and the merge queue are notes, apart from the blockers.
		review.Merge.AutoMerge        = true;
		review.Merge.AutoMergeRequest = application::github_auto_merge_request{ .Method = application::github_merge_method::squash, .EnabledBy = "fixture-author" };
		review.Merge.InMergeQueue     = true;
		review.Merge.QueueEntry       = application::github_merge_queue_entry{ .State = application::github_merge_queue_state::awaiting_checks, .Position = 2U };
		const auto queued             = application::project_pull_request_overview(review, context);
		expect(queued.MergeNotes == std::vector<std::string>{ "Auto-merge is enabled (squash) by fixture-author: GitHub merges it once every requirement is met.", "In the merge queue, position 2: waiting for the queue's checks." },
			   "auto-merge and the queue each have their own line");
		expect(queued.MergeState == "Waiting for 1 required check", "neither changes the heading");
		review.Merge.AutoMergeRequest.reset();
		review.Merge.InMergeQueue = false;
		review.Merge.QueueEntry.reset();
		expect(application::project_pull_request_overview(review, context).MergeNotes == std::vector<std::string>{ "Auto-merge is enabled: GitHub merges it once every requirement is met." },
			   "Home's shorter read still says auto-merge is on");

		// Converted to a draft in place, the conflict goes as projecting would.
		review.Merge.Assessment = application::github_merge_assessment::conflicts;
		auto moved              = application::project_pull_request_overview(review, context);
		expect(moved.MergeConflict.has_value(), "the conflict is shown");
		expect(application::apply_draft_state(moved, review, core::projected_draft_state{ .Draft = true, .Pending = true }) && !moved.MergeConflict && moved.MergeState.starts_with("Draft"),
			   "a draft is a draft's, not a conflict");
		expect(application::apply_draft_state(moved, review, std::nullopt) && moved.MergeConflict && moved.MergeConflict->Files == context.ConflictingPaths, "withdrawn, the conflict returns");
	}

	void test_update_from_target_requires_the_current_author()
	{
		auto review                       = snapshot();
		review.Account                    = core::github_account_id{ 7U };
		review.Snapshot                   = core::provider_snapshot_id{ 11U };
		review.Viewer                     = { .Actor = application::github_actor_id{ "viewer" }, .Login = "same-login" };
		review.PullRequest.Author         = application::github_actor_record{ .Actor = application::github_actor_id{ "different" }, .Login = "same-login" };
		review.PullRequest.HeadRepository = core::repository_locator{ "fork-owner", "fork-repo" };
		review.Merge.Availability         = application::github_observation_availability::available;
		review.Merge.Assessment           = application::github_merge_assessment::conflicts;
		const auto project                = [&] {
			return application::project_pull_request_overview(review, { .UpdateFromTargetAvailable = true });
		};
		expect(!project().UpdateFromTarget && !project().SuggestUpdateFromTarget, "a matching login does not grant authorship");
		review.PullRequest.Author->Actor = review.Viewer.Actor;
		expect(project().UpdateFromTarget == review.Snapshot && project().SuggestUpdateFromTarget, "the exact author can update, with a fresh conflict suggestion");
		review.Merge.Stale = true;
		expect(project().UpdateFromTarget && !project().SuggestUpdateFromTarget, "a stale conflict is not a suggestion");
		review.Merge.Stale      = false;
		review.Merge.Assessment = application::github_merge_assessment::behind;
		expect(project().UpdateFromTarget && !project().SuggestUpdateFromTarget, "a non-conflicting author keeps the action without priority in Status");
		review.PullRequest.State = application::github_pull_request_state::closed;
		expect(!project().UpdateFromTarget, "closed pull requests have no update action");
		review.PullRequest.State = application::github_pull_request_state::open;
		review.PullRequest.HeadRepository.reset();
		expect(!project().UpdateFromTarget, "a deleted head repository has no update action");
		review.PullRequest.HeadRepository = core::repository_locator{ "fork-owner", "fork-repo" };
		review.Account                    = core::github_account_id{ };
		expect(!project().UpdateFromTarget, "the action requires an authenticated account");
	}

	/// [[BPR-2329]]. Auto-merge's line and offer: shown when the repository
	/// allows it, offered as the core decides when the connection can change
	/// it, and moved in place by the viewer's own change.
	void test_auto_merge_is_shown_and_offered()
	{
		auto review                    = snapshot();
		review.Merge.Availability      = application::github_observation_availability::available;
		review.Merge.Assessment        = application::github_merge_assessment::blocked;
		review.Merge.AutoMerge         = false;
		review.Merge.AutoMergeSettings = application::github_auto_merge_settings{ .Allowed = true, .MergeCommit = false, .Squash = true, .Rebase = true, .ViewerCanEnable = true, .ViewerCanDisable = false };
		auto context                   = application::overview_context{ };
		auto off                       = application::project_pull_request_overview(review, context);
		expect(off.AutoMerge && off.AutoMerge->Line == "Auto-merge is off." && !off.AutoMerge->Offer.Change, "off is said; without the connection's capability nothing is offered");
		context.AutoMergeControl = true;
		off                      = application::project_pull_request_overview(review, context);
		expect(off.AutoMerge->Offer.Change == core::auto_merge_change::enable && off.AutoMerge->Offer.Methods == std::vector{ core::merge_method::squash, core::merge_method::rebase },
			   "with it, Enable with the methods the repository allows");

		review.Merge.AutoMerge                           = true;
		review.Merge.AutoMergeRequest                    = application::github_auto_merge_request{ .Method = application::github_merge_method::squash, .EnabledBy = "fixture-author" };
		review.Merge.AutoMergeSettings->ViewerCanDisable = true;
		const auto on                                    = application::project_pull_request_overview(review, context);
		expect(on.AutoMerge->Enabled && on.AutoMerge->Line == "Auto-merge is enabled (squash) by fixture-author: GitHub merges it once every requirement is met." && on.AutoMerge->Offer.Change == core::auto_merge_change::disable
				   && on.MergeNotes.empty(),
			   "on: its line replaces the note, and Disable is offered");

		review.Merge.AutoMergeSettings->Allowed = false;
		expect(!application::project_pull_request_overview(review, context).AutoMerge, "a repository that does not allow auto-merge shows no line and no control");
		review.Merge.AutoMergeSettings.reset();
		const auto unknown = application::project_pull_request_overview(review, context);
		expect(!unknown.AutoMerge && unknown.MergeNotes.size() == 1U && unknown.MergeNotes.front().starts_with("Auto-merge is enabled (squash)"), "a read without the settings keeps the note alone");

		// The viewer's own change, in place, as projecting would decide.
		review.Merge.AutoMerge = false;
		review.Merge.AutoMergeRequest.reset();
		review.Merge.AutoMergeSettings = application::github_auto_merge_settings{ .Allowed = true, .Squash = true, .ViewerCanEnable = true };
		auto       moved               = application::project_pull_request_overview(review, context);
		const auto pending             = core::projected_auto_merge{ .Enabled = true, .Pending = true, .Method = core::merge_method::squash };
		expect(application::apply_auto_merge_state(moved, review, pending, true) && moved.AutoMerge->Pending && moved.AutoMerge->Enabled && !moved.AutoMerge->Offer.Change
				   && moved.AutoMerge->Line.ends_with("Waiting for GitHub."),
			   "an enable asked is shown at once, waiting, with nothing more offered");
		context.ProjectedAutoMerge = pending;
		expect(moved == application::project_pull_request_overview(review, context), "and that is the projection");
		const auto answered = core::projected_auto_merge{ .Enabled = true, .Method = core::merge_method::squash };
		expect(application::apply_auto_merge_state(moved, review, answered, true) && moved.AutoMerge->Offer.Change == core::auto_merge_change::disable
				   && moved.AutoMerge->Line.starts_with("Auto-merge is enabled (squash)"),
			   "answered, Disable is offered before a read agrees");
		expect(!application::apply_auto_merge_state(moved, review, answered, true), "the same state changes nothing");
	}

	/// [[BPR-1589]]. The Status drawer's role and attention, from the snapshot.
	void test_status_leads_with_my_role_and_what_needs_attention()
	{
		using kind  = core::review_role_kind;
		auto review = snapshot();
		auto plain  = application::project_pull_request_overview(review, { });
		expect(plain.Status.Roles.ViewerKnown && plain.Status.Roles.Roles.size() == 1U && plain.Status.Roles.Roles.front().Kind == kind::reviewed
				   && plain.Status.Roles.Roles.front().Review == core::my_review_state::changes_requested,
			   "my latest submitted review is my role when nothing else applies");
		expect(plain.Status.Attention.empty() && plain.SinceLastReview.RepliesToMe == 2U,
			   "nothing in the read needs me: the replies to my thread are counted, and whether they still wait is the conversation's to say");

		review.PullRequest.Body = "Fixes three crashes. cc @Mike";
		auto direct             = application::github_review_request_record{ };
		direct.Login            = "mike";
		direct.Kind             = application::github_requested_actor_kind::user;
		direct.AsCodeOwner      = true;
		auto team               = application::github_review_request_record{ };
		team.Organization       = "EpicGames";
		team.Login              = "render";
		team.Kind               = application::github_requested_actor_kind::team;
		team.AsCodeOwner        = true;
		review.ReviewRequests   = { direct, team };
		expect(application::requested_reviewer_logins(review) == std::vector<std::string>{ "mike", "EpicGames/render" }, "People preserves the team namespace for observation and removal");
		auto overlay                    = application::overview_context{ };
		overlay.ProjectedReviewRequests = { { .Login = "epicgames/RENDER", .Pending = true, .Removed = true } };
		const auto removing             = application::project_pull_request_overview(review, overlay);
		expect(removing.ReviewRequests.size() == 2U && removing.ReviewRequests.back().Team && removing.ReviewRequests.back().Removing, "the observed team remains in place, marked removing");
		overlay.ProjectedReviewRequests.front().Pending = false;
		const auto removed                              = application::project_pull_request_overview(review, overlay);
		expect(removed.ReviewRequests.size() == 1U && removed.ReviewRequests.front().Name == "mike", "the confirmed removal hides just the team");
		review.Reviews.push_back({ .Author = actor("mike", 1U), .State = application::github_review_state::pending });
		review.Merge.Availability = application::github_observation_availability::available;
		review.Merge.Assessment   = application::github_merge_assessment::conflicts;
		review.Checks.push_back({ .Check = application::github_check_id{ "a" }, .Name = "build-linux", .Status = application::github_check_status::completed, .Conclusion = application::github_check_conclusion::failure });
		review.Checks.push_back({ .Check = application::github_check_id{ "b" }, .Name = "lint-strict", .Status = application::github_check_status::completed, .Conclusion = application::github_check_conclusion::failure });
		const auto busy  = application::project_pull_request_overview(review, { });
		auto       roles = std::vector<core::review_role_kind>{ };
		for (const auto& role : busy.Status.Roles.Roles) {
			roles.push_back(role.Kind);
		}
		expect(roles == std::vector{ kind::requested, kind::team_requested, kind::reviewed, kind::mentioned } && busy.Status.Roles.Roles[0].CodeOwner
				   && busy.Status.Roles.Roles[1].Teams == std::vector<std::string>{ "EpicGames/render" } && busy.Status.Roles.Roles[1].Membership == core::team_membership::unknown
				   && busy.Status.Roles.Roles[2].Review == core::my_review_state::changes_requested && busy.Status.Roles.Roles[3].Mention == core::mention_place::description,
			   "several roles at once, strongest first; a pending review is not my latest; team membership is not observed");
		const auto& attention = busy.Status.Attention;
		expect(attention.size() == 3U && attention[0].Kind == core::status_attention_kind::conflicts && attention[1].Kind == core::status_attention_kind::failed_checks
				   && attention[1].Names == std::vector<std::string>{ "build-linux", "lint-strict" } && attention[2].Kind == core::status_attention_kind::waiting_on
				   && attention[2].Names == std::vector<std::string>{ "EpicGames/render" },
			   "conflicts, each failed check once, the team waited on without me");
		expect(std::ranges::none_of(busy.Status.OpenConditions, [](const std::string& aCondition) { return aCondition.find(" failed") != std::string::npos; })
				   && std::ranges::count_if(busy.MergeConditions, [](const std::string& aCondition) { return aCondition.find(" failed") != std::string::npos; }) == 2,
			   "Merge's other conditions leave the failures to the attention list");

		review.Viewer     = actor("jiayin", 2U);
		const auto author = application::project_pull_request_overview(review, { });
		expect(!author.Status.Roles.Roles.empty() && author.Status.Roles.Roles.front().Kind == core::review_role_kind::author, "the author leads with authorship");

		// [[BPR-1589]] v002. GitHub's membership answer decides the team role.
		review.Viewer                = actor("mike", 1U);
		review.ViewerTeamMemberships = { { .Team = "EpicGames/render", .Membership = application::github_team_membership::member } };
		const auto member            = application::project_pull_request_overview(review, { });
		expect(member.Status.Roles.Roles.size() > 1U && member.Status.Roles.Roles[1].Kind == core::review_role_kind::team_requested && member.Status.Roles.Roles[1].Membership == core::team_membership::member,
			   "a team GitHub says I am in is my team's request");
		review.ViewerTeamMemberships = { { .Team = "epicgames/RENDER", .Membership = application::github_team_membership::not_member } };
		const auto outsider          = application::project_pull_request_overview(review, { });
		expect(std::ranges::none_of(outsider.Status.Roles.Roles, [](const core::review_role& aRole) { return aRole.Kind == core::review_role_kind::team_requested; }),
			   "a team GitHub says I am not in, matched without regard to case, is no role");
		review.ViewerTeamMemberships = { { .Team = "EpicGames/render", .Membership = application::github_team_membership::needs_read_org } };
		const auto scoped            = application::project_pull_request_overview(review, { });
		expect(scoped.Status.Roles.Roles.size() > 1U && scoped.Status.Roles.Roles[1].Membership == core::team_membership::unknown && scoped.Status.Roles.Roles[1].Reason == core::team_membership_reason::needs_read_org,
			   "a sign-in without read:org leaves the team named, with the reason");
		review.ViewerTeamMemberships.clear();
		review.Viewer        = actor("observer", 9U);
		const auto bystander = application::project_pull_request_overview(review, { });
		expect(bystander.Status.Roles.ViewerKnown && bystander.Status.Roles.Roles.size() == 1U && bystander.Status.Roles.Roles.front().Kind == kind::team_requested,
			   "an unobserved team membership is the only role a bystander may have");
		review.ReviewRequests.pop_back();
		expect(application::project_pull_request_overview(review, { }).Status.Roles.Roles.empty(), "no role at all");

		review.Viewer = { };
		expect(!application::project_pull_request_overview(review, { }).Status.Roles.ViewerKnown, "an unknown viewer is told nothing");
	}

	// [[BPR-1849]]. A review request the viewer asked for is in People and
	// the status at once; moving it in place decides what projecting the
	// whole overview with it would.
	void test_a_requested_reviewer_moves_people_as_a_projection_would()
	{
		auto review                       = snapshot();
		review.ReviewRequestsAvailability = application::github_observation_availability::available;
		auto known                        = application::github_review_request_record{ };
		known.Login                       = "rui";
		known.Kind                        = application::github_requested_actor_kind::user;
		review.ReviewRequests             = { known };
		expect(application::requested_reviewer_logins(review) == std::vector<std::string>{ "rui" }, "the read's user requests are its logins");

		const auto read                 = application::project_pull_request_overview(review, { });
		const auto pending              = std::vector<core::projected_reviewer_request>{ { .Login = "ana", .Pending = true } };
		auto       context              = application::overview_context{ };
		context.ProjectedReviewRequests = pending;
		const auto projected            = application::project_pull_request_overview(review, context);
		expect(projected.ReviewRequests.size() == 2U && projected.ReviewRequests.back().Name == "ana" && projected.ReviewRequests.back().Pending
				   && !projected.ReviewRequests.front().Pending,
			   "the asked request follows the read's, pending");
		const auto waiting = std::ranges::find(projected.Status.Attention, core::status_attention_kind::waiting_on, &core::status_attention::Kind);
		expect(waiting != projected.Status.Attention.end() && waiting->Names == std::vector<std::string>{ "rui", "ana" }, "the status waits on them too");

		auto moved = read;
		expect(application::apply_review_requests(moved, review, pending) && moved == projected, "moved in place, it is the projection");
		expect(!application::apply_review_requests(moved, review, pending) && moved == projected, "the same requests change nothing");
		const auto confirmed = std::vector<core::projected_reviewer_request>{ { .Login = "ana", .Pending = false } };
		expect(application::apply_review_requests(moved, review, confirmed) && !moved.ReviewRequests.back().Pending, "GitHub's answer confirms the row");
		expect(application::apply_review_requests(moved, review, { }) && moved == read, "a withdrawn request leaves the read's roster");

		// A read without the roster says the list is partial, not empty.
		review.ReviewRequests.clear();
		review.ReviewRequestsAvailability = application::github_observation_availability::failed;
		auto partial                      = application::project_pull_request_overview(review, { });
		expect(partial.ReviewRequests.empty() && partial.ReviewRequestsNote.starts_with("Review requests unavailable"), "an unread roster is unavailable");
		expect(application::apply_review_requests(partial, review, pending) && partial.ReviewRequests.size() == 1U
				   && partial.ReviewRequestsNote.starts_with("Code owners and the complete list unavailable"),
			   "the asked request is shown and the list still says it is partial");
	}

	// [[BPR-1852]]. The viewer's own draft-state change is in the overview at
	// once; moving it in place decides what projecting the whole overview
	// with it would, the merge assessment included.
	void test_a_draft_state_change_moves_the_overview_as_a_projection_would()
	{
		auto review               = snapshot();
		review.PullRequest.Draft  = true;
		review.Merge.Availability = application::github_observation_availability::available;
		review.Merge.Assessment   = application::github_merge_assessment::draft;
		const auto read           = application::project_pull_request_overview(review, { });
		expect(read.Draft && !read.DraftPending && read.MergeState == "Draft" && read.RequirementDetails.starts_with("Merging is blocked while this pull request is a draft"),
			   "a draft's merge is blocked as a draft's");

		auto context           = application::overview_context{ };
		context.ProjectedDraft = core::projected_draft_state{ .Draft = false, .Pending = true };
		const auto projected   = application::project_pull_request_overview(review, context);
		expect(!projected.Draft && projected.DraftPending && projected.MergeState == "Merge state unknown"
				   && projected.RequirementDetails.starts_with("GitHub is checking merge requirements"),
			   "made ready, it is no longer a draft and GitHub assesses it afresh");

		auto moved = read;
		expect(application::apply_draft_state(moved, review, context.ProjectedDraft) && moved == projected, "moved in place, it is the projection");
		expect(!application::apply_draft_state(moved, review, context.ProjectedDraft), "the same state changes nothing");
		expect(application::apply_draft_state(moved, review, core::projected_draft_state{ .Draft = false }) && !moved.DraftPending, "GitHub's answer confirms it");
		expect(application::apply_draft_state(moved, review, std::nullopt) && moved == read, "a withdrawn change leaves the read's state");

		// Converted to a draft, a mergeable pull request is a draft's.
		review.PullRequest.Draft = false;
		review.Merge.Assessment  = application::github_merge_assessment::clean;
		auto ready               = application::project_pull_request_overview(review, { });
		expect(application::apply_draft_state(ready, review, core::projected_draft_state{ .Draft = true, .Pending = true }) && ready.Draft && ready.MergeState == "Draft",
			   "converted, it is blocked as a draft");
		context.ProjectedDraft = core::projected_draft_state{ .Draft = true, .Pending = true };
		expect(ready == application::project_pull_request_overview(review, context), "and that is the projection");
	}

} // namespace

auto main() -> int
{
	test_merge_evidence_boundaries();
	test_merge_names_the_conflict_and_what_else_blocks();
	test_update_from_target_requires_the_current_author();
	test_auto_merge_is_shown_and_offered();
	test_status_leads_with_my_role_and_what_needs_attention();
	test_a_requested_reviewer_moves_people_as_a_projection_would();
	test_a_draft_state_change_moves_the_overview_as_a_projection_would();
	test_history_header_matches_complete_projection();
	test_receipt_readoption_keeps_exact_current_paths();
	test_a_resolution_moves_the_counts_as_a_projection_would();
	test_receipt_updates_match_a_complete_projection();
	test_an_accepted_file_shows_accepted_and_counts_as_done();
	test_first_visit_starts_at_the_first_file();
	test_continue_lands_on_the_first_changed_then_unread_file();
	test_comment_groups_stand_in_for_threads_when_signed_out();
	test_epoch_row_ledger_keeps_the_published_rows();
	std::cout << "pull-request-overview-tests:pass\n";
	return EXIT_SUCCESS;
}
