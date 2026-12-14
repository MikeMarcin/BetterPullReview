#ifndef BPR_SRC_APP_SRC_PRIVATE_REVIEW_WORKFLOW_HPP
#define BPR_SRC_APP_SRC_PRIVATE_REVIEW_WORKFLOW_HPP
#include "bpr/adapters/sqlite/private_review_store.hpp"
#include "bpr/application/port.hpp"
#include "bpr/application/private_publication_application_host.hpp"
#include "bpr/application/private_review_application_host.hpp"
#include "bpr/core/thread_reply_carry.hpp"
#include "bpr/qt/private_composition_editor.hpp"
#include "bpr/qt/private_review_panel.hpp"
#include <QPointer>
#include <mutex>
#include <vector>
namespace bpr::app {
	/// Shared by profile windows on their serialized private-store effect lane.
	struct private_review_recovery_registry
	{
		std::vector<core::private_review_scope> Scopes;
	};
	/// Composes private storage on the mutation effect lane and returns typed results to decisions.
	/// Keep alive until the invocation host, mutation providers and pending operations are quiescent.
	/// Every store operation holds the profile's review-ledger file exclusion, the one its ledger
	/// store tasks hold, because both open and use the same SQLite file ([[BPR-1254]]).
	class private_review_workflow final : public application::private_agent_run_port, public application::review_publication_lineage_port
	{
	public:
		using draft_sink       = std::function<void(const application::durable_draft_commit&, bool)>;
		using run_sink         = std::function<bool(core::agent_profile_id, application::private_run_intent, core::agent_setting_facts, std::string)>;
		using draft_completion = std::function<void(application::private_run_result<application::durable_draft_commit>)>;
		using press_completion = std::function<void(application::private_run_result<application::private_workshop_press>)>;
		private_review_workflow(application::effect_executor&, application::decision_executor&, std::mutex& aLedgerFile, private_review_recovery_registry&, qt::private_review_panel&, QWidget*, draft_sink, run_sink);
		~private_review_workflow() override;
		void open(adapters::sqlite::private_review_configuration, std::function<void()>);
		void observe(core::private_review_binding, std::shared_ptr<const core::diff_semantic_index>, std::optional<core::source_line_ref>);
		void profiles(std::span<const core::agent_profile>);
		void dispatch(application::private_conversation_intent);
		void compose(application::private_composition_intent);
		void changed(const application::private_review_delta&);
		void invalidate();
		void shutdown();
		auto is_quiescent() const noexcept -> bool;
		auto binding() const -> std::optional<core::private_review_binding>;
		/// [[BPR-2269]]. Whether the open store is \p aConfiguration's pull
		/// request's, for this profile, host and account.
		auto serves(const adapters::sqlite::private_review_configuration& aConfiguration) const -> bool;
		auto default_run(const core::agent_revision_binding&, bool aConversation) const -> std::optional<application::private_run_intent>;
		using restore_observer = std::function<void(core::git_commit_oid, std::span<const core::thread_reply_carry>, bool)>;
		void on_restore(restore_observer aObserver) { Restored = std::move(aObserver); }
		void restore(draft_completion);
		void select_draft(core::source_line_ref, draft_completion);
		void select_reply(core::source_line_ref, std::string, draft_completion);
		/// [[BPR-1745]]. Opens the outdated thread's reply, bound to the
		/// thread, under the bound comparison.
		void select_thread_reply(std::string, draft_completion);
		/// RFC-BPR-0123 ([[BPR-2110]]). Draft replies' answer: a
		/// thread-bound reply with its words for each thread that has none
		/// unsent, in one transaction. Nothing is sent.
		void draft_thread_replies(std::vector<std::pair<std::string, std::string>>, bool aReplace, draft_completion);
		void change_draft(core::revisioned_review_draft_command, draft_completion);
		void materialize_draft(core::revisioned_review_draft, core::revisioned_review_draft_command, draft_completion);
		/// [[BPR-1345]]. Every command in one store transaction, or none.
		void change_drafts(std::vector<core::revisioned_review_draft_command>, draft_completion);
		/// \brief [[BPR-1733]]. A kept suggestion written on another head of
		/// this pull request than the one bound, and that head.
		struct earlier_suggestion
		{
			core::revisioned_review_draft Draft;
			core::git_commit_oid          Head;
		};
		using earlier_completion = std::function<void(std::vector<earlier_suggestion>)>;
		/// \brief [[BPR-1733]]. Every kept suggestion of this pull request on
		/// another head than the one bound: a draft still being written whose
		/// body is one suggestion (`core::decide_suggestion_head_move`). Read on
		/// the store's lane; answers on the decision lane, with none when the
		/// store refuses or the binding moved meanwhile.
		void earlier_suggestions(earlier_completion);
		/// \brief [[BPR-1733]]. Deletes one of them at the revision shown, once
		/// it is carried. Answers on the decision lane whether it was deleted.
		void discard_earlier_suggestion(core::review_draft_id, std::uint64_t aRevision, std::function<void(bool)>);
		void settle_review_comments(std::string aKey, bool aPublished, std::optional<core::review_submission_proposal>);
		/// \brief RFC-BPR-0127 ([[BPR-2158]]). Keep local: the draft at its
		/// revision becomes `aComment` in one store transaction; the draft's
		/// end fans out to every window. Answers on the decision lane with
		/// the stored comment, or the refusal. With `aReworded` (Save as
		/// Local with changed words, [[BPR-2183]]) the comment keeps its own
		/// words in that same transaction.
		using local_completion = std::function<void(application::private_run_result<application::local_comment_record>)>;
		void keep_local(core::review_draft_id, std::uint64_t aRevision, application::local_comment_record aComment, bool aReworded, local_completion);
		/// \brief RFC-BPR-0127. Make draft: the Local comment at its revision
		/// becomes a new draft at `aAnchor` (its range and reply target), not
		/// in the review, in one store transaction; the draft fans out.
		void make_draft(application::local_comment_id, application::local_comment_revision, std::string aBody, core::source_line_ref aAnchor, std::optional<std::uint32_t> aStartLine,
						std::optional<std::string> aReplyToThread, draft_completion);
		/// [[BPR-1245]]. Records the draft as it stands on this lane, after every draft change
		/// already queued, as one reviewer revision that History then shows; answers on the decision lane.
		void record_workshop_press(core::review_draft_id, press_completion);
		/// \brief [[BPR-1773]]. Records a note's text as the run's source.
		void record_note_press(std::string, press_completion);
		auto admit(const application::private_run_intent&, const core::agent_profile&, const core::agent_session&, const application::agent_context_observation&, const core::agent_setting_facts&) -> application::private_run_result<application::private_run_admission> override;
		auto claim(const application::private_run_admission&, std::stop_token) -> application::private_run_result<std::shared_ptr<application::agent_input_claim>> override;
		auto finish(const application::private_run_admission&, const application::agent_run_result&, const core::agent_finding_snapshot&) -> application::private_run_result<application::private_review_delta> override;
		auto prepare(const application::review_mutation_request&, std::string_view, std::string_view) -> bool override;
		auto complete(const application::review_mutation_request&, std::string_view, std::string_view, const application::review_mutation_receipt&) -> bool override;
		auto pending(const core::review_mutation_target&, core::github_account_id) -> std::vector<application::private_publication_record> override;
		auto complete_observed(const application::private_publication_record&, std::string_view, const application::review_mutation_receipt&) -> bool override;

	private:
		restore_observer Restored;
		void             restore(draft_completion, std::shared_ptr<std::vector<core::thread_reply_carry>>);
		struct context;
		struct result;
		using operation = std::function<result(context&)>;
		void                                     post(operation, draft_completion = { });
		void                                     refresh();
		auto                                     find(const core::private_review_scope&) -> std::shared_ptr<context>;
		auto                                     publication_context(const application::review_mutation_request&) -> std::shared_ptr<context>;
		application::effect_executor&            Effects;
		application::decision_executor&          Decisions;
		private_review_recovery_registry&        Recovery;
		qt::private_review_panel&                Panel;
		QPointer<qt::private_composition_editor> Editor;
		draft_sink                               Drafts;
		run_sink                                 Launch;
		std::mutex&                              Gate;
		std::vector<std::shared_ptr<context>>    Contexts;
		/// [[BPR-2181]]. The private-run port, free of the panel: this
		/// workflow's opened scopes behind the Qt-free run boundary.
		application::scoped_private_agent_runs                      Runs;
		std::shared_ptr<context>                                    Current;
		std::optional<core::private_review_binding>                 Binding;
		std::vector<core::private_review_binding>                   KnownBindings;
		std::shared_ptr<const core::diff_semantic_index>            Index;
		std::optional<core::source_line_ref>                        SelectedLine;
		std::vector<std::pair<core::agent_profile_id, std::string>> Profiles;
		std::uint64_t                                               Generation = 0;
		std::size_t                                                 Pending    = 0;
		bool                                                        Closing    = false;
	};
}
#endif
