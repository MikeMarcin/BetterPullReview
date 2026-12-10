#ifndef BPR_SRC_CORE_INCLUDE_BPR_CORE_OPERATION_DIAGNOSIS_HPP
#define BPR_SRC_CORE_INCLUDE_BPR_CORE_OPERATION_DIAGNOSIS_HPP

#include "bpr/core/agent_follow_up.hpp"
#include "bpr/core/agent_profile.hpp"
#include "bpr/core/review_submission_refusal.hpp"

#include <compare>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace bpr::core {
	/// \brief [[BPR-1828]]. Which family of host operations a diagnostic
	/// line belongs to. Each family is one diagnostic operation in the log.
	enum class operation_diagnosis_family : std::uint8_t {
		/// Agent setup's Check it works (`agent.setup_check`).
		agent_setup,
		/// A disposable agent workspace made or removed (`agent.workspace`).
		agent_workspace,
		/// A write to, or read for a write to, the pull request on GitHub
		/// (`github.review_mutation`).
		review_mutation,
		/// [[BPR-1829]]. Device sign-in, token renewal, Sign out and the
		/// selected account changing (`github.sign_in`).
		sign_in,
		/// [[BPR-1829]]. A credential vault slot stored, loaded or deleted
		/// (`credential.vault`).
		credential_vault,
		/// [[BPR-1829]]. An updater check, download, verification or
		/// installation handoff (`updater.release`).
		updater,
		/// [[BPR-1831]]. A SQLite store opened, migrated, read or written
		/// (`storage.database`).
		storage,
		/// [[BPR-1831]]. The linked clone scan and its checks
		/// (`workspace.clone_scan`).
		clone_scan,
		/// [[BPR-1831]]. One source search execution (`search.source`).
		source_search,
		/// [[BPR-1831]]. A body image or avatar fetch (`image.fetch`).
		image_fetch,
		/// [[BPR-1831]]. A queue notification handed to the platform
		/// (`notification.delivery`).
		notification,
		/// [[BPR-1830]]. The read-only MCP context helper run for one request
		/// (`agent.mcp_helper`).
		mcp_helper,
		/// [[BPR-1830]]. A review tour imported, or read from or published to
		/// the pull request by `bpr tour` (`tour.operation`).
		tour,
		/// [[BPR-1830]]. A Review Cycle round frozen, granted, read, answered,
		/// exported, imported or sent (`cycle.round`).
		cycle_round,
		/// [[BPR-2322]]. A question asked, a text proposed or a proposal used
		/// in the side chat about one review item (`agent.side_chat`).
		side_chat,
		/// [[BPR-2325]]. What a finding card's kept disposition did on its
		/// own (`agent.finding_card`).
		finding_card,
		/// [[BPR-2324]]. A window's document tabs (`workbench.tabs`).
		workbench_tabs,
	};

	/// \brief [[BPR-1828]]. What one operation line is about.
	enum class operation_action : std::uint8_t {
		/// A preset agent's sign-in status run, and its `--version` run.
		agent_status_check,
		/// The plain-text harness's check that its program can run.
		agent_program_check,
		/// A custom agent's own check command, or its launchability.
		agent_custom_check,
		/// A disposable workspace materialized for one agent invocation.
		workspace_materialize,
		/// That workspace removed again.
		workspace_cleanup,
		/// The pull request read again before a write.
		observe_target,
		/// One comment publication and its reconciliation.
		publish_comment,
		/// A read-only repair of an earlier publication attempt.
		reconcile_publication,
		/// One read-only pass over retained publication joins.
		repair_publications,
		resolve_thread,
		unresolve_thread,
		add_reaction,
		remove_reaction,
		edit_description,
		edit_comment,
		search_reviewers,
		request_reviewer,
		/// [[BPR-1829]]. One device sign-in flow, from its device-code request
		/// to its terminal stage.
		device_sign_in,
		/// [[BPR-1829]]. One renewal of a device grant's access token.
		token_renewal,
		/// [[BPR-1829]]. Sign out of the selected account.
		sign_out,
		/// [[BPR-1829]]. The selected account replaced, gained or lost.
		account_change,
		/// [[BPR-1829]]. The account credential's vault slot.
		vault_store,
		vault_load,
		vault_delete,
		/// [[BPR-1829]]. The refresh material's vault slot beside it.
		refresh_store,
		refresh_load,
		refresh_delete,
		/// [[BPR-1829]]. The updater's effect jobs.
		update_check,
		update_download,
		update_verify,
		/// The release read again immediately before installing.
		update_refresh,
		/// Installation handed to the platform installer.
		update_apply,
		/// [[BPR-1831]]. A store's connection opened and its policy applied;
		/// `Schema` is the version found.
		storage_open,
		/// [[BPR-1831]]. A store's schema version written (a fresh store's
		/// creation is a migration from 0); `Schema` is the new version.
		storage_migrate,
		/// [[BPR-1831]]. A read-only statement failed.
		storage_read,
		/// [[BPR-1831]]. A writing statement failed.
		storage_write,
		/// [[BPR-1831]]. A statement failed before it could be classified
		/// as a read or a write (it did not prepare).
		storage_statement,
		/// [[BPR-1831]]. The listed clone folders scanned for a repository's
		/// clones; `Count` is the clones found.
		clone_scan,
		/// [[BPR-1831]]. A remembered clone link checked again.
		clone_verify,
		/// [[BPR-1831]]. The clone folders and links read from their store.
		clone_load,
		/// [[BPR-1831]]. One source search execution.
		source_search,
		/// [[BPR-1831]]. One body image fetch.
		image_fetch,
		/// [[BPR-1831]]. One avatar fetch.
		avatar_fetch,
		/// [[BPR-1831]]. One queue notification handed to the platform.
		notification_deliver,
		/// [[BPR-1831]]. The reviewer asked once for notification permission.
		notification_permission,
		/// [[BPR-1831]]. The reviewer chose a delivered notification.
		notification_activate,
		/// [[BPR-1830]]. The MCP context helper started for one request and
		/// its answer.
		mcp_helper_request,
		/// [[BPR-1830]]. Tours offered for import, as read from the pull request.
		tour_observe_imports,
		/// [[BPR-1830]]. One offered tour imported into the private draft.
		tour_import,
		/// [[BPR-1830]]. `bpr tour open`: the pull request read for a draft.
		tour_open,
		/// [[BPR-1830]]. `bpr tour source`: one pinned source read.
		tour_source,
		/// [[BPR-1830]]. `bpr tour counts`: the conversations read and counted.
		tour_counts,
		/// [[BPR-1830]]. `bpr tour preview`/`publish`: the plan prepared.
		tour_preview,
		/// [[BPR-1830]]. `bpr tour publish`: the confirmed plan published.
		tour_publish,
		/// [[BPR-1830]]. A round draft frozen into a round.
		cycle_round_freeze,
		/// [[BPR-1830]]. A frozen round granted to a harness.
		cycle_round_grant,
		/// [[BPR-1830]]. A round's grant withdrawn.
		cycle_round_revoke,
		/// [[BPR-1830]]. A granted round read by its harness.
		cycle_round_read,
		/// [[BPR-1830]]. A granted harness's response appended (acting on it).
		cycle_round_respond,
		/// [[BPR-1830]]. A response file imported into a round by the reviewer.
		cycle_response_import,
		/// [[BPR-1830]]. A frozen round exported (rendered, or to a file).
		cycle_round_export,
		/// [[BPR-1830]]. A portable round bundle opened into quarantine.
		cycle_bundle_import,
		/// [[BPR-1830]]. What one Send to Agent of a round observed, recorded.
		cycle_round_send,
		/// [[BPR-1850]]. An activity poll GitHub answered 200: the list changed.
		/// `count` is the wire requests the poll sent.
		activity_poll_changed,
		/// [[BPR-1850]]. An activity poll answered 304 (`count`: wire requests).
		activity_poll_unchanged,
		/// [[BPR-1850]]. An activity poll that failed, was rate limited or is
		/// not supported for the sign-in (`count`: wire requests).
		activity_poll,
		/// [[BPR-1850]]. Activity notifications decided by one poll and handed
		/// to the platform (`count`); `unavailable` when it has no surface.
		activity_post,
		/// [[BPR-1850]]. New activity not announced: read, another reason or
		/// focused (`count`).
		activity_suppress,
		/// [[BPR-1850]]. The reviewer chose an activity notification.
		activity_activate,
		/// [[BPR-1867]]. Pull requests with new activity handed on, so a window
		/// showing one reads it again (`count`).
		activity_refresh,
		/// [[BPR-1879]]. The clone BetterPullReview keeps for a repository,
		/// downloaded or found in place; a clone-scan line.
		clone_keep,
		/// [[BPR-1884]]. The kept clone brought up to a pull request before a
		/// question; a clone-scan line.
		clone_refresh,
		/// A native question refused before process dispatch.
		native_continuation,
		/// [[RFC-BPR-0105]]. A review submission the reviewer pressed
		/// (`count`: the comments it carries).
		review_submit_request,
		/// [[RFC-BPR-0105]]. One wait before sending, with what it waited
		/// for (`submit_subject`) and how long.
		review_submit_wait,
		/// [[RFC-BPR-0105]]. Sending began (`duration_ms` since the press).
		review_submit_send,
		/// [[RFC-BPR-0105]]. A completion that no longer matched what the
		/// window was doing, and why (`submit_subject`).
		review_submit_drop,
		/// [[RFC-BPR-0105]]. How the visible submission ended
		/// (`submit_subject`), `duration_ms` since the press.
		review_submit_end,
		/// [[BPR-2261]]. A retained workspace checked before it is used
		/// again (a turn reattaching, or the setup's workspace check):
		/// nothing is made, so it is never said as materialized.
		workspace_verify,
		/// [[BPR-2263]]. A refusal before sending that the window repairs
		/// itself (`submit_subject=repairing`), and how the repair went
		/// (`repaired`: the same request sent again; `repair_failed`).
		review_submit_repair,
		/// [[BPR-2322]]. One question in an item's side chat, from its send
		/// to its answer (or why there is none).
		side_chat_ask,
		/// [[BPR-2322]]. One apply action's text asked for (Update suggested
		/// comment, Update draft, Draft reply), until it is shown or refused.
		side_chat_propose,
		/// [[BPR-2322]]. Use on a proposal: applied, or refused and why.
		side_chat_apply,
		/// [[BPR-2325]]. Findings whose draft was deleted are open again;
		/// `Count` is how many.
		finding_draft_cleared,
		/// [[BPR-2324]]. A pull request opened again brought back its
		/// remembered tabs: `count` came back and `tabs_dropped` did not,
		/// their files gone from the pull request.
		tabs_restore,
		/// [[BPR-2329]]. One draft-state change (Ready for review or Convert
		/// to draft) GitHub was asked for, and its outcome.
		change_draft_state,
		/// [[BPR-2329]]. One Enable auto-merge, and its outcome.
		enable_auto_merge,
		/// [[BPR-2329]]. One Disable auto-merge, and its outcome.
		disable_auto_merge,
		/// [[BPR-2498]]. The reviewer's fetch of a pull request's head,
		/// without the per-file limit; a clone-scan line
		/// (`connection_failed`, `sign_in_refused` or `fetch_failed` when it
		/// fails). [[BPR-2499]]. Into the linked clone's object store:
		/// `locked` when another Git command holds a lock there, `unsupported`
		/// for a shallow, partial or otherwise unsuitable clone.
		head_fetch,
		/// [[BPR-2323]]. Discard on a side chat's proposal or proposed edit
		/// of a finding: the apply action it was for, and lengths only.
		side_chat_discard,
		/// [[BPR-2323]]. Update draft on a finding whose updated comment its
		/// changed draft did not take: `update_draft`, and the draft's
		/// length before and after; refused (`target_changed`) when the
		/// draft changed again before the edit was kept.
		side_chat_update_draft,
		/// [[BPR-2323]]. Restore original on a finding a side chat updated
		/// or edited: the apply action it undoes, and the comment's length
		/// before and after.
		side_chat_restore,
	};

	/// \brief [[RFC-BPR-0105]]. What a review submission line is about: what
	/// a wait waited for, why a completion was dropped, or how it ended.
	enum class review_submission_note : std::uint8_t {
		none,
		// Waits.
		pending_comments,
		review_lane,
		// Drops.
		superseded,
		retired,
		// Endings.
		published,
		not_published,
		outcome_unknown,
		wait_expired,
		// [[BPR-2263]]. Repairs.
		repairing,
		repaired,
		repair_failed,
	};

	/// \brief [[BPR-1828]]. Why an operation did not succeed: a closed set
	/// drawn from each family's own typed failure. `none` on a start and a
	/// success.
	enum class operation_failure : std::uint8_t {
		none,
		// Shared.
		cancelled,
		unavailable,
		// Agent setup (core::agent_setup_failure).
		agent_not_found,
		program_refused,
		no_program_chosen,
		not_signed_in,
		failed_to_start,
		status_unreadable,
		timed_out,
		workspace_unavailable,
		// Agent workspace (application::agent_workspace_failure and, for an
		// unavailable one, its agent_workspace_unavailable_reason).
		invalid_request,
		stale,
		cleanup_failed,
		copy_failed,
		download_failed,
		connection_failed,
		sign_in_refused,
		too_large,
		clone_needed,
		// Review mutation (application::review_mutation_failure).
		refused_by_server,
		undesignated_target,
		target_moved,
		stale_head,
		unsupported,
		target_unavailable,
		malformed_response,
		incompatible_body,
		credential_unavailable,
		credential_tool_failed,
		unplaceable_line,
		refused_not_published,
		settled_not_published,
		off_hunk_refused,
		not_confirmed,
		/// An edit found GitHub's text changed since editing began; nothing
		/// was written.
		conflict,
		// [[BPR-1829]]. Sign-in (core::device_authorization_reason_code and
		// application::device_authorization_refresh_failure); `timed_out`,
		// `malformed_response` and `cancelled` are shared.
		authorization_denied,
		authorization_expired,
		device_flow_disabled,
		device_flow_unavailable,
		network_unavailable,
		certificate_rejected,
		redirect_rejected,
		response_too_large,
		vault_unavailable,
		refresh_absent,
		refresh_rejected,
		transport_failed,
		storage_failed,
		/// Sign out found no account or flow to end.
		no_session,
		// [[BPR-1829]]. Credential vault (the application vault port's typed failure);
		// `invalid_request`, `unavailable` and `cancelled` are shared.
		locked,
		access_denied,
		corrupt,
		operation_failed,
		allocation_failure,
		// [[BPR-1829]]. Updater (core::release_update_reason); `timed_out`,
		// `unavailable`, `cancelled`, `certificate_rejected` and
		// `redirect_rejected` are shared.
		/// A policy reason (current, skipped, disabled, an ineligible
		/// installation, not due, no candidate) ended an effect job.
		policy_refused,
		access_required,
		unauthenticated,
		forbidden,
		inaccessible,
		offline,
		rate_limited,
		malformed_release,
		invalid_version,
		unstable_release,
		no_compatible_asset,
		ambiguous_asset,
		invalid_digest,
		size_limit,
		unsafe_archive,
		invalid_bundle,
		wrong_architecture,
		wrong_signer,
		digest_mismatch,
		changed_candidate,
		busy,
		stale_completion,
		invalid_progress,
		identity_exhausted,
		installer_unavailable,
		flush_failed,
		quit_refused,
		recovery_required,
		shutdown,
		// [[BPR-1831]]. Storage: a refused open (native_storage::failure) or
		// a statement's SQLite result class (and the shared `busy` and
		// `locked`).
		invalid_path,
		invalid_permissions,
		schema_mismatch,
		integrity_failure,
		quota_exceeded,
		platform_unsupported,
		io_error,
		read_only,
		constraint,
		not_a_database,
		cannot_open,
		sql_error,
		// [[BPR-1831]]. Clone scan.
		not_a_clone,
		no_matching_remote,
		scan_failed,
		store_unreadable,
		// [[BPR-1831]]. Source search (and the shared `unavailable` and
		// `identity_exhausted`).
		search_failed,
		resource_limit,
		// [[BPR-1831]]. Image and avatar fetch (and the shared `too_large`
		// and `unsupported`).
		fetch_failed,
		blocked,
		over_limit,
		// [[BPR-1831]]. Notification.
		permission_refused,
		unattributable_activation,
		// [[BPR-1830]]. MCP helper (application::mcp_helper_refusal, and how
		// its run ended).
		no_helper,
		not_pinned,
		network_location,
		already_running,
		helper_failed,
		// [[BPR-1830]]. Tour: the CLI's error classes, and an import's refusals.
		invalid_input,
		interaction_required,
		authentication_unavailable,
		transport_unavailable,
		remote_incomplete,
		outcome_unknown,
		storage_unavailable,
		local_failure,
		not_offered,
		draft_exists,
		target_mismatch,
		refused,
		// [[BPR-1830]]. Review Cycle round (application::cycle_store_failure,
		// a grant's authorization and a response's or bundle's refusal);
		// `corrupt`, `busy`, `invalid_bundle` ([[BPR-1829]]) and
		// `schema_mismatch` ([[BPR-1831]]) are shared.
		wrong_profile,
		not_found,
		operation_reused,
		bounds,
		object_unavailable,
		quota,
		preview_stale,
		store_damaged,
		not_granted,
		revoked,
		wrong_target,
		not_authorized,
		read_failed,
		// [[BPR-1879]]. A kept clone was not made (or not linked).
		keep_failed,
		// [[BPR-1884]].
		refresh_failed,
		// [[BPR-2295]]. An agent workspace whose history Git could not walk:
		// the source holds the head but not its ancestors.
		history_missing,
	};

	/// \brief [[BPR-1831]]. Which SQLite store a storage line is about, by its
	/// file's fixed name; `unknown` when a statement's store could not be told.
	enum class operation_store : std::uint8_t {
		unknown,
		other,
		agent_setup,
		appearance_settings,
		diagnostic_preferences,
		workbench_settings,
		review_queue,
		review_ledger,
		review_tours,
		review_cycles,
		review_overviews,
		window_restoration,
		remembered_connections,
		device_bindings,
		review_mutation_recovery,
		epoch_catalog,
		markdown_images,
		insights,
		profile_registry,
		release_update,
		update_draft_recovery,
		clone_ledger,
		/// [[BPR-1844]]. The remembered view filters.
		view_filters,
		/// [[BPR-1850]]. Activity notifications' setting and seen threads.
		pull_request_activity,
	};

	/// \brief [[BPR-1828]]. How an agent setup check's process run ended,
	/// as the host's run outcome names it; `none` when no process ran.
	/// [[BPR-1830]]. Also how an MCP helper run ended.
	enum class operation_process : std::uint8_t {
		none,
		success,
		private_storage_failure,
		failed_to_start,
		workspace_unavailable,
		nonzero_exit,
		protocol_failure,
		cancelled,
		timeout,
		stale_result,
	};

	/// \brief Closed publication lifecycle and exact transport-operation stages.
	enum class tour_publication_stage : std::uint8_t {
		preview,
		admission,
		discovery,
		recovery,
		publish,
		factory,
		identity_check,
		request_preparation,
		baseline_read,
		journal,
		verification,
		terminal,
		stop,
		list_reviews,
		read_review,
		list_comments,
		create_pending,
		update_comment,
		update_summary,
		submit_comment,
		discard_pending,
		update_description,
		list_issue_comments,
		create_issue_comment,
		update_issue_comment,
		update_pending_comment,
		plan_validation,
		recovery_open,
		lease,
		configuration,
		binding,
		journal_read,
		credential_scope,
		journal_save,
		create_file_comment,
		list_file_comments
	};
	/// \brief State observed by the publisher, never inferred from a failed request.
	enum class tour_publication_trace_state : std::uint8_t { none,
															 unavailable,
															 ready,
															 staged,
															 outcome_unknown,
															 conflict,
															 published,
															 description_attention,
															 partial };
	/// \brief Safe lifecycle metadata; Attempt is a full authority/key digest or none.
	struct tour_publication_trace
	{
		tour_publication_stage       Stage                                            = tour_publication_stage::preview;
		tour_publication_trace_state State                                            = tour_publication_trace_state::none;
		std::string                  Attempt                                          = "none";
		std::uint16_t                HttpStatus                                       = 0;
		auto                         operator<=>(const tour_publication_trace&) const = default;
	};

	/// \brief [[BPR-2295]]. Where an agent workspace's head came from.
	enum class workspace_source : std::uint8_t {
		/// No branch was reached: the request was refused before one.
		none,
		/// The pull request's files only, on a sparse review with no clone.
		pull_request_files,
		/// The linked clone holds the head and lends it.
		borrowed,
		/// The clone was asked for the head alone and lacked it.
		head_from_clone,
		/// The clone, and a fetched delta of what it lacks.
		delta,
		/// The review's cache, walking the head's history.
		cache_copy,
		/// The review's cache, its history ending at the head (and base)
		/// because the cache could not walk past them.
		cache_copy_shallow,
	};

	/// \brief [[BPR-2295]]. The Git command an agent workspace failed in.
	enum class workspace_git_command : std::uint8_t {
		none,
		init,
		rev_parse,
		ls_tree,
		pack_objects,
		rev_list,
		hash_object,
		index_pack,
		cat_file,
		read_tree,
		checkout_index,
		config,
		other,
	};

	/// \brief [[BPR-2295]]. Git's own words on an agent workspace failure,
	/// as a fixed class: the diagnostics log names no object or path.
	enum class workspace_git_error : std::uint8_t {
		none,
		/// `error: Could not read <object>`.
		could_not_read,
		/// `fatal: Failed to traverse parents of commit <commit>`.
		failed_to_traverse_parents,
		/// `missing`, `unable to read` or `bad object` naming an object.
		missing_object,
		/// Anything else Git wrote.
		other,
	};

	/// \brief [[BPR-2497]]. Git's own words on a failed `gh repo clone`, as
	/// a fixed class: the log names the error, never an object, path or host
	/// message.
	enum class git_clone_error : std::uint8_t {
		/// Git wrote nothing.
		none,
		/// The borrowed clone was refused as a reference (shallow, grafted,
		/// a linked worktree, or not a repository).
		reference_refused,
		/// GitHub refused the account (`Authentication failed`, HTTP 401 or
		/// 403, `Repository not found`).
		authentication,
		/// The connection failed or was cut (`Could not resolve host`,
		/// `early EOF`, `the remote end hung up`, `RPC failed`).
		connection,
		/// GitHub would not send the asked-for commit (`not our ref`, an
		/// unadvertised object, a revision not found).
		object_not_served,
		/// Git could not store the pack it received: `index-pack` died or
		/// failed, as it does when the per-file limit stops it, and the clone
		/// removed what it had written.
		pack_not_stored,
		/// GitHub's pack lacked objects Git needed (`did not send all
		/// necessary objects`, `missing`, `bad object`, `unable to read`).
		incomplete_pack,
		/// Anything else Git wrote.
		other,
		/// [[BPR-2499]]. Another Git command holds a lock the command needed
		/// (`Unable to create '….lock': File exists`, `cannot lock ref`).
		locked,
	};

	/// \brief [[BPR-2497]]. Why the delta an agent workspace asked for was
	/// not used. The workspace then holds only the pull request's files.
	enum class workspace_delta_failure : std::uint8_t {
		/// No delta was asked for, or it was fetched.
		none,
		/// It was larger than the fetch may hold.
		too_large,
		/// The connection to GitHub failed.
		connection,
		/// GitHub refused the signed-in account.
		sign_in,
		/// Anything else: Git's class says what.
		failed,
	};

	/// \brief [[BPR-2321]]. What became of seeding a workspace from the
	/// linked clone's working tree ([[BPR-2294]]).
	enum class workspace_seed_outcome : std::uint8_t {
		/// No seed was tried: no clone, a managed clone, or not macOS.
		none,
		/// The workspace was seeded from the clone.
		seeded,
		/// The clone's extra files were so spread out that seeding would
		/// take more clone calls than its bound: every file was checked out.
		too_spread,
		/// The clone was no cache (a submodule, a hidden index entry, an
		/// index too large): every file was checked out.
		refused,
		/// A step failed part way: every file was checked out.
		failed,
	};

	/// \brief [[BPR-2345]]. The seed step that failed, on a `seed=failed`
	/// line.
	enum class workspace_seed_step : std::uint8_t {
		/// No step failed: the seed was not tried, or did not fail.
		none,
		/// Reading the head's tree (`ls-tree`).
		list,
		/// Listing the clone's folders.
		walk,
		/// Copying the clone's index, or making the workspace's folders.
		clone,
		/// Seeding the index from the head (`config`, `read-tree`, the
		/// hidden-entry check).
		read_tree,
		/// Finding the files that differ (`update-index --refresh`,
		/// `diff-files`).
		refresh,
		/// Checking the differing files out (`checkout-index`).
		checkout,
		/// The last guard (`clean -ffdx`) and its refresh.
		clean,
		/// The final check: files still modified, or untracked.
		verify,
	};

	/// \brief [[BPR-2321]]. The seed's steps and counts, on the
	/// `workspace_materialize` line.
	///
	/// \details `FoldersCloned` and `FilesCloned` count the `clonefile`
	/// calls (a whole folder, or one file in a folder that held something
	/// the head does not); `FilesWritten` the files checked out instead
	/// (the head's file count until the seed had found which differ);
	/// `Cleaned` the entries `clean` reported removing (a whole untracked
	/// folder is one). [[BPR-2345]]: `CheckoutMilliseconds`,
	/// `CleanMilliseconds` and `Cleaned` are always the seed's own; after a
	/// fallback the full checkout's are the `Fallback` fields. `Rewritten`
	/// counts the files the final check found modified and the seed checked
	/// out once more. On a failed seed, `Step` names the step, and for
	/// `verify` `Modified` and `Untracked` what the final check found.
	struct workspace_seed_trace
	{
		workspace_seed_outcome Outcome              = workspace_seed_outcome::none;
		std::uint32_t          WalkMilliseconds     = 0U;
		std::uint32_t          CloneMilliseconds    = 0U;
		std::uint32_t          RefreshMilliseconds  = 0U;
		std::uint32_t          CheckoutMilliseconds = 0U;
		std::uint32_t          CleanMilliseconds    = 0U;
		std::uint32_t          FoldersCloned        = 0U;
		std::uint32_t          FilesCloned          = 0U;
		std::uint32_t          FilesWritten         = 0U;
		std::uint32_t          Cleaned              = 0U;
		/// [[BPR-2345]].
		std::uint32_t       Rewritten                    = 0U;
		workspace_seed_step Step                         = workspace_seed_step::none;
		std::uint32_t       Modified                     = 0U;
		std::uint32_t       Untracked                    = 0U;
		std::uint32_t       FallbackCheckoutMilliseconds = 0U;
		std::uint32_t       FallbackCleanMilliseconds    = 0U;
		std::uint32_t       FallbackCleaned              = 0U;

		auto operator<=>(const workspace_seed_trace&) const = default;
	};

	/// \brief [[BPR-2364]]. The inputs to the loading decision, without object identities.
	struct review_loading_trace
	{
		bool                SelectedObjects = false;
		std::optional<bool> LoadedSparse;
		bool                SparseCapable  = false;
		bool                CacheHasParent = false;

		auto operator<=>(const review_loading_trace&) const = default;
	};

	[[nodiscard]] auto describe(const review_loading_trace& aTrace) -> std::string;

	/// \brief [[BPR-2295]]. How one agent workspace was made, or why not.
	struct workspace_trace
	{
		workspace_source      Source        = workspace_source::none;
		bool                  Sparse        = false;
		bool                  CloneGiven    = false;
		bool                  CloneHeldHead = false;
		workspace_git_command Command       = workspace_git_command::none;
		workspace_git_error   GitError      = workspace_git_error::none;
		/// [[BPR-2497]]. Written only when a delta was asked for and not
		/// used; the clone's Git error is `none` otherwise.
		workspace_delta_failure DeltaFailure = workspace_delta_failure::none;
		git_clone_error         DeltaGit     = git_clone_error::none;
		/// [[BPR-2321]]. Written only when a seed was tried.
		workspace_seed_trace                Seed;
		std::optional<review_loading_trace> Loading;

		auto operator<=>(const workspace_trace&) const = default;
	};

	[[nodiscard]] auto name(workspace_source aSource) noexcept -> std::string_view;
	[[nodiscard]] auto name(workspace_git_command aCommand) noexcept -> std::string_view;
	[[nodiscard]] auto name(workspace_git_error aError) noexcept -> std::string_view;
	[[nodiscard]] auto name(workspace_seed_outcome aOutcome) noexcept -> std::string_view;
	[[nodiscard]] auto name(workspace_seed_step aStep) noexcept -> std::string_view;

	/// \brief [[BPR-2295]]. The class of Git's standard error on a failed
	/// workspace command: its first recognized line, never its text.
	[[nodiscard]] auto classify_workspace_git_error(std::string_view aStandardError) noexcept -> workspace_git_error;

	[[nodiscard]] auto name(git_clone_error aError) noexcept -> std::string_view;
	[[nodiscard]] auto name(workspace_delta_failure aFailure) noexcept -> std::string_view;

	/// \brief [[BPR-2497]]. The class of Git's standard error on a failed
	/// clone: the first class, in a fixed order, any of its lines names. A
	/// cut connection also fails `index-pack`, so the connection is asked
	/// before the pack.
	[[nodiscard]] auto classify_git_clone_error(std::string_view aStandardError) noexcept -> git_clone_error;

	/// \brief [[BPR-2322]]. What a side chat line is about, without any of
	/// its words: the item's kind, the round, the apply action and the
	/// core's refusal. No question, answer, proposal, title, path or key.
	struct side_chat_trace
	{
		follow_up_subject_kind Item = follow_up_subject_kind::suggested_comment;
		/// The round the question is (from 1), or the rounds the chat had
		/// when the text was asked for or used.
		std::uint32_t                  Round = 0U;
		std::optional<follow_up_apply> Apply;
		follow_up_refusal              Refusal = follow_up_refusal::none;
		/// Lengths in characters (Unicode code points), never the text: the
		/// question asked; the answer, or the text proposed; and, for a
		/// proposal or a Use, the text it replaces (before) and the one put
		/// in its place (after).
		std::uint32_t QuestionChars = 0U;
		std::uint32_t AnswerChars   = 0U;
		std::uint32_t BeforeChars   = 0U;
		std::uint32_t AfterChars    = 0U;
		/// [[BPR-2323]]. The protocol of the agent the item's chat last ran
		/// with, never its program or profile; none when it has not run one
		/// (a Restore original or Update draft from the report alone). A
		/// line written before it reads back with none.
		std::optional<agent_protocol> Agent;

		auto operator<=>(const side_chat_trace&) const = default;
	};

	/// \brief [[BPR-1828]]. One host operation's diagnostic line: enums,
	/// counts, a duration and an exit code only.
	///
	/// \details Diagnostics are exported, so nothing here names a program
	/// path, workspace path, repository, account, thread, comment or body.
	/// `Count` is the family's one useful count: the process runs a check
	/// made, the reviewers a reviewer answer lists, or the comments a
	/// reconciliation read back. [[BPR-1829]]: a device sign-in's token
	/// polls, 1 when a vault load found or a delete removed its slot (0
	/// when absent), 1 when an account change leaves an account selected,
	/// and a download's received bytes. `Written` and `ReadBack` say, for a
	/// mutation, whether a write was sent and whether its outcome was
	/// learned by reading GitHub back. `Process` and `ExitCode` are an agent
	/// setup check's last process run.
	struct operation_diagnosis
	{
		operation_action   Action  = operation_action::agent_status_check;
		operation_failure  Failure = operation_failure::none;
		operation_process  Process = operation_process::none;
		std::optional<int> ExitCode;
		std::uint32_t      DurationMilliseconds = 0U;
		std::uint32_t      Count                = 0U;
		bool               Written              = false;
		bool               ReadBack             = false;
		/// [[BPR-1831]]. A storage line's store and schema version, written
		/// after the fixed keys as `store=STORE schema=N`; absent on every
		/// other family's line.
		std::optional<operation_store>        Store;
		std::uint32_t                         Schema = 0U;
		std::optional<tour_publication_trace> Tour   = std::nullopt;
		/// [[RFC-BPR-0105]]. Exactly on a review submission line, written
		/// after the fixed keys as `submit_subject=NOTE`.
		std::optional<review_submission_note> Submission = std::nullopt;
		/// [[BPR-2263]]. On a review submission end or repair line, the check
		/// that refused it before sending and why, written after the subject
		/// as `submit_check=CHECK submit_reason=REASON submit_part=PART`.
		std::optional<review_submission_refusal> Refusal = std::nullopt;
		/// [[BPR-2295]]. Exactly on a finished `workspace_materialize` line,
		/// when the host knows it, written after the fixed keys as
		/// `source=SOURCE sparse=0|1 clone=0|1 clone_head=0|1 git=COMMAND
		/// git_error=CLASS`. [[BPR-2321]]: when a seed from the linked clone
		/// was tried, then `seed=OUTCOME seed_walk_ms=N seed_clone_ms=N
		/// seed_refresh_ms=N seed_checkout_ms=N seed_clean_ms=N
		/// seed_folders=N seed_files=N seed_written=N seed_cleaned=N`.
		/// [[BPR-2345]]: then `seed_rewritten=N`; on a failed seed
		/// `seed_step=STEP seed_modified=N seed_untracked=N`; and when the
		/// seed did not seed, the full checkout's `fallback_checkout_ms=N
		/// fallback_clean_ms=N fallback_cleaned=N`.
		std::optional<workspace_trace> Workspace = std::nullopt;
		/// [[BPR-2322]]. Exactly on a side chat line, written after the fixed
		/// keys as `item=KIND round=N apply=ACTION|none refusal=REFUSAL
		/// question_chars=N answer_chars=N before_chars=N after_chars=N`.
		std::optional<side_chat_trace> SideChat = std::nullopt;
		/// [[BPR-2324]]. Exactly on a `tabs_restore` line, written after the
		/// fixed keys as `tabs_dropped=N`: the remembered tabs that did not
		/// come back.
		std::optional<std::uint32_t> TabsDropped = std::nullopt;

		auto operator<=>(const operation_diagnosis&) const = default;
	};

	[[nodiscard]] auto family(operation_action aAction) noexcept -> operation_diagnosis_family;

	/// \brief [[BPR-2322]]. The characters (Unicode code points) of UTF-8
	/// `aText`, saturated to 32 bits: what a side chat line says of a text.
	[[nodiscard]] auto character_count(std::string_view aText) noexcept -> std::uint32_t;

	/// \brief The stable lower-case names, empty outside each set.
	[[nodiscard]] auto name(operation_action aAction) noexcept -> std::string_view;
	[[nodiscard]] auto name(operation_failure aFailure) noexcept -> std::string_view;
	[[nodiscard]] auto name(operation_process aProcess) noexcept -> std::string_view;
	[[nodiscard]] auto name(operation_store aStore) noexcept -> std::string_view;
	[[nodiscard]] auto name(review_submission_note aNote) noexcept -> std::string_view;

	/// \brief Whether a line is one the host writes: known enums, a failure
	/// of the action's own family, a process and exit code only on an agent
	/// setup check or ([[BPR-1830]]) an MCP helper run (an exit code only
	/// with a process), and the write flags
	/// only on a review mutation or classified tour publication trace; a store
	/// exactly on a storage line, and a
	/// schema version only there ([[BPR-1831]]).
	[[nodiscard]] auto valid(const operation_diagnosis& aDiagnosis) noexcept -> bool;

	/// \brief The line for the diagnostics log, in fixed key order:
	/// `action=ACTION failure=FAILURE process=PROCESS exit=none|N
	/// duration_ms=N count=N written=0|1 read_back=0|1`, and on a storage
	/// line ` store=STORE schema=N` ([[BPR-1831]]). Empty when the line is
	/// not valid.
	[[nodiscard]] auto describe(const operation_diagnosis& aDiagnosis) -> std::string;

	/// \brief Reads exactly what `describe` writes; anything else is none.
	[[nodiscard]] auto parse_operation_diagnosis(std::string_view aText) -> std::optional<operation_diagnosis>;
} // namespace bpr::core

#endif // BPR_SRC_CORE_INCLUDE_BPR_CORE_OPERATION_DIAGNOSIS_HPP
