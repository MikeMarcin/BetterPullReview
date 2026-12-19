#ifndef BPR_SRC_APPLICATION_INCLUDE_BPR_APPLICATION_WORKBENCH_RUNTIME_PORTS_HPP
#define BPR_SRC_APPLICATION_INCLUDE_BPR_APPLICATION_WORKBENCH_RUNTIME_PORTS_HPP

#include "bpr/application/home_view_state.hpp"
#include "bpr/core/agent_wrapper.hpp"
#include "bpr/core/discuss_bar.hpp"
#include "bpr/core/feedback_label_columns.hpp"
#include "bpr/core/filtered_comment.hpp"
#include "bpr/core/generated_files.hpp"
#include "bpr/core/github_model.hpp"
#include "bpr/core/profile_window.hpp"
#include "bpr/core/review_preparation.hpp"
#include "bpr/core/review_queue_attention.hpp"
#include "bpr/core/review_submission.hpp"
#include "bpr/core/view_filter_memory.hpp"
#include "bpr/core/workbench_interaction.hpp"

#include <compare>
#include <cstddef>
#include <cstdint>
#include <expected>
#include <filesystem>
#include <functional>
#include <optional>
#include <span>
#include <stop_token>
#include <string>
#include <utility>
#include <vector>

namespace bpr::application {
	class epoch_application_host;

	inline constexpr std::size_t   maximum_workbench_actionable_files     = 262'144U;
	inline constexpr std::size_t   maximum_workbench_outstanding_requests = 64U;
	inline constexpr std::uint32_t minimum_workbench_drawer_width         = 64U;
	inline constexpr std::uint32_t maximum_workbench_drawer_width         = 4'096U;

	/// \brief Describes the workbench host limits record.
	///
	/// \details `ActionableFiles` bounds the ordered actionable set the host will
	/// retain for one workbench, `OutstandingRequests` bounds concurrently
	/// submitted effect work, and `DrawerWidth` is the largest drawer width the
	/// host will retain or persist.
	struct workbench_host_limits
	{
		std::size_t   ActionableFiles     = 4'096U;
		std::size_t   OutstandingRequests = 8U;
		std::uint32_t DrawerWidth         = 1'024U;

		auto operator<=>(const workbench_host_limits&) const = default;
	};

	/// \brief Checks whether the supplied value satisfies its contract.
	[[nodiscard]] constexpr auto valid(
		const workbench_host_limits& aLimits) noexcept -> bool
	{
		return aLimits.ActionableFiles > 0U
			&& aLimits.ActionableFiles <= maximum_workbench_actionable_files
			&& aLimits.OutstandingRequests > 0U
			&& aLimits.OutstandingRequests <= maximum_workbench_outstanding_requests
			&& aLimits.DrawerWidth >= minimum_workbench_drawer_width
			&& aLimits.DrawerWidth <= maximum_workbench_drawer_width;
	}

	enum class workbench_file_content_kind : std::uint8_t {
		unknown,
		text,
		binary,
	};

	/// \brief Retains the provider-free change fact attached to one file row.
	enum class workbench_file_change_kind : std::uint8_t {
		uninitialized,
		added,
		modified,
		removed,
		renamed,
		copied,
		type_changed,
		unchanged,
	};

	/// \brief RFC-BPR-0089 M3. One exact per-commit diff of a split file: the
	/// path at a shown commit's parent against the path at that commit, with
	/// that commit's own change to it.
	struct workbench_split_segment
	{
		core::filtered_diff_endpoints        Endpoints;
		workbench_file_change_kind           Change = workbench_file_change_kind::modified;
		std::optional<std::filesystem::path> PreviousPath;

		auto operator<=>(const workbench_split_segment&) const = default;
	};

	/// \brief Retains one bounded provider-free workbench file observation.
	struct workbench_file_observation_entry
	{
		core::workbench_file_id              File;
		std::string                          PresentationPath;
		std::filesystem::path                CurrentPath;
		std::optional<std::filesystem::path> PreviousPath;
		workbench_file_change_kind           Change      = workbench_file_change_kind::uninitialized;
		workbench_file_content_kind          ContentKind = workbench_file_content_kind::unknown;
		/// [[BPR-0972]]. The file's position in the port's complete catalogue,
		/// so a withheld file restored later returns to its place without a
		/// new observation. Absent from a port that does not number it.
		std::optional<std::size_t> Ordinal;
		/// RFC-BPR-0089. Under a commit filter, the two chain commits this
		/// file's one exact diff is between; absent when the file keeps the
		/// comparison's own diff.
		std::optional<core::filtered_diff_endpoints> Filter;
		/// RFC-BPR-0089. A hidden commit changes this file between two shown
		/// ones, so no one exact diff covers what is shown. It is listed and
		/// walked as one file.
		bool SplitByFilter = false;
		/// RFC-BPR-0089 M3 (owner, Q2). A split file's exact per-commit diffs, in
		/// chain order; each is read on its own, as its own material. A split
		/// file without them reads nothing and says why.
		std::vector<workbench_split_segment> Segments;

		auto operator<=>(const workbench_file_observation_entry&) const = default;
	};

	/// \brief Checks whether one bounded file observation is exact and usable.
	[[nodiscard]] auto valid(
		const workbench_file_observation_entry& aEntry) noexcept -> bool;

	/// \brief Describes the workbench request context record.
	///
	/// \details `Request` is unique for the host lifetime and is the exactly-once
	/// terminal key: a second delivery of the same request finds no outstanding
	/// record. `Session` names the host that issued the request, so a terminal
	/// from a foreign host cannot be mistaken for a local one. `Generation` names
	/// the retained workbench incarnation the request was issued under; it
	/// advances whenever the host adopts a new observation or abandons its
	/// outstanding work. A locally decided change carries a zero `Request`,
	/// because no effect produced it.
	struct workbench_request_context
	{
		core::request_id             Request;
		core::application_session_id Session;
		core::request_generation     Generation;

		auto operator<=>(const workbench_request_context&) const = default;
	};

	/// \brief Names one accepted GitHub pull-request observation exactly.
	///
	/// \details Workbench files come from the accepted provider snapshot, not
	/// from the local Git cache. This authority therefore carries the complete
	/// provider/session identity and deliberately has no cache or epoch-catalog
	/// scope. Using `core::pull_request_authority` here would require inventing
	/// those local identities before the epoch host has opened either resource.
	struct workbench_pull_request_authority
	{
		core::application_session_id     ApplicationSession;
		core::host_profile_id            Profile;
		core::github_profile_revision    ProfileRevision;
		core::git_host_id                Host;
		core::host_authority_fingerprint HostAuthority;
		core::github_account_id          Account;
		core::github_viewer_actor_id     Viewer;
		core::repository_id              Repository;
		core::pull_request_id            PullRequest;
		core::pull_request_number        Number;
		core::provider_snapshot_id       Snapshot;
		core::github_identity_generation IdentityGeneration;
		core::request_generation         PullRequestGeneration;

		auto operator<=>(const workbench_pull_request_authority&) const = default;
	};

	/// \brief Reports whether the workbench authority is the signed-out one.
	///
	/// \details [[BPR-0715]]. A public-preview read names no account and no
	/// viewer; both zeroes together are that authority's discriminant, the
	/// same rule `core::pull_request_authority` applies. One zero without the
	/// other is a malformed authority, not a signed-out one.
	[[nodiscard]] constexpr auto anonymous(
		const workbench_pull_request_authority& aAuthority) noexcept -> bool
	{
		return aAuthority.Account.value() == 0U && aAuthority.Viewer.value() == 0U;
	}

	/// \brief Checks whether the workbench authority is complete and usable.
	[[nodiscard]] constexpr auto valid(
		const workbench_pull_request_authority& aAuthority) noexcept -> bool
	{
		return aAuthority.ApplicationSession.value() != 0U
			&& aAuthority.Profile.value() != 0U
			&& aAuthority.ProfileRevision.value() != 0U
			&& aAuthority.Host.value() != 0U && aAuthority.HostAuthority.valid()
			&& (anonymous(aAuthority)
				|| (aAuthority.Account.value() != 0U
					&& aAuthority.Viewer.value() != 0U))
			&& aAuthority.Repository.value() != 0U
			&& aAuthority.PullRequest.value() != 0U && aAuthority.Number.valid()
			&& aAuthority.Snapshot.value() != 0U
			&& aAuthority.IdentityGeneration.value() != 0U
			&& aAuthority.PullRequestGeneration.value() != 0U;
	}

	/// \brief [[BPR-2191]]. The review a first read names before GitHub has
	/// answered with its identities: the host and account it is read under,
	/// the repository as asked for, and the number.
	/// \details An accepted review names the same key from its handoff, so a
	/// file asked for while the read was loading can be tied to the review that
	/// reported it, and to no other.
	struct workbench_review_key
	{
		core::git_host_id         Host;
		core::github_account_id   Account;
		core::repository_locator  Repository;
		core::pull_request_number Number;

		auto operator<=>(const workbench_review_key&) const = default;
	};

	/// \brief [[BPR-2191]]. Whether two keys name one review. GitHub's
	/// owner and repository names are case-insensitive, and a read asked for
	/// by hand may spell them differently from GitHub's answer.
	[[nodiscard]] auto same_review(const workbench_review_key& aLeft, const workbench_review_key& aRight) noexcept -> bool;

	/// \brief [[BPR-2191]]. A file the reviewer asked for from a first read's
	/// reported files, before the review that reported it is accepted.
	struct workbench_pending_open
	{
		workbench_review_key Review;
		std::string          Path;

		auto operator<=>(const workbench_pending_open&) const = default;
	};

	/// \brief [[BPR-2191]]. The pending open as the host decided it: the
	/// path still waited for, or none; and when none, whether the last one
	/// ended by opening its file (its wait goes on as that file's) rather than
	/// by being cancelled.
	struct workbench_pending_open_projection
	{
		std::optional<std::string> Path;
		bool                       Opened = false;

		auto operator<=>(const workbench_pending_open_projection&) const = default;
	};

	/// \brief Describes the workbench observation request record.
	///
	/// \details `MaximumFiles` is the bound the host will accept. A port that
	/// cannot answer within it must report `limit_exceeded` rather than truncate,
	/// because a truncated order would give the core false neighbour facts.
	struct workbench_observation_request
	{
		workbench_request_context        Context;
		workbench_pull_request_authority Authority;
		std::size_t                      MaximumFiles = 0U;

		auto operator<=>(const workbench_observation_request&) const = default;
	};

	enum class workbench_observation_status : std::uint8_t {
		available,
		cancelled,
		unavailable,
		limit_exceeded,
	};

	/// \brief Describes the workbench file observation record.
	///
	/// \details `Actionable` is the filtered actionable order in presentation
	/// order. The host owns it; the core never sees it and receives only the
	/// bounded cursor facts derived from it. `Context` and `Authority` must repeat
	/// the request exactly, so a misrouted answer cannot be adopted. The port owns
	/// uniqueness within `Actionable`; the host resolves the first matching entry.
	struct workbench_file_observation
	{
		workbench_request_context                     Context;
		workbench_pull_request_authority              Authority;
		workbench_observation_status                  Status = workbench_observation_status::unavailable;
		std::vector<workbench_file_observation_entry> Actionable;
		/// [[BPR-0972]]. Catalogue files the port left out of the order because
		/// an exact-material receipt makes them not actionable. A port that
		/// names them lets the host restore one without observing again.
		std::vector<workbench_file_observation_entry> Withheld;

		auto operator<=>(const workbench_file_observation&) const = default;
	};

	/// \brief Describes the exact accepted comparison used for file resolution.
	struct workbench_selected_diff_context
	{
		core::application_session_id  ApplicationSession;
		core::pull_request_authority  Authority;
		core::comparison_pair         Comparison;
		core::comparison_revision     ComparisonRevision;
		core::diff_options            Options;
		core::diff_options_digest     OptionsDigest;
		core::diff_algorithm_revision Algorithm;

		auto operator<=>(const workbench_selected_diff_context&) const = default;
	};

	/// \brief Describes one exact selected-file tree lookup request.
	struct workbench_selected_diff_request
	{
		workbench_request_context        Context;
		workbench_pull_request_authority WorkbenchAuthority;
		workbench_selected_diff_context  Diff;
		workbench_file_observation_entry File;
		/// RFC-BPR-0089. Present when a commit filter gives this file one exact
		/// diff between two chain commits: its sides are read at these commits,
		/// not at the comparison's. `Diff` stays the window's comparison.
		std::optional<core::filtered_diff_endpoints> Filter;

		auto operator<=>(const workbench_selected_diff_request&) const = default;
	};

	/// \brief [[BPR-1277]]. Whether `aAsked` asks for the same diff as `aShown`:
	/// the same authority, comparison context, file entry and filtered
	/// endpoints. Only the request context (its generation) may differ, as when
	/// a refresh asks again.
	[[nodiscard]] inline auto same_selected_diff(
		const workbench_selected_diff_request& aShown,
		const workbench_selected_diff_request& aAsked) noexcept -> bool
	{
		return aShown.WorkbenchAuthority == aAsked.WorkbenchAuthority
			&& aShown.Diff == aAsked.Diff
			&& aShown.File == aAsked.File
			&& aShown.Filter == aAsked.Filter;
	}

	/// \brief Opaque provenance for one endpoint resolved by the epoch host.
	///
	/// \details The value repeats the complete selected-diff request, side,
	/// blob, and repository path that the epoch cache actor resolved. Production
	/// code outside that actor can copy and validate the value but cannot mint a
	/// replacement for an arbitrary presentation or caller-supplied path.
	class workbench_selected_diff_endpoint final
	{
	public:
		workbench_selected_diff_endpoint(
			const workbench_selected_diff_endpoint&)                                  = default;
		workbench_selected_diff_endpoint(workbench_selected_diff_endpoint&&) noexcept = default;
		auto operator=(const workbench_selected_diff_endpoint&)
			-> workbench_selected_diff_endpoint& = default;
		auto operator=(workbench_selected_diff_endpoint&&) noexcept
			-> workbench_selected_diff_endpoint& = default;
		~workbench_selected_diff_endpoint()      = default;

		[[nodiscard]] auto request() const noexcept
			-> const workbench_selected_diff_request&
		{
			return Request;
		}

		[[nodiscard]] auto side() const noexcept -> core::diff_side
		{
			return Side;
		}

		[[nodiscard]] auto blob() const noexcept -> const core::git_blob_oid&
		{
			return Blob;
		}

		[[nodiscard]] auto path() const noexcept
			-> const std::filesystem::path&
		{
			return Path;
		}

		auto operator<=>(const workbench_selected_diff_endpoint&) const = default;

	private:
		workbench_selected_diff_endpoint(
			workbench_selected_diff_request aRequest,
			const core::diff_side           aSide,
			core::git_blob_oid              aBlob,
			std::filesystem::path           aPath)
			: Request{ std::move(aRequest) }
			, Side{ aSide }
			, Blob{ std::move(aBlob) }
			, Path{ std::move(aPath) }
		{
		}

		friend class epoch_application_host;
#if defined(BPR_APPLICATION_TESTING) || defined(BPR_BUILD_TESTING)
		friend auto make_workbench_selected_diff_endpoint_for_testing(
			workbench_selected_diff_request,
			core::diff_side,
			core::git_blob_oid,
			std::filesystem::path) -> workbench_selected_diff_endpoint;
#endif

		workbench_selected_diff_request Request;
		core::diff_side                 Side = core::diff_side::left;
		core::git_blob_oid              Blob;
		std::filesystem::path           Path;
	};

#if defined(BPR_APPLICATION_TESTING) || defined(BPR_BUILD_TESTING)
	/// \brief Mints endpoint provenance for application-host fixtures only.
	[[nodiscard]] auto make_workbench_selected_diff_endpoint_for_testing(
		workbench_selected_diff_request aRequest,
		core::diff_side                 aSide,
		core::git_blob_oid              aBlob,
		std::filesystem::path           aPath)
		-> workbench_selected_diff_endpoint;
#endif

	/// \brief Checks exact epoch endpoint provenance against a publication.
	[[nodiscard]] inline auto valid(
		const workbench_selected_diff_endpoint& aEndpoint,
		const workbench_selected_diff_request&  aRequest,
		const core::diff_side                   aSide,
		const core::git_blob_oid&               aBlob,
		const std::filesystem::path&            aPath) noexcept -> bool
	{
		return aEndpoint.request() == aRequest && aEndpoint.side() == aSide
			&& aEndpoint.blob() == aBlob && aEndpoint.path() == aPath;
	}

	enum class workbench_selected_diff_status : std::uint8_t {
		available,
		binary,
		missing_left,
		earlier_unavailable,
		missing_right,
		both_missing,
		ambiguous_left,
		ambiguous_right,
		ambiguous_both,
		cancelled,
		stale,
		failure,
		/// RFC-BPR-0089. The file is split by the commit filter; nothing read.
		split_by_commit_filter,
	};

	/// \brief Describes one exact selected-file tree lookup terminal.
	struct workbench_selected_diff_observation
	{
		workbench_selected_diff_request                 Request;
		workbench_selected_diff_status                  Status = workbench_selected_diff_status::failure;
		std::optional<core::git_blob_oid>               LeftBlob;
		std::optional<core::git_blob_oid>               RightBlob;
		std::optional<std::filesystem::path>            LeftPath;
		std::optional<std::filesystem::path>            RightPath;
		std::optional<workbench_selected_diff_endpoint> LeftEndpoint;
		std::optional<workbench_selected_diff_endpoint> RightEndpoint;

		auto operator<=>(const workbench_selected_diff_observation&) const = default;
	};

	/// \brief The diff key an available resolution opens.
	///
	/// \details [[BPR-1327]]. The one place the key is built, so a comparison
	/// prepared ahead of the reviewer carries exactly the key the reviewer's
	/// own open of the file will ask the diff cache for. Absent when the
	/// resolution is not available or the key would be invalid.
	[[nodiscard]] auto selected_diff_key(const workbench_selected_diff_observation& aObservation)
		-> std::optional<core::file_comparison_key>;

	/// \brief RFC-BPR-0089. One first-parent commit whose own change is asked
	/// for: the tree diff from `Parent` to `Commit`.
	struct commit_filter_touch_step
	{
		core::git_commit_oid Parent;
		core::git_commit_oid Commit;

		auto operator<=>(const commit_filter_touch_step&) const = default;
	};

	/// \brief RFC-BPR-0089. Asks for the paths each chain commit changes.
	///
	/// \details `Steps` run oldest first. `Head` is the accepted head; the host
	/// refuses a request for any other revision. Answered beside the reviewer's
	/// comparison, never through it.
	struct commit_filter_touches_request
	{
		workbench_pull_request_authority      WorkbenchAuthority;
		core::git_commit_oid                  Head;
		std::vector<commit_filter_touch_step> Steps;

		auto operator<=>(const commit_filter_touches_request&) const = default;
	};

	inline constexpr std::size_t maximum_commit_filter_touch_steps = 250U;

	/// \brief One path a commit's first-parent diff changes.
	///
	/// \details `Path` is the path after the change, or before it for a
	/// deletion; an exact rename names its old path in `PreviousPath`.
	/// `Change` is Git's raw letter (`A`, `C`, `D`, `M`, `R`, `T`).
	struct commit_filter_touched_path
	{
		std::string                Path;
		std::optional<std::string> PreviousPath;
		char                       Change = 'M';
		/// RFC-BPR-0089 M3. The blob on each side of the change, none where the
		/// path is absent: what "the same change" compares after a force push.
		std::optional<core::git_blob_oid> LeftBlob;
		std::optional<core::git_blob_oid> RightBlob;

		auto operator<=>(const commit_filter_touched_path&) const = default;
	};

	/// \brief The paths one step's commit changes, sorted by path.
	struct commit_filter_commit_touch
	{
		core::git_commit_oid                    Commit;
		std::vector<commit_filter_touched_path> Paths;

		auto operator<=>(const commit_filter_commit_touch&) const = default;
	};

	enum class commit_filter_touches_status : std::uint8_t {
		/// `Touches` covers every step, in order.
		resolved,
		/// A step's commit or parent tree is not in the retained cache. The
		/// filter stays unavailable until they are acquired.
		objects_unavailable,
		/// A commit changes more paths than one tree diff reports.
		limit_exceeded,
		/// The retained cache no longer serves the accepted review.
		stale,
		cancelled,
		failure,
	};

	/// \brief One exact answer to a `commit_filter_touches_request`.
	struct commit_filter_touches_observation
	{
		commit_filter_touches_request           Request;
		commit_filter_touches_status            Status = commit_filter_touches_status::failure;
		std::vector<commit_filter_commit_touch> Touches;

		auto operator<=>(const commit_filter_touches_observation&) const = default;
	};

	using commit_filter_touches_completion = std::function<void(const commit_filter_touches_observation&)>;

	/// \brief RFC-BPR-0089 M2 ([[BPR-1692]]). Asks for the head's
	/// `.gitattributes` files, for `linguist-generated`.
	///
	/// \details `Directories` are `core::generated_attribute_directories` of
	/// the review's paths: the root (empty) and every ancestor, sorted and
	/// unique. The host looks up `<directory>/.gitattributes` at `Head` by
	/// literal path and reads the blobs it finds. GitHub's Files changed reads
	/// the head's files only (measured on BPR-Test #112), so no other commit
	/// is read.
	struct generated_attributes_request
	{
		workbench_pull_request_authority WorkbenchAuthority;
		core::git_commit_oid             Head;
		std::vector<std::string>         Directories;

		auto operator<=>(const generated_attributes_request&) const = default;
	};

	/// Directories one request may name. A review with more is not read.
	inline constexpr std::size_t maximum_generated_attribute_directories = 4096U;

	enum class generated_attributes_status : std::uint8_t {
		/// `Files` holds every `.gitattributes` the head has in the directories.
		resolved,
		/// More than `core::maximum_generated_attribute_files` were found.
		too_many_files,
		/// One is larger than `core::maximum_generated_attribute_file_bytes`;
		/// `Exceeded` names its directory.
		file_too_large,
		/// The head's trees or a blob are not in this review's local objects
		/// and cannot be read exactly.
		objects_unavailable,
		/// The retained cache no longer serves the accepted review.
		stale,
		cancelled,
		failure,
	};

	/// \brief One exact answer to a `generated_attributes_request`.
	struct generated_attributes_observation
	{
		generated_attributes_request                Request;
		generated_attributes_status                 Status = generated_attributes_status::failure;
		std::vector<core::generated_attribute_file> Files;
		std::optional<std::string>                  Exceeded;

		auto operator<=>(const generated_attributes_observation&) const = default;
	};

	using generated_attributes_completion = std::function<void(const generated_attributes_observation&)>;

	/// \brief RFC-BPR-0089 M4. Asks how a commit-filtered diff's lines
	/// correspond to the head's and the merge base's, for the comments written
	/// on it (owner decision Q1).
	///
	/// \details `Key` is the filtered diff's own key; its `Filter` names the
	/// two commits, which must be commits the review's touches job diffed. The
	/// host reads the file at the diff's right commit, the head and the merge
	/// base (and at the left commit when it is not the merge base), each by
	/// literal path, and compares them with the review's own diff engine and
	/// exact whitespace. A path absent at a commit compares as an empty file.
	struct filtered_comment_lines_request
	{
		workbench_pull_request_authority WorkbenchAuthority;
		core::git_commit_oid             Head;
		core::git_commit_oid             MergeBase;
		core::file_comparison_key        Key;
		/// The file's path at the diff's left commit, its right commit, the
		/// head and the merge base.
		std::string LeftPath;
		std::string RightPath;
		std::string HeadPath;
		std::string BasePath;

		auto operator<=>(const filtered_comment_lines_request&) const = default;
	};

	/// Bytes of one side the comparison reads; a larger file places no comment
	/// off GitHub's own diff.
	inline constexpr std::uint64_t maximum_filtered_comment_side_bytes = 8U * 1024U * 1024U;

	enum class filtered_comment_lines_status : std::uint8_t {
		/// `Lines` holds every correspondence a placement may need.
		resolved,
		/// A commit is not one the review's touches job diffed, or the merge
		/// base is none the review may read.
		unauthorized,
		/// A side is larger than `maximum_filtered_comment_side_bytes`.
		too_large,
		/// A tree or blob is not in this review's local objects and cannot be
		/// read exactly.
		objects_unavailable,
		/// The retained cache no longer serves the accepted review.
		stale,
		cancelled,
		failure,
	};

	/// \brief One exact answer to a `filtered_comment_lines_request`.
	struct filtered_comment_lines_observation
	{
		filtered_comment_lines_request Request;
		filtered_comment_lines_status  Status = filtered_comment_lines_status::failure;
		core::filtered_comment_lines   Lines;

		auto operator<=>(const filtered_comment_lines_observation&) const = default;
	};

	using filtered_comment_lines_completion = std::function<void(const filtered_comment_lines_observation&)>;

	/// \brief [[BPR-1733]]. Asks how one file's lines at an earlier head of the
	/// review correspond to its lines at the accepted head, for a kept
	/// suggestion written on that earlier head (RFC-BPR-0090, "A new head
	/// while editing").
	///
	/// \details `EarlierHead` must be a head this host accepted for the same
	/// pull request since it started, before `Head`. The host reads the file by
	/// literal path at both commits from the review's objects, as a filtered
	/// diff's sides are read, and compares them with the review's own diff
	/// engine and exact whitespace, the earlier head on the left. A path
	/// absent at a commit compares as an empty file. `Key` is the comparison
	/// shown at the head; its blobs and endpoints are replaced by the two read.
	struct head_move_lines_request
	{
		workbench_pull_request_authority WorkbenchAuthority;
		core::git_commit_oid             Head;
		core::git_commit_oid             EarlierHead;
		core::file_comparison_key        Key;
		std::string                      EarlierPath;
		std::string                      HeadPath;

		auto operator<=>(const head_move_lines_request&) const = default;
	};

	/// \brief [[BPR-1733]]. The same answers as a filtered diff's: `unauthorized`
	/// when the earlier head is not one this host accepted for the review.
	using head_move_lines_status = filtered_comment_lines_status;

	/// \brief [[BPR-1733]]. One exact answer to a `head_move_lines_request`.
	struct head_move_lines_observation
	{
		head_move_lines_request                  Request;
		head_move_lines_status                   Status = head_move_lines_status::failure;
		std::optional<core::line_correspondence> Lines;

		auto operator<=>(const head_move_lines_observation&) const = default;
	};

	using head_move_lines_completion = std::function<void(const head_move_lines_observation&)>;

	/// \brief [[BPR-1735]]. Asks how one file's lines at the merge base
	/// correspond to its lines at the accepted head: GitHub's own diff of the
	/// pull request, whose hunks are where GitHub resolves a line comment.
	///
	/// \details `MergeBase` must be the accepted comparison's left commit. The
	/// host reads the file by literal path at both commits from the review's
	/// objects, as a filtered diff's sides are read, and compares them with
	/// the review's own diff engine and exact whitespace, the merge base on the
	/// left. A path absent at a commit compares as an empty file. `Key` is the
	/// comparison shown; its blobs and endpoints are replaced by the two read.
	struct github_diff_lines_request
	{
		workbench_pull_request_authority WorkbenchAuthority;
		core::git_commit_oid             Head;
		core::git_commit_oid             MergeBase;
		core::file_comparison_key        Key;
		std::string                      HeadPath;
		std::string                      BasePath;

		auto operator<=>(const github_diff_lines_request&) const = default;
	};

	/// \brief [[BPR-1735]]. The same answers as a filtered diff's:
	/// `unauthorized` when the merge base is not the accepted comparison's left.
	using github_diff_lines_status = filtered_comment_lines_status;

	/// \brief [[BPR-1735]]. One exact answer to a `github_diff_lines_request`.
	struct github_diff_lines_observation
	{
		github_diff_lines_request                Request;
		github_diff_lines_status                 Status = github_diff_lines_status::failure;
		std::optional<core::line_correspondence> BaseToHead;

		auto operator<=>(const github_diff_lines_observation&) const = default;
	};

	using github_diff_lines_completion = std::function<void(const github_diff_lines_observation&)>;

	/// \brief [[BPR-1802]]. Asks for one file's bytes at one commit of the
	/// review's repository, for a blob line permalink's snippet box.
	///
	/// \details The host reads the file by literal path from the review's own
	/// objects, as a filtered diff's sides are read: the retained cache, or a
	/// sparse review's chain store and its lease's exact, OID-checked blob
	/// read. It never fetches a commit or tree it does not hold; such a
	/// commit answers `objects_unavailable`.
	struct permalink_source_request
	{
		workbench_pull_request_authority WorkbenchAuthority;
		core::git_commit_oid             Head;
		core::git_commit_oid             Commit;
		std::string                      Path;

		auto operator<=>(const permalink_source_request&) const = default;
	};

	/// \brief [[BPR-1802]]. A filtered diff's answers; `too_large` past
	/// `maximum_permalink_source_bytes`.
	using permalink_source_status = filtered_comment_lines_status;

	/// Bytes of the file a snippet's lines are read from.
	inline constexpr std::uint64_t maximum_permalink_source_bytes = 1024U * 1024U;

	/// \brief [[BPR-1802]]. One exact answer to a `permalink_source_request`:
	/// the bytes, or none for a path the commit does not hold.
	struct permalink_source_observation
	{
		permalink_source_request   Request;
		permalink_source_status    Status = permalink_source_status::failure;
		std::optional<std::string> Bytes;

		auto operator<=>(const permalink_source_observation&) const = default;
	};

	using permalink_source_completion = std::function<void(const permalink_source_observation&)>;

	/// \brief Asks which of a review's files differ between two exact commits.
	///
	/// \details [[BPR-0654]]. The overview's "changed since my last review"
	/// column: `Left` is the head I last reviewed, `Right` the accepted head,
	/// and `Paths` the pull request's files as the snapshot names them. The
	/// host answers beside the reviewer's selected comparison, never through
	/// it, so what the reviewer is looking at is not disturbed.
	struct changed_paths_request
	{
		workbench_pull_request_authority   WorkbenchAuthority;
		core::git_commit_oid               Left;
		core::git_commit_oid               Right;
		std::vector<std::filesystem::path> Paths;

		auto operator<=>(const changed_paths_request&) const = default;
	};

	enum class changed_paths_status : std::uint8_t {
		/// `Changed` names exactly the paths whose blob differs.
		resolved,
		/// The retained cache no longer serves the accepted review.
		stale,
		cancelled,
		failure,
	};

	/// \brief One exact answer to a `changed_paths_request`.
	struct changed_paths_observation
	{
		changed_paths_request              Request;
		changed_paths_status               Status = changed_paths_status::failure;
		std::vector<std::filesystem::path> Changed;

		auto operator<=>(const changed_paths_observation&) const = default;
	};

	using changed_paths_completion = std::function<void(const changed_paths_observation&)>;

	/// \brief [[BPR-2328]]. Asks which files a merge of the pull request's
	/// base tip into its head would leave conflicting.
	///
	/// \details GitHub reports that a pull request conflicts, never which
	/// files. `Head` is the accepted head and `Base` the base branch tip the
	/// read recorded (not the comparison's merge base). The review's cache
	/// answers only when it holds both with their whole history; nothing is
	/// fetched for it and nothing is written into the cache.
	struct merge_conflicts_request
	{
		workbench_pull_request_authority WorkbenchAuthority;
		core::git_commit_oid             Base;
		core::git_commit_oid             Head;

		auto operator<=>(const merge_conflicts_request&) const = default;
	};

	enum class merge_conflicts_status : std::uint8_t {
		/// `Paths` names every conflicting file, in byte order.
		conflicted,
		/// The two merge cleanly here; GitHub's assessment may be older.
		clean,
		/// The cache does not hold both sides with their history, as for a
		/// sparse review. Nothing was fetched.
		unavailable,
		/// The retained cache no longer serves the accepted review.
		stale,
		cancelled,
		failure,
	};

	/// \brief One exact answer to a `merge_conflicts_request`.
	struct merge_conflicts_observation
	{
		merge_conflicts_request  Request;
		merge_conflicts_status   Status = merge_conflicts_status::failure;
		std::vector<std::string> Paths;

		auto operator<=>(const merge_conflicts_observation&) const = default;
	};

	using merge_conflicts_completion = std::function<void(const merge_conflicts_observation&)>;

	/// \brief [[BPR-2247]]. Asks for the change since a review: each step's
	/// changed files, with both sides' bytes.
	///
	/// \details `Steps` run oldest first (core's `returning_plan`): the
	/// earlier revision to the head as one step, or each real commit's own
	/// change. `Head` is the accepted head. A step's commit the review's
	/// objects do not hold is fetched, trees only, through the review's own
	/// lease: `Depth` generations of the head's history, and `Outside`, a
	/// commit that may lie outside it (the reviewed head of a rewritten
	/// branch), by its SHA. Blobs the cache lacks are read exactly. When
	/// `Paths` is not empty, only those paths are read.
	///
	/// [[BPR-2250]]. With `PathsOnly`, only which files changed is answered:
	/// no blob is read and no file bound applies, and the cache is read at
	/// the actor's preparation priority, behind the reviewer's own reads.
	/// The Overview's changed-since-my-review mark asks it this way.
	struct returning_change_request
	{
		workbench_pull_request_authority      WorkbenchAuthority;
		core::git_commit_oid                  Head;
		std::vector<commit_filter_touch_step> Steps;
		std::uint32_t                         Depth = 2U;
		std::optional<core::git_commit_oid>   Outside;
		std::vector<std::string>              Paths;
		bool                                  PathsOnly = false;

		auto operator<=>(const returning_change_request&) const = default;
	};

	/// The most files a returning change reads, across its steps, and the
	/// largest side read; a larger side is said to be too large.
	inline constexpr std::size_t maximum_returning_change_files      = 64U;
	inline constexpr std::size_t maximum_returning_change_side_bytes = 256U * 1024U;

	/// \brief One changed file of a step: each side's bytes, none where the
	/// file is absent on that side.
	struct returning_change_file
	{
		std::string                Path;
		std::optional<std::string> Earlier;
		std::optional<std::string> Current;
		bool                       TooLarge = false;

		auto operator<=>(const returning_change_file&) const = default;
	};

	struct returning_change_step
	{
		core::git_commit_oid               Commit;
		std::vector<returning_change_file> Files;

		auto operator<=>(const returning_change_step&) const = default;
	};

	enum class returning_change_status : std::uint8_t {
		/// `Steps` answers every step, in order.
		resolved,
		/// A commit to compare is neither held nor could be fetched from the
		/// repository: GitHub no longer serves it, or the fetch failed.
		earlier_unavailable,
		/// A step changes more paths than one tree diff reports.
		limit_exceeded,
		/// The retained cache no longer serves the accepted review.
		stale,
		cancelled,
		failure,
	};

	struct returning_change_observation
	{
		returning_change_request           Request;
		returning_change_status            Status = returning_change_status::failure;
		std::vector<returning_change_step> Steps;
		/// Changed files past `maximum_returning_change_files`, not read.
		std::size_t FilesOmitted = 0U;

		auto operator<=>(const returning_change_observation&) const = default;
	};

	using returning_change_completion = std::function<void(const returning_change_observation&)>;

	/// \brief Asks whether a comparison's base side is numbered as GitHub
	/// numbers a pull request's `LEFT` lines.
	///
	/// \details [[BPR-1212]]. GitHub's diff of a pull request runs from the
	/// merge base of its base and head, so a review comment's `side: LEFT`
	/// line counts the merge base's version of the file. [[BPR-1560]]: Whole
	/// PR's left side is the merge base GitHub named, which the caller answers
	/// without asking; any other left side (an earlier update's base) numbers
	/// the same only where the file is the same at both. `BaseTip` is that
	/// merge base (GitHub's recorded base when it named none), `Head` the
	/// accepted head, `Left` the comparison's left commit and `LeftPath` its
	/// path on that side.
	struct github_base_numbering_request
	{
		workbench_pull_request_authority WorkbenchAuthority;
		core::git_commit_oid             BaseTip;
		core::git_commit_oid             Head;
		core::git_commit_oid             Left;
		std::filesystem::path            LeftPath;

		auto operator<=>(const github_base_numbering_request&) const = default;
	};

	enum class github_base_numbering_status : std::uint8_t {
		/// The left document is the merge base's version of the file.
		same,
		/// The merge base holds another version of the file, or none.
		differs,
		/// No unique merge base is known from the retained objects.
		unavailable,
		/// The retained cache no longer serves the accepted review.
		stale,
		cancelled,
		failure,
	};

	/// \brief One exact answer to a `github_base_numbering_request`.
	struct github_base_numbering_observation
	{
		github_base_numbering_request       Request;
		github_base_numbering_status        Status = github_base_numbering_status::failure;
		std::optional<core::git_commit_oid> MergeBase;

		auto operator<=>(const github_base_numbering_observation&) const = default;
	};

	using github_base_numbering_completion = std::function<void(const github_base_numbering_observation&)>;

	/// \brief Resolves selected files through the retained epoch cache actor.
	class workbench_selected_diff_port
	{
	public:
		virtual ~workbench_selected_diff_port() = default;

		[[nodiscard]] virtual auto context(
			const workbench_pull_request_authority& aAuthority) const
			-> std::optional<workbench_selected_diff_context> = 0;
		[[nodiscard]] virtual auto resolve(
			const workbench_selected_diff_request& aRequest,
			std::stop_token                        aStop)
			-> workbench_selected_diff_observation = 0;
	};

	/// \brief Describes an exact resolved file-comparison request.
	struct workbench_selected_diff_publication
	{
		workbench_selected_diff_request                 Request;
		core::file_comparison_key                       Key;
		std::optional<std::filesystem::path>            LeftPath;
		std::optional<std::filesystem::path>            RightPath;
		std::optional<workbench_selected_diff_endpoint> LeftEndpoint;
		std::optional<workbench_selected_diff_endpoint> RightEndpoint;

		auto operator<=>(const workbench_selected_diff_publication&) const = default;
	};

	/// \brief Presents selected-file resolution without performing its effects.
	class workbench_selected_diff_projection_port
	{
	public:
		virtual ~workbench_selected_diff_projection_port() = default;

		virtual void begin(const workbench_selected_diff_request& aRequest) = 0;
		virtual void publish(
			const workbench_selected_diff_publication& aPublication) = 0;
		virtual void fail(
			const workbench_selected_diff_observation& aFailure) = 0;
	};

	/// \brief Provides the workbench observation port contract.
	///
	/// \details The host calls this on the effect executor, never on the decision
	/// lane. An implementation must honour the supplied stop token and must repeat
	/// the request context and authority in its answer.
	class workbench_observation_port
	{
	public:
		virtual ~workbench_observation_port() = default;

		[[nodiscard]] virtual auto assemble(
			const workbench_observation_request& aRequest,
			std::stop_token                      aStop)
			-> workbench_file_observation = 0;
	};

	/// \brief Which modality a pull request opens in ([[BPR-0661]]).
	///
	/// \details [[BPR-1295]]. Read merged into Review on 2026-10-06. The
	/// stored value 1 keeps its number and now names Review, so a reviewer
	/// who chose to open in Read opens in Review.
	enum class review_open_modality : std::uint8_t {
		overview,
		review,
		/// The modality the reviewer last used in this session.
		last_used,
		/// [[BPR-2689]]. Author, where the pull request is the viewer's;
		/// Overview where it is not. Stored as 3, after the older values.
		author,
	};

	/// \brief When a file is marked read ([[BPR-0661]]).
	enum class review_mark_read_behaviour : std::uint8_t {
		by_hand,
		when_fully_seen,
	};

	/// \brief The comparison selected on return to a pull request ([[BPR-0661]]).
	enum class review_return_comparison : std::uint8_t {
		whole_pr,
		since_last_review,
		since_last_upload,
	};

	/// \brief The comments drawer's first filter ([[BPR-0661]]).
	enum class review_comments_filter : std::uint8_t {
		all,
		unread,
		unresolved,
	};

	/// \brief [[BPR-1844]]. The first filter as the choice it stands for,
	/// what Review's Comments opens with until a choice is remembered.
	[[nodiscard]] constexpr auto first_filter_choice(const review_comments_filter aFilter) noexcept -> core::view_filter_choice
	{
		return { .OnlyNew = aFilter == review_comments_filter::unread, .HideResolved = aFilter == review_comments_filter::unresolved };
	}

	/// \brief Whether a drawer carries its own controls ([[BPR-0721]]).
	///
	/// \details Hidden, the owner's direction and the default: a collapsed
	/// drawer leaves no column at all and an expanded one has no Hide
	/// button, so the strip's toggles and their shortcuts are the only way to
	/// open or collapse a drawer. Shown restores the 18-pixel rail and the
	/// Hide button. Presentation only; the drawer state is the core's either
	/// way.
	enum class review_drawer_controls : std::uint8_t {
		hidden,
		shown,
	};

	/// \brief How Conventional Comments label marks are drawn ([[BPR-1083]]).
	///
	/// \details The owner, 2026-10-05: "i think settings should also have a
	/// toggle to switch between the icons and the shortcode icons, because i
	/// liked both of them." Icons, the default, are BPR-1080's twelve glyphs;
	/// letters are the label's two letters (`qu` for question) in the same mark, with the
	/// same tints, blocking fill, size and names. Presentation only.
	enum class review_feedback_marks : std::uint8_t {
		icons,
		letters,
	};

	/// \brief The profile's label helper ([[BPR-1088]]).
	///
	/// \details Until [[BPR-1565]] it also turned on the comment editor's
	/// leading `:xx:` codes and their completion; the owner removed those on
	/// 2026-10-16 (RFC-BPR-0048 owner amendment 1). It now decides only
	/// whether a comment workshop request carries the Review feedback
	/// guidance ([[BPR-1091]]). Off by default (owner, BPR-1079 Settings v1):
	/// a label typed out in full, or chosen with the chip, is recognized and
	/// counted either way.
	enum class review_label_helper : std::uint8_t {
		off,
		on,
	};

	/// \brief Where the Overview's label counts start ([[BPR-1088]]).
	///
	/// \details Open is `core::feedback_resolution_mode::unresolved`, the
	/// default (RFC-BPR-0049); All is `feedback_resolution_mode::all`. This
	/// is the default a pull request's Overview opens with. The mode a
	/// reviewer switches to on an Overview is that view's own state and is
	/// never written back here.
	enum class review_overview_counts : std::uint8_t {
		open,
		all,
	};

	/// \brief Whether Line details shows under the comparison ([[BPR-1334]]).
	///
	/// \details The owner, 2026-10-08: "an optional on by default view page
	/// below the side by side which shows just the current cursor's line as a
	/// full width single pane diff". Shown is the default, and zero, so a
	/// stored profile older than the preference reads it shown. The strip's
	/// height is the window's own and is not here. Presentation only.
	enum class review_line_details : std::uint8_t {
		shown,
		hidden,
	};

	/// \brief RFC-BPR-0084 Q3. Whether images in pull request descriptions and
	/// comments load (owner, 2026-10-16: a "Load images in descriptions and
	/// comments" preference, on by default). Load is zero, so a stored profile
	/// older than the preference loads them. Off, each image is its accessible
	/// placeholder and nothing is fetched.
	enum class review_markdown_images : std::uint8_t {
		load,
		off,
	};

	/// \brief What reading the stored label columns left out ([[BPR-1088]]).
	///
	/// \details A load observation, never a preference: no store writes it,
	/// and a reviewer's edit to the review behaviour clears it. Both counts
	/// are `core::read_feedback_label_columns`'s; every valid stored label
	/// kept its place in `LabelColumns`.
	struct review_label_columns_recovery
	{
		std::uint8_t Unknown  = 0U;
		std::uint8_t Repeated = 0U;

		auto operator<=>(const review_label_columns_recovery&) const = default;
	};

	inline constexpr std::uint32_t minimum_center_ribbon_width = 16U;
	inline constexpr std::uint32_t maximum_center_ribbon_width = 256U;
	inline constexpr std::uint32_t default_center_ribbon_width = 28U;

	/// \brief The reviewer's durable review-behaviour preferences.
	///
	/// \details [[BPR-0661]]. RFC-BPR-0028's Reviews & queue rows (Settings › Review and Comments since [[BPR-1597]]). Stored
	/// beside the layout in the workbench settings record, validated by the
	/// host, honoured by the window: the modality on open, whether a file
	/// marks itself read once fully seen, the
	/// comparison on return, the comments drawer's first filter and, since
	/// [[BPR-0721]], whether the drawers carry their own controls. Every
	/// default is the behaviour the window had before the preference existed,
	/// except the drawer controls, which the owner asked to have off, and the
	/// center ribbon width, which the owner asked to halve ([[BPR-1512]]).
	struct review_behaviour_settings
	{
		review_open_modality OpenModality = review_open_modality::overview;
		/// [[BPR-1295]]. "Continue review enters" is gone with Read: Start
		/// and Continue review both enter Review.
		review_mark_read_behaviour MarkRead         = review_mark_read_behaviour::by_hand;
		review_return_comparison   ReturnComparison = review_return_comparison::whole_pr;
		review_comments_filter     CommentsFilter   = review_comments_filter::all;
		review_drawer_controls     DrawerControls   = review_drawer_controls::hidden;
		/// [[BPR-1083]]. Icons by default.
		review_feedback_marks FeedbackMarks = review_feedback_marks::icons;
		/// [[BPR-1088]]. The comment editor's label helper, off by default.
		review_label_helper LabelHelper = review_label_helper::off;
		/// [[BPR-1088]]. The Overview's starting count, Open by default.
		review_overview_counts OverviewCounts = review_overview_counts::open;
		/// [[BPR-1088]]. The Overview's dedicated label chips, in order. None
		/// by default, so the catch-all counts every conversation.
		core::feedback_label_columns LabelColumns{ };
		/// [[BPR-1088]]. Set only on a record read from a store whose label
		/// columns named an unknown or repeated label; see the type.
		std::optional<review_label_columns_recovery> LabelColumnsRecovery;
		/// [[BPR-1334]]. Line details under the comparison, shown by default.
		review_line_details LineDetails = review_line_details::shown;
		/// [[BPR-1512]]. Logical pixels; half the previous fixed 56-pixel divider.
		std::uint32_t CenterRibbonWidth = default_center_ribbon_width;
		/// RFC-BPR-0084 Q3. Images in descriptions and comments load by default.
		review_markdown_images MarkdownImages = review_markdown_images::load;
		/// [[BPR-2326]]. Where Home lists another author's draft that would
		/// need me: Following by default (owner, 2026-11-20).
		core::home_draft_placement OthersDrafts = core::home_draft_placement::following;
		/// [[BPR-1584]], [[BPR-2299]]. How wide every reading column grows;
		/// never the code.
		core::reading_width ReadingWidth = core::default_reading_width;
		/// [[BPR-2299]]. Reading width › Advanced: each surface's own width,
		/// or the Reading width's.
		core::reading_overrides ReadingOverrides{ };
		/// [[BPR-1816]]. Where a confirmed review goes, by its verdict: Home,
		/// closing the review, for each by default (owner, 2026-10-29).
		core::review_finish_settings FinishReview{ };
		/// [[BPR-2577]]. The filters kept on Discuss's bar, in order: a fresh
		/// profile's four by default (RFC-BPR-0146 Q7). One profile setting,
		/// so it applies to every window at once.
		core::discuss_quick_filters QuickFilters = core::default_discuss_quick_filters();
		/// [[BPR-2577]]. Set only on a record read from a store whose quick
		/// filters named an unknown or repeated filter; as `LabelColumnsRecovery`.
		std::optional<review_label_columns_recovery> QuickFiltersRecovery;

		auto operator<=>(const review_behaviour_settings&) const = default;
	};

	/// \brief The record a reviewer's edit asks for: the same preferences,
	/// with no load observation carried into the write.
	[[nodiscard]] inline auto edited(review_behaviour_settings aSettings) noexcept -> review_behaviour_settings
	{
		aSettings.LabelColumnsRecovery.reset();
		aSettings.QuickFiltersRecovery.reset();
		return aSettings;
	}

	/// \brief Checks whether every preference names a value of its vocabulary.
	///
	/// \details [[BPR-1088]]. The label columns must be a selection
	/// `core::check_feedback_label_columns` accepts: no unknown or repeated
	/// label is ever admitted, so a store never has one to write.
	[[nodiscard]] inline auto valid(const review_behaviour_settings& aSettings) noexcept -> bool
	{
		return static_cast<std::uint8_t>(aSettings.OpenModality)
			<= static_cast<std::uint8_t>(review_open_modality::author)
			&& static_cast<std::uint8_t>(aSettings.MarkRead)
			<= static_cast<std::uint8_t>(review_mark_read_behaviour::when_fully_seen)
			&& static_cast<std::uint8_t>(aSettings.ReturnComparison)
			<= static_cast<std::uint8_t>(review_return_comparison::since_last_upload)
			&& static_cast<std::uint8_t>(aSettings.CommentsFilter)
			<= static_cast<std::uint8_t>(review_comments_filter::unresolved)
			&& static_cast<std::uint8_t>(aSettings.DrawerControls)
			<= static_cast<std::uint8_t>(review_drawer_controls::shown)
			&& static_cast<std::uint8_t>(aSettings.FeedbackMarks)
			<= static_cast<std::uint8_t>(review_feedback_marks::letters)
			&& static_cast<std::uint8_t>(aSettings.LabelHelper)
			<= static_cast<std::uint8_t>(review_label_helper::on)
			&& static_cast<std::uint8_t>(aSettings.OverviewCounts)
			<= static_cast<std::uint8_t>(review_overview_counts::all)
			&& static_cast<std::uint8_t>(aSettings.LineDetails)
			<= static_cast<std::uint8_t>(review_line_details::hidden)
			&& static_cast<std::uint8_t>(aSettings.MarkdownImages)
			<= static_cast<std::uint8_t>(review_markdown_images::off)
			&& static_cast<std::uint8_t>(aSettings.OthersDrafts)
			<= static_cast<std::uint8_t>(core::home_draft_placement::needs_me)
			&& aSettings.CenterRibbonWidth >= minimum_center_ribbon_width
			&& aSettings.CenterRibbonWidth <= maximum_center_ribbon_width
			&& core::valid(aSettings.ReadingWidth)
			&& core::valid(aSettings.ReadingOverrides)
			&& core::valid(aSettings.FinishReview)
			&& core::check_feedback_label_columns(aSettings.LabelColumns).has_value() && core::valid(aSettings.QuickFilters);
	}

	/// Window-local normal geometry in logical display coordinates. Zero size
	/// means no saved placement. Qt observes screens and fits it for presentation.
	struct workbench_window_geometry
	{
		std::int32_t X = 0, Y = 0, Width = 0, Height = 0;
		bool         Maximized                                           = false;
		auto         operator<=>(const workbench_window_geometry&) const = default;
	};
	[[nodiscard]] inline auto valid(const workbench_window_geometry& aGeometry) noexcept -> bool
	{
		return aGeometry == workbench_window_geometry{ }
		|| (aGeometry.X >= -1'000'000 && aGeometry.X <= 1'000'000
			&& aGeometry.Y >= -1'000'000 && aGeometry.Y <= 1'000'000
			&& aGeometry.Width >= 64 && aGeometry.Width <= 16'384
			&& aGeometry.Height >= 64 && aGeometry.Height <= 16'384);
	}

	/// \brief [[BPR-1334]]. The largest Line details height a window keeps,
	/// in logical pixels: taller than any screen the window can have.
	inline constexpr std::uint32_t maximum_line_details_height = 16'384U;

	/// \brief An empty height (the default) or one between 1 and the maximum.
	[[nodiscard]] constexpr auto valid_line_details_height(const std::optional<std::uint32_t> aHeight) noexcept -> bool
	{
		return !aHeight || (*aHeight > 0U && *aHeight <= maximum_line_details_height);
	}

	/// \brief [[BPR-2333]]. The widest item side chat a window keeps, in
	/// logical pixels: wider than any screen the window can have. The column
	/// itself bounds what it shows by the page beside it.
	inline constexpr std::uint32_t maximum_side_chat_width = 16'384U;

	/// \brief An empty width (the default) or one between 1 and the maximum.
	[[nodiscard]] constexpr auto valid_side_chat_width(const std::optional<std::uint32_t> aWidth) noexcept -> bool
	{
		return !aWidth || (*aWidth > 0U && *aWidth <= maximum_side_chat_width);
	}

	/// \brief [[BPR-1588]]. The Overview's Status drawer: the narrowest and
	/// widest it drags to and the width it opens at, in logical pixels
	/// (RFC-BPR-0085).
	inline constexpr std::uint32_t minimum_status_drawer_width = 260U;
	inline constexpr std::uint32_t maximum_status_drawer_width = 560U;
	inline constexpr std::uint32_t default_status_drawer_width = 340U;

	/// \brief [[BPR-1588]]. This window's Status drawer: its chosen width,
	/// empty for the default, and whether it is collapsed.
	///
	/// \details Like the summary share and Line details height it belongs to
	/// the window alone and travels the window's layout path. It is not one of
	/// the core's drawers: the Overview keeps those collapsed ([[BPR-0727]]),
	/// while Status is the Overview's own column.
	struct workbench_status_drawer
	{
		std::optional<std::uint32_t> Width = { };
		core::workbench_drawer_state State = core::workbench_drawer_state::expanded;

		auto operator<=>(const workbench_status_drawer&) const = default;
	};

	/// \brief An empty width (the default) or one within the bounds, and a known state.
	[[nodiscard]] constexpr auto valid(const workbench_status_drawer& aDrawer) noexcept -> bool
	{
		return (!aDrawer.Width || (*aDrawer.Width >= minimum_status_drawer_width && *aDrawer.Width <= maximum_status_drawer_width))
			&& (aDrawer.State == core::workbench_drawer_state::expanded || aDrawer.State == core::workbench_drawer_state::collapsed);
	}

	/// \brief Describes the workbench layout settings record.
	///
	/// \details This is the whole durable workbench layout: the semantic drawer
	/// states and source-pane numbering the core owns while a workbench is
	/// active, and the drawer widths the host owns outright because they carry
	/// no semantic meaning.
	struct workbench_layout_settings
	{
		core::workbench_drawer_state Files         = core::workbench_drawer_state::expanded;
		core::workbench_drawer_state Conversations = core::workbench_drawer_state::expanded;
		/// [[BPR-0651]]. The repositories drawer, left of the files.
		core::workbench_drawer_state Repositories       = core::workbench_drawer_state::expanded;
		core::workbench_line_numbers LineNumbers        = core::workbench_line_numbers::shown;
		core::workbench_one_pane     OnePane            = core::workbench_one_pane::disabled;
		std::uint32_t                FilesWidth         = 320U;
		std::uint32_t                ConversationsWidth = 320U;
		std::uint32_t                RepositoriesWidth  = 300U;
		/// [[BPR-0661]]. The review-behaviour preferences, durable beside the
		/// layout because they are one reviewer's, not one review's.
		review_behaviour_settings Behaviour;
		/// [[BPR-0783]]. This window's Home view. It belongs to the window
		/// alone: the profile's defaults do not store it.
		home_view_state           Home;
		workbench_window_geometry Geometry;
		/// [[BPR-1130]]. This window's Updates line, folded or open. Like
		/// Home it belongs to the window alone: the profile's defaults never
		/// store it, so every new window starts folded.
		core::workbench_updates_line UpdatesLine  = core::workbench_updates_line::folded;
		core::writing_hook_settings  WritingHooks = { };
		/// [[BPR-1301]]. The profile's Claude process wrapper, carried here
		/// only because this record is what the store writes.
		std::string ClaudeWrapper = { };
		/// [[BPR-1313]]. This window's preferred summary share in ten-thousandths.
		std::optional<std::uint32_t> SummaryFraction = { };
		/// [[BPR-1334]]. This window's preferred Line details height in
		/// logical pixels; empty is the default height.
		std::optional<std::uint32_t> LineDetailsHeight = { };
		/// [[BPR-1588]]. This window's Status drawer on the Overview.
		workbench_status_drawer StatusDrawer = { };
		/// [[BPR-2333]]. This window's preferred item side chat width in
		/// logical pixels; empty is the default width.
		std::optional<std::uint32_t> SideChatWidth = { };
		/// [[BPR-1375]]. The profile's Claude model, carried here only
		/// because this record is what the store writes.
		std::string ClaudeModel = { };

		auto operator<=>(const workbench_layout_settings&) const = default;
	};

	/// Profile defaults are separate from each admitted window's geometry.
	struct workbench_window_layout
	{
		core::workbench_drawer_state Files         = core::workbench_drawer_state::expanded;
		core::workbench_drawer_state Conversations = core::workbench_drawer_state::expanded;
		core::workbench_drawer_state Repositories  = core::workbench_drawer_state::expanded;
		core::workbench_line_numbers LineNumbers   = core::workbench_line_numbers::shown;
		core::workbench_one_pane     OnePane       = core::workbench_one_pane::disabled;
		std::uint32_t                FilesWidth = 320U, ConversationsWidth = 320U, RepositoriesWidth = 300U;
		/// [[BPR-0783]].
		home_view_state           Home;
		workbench_window_geometry Geometry;
		/// [[BPR-1130]].
		core::workbench_updates_line UpdatesLine     = core::workbench_updates_line::folded;
		std::optional<std::uint32_t> SummaryFraction = { };
		/// [[BPR-1334]].
		std::optional<std::uint32_t> LineDetailsHeight = { };
		/// [[BPR-1588]].
		workbench_status_drawer StatusDrawer = { };
		/// [[BPR-2333]].
		std::optional<std::uint32_t> SideChatWidth                                     = { };
		auto                         operator<=>(const workbench_window_layout&) const = default;
	};
	struct workbench_profile_preferences
	{
		review_behaviour_settings   Behaviour;
		workbench_window_layout     NewWindowDefaults;
		core::writing_hook_settings WritingHooks = { };
		/// [[BPR-1301]]. One absolute path run in place of `claude` for every
		/// Claude launch in this profile; empty runs `claude` as before. An
		/// agent-free build carries it unread, so its saves keep it.
		std::string ClaudeWrapper = { };
		/// [[BPR-1375]], owner 2026-10-09. The model every Claude request in
		/// this profile names with `--model`; empty leaves the choice to
		/// Claude. Stored only as `core::storable_claude_model` admits it.
		std::string ClaudeModel                                             = { };
		auto        operator<=>(const workbench_profile_preferences&) const = default;
	};
	[[nodiscard]] inline auto window_layout(const workbench_layout_settings& aSettings) -> workbench_window_layout
	{
		return { aSettings.Files, aSettings.Conversations, aSettings.Repositories, aSettings.LineNumbers, aSettings.OnePane,
				 aSettings.FilesWidth, aSettings.ConversationsWidth, aSettings.RepositoriesWidth, aSettings.Home, aSettings.Geometry,
				 aSettings.UpdatesLine, aSettings.SummaryFraction, aSettings.LineDetailsHeight, aSettings.StatusDrawer, aSettings.SideChatWidth };
	}
	[[nodiscard]] inline auto combined_layout(const workbench_window_layout&   aLayout,
											  const review_behaviour_settings& aBehaviour) -> workbench_layout_settings
	{
		auto result              = workbench_layout_settings{ aLayout.Files, aLayout.Conversations, aLayout.Repositories, aLayout.LineNumbers, aLayout.OnePane,
															  aLayout.FilesWidth, aLayout.ConversationsWidth, aLayout.RepositoriesWidth, aBehaviour, aLayout.Home, aLayout.Geometry,
															  aLayout.UpdatesLine };
		result.SummaryFraction   = aLayout.SummaryFraction;
		result.LineDetailsHeight = aLayout.LineDetailsHeight;
		result.StatusDrawer      = aLayout.StatusDrawer;
		result.SideChatWidth     = aLayout.SideChatWidth;
		return result;
	}
	[[nodiscard]] inline auto valid(const workbench_window_layout& aLayout) noexcept -> bool
	{
		const auto drawer = [](const core::workbench_drawer_state aValue) { return aValue == core::workbench_drawer_state::expanded || aValue == core::workbench_drawer_state::collapsed; };
		const auto width  = [](const std::uint32_t aValue) { return aValue >= minimum_workbench_drawer_width && aValue <= maximum_workbench_drawer_width; };
		return drawer(aLayout.Files) && drawer(aLayout.Conversations) && drawer(aLayout.Repositories)
			&& (aLayout.LineNumbers == core::workbench_line_numbers::shown || aLayout.LineNumbers == core::workbench_line_numbers::hidden)
			&& (aLayout.OnePane == core::workbench_one_pane::disabled || aLayout.OnePane == core::workbench_one_pane::enabled)
			&& width(aLayout.FilesWidth) && width(aLayout.ConversationsWidth) && width(aLayout.RepositoriesWidth)
			&& valid(aLayout.Home) && valid(aLayout.Geometry)
			&& (!aLayout.SummaryFraction || (*aLayout.SummaryFraction > 0 && *aLayout.SummaryFraction < 10000))
			&& valid_line_details_height(aLayout.LineDetailsHeight) && valid(aLayout.StatusDrawer) && valid_side_chat_width(aLayout.SideChatWidth)
			&& (aLayout.UpdatesLine == core::workbench_updates_line::folded || aLayout.UpdatesLine == core::workbench_updates_line::open);
	}
	[[nodiscard]] inline auto valid(const workbench_profile_preferences& aPreferences) noexcept -> bool
	{
		return core::valid(aPreferences.WritingHooks) && core::storable_agent_wrapper(aPreferences.ClaudeWrapper) && core::storable_claude_model(aPreferences.ClaudeModel) && valid(aPreferences.Behaviour) && valid(aPreferences.NewWindowDefaults)
			&& aPreferences.NewWindowDefaults.Geometry == workbench_window_geometry{ }
		&& aPreferences.NewWindowDefaults.UpdatesLine == core::workbench_updates_line::folded
			&& !aPreferences.NewWindowDefaults.SummaryFraction && !aPreferences.NewWindowDefaults.LineDetailsHeight
			&& aPreferences.NewWindowDefaults.StatusDrawer == workbench_status_drawer{ } && !aPreferences.NewWindowDefaults.SideChatWidth;
	}
	inline constexpr std::size_t maximum_workbench_window_layouts = 32U;
	enum class workbench_settings_failure : std::uint8_t {
		unavailable,
		cancelled,
	};

	/// \brief Describes the workbench settings error record.
	struct workbench_settings_error
	{
		workbench_settings_failure Failure = workbench_settings_failure::unavailable;

		auto operator<=>(const workbench_settings_error&) const = default;
	};

	template <typename Value>
	using workbench_settings_result = std::expected<Value, workbench_settings_error>;

	/// \brief Provides the workbench settings port contract.
	///
	/// \details The host calls this on the effect executor, never on the decision
	/// lane, and marshals the answer back as a typed terminal. An absent durable
	/// record is not a failure: an implementation with nothing stored returns the
	/// default settings.
	class workbench_settings_port
	{
	public:
		virtual ~workbench_settings_port() = default;
		/// An adapter binds this legacy surface to an explicitly admitted window.
		[[nodiscard]] virtual auto window() const noexcept -> core::bpr_window_id { return { }; }
		[[nodiscard]] virtual auto profile_scoped() const noexcept -> bool { return false; }
		[[nodiscard]] virtual auto load_preferences(std::stop_token aStop) -> workbench_settings_result<workbench_profile_preferences>
		{
			auto loaded = load(aStop);
			if (!loaded) {
				return std::unexpected(loaded.error());
			}
			// [[BPR-0783]]. A window's Home view is never a profile default. The
			// durable adapter strips it; stripping it here too makes that
			// structural, so no legacy window-bound port can carry one through.
			auto defaults     = window_layout(*loaded);
			defaults.Home     = { };
			defaults.Geometry = { };
			return workbench_profile_preferences{ loaded->Behaviour, defaults, loaded->WritingHooks, loaded->ClaudeWrapper, loaded->ClaudeModel };
		}
		[[nodiscard]] virtual auto store_preferences(const workbench_profile_preferences& aPreferences,
													 std::stop_token                      aStop) -> workbench_settings_result<void>
		{
			// Compatibility for legacy in-memory ports. Durable adapters override
			// this operation; window stores never invoke it.
			auto settings          = combined_layout(aPreferences.NewWindowDefaults, aPreferences.Behaviour);
			settings.WritingHooks  = aPreferences.WritingHooks;
			settings.ClaudeWrapper = aPreferences.ClaudeWrapper;
			settings.ClaudeModel   = aPreferences.ClaudeModel;
			return store(settings, aStop);
		}
		/// Retains only explicitly authoritative stable window IDs; empty removes all layout rows.
		[[nodiscard]] virtual auto retain_windows(std::span<const core::bpr_window_id>, std::stop_token) -> workbench_settings_result<void>
		{
			return std::unexpected(workbench_settings_error{ });
		}

		[[nodiscard]] virtual auto erase_window(core::bpr_window_id, std::stop_token) -> workbench_settings_result<void>
		{
			return std::unexpected(workbench_settings_error{ });
		}

		[[nodiscard]] virtual auto load(std::stop_token aStop)
			-> workbench_settings_result<workbench_layout_settings> = 0;
		[[nodiscard]] virtual auto store(
			const workbench_layout_settings& aSettings,
			std::stop_token                  aStop)
			-> workbench_settings_result<void> = 0;
	};

	/// \brief Describes the workbench layout delta record.
	///
	/// \details Drawer widths only. Collapsed and expanded are semantic and travel
	/// in the core's drawer delta instead, so one meaning never has two carriers.
	struct workbench_layout_delta
	{
		std::uint32_t FilesWidth         = 0U;
		std::uint32_t ConversationsWidth = 0U;
		std::uint32_t RepositoriesWidth  = 0U;
		/// Absent until the window layout is loaded; the nested optional carries Reset.
		std::optional<std::optional<std::uint32_t>> SummaryFraction = { };
		/// [[BPR-1334]]. The same for the window's Line details height.
		std::optional<std::optional<std::uint32_t>> LineDetailsHeight = { };
		/// [[BPR-1588]]. The window's Status drawer, absent until the window
		/// layout is loaded.
		std::optional<workbench_status_drawer> StatusDrawer = { };
		/// [[BPR-2333]]. The same as Line details' for the item side chat's width.
		std::optional<std::optional<std::uint32_t>> SideChatWidth = { };

		auto operator<=>(const workbench_layout_delta&) const = default;
	};

	/// \brief Describes one file-drawer row by opaque semantic identity.
	struct workbench_file_projection
	{
		core::workbench_file_id File;
		std::string             Path;

		auto operator<=>(const workbench_file_projection&) const = default;
	};

	/// \brief [[BPR-0972]]. A bounded change to the published file order.
	///
	/// \details Removals name files that left; insertions carry each joining
	/// file at its position in the new order, ascending. A consumer removes
	/// first, then inserts.
	struct workbench_files_delta
	{
		std::vector<core::workbench_file_id>                           Removed;
		std::vector<std::pair<std::size_t, workbench_file_projection>> Inserted;

		auto operator<=>(const workbench_files_delta&) const = default;
	};

	/// \brief Describes the workbench projection record.
	///
	/// \details Every domain is engaged only when its published meaning changed,
	/// so a bounded change never forces presentation to rebuild the whole
	/// workbench. The host publishes nothing when no domain changed.
	struct workbench_projection
	{
		workbench_request_context                      Context;
		std::optional<core::workbench_selection_delta> Selection;
		std::optional<core::workbench_drawer_delta>    Drawers;
		/// [[BPR-1295]]. What showing the drawers would open, published when
		/// it changes, so the hide-and-show command can name it.
		std::optional<core::workbench_drawer_restore_delta> DrawerRestore;
		std::optional<core::workbench_line_numbers_delta>   LineNumbers;
		std::optional<core::workbench_one_pane_delta>       OnePane;
		/// [[BPR-1130]]. The Updates line's fold, published when it changes
		/// and once when this window's choice is restored.
		std::optional<core::workbench_updates_line_delta>     UpdatesLine;
		std::optional<core::workbench_command_delta>          Commands;
		std::optional<workbench_layout_delta>                 Layout;
		std::optional<std::vector<workbench_file_projection>> Files;
		/// [[BPR-0972]]. A bounded change to the last published file order,
		/// published instead of `Files` when a retained receipt moves one file.
		std::optional<workbench_files_delta> FilesDelta;
		/// [[BPR-0661]]. Published when the preferences change, when they are
		/// first loaded, and again when a change was refused so the page
		/// reverts to what the host holds.
		std::optional<review_behaviour_settings> Behaviour;
		/// [[BPR-0727]]. The reason the core refused the gesture this
		/// publication answers, when it refused one. A refusal is an event,
		/// not a retained state, so it is published each time it happens and
		/// never carried into a later publication.
		std::optional<core::workbench_reason_code> Refusal;
		/// [[BPR-0783]]. The window's Home view: published when the layout is
		/// first loaded and whenever the accepted view changes, and again when a
		/// view was refused so Home reverts to what the host holds.
		std::optional<home_view_state> HomeView;
		/// Published once after this window's load, never as a sibling preference.
		std::optional<workbench_window_geometry> Geometry;
		/// [[BPR-2191]]. Published when the pending open starts, opens its
		/// file or is cancelled.
		std::optional<workbench_pending_open_projection> PendingOpen;

		auto operator<=>(const workbench_projection&) const = default;
	};

	/// \brief Checks whether the supplied projection carries no changed domain.
	[[nodiscard]] constexpr auto empty(
		const workbench_projection& aProjection) noexcept -> bool
	{
		return !aProjection.Selection.has_value()
			&& !aProjection.Drawers.has_value()
			&& !aProjection.DrawerRestore.has_value()
			&& !aProjection.LineNumbers.has_value()
			&& !aProjection.OnePane.has_value()
			&& !aProjection.UpdatesLine.has_value()
			&& !aProjection.Commands.has_value()
			&& !aProjection.Layout.has_value()
			&& !aProjection.Files.has_value()
			&& !aProjection.FilesDelta.has_value()
			&& !aProjection.Behaviour.has_value()
			&& !aProjection.Refusal.has_value()
			&& !aProjection.HomeView.has_value()
			&& !aProjection.Geometry.has_value()
			&& !aProjection.PendingOpen.has_value();
	}

	enum class workbench_host_failure : std::uint8_t {
		observation_unavailable,
		observation_limit,
		settings_unavailable,
		selected_file_binary,
		selected_file_missing_left,
		selected_file_missing_right,
		selected_file_missing_both,
		selected_file_ambiguous,
		selected_file_cancelled,
		selected_file_comparison_unavailable,
		selected_file_stale,
		host_failure,
		/// RFC-BPR-0089. A hidden commit changed the file between shown ones.
		selected_file_split_by_commit_filter,
	};

	/// \brief Describes the workbench failure publication record.
	struct workbench_failure_publication
	{
		workbench_request_context Context;
		workbench_host_failure    Failure = workbench_host_failure::host_failure;

		auto operator<=>(const workbench_failure_publication&) const = default;
	};

	/// \brief Provides the workbench projection port contract.
	///
	/// \details Both operations run on the decision lane inside the host's
	/// exception boundary. A stale, superseded, cancelled, duplicate, or foreign
	/// terminal reaches neither operation.
	class workbench_projection_port
	{
	public:
		virtual ~workbench_projection_port() = default;

		virtual void publish(const workbench_projection& aProjection)    = 0;
		virtual void fail(const workbench_failure_publication& aFailure) = 0;
	};

	enum class workbench_terminal_rejection : std::uint8_t {
		none,
		unknown_request,
		inexact_terminal,
		superseded,
		cancelled,
	};
} // namespace bpr::application

#endif // BPR_SRC_APPLICATION_INCLUDE_BPR_APPLICATION_WORKBENCH_RUNTIME_PORTS_HPP
