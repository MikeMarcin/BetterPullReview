#ifndef BPR_SRC_APPLICATION_INCLUDE_BPR_APPLICATION_PULL_REQUEST_OVERVIEW_HPP
#define BPR_SRC_APPLICATION_INCLUDE_BPR_APPLICATION_PULL_REQUEST_OVERVIEW_HPP

#include "bpr/application/commit_filter_projection.hpp"
#include "bpr/application/epoch_projection.hpp"
#include "bpr/application/github_read_model.hpp"
#include "bpr/application/overview_checks_projection.hpp"
#include "bpr/application/overview_status_sections.hpp"
#include "bpr/application/review_ledger_port.hpp"
#include "bpr/core/auto_merge.hpp"
#include "bpr/core/check_failure.hpp"
#include "bpr/core/draft_state.hpp"
#include "bpr/core/epoch_model.hpp"
#include "bpr/core/file_progress_mark.hpp"
#include "bpr/core/review_ledger.hpp"
#include "bpr/core/review_role.hpp"
#include "bpr/core/reviewer_request.hpp"

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <span>
#include <string>
#include <utility>
#include <vector>

namespace bpr::application {
	/// \brief What GitHub did to a file in the pull request.
	enum class overview_file_operation : std::uint8_t {
		added,
		modified,
		removed,
		renamed,
		copied,
		type_changed,
		unchanged,
	};

	/// \brief Whether a file changed since my last review.
	///
	/// \details `unknown` is an honest answer: the pull request moved since
	/// my last review, and the set of files that moved with it has not been
	/// resolved. It is never rendered as "unchanged".
	enum class overview_change_since_review : std::uint8_t {
		unknown,
		unchanged,
		changed,
		/// The file did not exist at my last review.
		added,
	};

	/// \brief One file row of the overview's table.
	struct overview_file_row
	{
		std::string                Path;
		std::optional<std::string> PreviousPath;
		/// The folder the row is grouped under, empty at the root.
		std::string                  Folder;
		std::string                  Name;
		overview_file_operation      Operation = overview_file_operation::modified;
		std::uint64_t                Additions = 0U;
		std::uint64_t                Deletions = 0U;
		overview_change_since_review Changed   = overview_change_since_review::unchanged;
		/// My read state, absent when the ledger holds no receipt for the file.
		std::optional<core::file_read_state> Read;
		/// [[BPR-1339]]. The one mark the row shows, `core::progress_mark` of
		/// the receipt: accepted is stronger than read, seen and unread. Absent
		/// with no receipt.
		std::optional<core::file_progress_mark> Mark;
		std::size_t                             ThreadCount           = 0U;
		std::size_t                             UnresolvedThreadCount = 0U;
		/// Unread posts on the file; absent until the ledger keeps post read
		/// state ([[BPR-0648]]).
		std::optional<std::size_t> UnreadCount;

		auto operator<=>(const overview_file_row&) const = default;
	};

	/// [[BPR-1895]]. Read-only results while merge requirements are still loading.
	[[nodiscard]] auto project_loading_overview_checks(const github_pull_request_record&       aPullRequest,
													   const std::vector<github_check_record>& aChecks, github_collection_availability aRuns,
													   github_collection_availability aStatuses) -> overview_checks_projection;

	/// \brief RFC-BPR-0119 ([[BPR-2080]]). One failed check of the head as
	/// a check question reads it, by its Overview row identity.
	struct failed_check
	{
		std::string               Identity;
		core::check_failure_input Input;

		auto operator<=>(const failed_check&) const = default;
	};
	/// \brief The snapshot's failed, timed-out, cancelled and
	/// action-required checks, in the Overview's order: exactly the rows
	/// that offer Ask why it failed.
	[[nodiscard]] auto failed_checks(const github_pull_request_snapshot& aSnapshot) -> std::vector<failed_check>;

	[[nodiscard]] auto project_loading_overview_people(const github_pull_request_snapshot& aPeople) -> overview_people_projection;
	[[nodiscard]] auto project_loading_overview_merge(const github_merge_observation& aMerge) -> overview_merge_projection;

	/// \brief What happened since my last review.
	///
	/// \details Every count that the inputs cannot answer is absent rather
	/// than zero: an absent count reads as "not known", a zero as "none".
	struct overview_since_last_review
	{
		/// False while the ledger names no last-reviewed head.
		bool Known = false;
		/// When the update I last reviewed was observed, if it is retained.
		std::optional<core::observed_utc_milliseconds> ReviewedAt;
		/// Updates after the one I last reviewed; absent when that update is
		/// not among the retained rows.
		std::optional<std::size_t> Uploads;
		/// Files that changed since; absent until the change set is resolved.
		std::optional<std::size_t> FilesChanged;
		/// Posts since; absent because the read model carries no post times.
		std::optional<std::size_t> NewComments;
		/// Replies to posts of mine, over the whole pull request.
		std::size_t RepliesToMe = 0U;
		/// Threads I started that are not resolved.
		std::size_t MyUnresolvedThreads = 0U;

		auto operator<=>(const overview_since_last_review&) const = default;
	};

	/// Header facts supplied by retained epoch history, independent of files.
	struct overview_history_update
	{
		bool                                           Known = false;
		std::optional<core::observed_utc_milliseconds> ReviewedAt;
		std::optional<std::size_t>                     Uploads;
		auto                                           operator<=>(const overview_history_update&) const = default;
	};

	[[nodiscard]] auto project_overview_history(std::span<const epoch_row_projection>      aUpdates,
												const std::optional<core::git_commit_oid>& aReviewed) -> overview_history_update;

	/// Readiness of one independent local input, not of the GitHub snapshot.
	enum class overview_readiness : std::uint8_t { ready,
												   loading,
												   unavailable };

	struct overview_review_progress
	{
		/// [[BPR-1339]]. Files read or accepted (`core::progress_done`).
		std::size_t FilesRead  = 0U;
		std::size_t FilesTotal = 0U;
		/// RFC-BPR-0127. My Local comments on this pull request.
		std::size_t                PrivateNotes = 0U;
		std::optional<std::size_t> DraftedComments;
		overview_readiness         FilesReadiness = overview_readiness::ready;
		overview_readiness         NotesReadiness = overview_readiness::ready;

		auto operator<=>(const overview_review_progress&) const = default;
	};

	/// \brief [[BPR-1589]]. What the Status drawer leads with (RFC-BPR-0085 D7).
	///
	/// \details My roles, strongest first, and what needs attention, as the
	/// core decided them from the accepted snapshot. Each failed check is named
	/// once, in `Attention`; `OpenConditions` are Merge's other conditions, so
	/// the drawer's details never name a failure a second time.
	struct overview_status
	{
		/// My login, empty when the viewer is not known.
		std::string                         Viewer;
		core::review_roles                  Roles;
		std::vector<core::status_attention> Attention;
		std::vector<std::string>            OpenConditions;

		auto operator<=>(const overview_status&) const = default;
	};

	/// \brief [[BPR-2327]]. A conflict with the base, as Merge shows it.
	struct overview_merge_conflict
	{
		std::string Base;
		/// The conflicting paths, when a local merge check supplied them;
		/// absent when nothing did. GitHub's API does not report them.
		std::optional<std::vector<std::string>> Files;
		/// Lines to resolve it from a terminal, ready to copy.
		std::string CommandHint;

		auto operator<=>(const overview_merge_conflict&) const = default;
	};

	/// \brief [[BPR-2329]]. Auto-merge as Merge shows it and what it offers.
	struct overview_auto_merge
	{
		bool Enabled = false;
		/// The viewer's change is shown and GitHub has not answered yet.
		bool        Pending = false;
		std::string Line;
		/// Empty when the connection cannot change auto-merge.
		core::auto_merge_offer Offer;

		auto operator<=>(const overview_auto_merge&) const = default;
	};

	/// \brief Which one action the overview offers.
	enum class overview_entry_kind : std::uint8_t {
		/// First visit: nothing read, no last review.
		start_review,
		continue_review,
	};

	/// \brief RFC-BPR-0028's overview: what changed and who has signed off.
	///
	/// \details [[BPR-0647]]. Everything here is decided from projections the
	/// host already holds: the accepted snapshot, the private ledger's
	/// receipts and notes, and the retained update rows. The Qt page draws it
	/// and asks for nothing else; where the inputs cannot answer, the field
	/// says so instead of guessing.
	struct pull_request_overview_projection
	{
		std::string               Owner;
		std::string               RepositoryName;
		core::pull_request_number Number{ };
		std::string               Title;
		std::string               Body;
		std::string               AuthorLogin;
		std::string               BaseRef;
		std::string               HeadRef;
		github_pull_request_state State = github_pull_request_state::open;
		bool                      Draft = false;
		/// [[BPR-1852]]. `Draft` is the viewer's own change, shown before GitHub
		/// has answered it.
		bool        DraftPending        = false;
		std::size_t CommitCount         = 0U;
		std::size_t ReturnedCommitCount = 0U;
		/// Rows in folder order, ready to be grouped by `Folder`.
		std::vector<overview_file_row>    Files;
		std::vector<overview_participant> Participants;
		overview_since_last_review        SinceLastReview;
		overview_check_summary            Checks;
		std::vector<overview_check_row>   CheckRows;
		bool                              ChecksComplete = true;
		std::string                       ChecksNote;
		/// [[BPR-1405]]. The assessment in a word or two, then one short line
		/// per unmet condition. The evidence limits live in the details.
		std::string              MergeState;
		overview_merge_tone      MergeTone = overview_merge_tone::unknown;
		std::vector<std::string> MergeConditions;
		/// [[BPR-2327]]. Present while GitHub assesses a conflict.
		std::optional<overview_merge_conflict> MergeConflict;
		/// The accepted snapshot the author's update action was offered for.
		std::optional<core::provider_snapshot_id> UpdateFromTarget;
		bool                                      SuggestUpdateFromTarget = false;
		/// [[BPR-2327]]. The context's conflicting paths, kept so a conflict
		/// that returns in place lists them again.
		std::optional<std::vector<std::string>> ConflictingPaths;
		/// [[BPR-2327]]. Auto-merge and the merge queue, one line each, apart
		/// from what blocks the merge.
		std::vector<std::string> MergeNotes;
		/// [[BPR-2329]]. Present when the read says the repository allows
		/// auto-merge; its line then replaces the note above.
		std::optional<overview_auto_merge>   AutoMerge;
		std::vector<overview_review_request> ReviewRequests;
		/// Why the roster is partial or last known; empty when it is complete,
		/// so an empty complete roster says nothing.
		std::string              ReviewRequestsNote;
		std::string              RequirementDetails;
		overview_review_progress Progress;
		overview_entry_kind      Entry = overview_entry_kind::start_review;
		/// Where the one action lands: the first unseen change's file.
		std::optional<std::string> EntryPath;
		/// [[BPR-1589]]. My role and what needs attention.
		overview_status Status;
		/// RFC-BPR-0089. While files are left out of the review (`Files`), the
		/// comparison's own count, so every count says it is filtered.
		std::optional<std::size_t> CommitFilterComparisonFiles;
		/// RFC-BPR-0089 M2. Why files are left out: the commit filter, the
		/// file filters (how many files they hide), and generated files set
		/// aside (how many).
		bool        FilteredByCommits = false;
		std::size_t FileFilteredFiles = 0U;
		std::size_t GeneratedFiles    = 0U;
		/// [[BPR-1692]]. Whether the head's `.gitattributes` were read for
		/// `linguist-generated`, or why not, so the heading can say so.
		generated_attributes_read  GeneratedAttributes = generated_attributes_read::pending;
		std::optional<std::string> GeneratedAttributesExceeded;

		auto operator<=>(const pull_request_overview_projection&) const = default;
	};

	/// \brief The ledger and history the overview is decided against.
	struct overview_context
	{
		/// The window has its authenticated review and Agent action composed.
		bool UpdateFromTargetAvailable = false;
		/// Receipts for any of the pull request's files, keyed by the
		/// identity `core::file_identity_of` gives their path.
		std::vector<core::file_receipt>           Receipts;
		std::optional<private_ledger_observation> Private;
		/// The retained update rows, in any order.
		std::vector<epoch_row_projection> Updates;
		/// The accepted revision's head, when the epoch host has one.
		std::optional<core::git_commit_oid> Head;
		/// Paths changed between my last review and the head, when resolved.
		std::optional<std::vector<std::string>> ChangedSinceReviewPaths;
		/// [[BPR-2327]]. The paths a local merge check found conflicting, when
		/// one ran. [[BPR-2328]]: the composition supplies them from
		/// `epoch_application_host::resolve_merge_conflicts` while GitHub
		/// reports a conflict and the cache holds both sides.
		std::optional<std::vector<std::string>> ConflictingPaths;
		std::optional<std::size_t>              DraftedComments;
		/// [[BPR-1841]]. Threads whose resolution the viewer changed since the
		/// read, by GitHub thread id, with the state the core projects. The
		/// overview counts them so; the read's value stands for the rest.
		std::map<std::string, bool, std::less<>> ProjectedResolutions;
		/// [[BPR-1849]]. Review requests the viewer asked for that the read
		/// does not list (`core::project_reviewer_requests`). People and the
		/// status count them with the read's.
		std::vector<core::projected_reviewer_request> ProjectedReviewRequests;
		/// [[BPR-1852]]. The draft state the core projects over the read while
		/// the viewer's own change is held (`core::project_draft_state`); none
		/// leaves the read's.
		std::optional<core::projected_draft_state> ProjectedDraft;
		/// [[BPR-2329]]. The auto-merge state the core projects over the read
		/// while the viewer's own change is held; none leaves the read's.
		std::optional<core::projected_auto_merge> ProjectedAutoMerge;
		/// [[BPR-2329]]. The connection in use can change auto-merge.
		bool AutoMergeControl = false;
		/// [[BPR-1898]]. Composition supplies the local load outcomes separately.
		overview_readiness ReceiptsReadiness = overview_readiness::ready;
		overview_readiness PrivateReadiness  = overview_readiness::ready;
	};

	/// \brief Decides the overview from the snapshot and the context.
	/// Whether this accepted read names an open PR by its viewer and a head repository.
	[[nodiscard]] auto can_update_from_target(const github_pull_request_snapshot& aSnapshot) noexcept -> bool;

	[[nodiscard]] auto project_pull_request_overview(
		const github_pull_request_snapshot& aSnapshot,
		const overview_context&             aContext)
		-> pull_request_overview_projection;

	/// \brief [[BPR-2221]]. The files the overview counts done (read, or
	/// accepted), in its order: the files I have marked reviewed.
	[[nodiscard]] auto overview_done_files(const pull_request_overview_projection& aProjection) -> std::vector<std::string>;

	/// \brief [[BPR-1841]]. One thread shown resolved as `aResolved` after
	/// the overview counted it as `aShownResolved`: its file's unresolved
	/// count and my unresolved threads move as projecting again with that
	/// state would move them, and nothing else is visited.
	/// \returns Whether the overview changed.
	[[nodiscard]] auto apply_thread_resolution(pull_request_overview_projection&   aProjection,
											   const github_pull_request_snapshot& aSnapshot,
											   const github_review_thread_record&  aThread,
											   bool                                aShownResolved,
											   bool                                aResolved) -> bool;

	/// \brief [[BPR-1849]]. The logins the read lists with an open review
	/// request, as `core::observe_reviewer_requests` and
	/// `core::project_reviewer_requests` take them.
	[[nodiscard]] auto requested_reviewer_logins(const github_pull_request_snapshot& aSnapshot) -> std::vector<std::string>;

	/// \brief [[BPR-1849]]. The review requests, their note and the status
	/// decided again for `aProjected` over the read, as projecting the whole
	/// overview with them would decide; nothing else is visited.
	/// \returns Whether the overview changed.
	[[nodiscard]] auto apply_review_requests(pull_request_overview_projection&                    aProjection,
											 const github_pull_request_snapshot&                  aSnapshot,
											 const std::vector<core::projected_reviewer_request>& aProjected) -> bool;

	/// \brief [[BPR-1852]]. The draft state and the merge assessment that
	/// follows from it decided again for `aProjected` over the read, as
	/// projecting the whole overview with it would decide; nothing else is
	/// visited.
	/// \returns Whether the overview changed.
	[[nodiscard]] auto apply_draft_state(pull_request_overview_projection&          aProjection,
										 const github_pull_request_snapshot&        aSnapshot,
										 std::optional<core::projected_draft_state> aProjected) -> bool;

	/// \brief [[BPR-2329]]. Auto-merge decided again for `aProjected` over
	/// the read, as projecting the whole overview with it would decide;
	/// nothing else is visited.
	/// \returns Whether the overview changed.
	[[nodiscard]] auto apply_auto_merge_state(pull_request_overview_projection&         aProjection,
											  const github_pull_request_snapshot&       aSnapshot,
											  std::optional<core::projected_auto_merge> aProjected,
											  bool                                      aControl) -> bool;

	/// \brief What one or more durable receipt changes did to a published overview.
	///
	/// \details [[BPR-0972]]. The changed rows carry their new read state and
	/// mark ([[BPR-1339]]); the progress and the one action are the overview's
	/// new values. Nothing else in the overview is a function of receipts.
	struct overview_receipt_update
	{
		std::vector<overview_file_row> Rows;
		overview_review_progress       Progress;
		overview_entry_kind            Entry = overview_entry_kind::start_review;
		std::optional<std::string>     EntryPath;

		auto operator<=>(const overview_receipt_update&) const = default;
	};

	/// \brief Applies receipt changes to a published overview one file at a time.
	///
	/// \details [[BPR-0972]]. `adopt` indexes a complete projection once, in
	/// O(N log N). `apply` then answers each changed receipt with a binary
	/// search and keeps the rows not yet done ordered, so the first such file
	/// is known without walking the files. It decides exactly what
	/// `project_pull_request_overview` decides for the same inputs; a file it
	/// was not given refuses the update, and the caller projects again.
	class overview_receipt_index final
	{
	public:
		/// \brief Indexes a projection built with `aReceipts` and a known or
		/// absent last-reviewed head.
		void adopt(const pull_request_overview_projection& aProjection,
				   bool                                    aLastReviewedKnown,
				   bool                                    aAnyReceipt);

		/// \brief Forgets the adopted projection, keeping only its paths'
		/// identities for the next one.
		void clear() noexcept;

		/// \brief Applies durable receipts to the adopted projection.
		/// \returns The changed rows and new summary, or nothing when a receipt
		/// names a file the projection does not hold.
		[[nodiscard]] auto apply(pull_request_overview_projection&   aProjection,
								 std::span<const core::file_receipt> aReceipts)
			-> std::optional<overview_receipt_update>;

	private:
		/// Exact current row paths bound the reusable identity index.
		std::vector<std::string>                                 Paths;
		std::vector<std::pair<core::file_identity, std::size_t>> Rows;
		/// Rows not yet done: neither read nor accepted ([[BPR-1339]]).
		std::set<std::size_t>      NotDone;
		std::optional<std::size_t> FirstChanged;
		bool                       Adopted           = false;
		bool                       LastReviewedKnown = false;
		bool                       AnyReceipt        = false;
	};

	/// \brief Retains the update rows the epoch host publishes.
	///
	/// \details The host publishes its catalog as a stream of row changes;
	/// this keeps the same rows the review-history model keeps, so the
	/// overview counts the updates the epoch line shows.
	class epoch_row_ledger final
	{
	public:
		void               apply(const epoch_catalog_projection& aProjection);
		void               clear();
		[[nodiscard]] auto rows() const noexcept
			-> const std::vector<epoch_row_projection>&;

	private:
		std::optional<core::epoch_catalog_identity> Catalog;
		std::vector<epoch_row_projection>           Rows;
	};
} // namespace bpr::application

#endif
