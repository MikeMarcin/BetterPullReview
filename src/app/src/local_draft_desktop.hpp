#ifndef BPR_SRC_APP_SRC_LOCAL_DRAFT_DESKTOP_HPP
#define BPR_SRC_APP_SRC_LOCAL_DRAFT_DESKTOP_HPP

#include "bpr/app/worker_executor.hpp"
#include "bpr/application/appearance_runtime_ports.hpp"
#include "bpr/application/author_git_port.hpp"
#include "bpr/application/author_worktree.hpp"
#include "bpr/application/file_reveal.hpp"
#include "bpr/application/local_changes_host.hpp"
#include "bpr/application/local_draft_change_host.hpp"
#include "bpr/application/local_draft_workbench.hpp"
#include "bpr/application/port.hpp"
#include "bpr/application/workspace_source_port.hpp"
#include "bpr/core/feedback_evaluation.hpp"
#include "bpr/core/feedback_fix.hpp"
#include "bpr/core/feedback_report.hpp"
#include "bpr/core/local_draft_self_review.hpp"
#include "bpr/core/local_tour_view.hpp"
#include "bpr/qt/local_tour_publish_question.hpp"
#include "bpr/qt/review_tour_editor.hpp"

#include "bpr/qt/local_draft_parts.hpp"

#include <QFont>
#include <QMetaObject>
#include <QPointer>
#include <QString>

#include <deque>
#include <expected>
#include <filesystem>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>

namespace bpr::adapters::syntax {
	class packaged_definition_catalog;
	class packaged_syntax_classifier;
}

namespace bpr::application {
	class insights_observer;
	class syntax_classification_application_host;
}

namespace bpr::qt {
	class appearance_profile;
	class workbench_window;
	class local_draft_parts;
}

namespace bpr::app {
	class suggestion_text_source;
	class code_syntax_relay;
	class local_draft_corpus;
	class pr_search_controller;

	/// \brief The packaged syntax definitions and the lane their classifier
	/// runs on, so a draft's comparison and Edit view are coloured as a pull
	/// request's are.
	struct local_draft_syntax
	{
		const adapters::syntax::packaged_definition_catalog* Definitions = nullptr;
		application::effect_executor*                        Effects     = nullptr;
		std::shared_ptr<application::insights_observer>      Insights;
	};

	/// \brief RFC-BPR-0108 ([[BPR-2021]]). Composes local PR drafts into one
	/// desktop window: Home's Prepare pull request… and In preparation, the
	/// draft page, and the harness handoff.
	/// \details Owns the read-only workspace source, the installed-Git
	/// local-draft reader in its own isolation root under the profile
	/// (`local-draft-git-v1`), and the host over the profile's
	/// `local-drafts.sqlite3`. Nothing here needs an account, a remote, an
	/// agent or the network, and nothing writes the chosen worktree.
	class local_draft_desktop final : public application::local_draft_workbench_port, public application::local_changes_port, public application::author_worktree_port, public application::local_change_port
	{
	public:
		local_draft_desktop(qt::workbench_window& aWindow, const std::filesystem::path& aProfileRoot, std::filesystem::path aGitExecutable,
							std::optional<std::filesystem::path> aWindowsSystemRoot, application::effect_executor& aEffects, application::decision_executor& aDecisions,
							local_draft_syntax aSyntax = { }, application::effect_executor* aAuthorGitLane = nullptr);
		~local_draft_desktop() override;
		local_draft_desktop(const local_draft_desktop&)                    = delete;
		auto operator=(const local_draft_desktop&) -> local_draft_desktop& = delete;
		local_draft_desktop(local_draft_desktop&&)                         = delete;
		auto operator=(local_draft_desktop&&) -> local_draft_desktop&      = delete;

		void publish(const application::local_draft_workbench_projection& aProjection) override;
		void publish(const application::local_draft_home_projection& aHome) override;
		/// \brief Author state (RFC-BPR-0113, 0114 as amended 2026-11-12).
		void publish(const application::local_changes_projection& aProjection) override;
		/// \brief RFC-BPR-0120, RFC-BPR-0103. A running check's activity.
		void publish_check_activity(const std::optional<core::agent_turn_activity>& aActivity) override;
		/// \brief [[BPR-2460]]. Author's worktree for the pull request shown.
		void publish(const application::author_worktree_projection& aProjection) override;
		/// \brief [[BPR-2460]]. A folder was accepted as the pull request's
		/// worktree: the window shows its draft.
		void adopted(const core::local_draft_id& aDraft, std::optional<application::local_draft_discovery> aObserved) override;
		/// \brief [[BPR-2460]]. The pull request the window shows when it is
		/// the viewer's own, as its read says it (host, repository, number,
		/// branches and head); none otherwise. Author's worktree row is
		/// offered from it.
		void set_pull_request_checkout(std::optional<core::pull_request_checkout> aPullRequest);
		/// \brief [[BPR-2510]]. Where agent setup's clone links and folders are
		/// read, so Author's worktree row finds the clone the same way.
		void set_clone_lookup(std::function<std::optional<application::clone_lookup>()> aClones);
		/// \brief [[BPR-2510]]. The clone links or folders changed: the pull
		/// request's worktree is looked for again.
		void clone_links_changed();
		/// \brief [[BPR-2460]]. The worktree host, for a course.
		[[nodiscard]] auto worktrees() noexcept -> application::author_worktree_host&;

		/// \brief Opens a worktree as Prepare pull request does, with a
		/// harness's context when one handed it over.
		void open_location(const std::string& aLocation, std::optional<std::string> aContext = std::nullopt);
		/// \brief Replaces the native folder chooser, for a course that cannot answer one.
		using folder_chooser = std::function<QString()>;
		void set_folder_chooser(folder_chooser aChooser);
		void set_code_font(const QFont& aFont);
		/// \brief RFC-BPR-0110. The agent a question goes to, as the window
		/// has it chosen, with the local-authoring prompts' text and versions.
		struct agent_choice
		{
			std::string   Identity;
			std::string   Name;
			std::uint64_t Profile = 0;
			std::string   Description;
			std::string   DescriptionVersion;
			std::string   Discussion;
			std::string   DiscussionVersion;
			/// RFC-BPR-0114 as amended 2026-11-12: `local.commit-message`.
			std::string CommitMessage;
			/// [[BPR-2140]]. Where the agent's instructions go (its switch).
			core::agent_instruction_delivery Delivery = core::agent_instruction_delivery::system_prompt;
			/// RFC-BPR-0120: `local-draft.run-check`'s effective text and version.
			std::string Check;
			std::string CheckVersion;
			/// RFC-BPR-0115 ([[BPR-2069]]): `local-draft.self-review`'s
			/// effective text and version, and whether it is the built-in.
			std::string SelfReview;
			std::string SelfReviewVersion;
			bool        SelfReviewBuiltIn = true;
			/// RFC-BPR-0123 ([[BPR-2108]]): `local-draft.feedback-evaluate`'s
			/// effective text and version, and whether it is the built-in.
			std::string FeedbackEvaluate;
			std::string FeedbackEvaluateVersion;
			bool        FeedbackEvaluateBuiltIn = true;
			/// RFC-BPR-0123 ([[BPR-2110]]): `local-draft.feedback-reply`'s.
			std::string FeedbackReply;
			std::string FeedbackReplyVersion;
			bool        FeedbackReplyBuiltIn = true;
			/// [[BPR-2602]]. `review-update-from-target`'s effective text:
			/// the guidance an Update from target run is briefed with.
			std::string UpdateFromTarget;
		};
		using agent_chooser = std::function<std::optional<agent_choice>()>;
		/// \brief Composes the agent runs; a null runner leaves authoring by hand only.
		void set_agent(application::local_draft_agent_runner aRunner, application::effect_executor* aLane, agent_chooser aChooser, std::function<bool()> aReady = { });
		/// \brief RFC-BPR-0120. The check copies (under the agents' scratch
		/// root) and the most bytes one may hold; without them no check is planned.
		void set_check_copies(std::unique_ptr<application::local_check_copy_port> aCopies, std::function<std::uint64_t()> aLimitBytes);
		/// \brief Replaces the first build question, for a course.
		void set_build_question(std::function<bool()> aQuestion);
		/// \brief A report's code reference (`bpr-check:PATH:LINE`): the
		/// checked candidate at that line. False when it is not one.
		auto follow_check_reference(const std::string& aLink) -> bool;
		/// \brief RFC-BPR-0111. The account Create draft PR acts as, asked each
		/// time; its GitHub calls run on this desktop's own lane, apart from
		/// every review submission (X22).
		using publication_account = std::function<std::optional<application::github_publication_account>()>;
		void set_publishing(publication_account aAccount);
		/// \brief RFC-BPR-0112. Reads the profile's workflows again, after Settings imported some.
		void reload_workflows();
		/// \brief Replaces the clipboard for the named push, for a course.
		void set_copier(std::function<void(const std::string&)> aCopier);
		/// \brief Shows a draft another interface opened (`bpr draft open`).
		void               show_draft(const core::local_draft_id& aId);
		[[nodiscard]] auto host() noexcept -> application::local_draft_workbench&;
		/// \brief RFC-BPR-0114 AC06. The author's own Git (status, commit,
		/// push) runs on this lane of its own, so a push waiting on its hooks
		/// or the network holds up no other work, a review submission least.
		[[nodiscard]] auto author_git_lane() noexcept -> application::effect_executor&;
		/// \brief RFC-BPR-0111 AC07. Create Draft PR's own lane, where a
		/// creation waits on GitHub; null before publishing is composed.
		[[nodiscard]] auto publication_lane() noexcept -> application::effect_executor*;
		/// \brief Author state's host, while a draft on its own worktree shows.
		[[nodiscard]] auto changes() noexcept -> application::local_changes_host&;
		/// \brief An attended look's pull request opened by its author: the
		/// shown draft is associated with pull request `aNumber` in its store.
		void associate_for_look(std::uint64_t aNumber);
		/// \brief Replaces the one-time hooks question, for a course.
		void set_consent_question(std::function<bool()> aQuestion);
		/// \brief RFC-BPR-0115 ([[BPR-2068]]). A change run's state.
		void publish(const application::local_change_projection& aProjection) override;
		void record(const application::local_change_turn& aTurn) override;
		void keep(const std::string& aPath) override;
		void reverted(const std::string& aPath) override;
		/// \brief The change runs' host, for a course.
		[[nodiscard]] auto change_runs() noexcept -> application::local_draft_change_host&;
		/// \brief [[BPR-2602]], owner 2026-12-09. Whether Author offers Update
		/// from target with agent for the shown draft: a pull request the
		/// author opened, in their own worktree, where their Git is qualified.
		/// Overview Status's shortcut is offered only when this is.
		[[nodiscard]] auto update_from_target_offered() const -> bool;
		/// \brief Update from target with agent: an author change run in the
		/// draft's own worktree that fetches the target and merges it in, and
		/// pushes nothing. Refused, with the reason in Author, when it may not
		/// start now.
		void update_from_target();
		/// \brief Overview Status's shortcut (owner, 2026-12-09: "status still
		/// have a shortcut that takes you to author tab and does it"): Author,
		/// on its Workflow tab, and the same update started there. While the
		/// pull request shows rather than its worktree's draft, the worktree
		/// set up for it is opened first and the update starts once it shows.
		void update_from_target_shortcut();
		/// \brief Told, after the change, when the update becomes offered or
		/// stops being offered: Overview's Status shortcut follows it.
		void set_update_observer(std::function<void()> aObserver) { UpdateObserver = std::move(aObserver); }
		/// \brief Replaces the Edits this worktree question and the
		/// unrecorded-files question, for a course.
		void               set_change_questions(std::function<bool(const std::string&)> aGrant, std::function<bool(const std::string&)> aConfirm);
		[[nodiscard]] auto view() noexcept -> qt::local_draft_parts*;
		/// \brief Find in files over the shown candidate, through the window's Search tab.
		void search(int aGesture);
		/// \brief The Search tab's results answer the draft's search.
		void attach_search();
		/// \brief The panes' code colours for the Edit view.
		void adopt_appearance(const qt::appearance_profile& aProfile);
		/// \brief RFC-BPR-0110 as amended (owner: "I thought we chose to stick
		/// with the PR view and just augment it"). While the window shows this
		/// draft, its Tour panel shows the draft's tour: presented from the
		/// draft through `core::view_local_tour`, and its gestures turned into
		/// the draft's own edits, questions and decisions here.
		[[nodiscard]] auto tour_shown() const -> bool;
		void               present_tour();
		void               tour_command(const core::tour_command& aCommand);
		/// \returns Whether the action was the draft's (it always is while
		/// `tour_shown`); a pull request's publication actions do nothing.
		void tour_action(qt::tour_editor_action aAction);
		void tour_ask(const qt::tour_ask& aAsk);
		/// \brief [[BPR-2509]]. Draft Tour, for this draft: a question of the
		/// whole tour's conversation whose proposals wait in the tour. Its
		/// control and the line under it say it drafts from the click until
		/// it ends, as a pull request's Draft Tour does.
		void tour_draft();
		/// \brief [[BPR-2509]]. Draft Tour's state for the shown draft.
		[[nodiscard]] auto draft_progress() const noexcept -> const core::draft_tour_progress& { return DraftProgress; }
		/// \brief RFC-BPR-0126 Q2 ([[BPR-2154]]). The draft whose tour the
		/// window shows; empty when none shows.
		[[nodiscard]] auto shown_draft() const -> std::string;
		/// \brief Whether a question of the draft is with its agent now.
		[[nodiscard]] auto asking() const -> bool;
		/// \brief [[BPR-2154]]. The discussion question with the agent: its
		/// part and number (`local_draft_workbench_projection::AskingRun`);
		/// none while nothing, a check or a first description runs.
		[[nodiscard]] auto asking_question() const -> std::optional<std::pair<core::tour_thread, std::uint64_t>>;
		/// \brief [[BPR-2154]]. The last question that ended, by its number,
		/// and what was steered into it, settled.
		[[nodiscard]] auto answered_steers() const -> std::pair<std::uint64_t, std::vector<application::local_draft_steered>>;
		/// \brief [[BPR-2154]]. The chosen agent's name; empty for none.
		[[nodiscard]] auto agent_name() const -> std::string;
		/// \brief Whether an agent is chosen for the draft's questions.
		[[nodiscard]] auto agent_ready() const -> bool;
		/// \brief Told when a question goes to the agent (`aAsking`) and when
		/// it has ended: failed, or stopped by Stop.
		using asking_observer = std::function<void(bool aAsking, bool aFailed, bool aStopped)>;
		void set_asking_observer(asking_observer aObserver) { AskingObserver = std::move(aObserver); }
		/// \brief Told each time the draft's tour is presented.
		void set_tour_observer(std::function<void()> aObserver) { TourObserver = std::move(aObserver); }
		/// \brief A one-shot writing request (a field's draft) asks the part's chat.
		void tour_writing(core::writing_hook aHook);
		void tour_stop();
		/// \brief A one-shot writing request was let go (the window lost
		/// focus): it stops a question, never a check (RFC-BPR-0120: the
		/// author keeps working while a check runs).
		void writing_stop();
		void tour_decide(std::size_t aIndex, core::tour_proposal_decision aDecision, const QString& aText);
		/// \brief Overview's description Save, for this draft: the body, with the draft's title.
		void save_description(const std::string& aBody);
		/// \brief Create Draft PR…: Author's Workflow tab, and GitHub read for the plan.
		void open_publication();
		/// \brief RFC-BPR-0111 as drawn: when the shown draft's pull request is
		/// created (or linked), the window becomes that pull request.
		using pull_request_opener = std::function<void(const std::string& aHost, const std::string& aOwner, const std::string& aName, std::uint64_t aNumber)>;
		void set_pull_request_opener(pull_request_opener aOpener);
		/// \brief [[BPR-2591]], owner decision 2026-12-09. Publish… on the
		/// tour of a draft on GitHub, while the window holds its pull request:
		/// the stops on pushed code go onto the pull request's tour, the rest
		/// stay local, listed as not published; when any would stay, the
		/// author is warned first and offered the push.
		struct pull_request_tour
		{
			/// The pull request's private tour draft for `aDraft`, when the
			/// window holds that pull request and its tour; none otherwise.
			std::function<std::optional<core::review_tour>(const core::local_draft& aDraft)> Target;
			/// Writes `aTour` onto the pull request's tour draft and shows it
			/// with its publication open, saying which stops stayed local.
			std::function<void(core::review_tour aTour, std::vector<core::local_tour_kept_stop> aKept)> Apply;
			/// Reads the pull request again (after Push First's push).
			std::function<void()> Refresh;
		};
		void set_pull_request_tour(pull_request_tour aTour);
		/// \brief The pull request's tour may have changed: Publish… is
		/// offered again or withdrawn.
		void pull_request_tour_changed();
		/// \brief Replaces the warning before publishing, for a course.
		using publish_question = std::function<qt::local_tour_publish_answer(const qt::local_tour_publish_question&)>;
		void               set_publish_question(publish_question aQuestion);
		void               shutdown();
		[[nodiscard]] auto is_quiescent() const noexcept -> bool;

	private:
		/// The draft's edits wait for the one before to be written, so the
		/// panel's typing is never lost to a stale version; a text edit
		/// replaces the one waiting for the same field.
		struct tour_edit
		{
			std::string           Key;
			std::function<void()> Apply;
		};
		std::deque<tour_edit> TourEdits;
		asking_observer       AskingObserver;
		std::function<void()> TourObserver;
		bool                  AskingSeen = false;
		/// RFC-BPR-0113 AC04. The local changes' saves already followed.
		std::uint64_t SavesSeen = 0U;
		bool          StopAsked = false;
		/// The question with the agent is a one-shot writing request's
		/// (`tour_writing`), which `writing_stop` lets go.
		bool WritingAsk       = false;
		bool AskingForWriting = false;
		/// [[BPR-2509]]. Draft Tour's question is being asked now, and its
		/// state as the core advances it.
		bool                      DraftAsking = false;
		core::draft_tour_progress DraftProgress;
		std::string               DraftProgressOf;
		void                      advance_draft(core::draft_tour_event aEvent, std::size_t aProposed = 0U, std::string_view aFailure = { });
		bool                      TourEditInFlight = false;
		pull_request_opener       OpenPullRequest;
		/// [[BPR-2591]]. Publish… for a draft on GitHub.
		pull_request_tour PullRequestTour;
		publish_question  PublishQuestion;
		bool              PublishOffered = false;
		/// Push First's push: started, and seen running.
		bool               TourPush        = false;
		bool               TourPushRunning = false;
		std::uint64_t      TourPushNumber  = 0U;
		[[nodiscard]] auto publish_offered() const -> bool;
		void               publish_tour();
		void               decide_tour_publication(std::uint64_t aNumber, core::local_tour_publication_plan aPlan);
		void               follow_tour_push(const application::local_changes_projection& aProjection);
		/// Whether each draft seen was linked when last published.
		std::map<std::string, bool> LinkedSeen;
		void                        queue_tour_edit(std::string aKey, std::function<void()> aApply);
		void                        flush_tour_edits();
		/// The view last presented, for the panel's proposals by index.
		std::optional<core::local_tour_view> TourView;
		void                                 ask_local(application::local_draft_question aQuestion);
		/// RFC-BPR-0112. An agent action asks the agent it is bound to.
		void                  ask_for_action(const std::string& aAction);
		qt::workbench_window& Window;
		/// RFC-BPR-0111. Create draft PR's own lane; outlives the host's work on it.
		std::unique_ptr<worker_executor>        PublishLane;
		std::function<void(const std::string&)> Copier;
		/// The window owns the page; a window torn down first takes it with it.
		QPointer<qt::local_draft_parts>                     View;
		std::unique_ptr<application::workspace_source_port> Source;
		/// RFC-BPR-0112. Workflow request and answer files; outlives the host's use of it.
		std::unique_ptr<application::workflow_exchange_port> Exchange;
		/// RFC-BPR-0120. Outlives the host, whose effect lane writes the copies.
		std::unique_ptr<application::local_check_copy_port> CheckCopies;
		std::unique_ptr<application::local_draft_workbench> Host;
		/// The agent the draft's checks run as: the one last asked, or the
		/// whole-change conversation's.
		std::string           CheckAgent;
		std::string           CheckAgentName;
		std::function<bool()> BuildQuestion;
		std::uint64_t         ReportCandidate = 0U;
		qint64                CheckStartedMs  = 0;
		void                  present_checks(core::local_tour_view& aView);
		void                  check_grants(bool aScratch, bool aBuilds);
		void                  open_check_report(core::tour_agent_run_id aRun);
		void                  run_check(core::tour_agent_run_id aRun, bool aAgain);
		void                  plan_check(const QString& aWords);
		[[nodiscard]] auto    check_question(const std::string& aWords) -> std::optional<application::local_check_question>;
		/// Author state: the author's own Git, the one file Save writes, and
		/// the one-time question's answers (`author-git-consent.txt`).
		std::unique_ptr<application::author_git_port>    AuthorGit;
		std::unique_ptr<application::worktree_file_port> WorktreeFiles;
		/// Outlives the host whose effects run on it; a course may lend its own.
		std::unique_ptr<worker_executor>                 OwnAuthorGitLane;
		application::effect_executor*                    AuthorGitLane = nullptr;
		std::unique_ptr<application::local_changes_host> Changes;
		std::filesystem::path                            ConsentFile;
		/// [[BPR-2673]]. Reveals the author's worktree files in the platform's
		/// file manager, through the read-only source above; on the
		/// workbench's effect lane.
		std::unique_ptr<application::file_manager_port> FileManager;
		std::unique_ptr<application::file_reveal_host>  Reveals;
		void                                            reveal(const std::string& aPath);
		/// RFC-BPR-0115 ([[BPR-2068]]). Change runs in the draft's own
		/// worktree, and the Edits this worktree answers
		/// (`agent-worktree-grants.txt`, one `DRAFT AGENT` a line).
		std::unique_ptr<application::local_draft_change_host> ChangeRuns;
		std::filesystem::path                                 GrantFile;
		std::function<bool(const std::string&)>               GrantQuestion;
		std::function<bool(const std::string&)>               ConfirmQuestion;
		std::uint64_t                                         ChangeAsked = 0U;
		void                                                  present_change_state();
		/// [[BPR-2602]]. The Author row's offer, to the window.
		void                  present_update(const core::change_run_facts& aFacts, const std::optional<agent_choice>& aChoice);
		[[nodiscard]] auto    update_facts() const -> core::update_from_target_facts;
		[[nodiscard]] auto    pull_request_update_facts(const application::author_worktree_projection& aWorktree) const -> core::update_from_target_facts;
		std::function<void()> UpdateObserver;
		bool                  UpdateOfferedSeen = false;
		/// Status's shortcut opened the worktree: Author starts the update
		/// once the draft shows and offers it.
		bool UpdatePending = false;
		void note_update_offered(bool aOffered);
		/// [[BPR-2602]], owner 2026-12-10. This run's Push when the merge
		/// finishes, and where its result stands: an update is watched from
		/// its press until it ends, GitHub's branch is then read again
		/// (`UpdateAwaitingRead`), and a chosen push is watched to its end.
		bool                   UpdatePushWhenDone = false;
		bool                   UpdateWatching     = false;
		bool                   UpdateAwaitingRead = false;
		std::uint64_t          UpdateReadAfter    = 0U;
		bool                   UpdatePushing      = false;
		bool                   UpdatePushStarted  = false;
		core::update_push_step UpdateStep         = core::update_push_step::none;
		void                   follow_update_end(const application::local_change_projection& aProjection);
		void                   follow_update_push(const application::local_changes_projection& aProjection);
		/// [[BPR-2629]]. One read of GitHub for an unpublished draft: its
		/// branch against the candidate, and against the worktree.
		void check_github();
		/// [[BPR-2629]]. A push of an unpublished draft is watched to its end,
		/// and GitHub read then: the creation is offered without another press.
		/// The draft it pushes, so that another one opened meanwhile is not read.
		std::optional<std::string> DraftPushing;
		/// [[BPR-2629]]. The publish step's Refresh: the newer candidate is
		/// checked once it is recorded. The draft it was pressed on.
		std::optional<std::string> CheckWhenRefreshed;
		void                       follow_draft_push(const application::local_changes_projection& aProjection);
		void                       ask_change(const QString& aWords);
		// RFC-BPR-0115 ([[BPR-2069]]). Review my change, its finding cards,
		// Fix on a note or finding, and Check the fix.
		void review_change();
		// RFC-BPR-0123 ([[BPR-2108]]). Evaluate feedback on Feedback.
		void evaluate_feedback(core::feedback_evaluation_brief aBrief);
		// [[BPR-2634]]. Ask for a suggestion, for one item or for all: the
		// same read-only question, its answer joined to the evaluation.
		void suggest_feedback(core::feedback_suggestion_plan aPlan, core::feedback_evaluation_brief aBrief);
		// RFC-BPR-0123 ([[BPR-2109]]). Fix accepted items as a change run, its
		// report per item kept with the Changes session's turns; Check the fix.
		void                                   fix_feedback(core::feedback_fix_brief aBrief);
		void                                   check_feedback(core::feedback_check_question aQuestion);
		std::vector<core::feedback_asked_item> FeedbackFixAsked;
		/// RFC-BPR-0145 ([[BPR-2572]]). The words of an Iterate… on the result running now.
		std::optional<std::string> FeedbackFixWords;
		// RFC-BPR-0123 ([[BPR-2110]]). Draft replies, and the answer's run
		// whose replies went to the window.
		void          draft_replies(core::feedback_reply_brief aBrief);
		std::uint64_t DraftedRepliesSeen = 0U;
		void          start_fix(application::local_change_ask aAsk);
		void          fix_note(std::uint64_t aNote);
		void          check_fix(std::uint64_t aNote);
		auto          keep_findings(core::tour_agent_run_id aRun, const std::vector<core::local_finding>& aFindings, const std::vector<std::uint32_t>& aOrdinals)
			-> std::expected<std::size_t, QString>;
		[[nodiscard]] auto               change_facts() const -> core::change_run_facts;
		std::unique_ptr<worker_executor> CommitAgentLane;
		void                             follow_author_state(const application::local_draft_workbench_projection& aProjection);
		/// [[BPR-2674]]. The window's Refresh on a local draft: the worktree
		/// is read and captured, and GitHub's branch read again.
		void refresh_sources();
		/// [[BPR-2674]]. Files' file, in a pull request's worktree: the
		/// worktree's host reads it against the merge base, from the disk.
		void open_on_disk(const std::string& aPath);
		/// [[BPR-2674]]. The author came back to the application, after a
		/// commit made in a terminal perhaps: the worktree is read again, with
		/// no call to GitHub.
		void returned();
		/// [[BPR-2674]]. Hands the draft's host the head the author's own Git
		/// last read, once that read has settled; the host and the core decide
		/// whether the captured comparison follows it.
		void           follow_worktree();
		folder_chooser Chooser;
		/// [[BPR-2460]]. Author's worktree for a pull request read from GitHub:
		/// reads on the workbench's effect lane, the author's Git on its own.
		std::unique_ptr<application::author_worktree_host> Worktrees;
		/// [[BPR-2664]]. What a feedback fix's start waits for: one read of
		/// GitHub's branch by the Changes host.
		std::function<void()>                    HostedRecheck;
		void                                     recheck_hosted_branch(std::function<void()> aThen);
		application::local_draft_home_projection HomeSeen;
		void                                     follow_worktree_association();
		agent_chooser                            AgentChooser;
		std::function<bool()>                    AgentReady;
		/// The page comes forward only when the author asked for it.
		/// A local text classified by the window's own definitions.
		struct wanted_syntax
		{
			application::token_span_cache_key  Key;
			std::shared_ptr<const std::string> Document;
		};
		void                                                                 want_syntax(const std::string& aPath, const std::string& aDocument);
		void                                                                 submit_syntax();
		void                                                                 syntax_done(const application::token_span_publication* aSpans);
		const adapters::syntax::packaged_definition_catalog*                 SyntaxDefinitions = nullptr;
		std::unique_ptr<suggestion_text_source>                              SyntaxTexts;
		std::unique_ptr<adapters::syntax::packaged_syntax_classifier>        SyntaxClassifier;
		std::unique_ptr<code_syntax_relay>                                   SyntaxRelay;
		std::unique_ptr<application::syntax_classification_application_host> SyntaxHost;
		std::deque<wanted_syntax>                                            SyntaxWanted;
		std::optional<wanted_syntax>                                         SyntaxClassifying;
		std::unique_ptr<local_draft_corpus>                                  SearchCorpus;
		std::unique_ptr<worker_executor>                                     SearchLane;
		std::unique_ptr<pr_search_controller>                                Find;
		/// [[BPR-2215]]. The panel's destroyed signal to Find, cut when the
		/// desktop goes first, so a window outliving the desktop does not call
		/// into a deleted controller.
		QMetaObject::Connection FindPanelGone;
		/// [[BPR-2674]]. The application came to the front again.
		QMetaObject::Connection Returned;
		bool                    BringForward = false;
		bool                    Closing      = false;
	};
}

#endif
