#ifndef BPR_SRC_APPLICATION_INCLUDE_BPR_APPLICATION_REVIEW_COMPOSITION_APPLICATION_HOST_HPP
#define BPR_SRC_APPLICATION_INCLUDE_BPR_APPLICATION_REVIEW_COMPOSITION_APPLICATION_HOST_HPP
#include "bpr/application/private_review_application_host.hpp"
#include "bpr/core/thread_reply_carry.hpp"
namespace bpr::application {
	/// \brief A bounded local workspace request. Bodies and provenance are reloaded by identity.
	struct review_composition_request
	{
		core::private_review_binding                    Binding;
		core::review_composition_mode                   Mode = core::review_composition_mode::reviewer_authored;
		std::vector<core::private_source_selection>     Sources;
		std::optional<core::private_composition_target> Target;
		std::string                                     Body;
	};
	struct review_composition_acceptance
	{
		core::review_composition_id          Composition;
		std::uint64_t                        ExpectedVersion = 0;
		core::private_source_reference       Candidate;
		std::optional<core::review_draft_id> Draft                 = { };
		std::uint64_t                        ExpectedDraftRevision = 0;
	};
	/// \brief Current host-owned material for each exact target in a split acceptance.
	struct composition_target_observation
	{
		core::private_review_binding Binding;
		core::diff_semantic_index    Index;
	};
	/// \brief Store acknowledgement carried from the storage lane to the existing shared draft owner.
	/// Runtime scopes and publication grants are never persisted or restored.
	class durable_draft_commit
	{
	public:
		[[nodiscard]] auto scope() const noexcept -> const core::private_review_scope& { return Scope; }
		[[nodiscard]] auto records() const noexcept -> std::span<const private_draft_record> { return Records; }
		[[nodiscard]] auto held_reviews() const noexcept -> std::span<const std::string> { return HeldReviews; }
		[[nodiscard]] auto removed_unused() const noexcept -> std::span<const core::review_draft_id> { return RemovedUnused; }
		[[nodiscard]] auto unused_retirement_frontier() const noexcept -> std::uint64_t { return UnusedBefore; }

	private:
		friend class review_composition_application_host;
		friend class private_publication_application_host;
		core::private_review_scope         Scope;
		std::vector<private_draft_record>  Records;
		std::vector<core::review_draft_id> RemovedUnused;
		std::vector<std::string>           HeldReviews;
		std::uint64_t                      UnusedBefore = 0;
	};
	struct review_composition_split
	{
		std::vector<private_composition_record>     Compositions;
		std::vector<core::private_source_selection> Unassigned;
	};
	/// \brief Local-only storage-lane orchestration. The caller posts results to the decision lane.
	/// The store outlives operations; this owner has no process, mutation, projection or executor port.
	class review_composition_application_host final
	{
	public:
		explicit review_composition_application_host(private_review_store_port& aStore)
			: Store(aStore)
		{ }
		[[nodiscard]] auto create(const review_composition_request&) -> private_run_result<private_composition_record>;
		/// \brief Splits all exact target partitions atomically; unanchored sources are returned explicitly.
		[[nodiscard]] auto split(const review_composition_request&) -> private_run_result<review_composition_split>;
		[[nodiscard]] auto revise(core::review_composition_id, std::uint64_t aExpectedVersion, std::string aBody) -> private_run_result<private_composition_record>;
		[[nodiscard]] auto target(core::review_composition_id, std::uint64_t aExpectedVersion, const core::private_composition_target&, const core::diff_semantic_index&) -> private_run_result<private_composition_record>;
		/// \brief Snapshots the exact unproposed workspace for one explicit existing invocation.
		[[nodiscard]] auto agent_intent(core::review_composition_id, std::uint64_t aExpectedVersion) -> private_run_result<private_run_intent>;
		/// \brief Accepts the whole bounded batch, or no workspace/draft changes. Current target is host-owned.
		[[nodiscard]] auto accept(std::span<const review_composition_acceptance>, const core::private_review_binding& aCurrent, const core::diff_semantic_index&, core::review_draft_scope_id aRuntimeScope) -> private_run_result<durable_draft_commit>;
		[[nodiscard]] auto accept(std::span<const review_composition_acceptance>, std::span<const composition_target_observation>, core::review_draft_scope_id aRuntimeScope) -> private_run_result<durable_draft_commit>;
		/// \brief Allocates an ordinary inline draft from the same durable identity frontier.
		[[nodiscard]] auto allocate_draft(const core::private_composition_target&, const core::diff_semantic_index&, std::string aBody = { }) -> private_run_result<durable_draft_commit>;
		/// \brief Ordinary replies may use either exact side; they carry no composition acceptance.
		[[nodiscard]] auto allocate_reply(const core::private_review_binding&, core::source_line_ref, const core::diff_semantic_index&, std::string aThread) -> private_run_result<durable_draft_commit>;
		/// \brief [[BPR-1745]]. The reply an outdated thread's Reply
		/// opens: the unsent thread-bound reply to `aThread` this head keeps
		/// (`core::reopen_thread_reply`), or a new one written in the bound
		/// comparison. It has no line, so it needs no semantic index.
		/// \details The commit carries only the draft opened.
		[[nodiscard]] auto select_thread_reply(const core::private_review_binding&, std::string aThread) -> private_run_result<durable_draft_commit>;
		/// \brief RFC-BPR-0123 ([[BPR-2110]]). Draft replies' answer: one
		/// thread-bound reply per thread, with its words, in one transaction.
		/// A thread that already has an unsent reply on this head keeps it and
		/// takes none. The commit carries the drafts made.
		/// RFC-BPR-0145 ([[BPR-2572]]). With `aReplace`, a redraft: a thread
		/// whose unsent reply is not being published takes the new words in
		/// place of its own, as an edit of the same draft.
		[[nodiscard]] auto draft_thread_replies(const core::private_review_binding&, std::vector<std::pair<std::string, std::string>> aReplies, bool aReplace = false)
			-> private_run_result<durable_draft_commit>;
		/// \brief [[BPR-1745]]. Carries every unsent thread-bound reply
		/// written on another head of this pull request to the bound one, in
		/// one transaction: a new draft with the same words under the binding,
		/// and the earlier one discarded. A reply has no line, so a head change
		/// cannot move it. One whose thread already has an unsent reply on this
		/// head, or one being published, stays where it is.
		[[nodiscard]] auto carry_thread_replies(const core::private_review_binding&, std::vector<core::thread_reply_carry>* aCarried = nullptr) -> private_run_result<durable_draft_commit>;
		/// \brief Explicitly frees only never-edited empty placeholders; retains all authored and publishing records.
		[[nodiscard]] auto clear_unused_drafts() -> private_run_result<durable_draft_commit>;
		[[nodiscard]] auto restore(std::optional<core::git_commit_oid> aHead = { }, std::optional<core::review_draft_id> aDraft = { }) -> private_run_result<durable_draft_commit>;
		/// \brief [[BPR-1374]]. The draft choosing a line opens: the saved one
		/// `core::reopen_draft_at` picks under this exact binding, or a new
		/// one, a reply when `aReplyThread` names a thread.
		/// \details The commit carries only the draft opened. A saved reply is
		/// opened again by its thread's Reply, so a reply written before a
		/// Refresh or a restart is the one shown, not a new empty one.
		[[nodiscard]] auto select_draft(const core::private_review_binding&, core::source_line_ref, const core::diff_semantic_index&, std::optional<std::string> aReplyThread = { }, bool aAllocate = true) -> private_run_result<durable_draft_commit>;
		/// Persist the first real edit of a runtime-only empty selection, in one transaction.
		[[nodiscard]] auto materialize_draft(const core::private_review_binding&, const core::diff_semantic_index&, const core::revisioned_review_draft&, const core::revisioned_review_draft_command&) -> private_run_result<durable_draft_commit>;
		/// \brief Uses the existing draft reducer; linked edits atomically retain a reviewer successor.
		[[nodiscard]] auto change_draft(const core::revisioned_review_draft_command&) -> private_run_result<durable_draft_commit>;
		/// \brief [[BPR-1345]]. Applies every command through the same draft
		/// reducer in one store transaction: all of them, or none. A review's
		/// Submit holds its pending drafts this way, and its answer completes
		/// or releases them. Linked prose edits are refused here.
		[[nodiscard]] auto change_drafts(std::span<const core::revisioned_review_draft_command>) -> private_run_result<durable_draft_commit>;

		/// Reconciles held comments across all retained heads in this exact store scope.
		[[nodiscard]] auto settle_review(std::string_view aKey, bool aPublished, const std::optional<core::review_submission_proposal>&) -> private_run_result<durable_draft_commit>;

	private:
		private_review_store_port& Store;
	};
}
#endif
