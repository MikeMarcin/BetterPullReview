#include "local_draft_desktop.hpp"
#include "bpr/application/writing_hooks.hpp"
#include "file_manager_launcher.hpp"

#include "bpr/adapters/git/installed_author_git.hpp"
#include "bpr/adapters/git/installed_git_publication.hpp"
#include "bpr/adapters/sqlite/local_draft_store.hpp"
#include "bpr/adapters/sqlite/storage_root.hpp"
#include "bpr/adapters/syntax/packaged_syntax_classifier.hpp"
#include "bpr/adapters/workspace/local_workspace_source.hpp"
#include "bpr/application/syntax_classification_application_host.hpp"
#include "bpr/core/diff_line_matcher.hpp"
#include "bpr/core/feedback_evaluation.hpp"
#include "bpr/core/git_objects.hpp"
#include "bpr/core/hex.hpp"
#include "bpr/core/local_draft_publication.hpp"
#include "bpr/core/local_draft_self_review.hpp"
#include "bpr/qt/agent_report_view.hpp"
#include "bpr/qt/agent_run_status.hpp"
#include "bpr/qt/local_draft_parts.hpp"
#include "bpr/qt/local_draft_workflow_area.hpp"
#include "bpr/qt/tour_side_chat.hpp"
#include "bpr/qt/workbench_window.hpp"
#include "local_draft_search.hpp"
#include "local_draft_workflow_exchange.hpp"
#include "pr_search_controller.hpp"
#include "syntax_text_sources.hpp"

#include <QClipboard>
#include <QDateTime>
#include <QFile>
#include <QFileDialog>
#include <QGuiApplication>
#include <QMessageBox>
#include <QRandomGenerator>
#include <QStatusBar>

#include <algorithm>
#include <array>
#include <utility>

namespace bpr::app {
	namespace {
		/// The author-Git runner is qualified on macOS and Linux (RFC-BPR-0114),
		/// and on Windows since [[BPR-2603]]. Where it is not, Author's worktree
		/// set-up and, as [[BPR-2588]] adds, every change run are not offered: a
		/// change run records the worktree through it first, so it could only
		/// refuse.
		constexpr auto author_git_qualified = true;

		auto random_seed() -> std::array<std::uint8_t, 32>
		{
			auto seed = std::array<std::uint8_t, 32>{ };
			for (auto& byte : seed) {
				byte = static_cast<std::uint8_t>(QRandomGenerator::global()->bounded(256U));
			}
			return seed;
		}
	}

	local_draft_desktop::local_draft_desktop(qt::workbench_window& aWindow, const std::filesystem::path& aProfileRoot, std::filesystem::path aGitExecutable,
											 std::optional<std::filesystem::path> aWindowsSystemRoot, application::effect_executor& aEffects, application::decision_executor& aDecisions,
											 local_draft_syntax aSyntax, application::effect_executor* const aAuthorGitLane)
		: Window{ aWindow }
		, Source{ adapters::workspace::make_local_workspace_source() }
	{
		// [[BPR-2673]]. Explorer is named from the Windows directory, read before the Git reader takes it.
		auto windowsDirectory = windows_directory(aWindowsSystemRoot);
		auto git              = [root = aProfileRoot, executable = aGitExecutable, windows = std::move(aWindowsSystemRoot)](
									const std::stop_token aStop) -> application::publication_git_result<std::unique_ptr<application::local_draft_git_port>> {
			const auto isolation = root / "local-draft-git-v1";
			if (executable.empty() || !adapters::sqlite::create_storage_root_owner_private(isolation)) {
				return std::unexpected{ application::publication_git_error{ .Failure = application::publication_git_failure::unavailable } };
			}
			auto made = adapters::git::make_installed_git_local_draft_reader({ .GitExecutable = executable, .IsolationRoot = isolation, .WindowsSystemRoot = windows }, aStop);
			if (!made) {
				return std::unexpected{ application::publication_git_error{ .Failure = application::publication_git_failure::unavailable, .Detail = made.error().Detail } };
			}
			return std::move(*made);
		};
		// [[BPR-2460]]. The worktree host makes its own reader the same way.
		auto worktreeReader = application::author_worktree_reader_factory{ git };
		Host                = std::make_unique<application::local_draft_workbench>(
			[root = aProfileRoot] { return adapters::sqlite::open_local_draft_store(root); }, *Source, std::move(git), aEffects, aDecisions, *this, random_seed(),
			[] { return static_cast<std::int64_t>(QDateTime::currentSecsSinceEpoch()); }, core::make_xdiff_line_matcher());
		// The window shows the draft in its own review surface; these are its additions.
		View = Window.local_draft();
		if (aSyntax.Definitions != nullptr && aSyntax.Effects != nullptr) {
			// The comparison's sides and the Edit view's text, classified by the
			// packaged definitions the review panes use, on their lane.
			SyntaxDefinitions = aSyntax.Definitions;
			SyntaxTexts       = std::make_unique<suggestion_text_source>();
			SyntaxClassifier  = std::make_unique<adapters::syntax::packaged_syntax_classifier>(*SyntaxDefinitions, *SyntaxTexts);
			SyntaxRelay       = std::make_unique<code_syntax_relay>([this](const application::token_span_publication* aSpans) { syntax_done(aSpans); });
			SyntaxHost        = std::make_unique<application::syntax_classification_application_host>(*SyntaxClassifier, *aSyntax.Effects, aDecisions, *SyntaxRelay, core::application_session_id{ 3U },
																									  application::appearance_host_limits{ .OutstandingRequests = 1U, .TokenSpanCacheEntries = 8U });
			SyntaxHost->observe_work(aSyntax.Insights);
			Window.set_local_syntax_dispatch([this](const std::string& aPath, const std::string& aDocument) { want_syntax(aPath, aDocument); });
		}
		// Find in files: the pull request's own search host and panel, over the shown candidate.
		SearchCorpus = std::make_unique<local_draft_corpus>([root = aProfileRoot] { return adapters::sqlite::open_local_draft_store(root); });
		SearchLane   = std::make_unique<worker_executor>();
		if (Window.pr_search() != nullptr && Window.comparison_surface() != nullptr) {
			Find = std::make_unique<pr_search_controller>(
				*Window.pr_search(), *Window.comparison_surface(), *SearchCorpus, core::default_source_regex_engine(), aDecisions, *SearchLane,
				[this]() -> std::optional<core::source_search_scope> {
					if (Closing || View == nullptr || !Window.showing_local_draft() || !View->projection().Draft) {
						return std::nullopt;
					}
					const auto& draft = *View->projection().Draft;
					const auto  shown = std::ranges::find(draft.Candidates, View->projection().Shown, &core::local_draft_candidate::Ordinal);
					if (shown == draft.Candidates.end()) {
						return std::nullopt;
					}
					auto scope = local_search_scope(draft, *shown);
					SearchCorpus->set_candidate(scope, local_candidate_subject(draft, shown->Ordinal), shown->Changes);
					return scope;
				},
				[this](const core::source_search_scope&, const application::source_corpus_entry& aEntry, pr_search_controller::result_tab) -> std::optional<core::document_tab_id> {
					const auto path = std::string{ aEntry.path() };
					if (!Window.open_local_file(QString::fromUtf8(path.data(), static_cast<qsizetype>(path.size())))) {
						return std::nullopt;
					}
					return local_search_tab;
				},
				[this](const core::source_search_scope&, core::file_identity, const std::string& aPath, const core::source_match_location& aLocation) {
					const auto& shown = Window.local_comparison();
					return shown && shown->Path == aPath && shown->Context.Key.File != core::file_identity{ }
					&& (aLocation.Side == core::diff_side::left ? shown->Context.Key.LeftBlob : shown->Context.Key.RightBlob) == std::optional{ aLocation.Blob };
				},
				[this]() -> std::optional<core::document_tab_id> { return Window.showing_local_draft() ? std::optional{ local_search_tab } : std::nullopt; });
			Find->set_scope_name(QStringLiteral("Local draft"));
			// The panel is the window's; a desktop outliving it leaves it alone.
			FindPanelGone = QObject::connect(Window.pr_search(), &QObject::destroyed, [find = Find.get()] { find->abandon_panel(); });
		}
		Window.set_local_change_dispatch([this](const std::string& aPath, const core::local_change_hunk aChange, const bool aStage) {
			if (aStage) {
				Changes->stage_change(aPath, aChange);
			} else {
				Changes->unstage_change(aPath, aChange);
			}
		});
		// Author state: the author's own Git in their own worktree, separate
		// from the isolated reader (RFC-BPR-0114 as amended 2026-11-12).
		AuthorGit     = adapters::git::make_installed_author_git(aGitExecutable.empty() ? std::filesystem::path{ } : aGitExecutable);
		WorktreeFiles = adapters::git::make_worktree_files();
		ConsentFile   = aProfileRoot / "author-git-consent.txt";
		if (aAuthorGitLane == nullptr) {
			OwnAuthorGitLane = std::make_unique<worker_executor>();
		}
		AuthorGitLane = aAuthorGitLane != nullptr ? aAuthorGitLane : OwnAuthorGitLane.get();
		// [[BPR-2673]]. Reveal in Finder (Show in Explorer, Show in File
		// Manager): the item checked beneath the worktree, then shown.
		FileManager = std::make_unique<system_file_manager>();
		Reveals     = std::make_unique<application::file_reveal_host>(*Source, *FileManager, application::native_file_manager(), std::move(windowsDirectory), aEffects, aDecisions);
		Reveals->observe([this](const application::file_reveal_outcome& aOutcome) {
			if (const auto words = qt::local_draft_parts::reveal_outcome_text(aOutcome, Reveals->manager()); !Closing && !words.isEmpty()) {
				Window.statusBar()->showMessage(words, 8000);
			}
		});
		Changes = std::make_unique<application::local_changes_host>(
			*AuthorGit, *WorktreeFiles, core::make_xdiff_line_matcher(), *AuthorGitLane, aDecisions, *this,
			application::local_changes_consent{
				.Allowed =
					[this](const std::string& aKey) {
						auto file = QFile{ QString::fromStdString(ConsentFile.string()) };
						if (aKey.empty() || !file.open(QIODevice::ReadOnly)) {
							return false;
						}
						return file.readAll().split('\n').contains(QByteArray::fromStdString(aKey));
					},
				.Remember =
					[this](const std::string& aKey) {
						auto file = QFile{ QString::fromStdString(ConsentFile.string()) };
						if (!aKey.empty() && file.open(QIODevice::Append)) {
							file.write(QByteArray::fromStdString(aKey + "\n"));
						}
					},
			});
		// RFC-BPR-0115 ([[BPR-2068]]). Change runs read and record the
		// worktree on the author's Git lane and revert through the same file port.
		GrantFile  = aProfileRoot / "agent-worktree-grants.txt";
		ChangeRuns = std::make_unique<application::local_draft_change_host>(
			*AuthorGit, *WorktreeFiles, core::make_xdiff_line_matcher(), *AuthorGitLane, aDecisions, *this,
			application::local_change_grants{
				.Granted =
					[this](const std::string& aDraft, const std::string& aAgent) {
						auto file = QFile{ QString::fromStdString(GrantFile.string()) };
						if (aDraft.empty() || aAgent.empty() || !file.open(QIODevice::ReadOnly)) {
							return false;
						}
						return file.readAll().split('\n').contains(QByteArray::fromStdString(aDraft + " " + aAgent));
					},
				.Remember =
					[this](const std::string& aDraft, const std::string& aAgent, const bool aAllow) {
						if (aDraft.empty() || aAgent.empty() || aAgent.find('\n') != std::string::npos) {
							return;
						}
						auto       file  = QFile{ QString::fromStdString(GrantFile.string()) };
						auto       lines = file.open(QIODevice::ReadOnly) ? file.readAll().split('\n') : QList<QByteArray>{ };
						const auto key   = QByteArray::fromStdString(aDraft + " " + aAgent);
						file.close();
						lines.removeAll(key);
						lines.removeAll(QByteArray{ });
						if (aAllow) {
							lines.append(key);
						}
						if (file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
							file.write(lines.join('\n') + (lines.isEmpty() ? QByteArray{ } : QByteArray{ "\n" }));
						}
					},
			});
		View->local_changes()->set_dispatch({
			.Choose = [this](const core::local_comparison aComparison) { Changes->choose(aComparison); },
			// RFC-BPR-0113 AC05. The file chosen replaces the Edit view's: unsaved edits are asked about first.
			.OpenFile =
				[this](const std::string& aPath) {
					if (View->settle_unsaved_edits(aPath, [this, aPath] {
							if (!Closing) {
								Changes->open_file(aPath);
							}
						})) {
						Changes->open_file(aPath);
					}
				},
			.Stage      = [this](std::vector<std::string> aPaths) { Changes->stage(std::move(aPaths)); },
			.Unstage    = [this](std::vector<std::string> aPaths) { Changes->unstage(std::move(aPaths)); },
			.Commit     = [this](core::local_commit_request aRequest) { Changes->commit(std::move(aRequest)); },
			.Push       = [this] { Changes->push(); },
			.CheckAgain = [this] { Changes->check_again(); },
			.Stop       = [this] { Changes->stop(); },
			.Suggest =
				[this] {
					const auto choice = AgentChooser ? AgentChooser() : std::nullopt;
					if (choice) {
						Changes->suggest_message({ .Agent = choice->Identity, .AgentName = choice->Name, .Profile = choice->Profile, .Instructions = choice->CommitMessage, .Delivery = choice->Delivery });
					}
				},
			.Consent = [this](const bool aAllow) { Changes->answer_consent(aAllow); },
		});
		// RFC-BPR-0112 ([[BPR-2032]] to [[BPR-2034]]). Optional workflows: the
		// profile's, read on the effect lane, and the exchange files under it.
		Exchange = std::make_unique<local_draft_workflow_exchange>(aProfileRoot);
		Host->set_workflows([root = aProfileRoot] { return read_workflow_profile(root); }, Exchange.get());
		View->workflow()->set_dispatch({
			.Select            = [this](std::optional<std::string> aId) { Host->select_workflow(std::move(aId)); },
			.AcceptUpdate      = [this] { Host->accept_workflow_update(); },
			.Publisher         = [this](const core::workflow_publisher aPublisher) { Host->choose_publisher(aPublisher); },
			.HandOff           = [this](const std::string& aAction, const std::string& aAnswer) { Host->hand_off(aAction, aAnswer); },
			.Ask               = [this](const std::string& aAction) { ask_for_action(aAction); },
			.ReadAnswer        = [this](const std::string& aAction) { Host->read_answer(aAction); },
			.Lost              = [this](const std::string& aAction) { Host->mark_lost(aAction); },
			.Publish           = [this](const std::string& aAction, const std::string& aDigest) { Host->hand_off_publication(aAction, aDigest); },
			.Reconcile         = [this](const std::string& aAction) { Host->reconcile_publication(aAction); },
			.FollowUp          = [this](const std::string& aAction) { Host->hand_off_follow_up(aAction); },
			.ReconcileFollowUp = [this](const std::string& aAction) { Host->reconcile_follow_up(aAction); },
			.Copy =
				[this](const std::string& aCommand) {
					if (Copier) {
						Copier(aCommand);
					} else if (auto* const clipboard = QGuiApplication::clipboard()) {
						clipboard->setText(QString::fromStdString(aCommand));
					}
				},
		});
		View->set_dispatch({
			.OpenFile      = [this](const std::string& aPath) {
				Host->open_file(aPath);
				// [[BPR-2674]]. A pull request's worktree compares itself:
				// the same file against its merge base, from the disk. That
				// read replaces the Edit view's file, so unsaved edits are
				// asked about first (RFC-BPR-0113 AC05).
				if (View->settle_unsaved_edits(aPath, [this, aPath] { open_on_disk(aPath); })) {
					open_on_disk(aPath);
				} },
			.Include       = [this](const std::string& aPath, const bool aIncluded) { Host->include(aPath, aIncluded); },
			.Refresh       = [this] { Host->refresh(); },
			.ShowCandidate = [this](const std::uint64_t aOrdinal) { Host->show_candidate(aOrdinal); },
			.AddNote       = [this](const std::string& aText, const std::string& aPath) { Host->add_note(aText, aPath); },
			.RemoveNote    = [this](const std::uint64_t aNote) { Host->remove_note(aNote); },
			.Rename        = [this](const std::string& aTitle) { Host->rename(aTitle); },
			.ChooseTarget  = [this](core::local_draft_target aTarget) { Host->choose_target(std::move(aTarget)); },
			.Rebind        = [this] { Host->rebind(); },
			.Discard       = [this] { Host->discard(); },
			.Close =
				[this] {
					Host->close();
					Window.leave_local_draft();
				},
			.OpenLocalFile     = [this](const std::string& aPath) { Changes->open_file(aPath); },
			.Save              = [this](const std::string& aPath, std::vector<std::uint8_t> aRead, std::vector<std::uint8_t> aEdited) { Changes->save(aPath, std::move(aRead), std::move(aEdited)); },
			.CreatePullRequest = [this] { open_publication(); },
			// [[BPR-2588]]. Fix is a change run, and Check the fix asks about
			// one: neither is offered where the author's Git is not qualified.
			.FixNote     = author_git_qualified ? std::function<void(std::uint64_t)>{ [this](const std::uint64_t aNote) { fix_note(aNote); } } : nullptr,
			.CheckFix    = author_git_qualified ? std::function<void(std::uint64_t)>{ [this](const std::uint64_t aNote) { check_fix(aNote); } } : nullptr,
			.ResolveNote = [this](const std::uint64_t aNote, const bool aResolved) { Host->resolve_note(aNote, aResolved); },
			// RFC-BPR-0122 ([[BPR-2106]]). Feedback: private dispositions, and
			// where the conversations are on the candidate.
			.SetFeedbackDisposition = [this](std::string aItem, const std::optional<core::feedback_disposition> aDisposition,
											 std::string aSeen) { Host->set_feedback_disposition(std::move(aItem), aDisposition, std::move(aSeen)); },
			.PlaceFeedback          = [this](std::vector<core::feedback_item_anchor> aAnchors) { Host->place_feedback(std::move(aAnchors)); },
			// RFC-BPR-0123 ([[BPR-2108]]). Evaluate feedback, Accept and Stop.
			.FeedbackAgentReady = [this] { return agent_ready(); },
			.EvaluateFeedback   = [this](core::feedback_evaluation_brief aBrief) { evaluate_feedback(std::move(aBrief)); },
			.SuggestFeedback    = [this](core::feedback_suggestion_plan aPlan, core::feedback_evaluation_brief aBrief) { suggest_feedback(std::move(aPlan), std::move(aBrief)); },
			.AcceptFeedback     = [this](const core::feedback_list& aList, std::vector<std::string> aItems) { return Host->accept_feedback(aList, std::move(aItems)); },
			.AnswerFeedback     = [this](std::string aItem, std::string aText) { Host->answer_feedback(std::move(aItem), std::move(aText)); },
			.StopAsking         = [this] { Host->stop_asking(); },
			// RFC-BPR-0123 ([[BPR-2109]]). Fix is a change run: not offered
			// where the author's Git is not qualified ([[BPR-2588]]).
			.FixFeedback   = author_git_qualified ? std::function<void(core::feedback_fix_brief)>{ [this](core::feedback_fix_brief aBrief) { fix_feedback(std::move(aBrief)); } } : nullptr,
			.CheckFeedback = [this](core::feedback_check_question aQuestion) { check_feedback(std::move(aQuestion)); },
			.DraftReplies  = [this](core::feedback_reply_brief aBrief) { draft_replies(std::move(aBrief)); },
			.Reveal        = [this](const std::string& aPath) { reveal(aPath); },
			.FileManager   = Reveals->manager(),
		});
		Window.set_feedback_change_dispatch({ .Keep   = [this](const std::string& aPath) { ChangeRuns->keep(aPath); },
											  .Revert = [this](const std::string& aPath) { ChangeRuns->revert(aPath); },
											  .Show   = [this](const std::string& aPath) { ChangeRuns->show(aPath); },
											  .Stop   = [this] { ChangeRuns->stop(); } });
		// RFC-BPR-0124 ([[BPR-2112]]). Push and post replies commits and
		// pushes through the worktree's own host, and keeps its steps on the draft.
		Window.set_feedback_response_local({ .Commit     = [this](core::local_commit_request aRequest) { Changes->commit(std::move(aRequest)); },
											 .Push       = [this](core::git_commit_oid aApproved) { Changes->push(aApproved); },
											 .CheckAgain = [this] { Changes->check_again(); },
											 .Record     = [this](core::feedback_response_record aRecord, std::function<void(bool)> aSaved) { Host->record_feedback_response(std::move(aRecord), std::move(aSaved)); } });
		// RFC-BPR-0113 AC05. Closing the window or quitting asks first about
		// the Edit view's unsaved edits.
		Window.set_leave_guard([this](std::function<void()> aThen) { return Closing || View == nullptr || View->settle_unsaved_edits({ }, std::move(aThen)); });
		// [[BPR-2674]]. The window's Refresh, on a local draft, reads its
		// worktree and GitHub's branch again.
		Window.set_local_refresh_dispatch([this] { refresh_sources(); });
		if (auto* const application = qobject_cast<QGuiApplication*>(QCoreApplication::instance()); application != nullptr) {
			Returned = QObject::connect(application, &QGuiApplication::applicationStateChanged, &Window, [this](const Qt::ApplicationState aState) {
				if (aState == Qt::ApplicationActive) {
					returned();
				}
			});
		}
		// [[BPR-2460]]. Author's worktree for a pull request read from GitHub.
		// Choose Worktree… stood in the Workflow tab wired to nothing: the
		// window's chooser was never set by any composition. Its gestures go
		// to this host, which answers every one with a projection.
		auto services      = application::author_worktree_services{ };
		services.Store     = [root = aProfileRoot] { return adapters::sqlite::open_local_draft_store(root); };
		services.Source    = Source.get();
		services.Reader    = std::move(worktreeReader);
		services.AuthorGit = author_git_qualified && !aGitExecutable.empty() ? AuthorGit.get() : nullptr;
		services.NewId     = [] {
			auto bytes = std::array<std::uint8_t, 16>{ };
			for (auto& byte : bytes) {
				byte = static_cast<std::uint8_t>(QRandomGenerator::global()->bounded(256U));
			}
			return core::local_draft_id{ core::lower_hex(bytes) };
		};
		services.Now = [] { return static_cast<std::int64_t>(QDateTime::currentSecsSinceEpoch()); };
		Worktrees    = std::make_unique<application::author_worktree_host>(std::move(services), aEffects, *AuthorGitLane, aDecisions, *this);
		Window.set_author_worktree_dispatch({
			.ChooseExisting = [this](const std::string& aLocation) { Worktrees->choose_existing(aLocation); },
			.Plan           = [this](const std::string& aClone, const std::string& aParent) { Worktrees->plan(aClone, aParent); },
			.SetUp          = [this] { Worktrees->set_up(); },
			.Stop           = [this] { Worktrees->stop(); },
			.Dismiss        = [this] { Worktrees->dismiss_plan(); },
			.Open =
				[this](const core::local_draft_id& aDraft) {
					BringForward = true;
					Host->resume(aDraft);
				},
			.Update = [this] { Worktrees->update(); },
			// [[BPR-2664]]. The same fetch and fast-forward for the worktree
			// Feedback already answers from, when the pull request moved ahead.
			.UpdateExisting = [this](const std::string& aLocation) { Worktrees->update_existing(aLocation); },
		});
		Window.present_author_worktree(Worktrees->projection());
		Window.set_local_draft_entry_dispatch(
			[this] {
				const auto chosen = Chooser ? Chooser() : QFileDialog::getExistingDirectory(&Window, QStringLiteral("Prepare Pull Request"));
				if (!chosen.isEmpty()) {
					open_location(chosen.toStdString());
				}
			},
			[this](const core::local_draft_id& aId) {
				BringForward = true;
				Host->resume(aId);
			});
		Host->refresh_home();
	}

	local_draft_desktop::~local_draft_desktop()
	{
		// [[BPR-2215]]. A window destroyed after the desktop (as a course's
		// session does) would otherwise run the panel's destroyed handler on
		// Find once it is gone: an access violation on Windows.
		QObject::disconnect(FindPanelGone);
		QObject::disconnect(Returned);
		shutdown();
	}

	void local_draft_desktop::publish(const application::local_draft_workbench_projection& aProjection)
	{
		if (Closing) {
			return;
		}
		if (aProjection.Stage == application::local_draft_stage::closed) {
			Window.present_local_draft(aProjection);
			follow_author_state(aProjection);
			Window.leave_local_draft();
			return;
		}
		if (std::exchange(BringForward, false) || Window.showing_local_draft()) {
			View->present(aProjection);
			Window.show_local_draft(View->window_title());
		}
		Window.present_local_draft(aProjection);
		follow_author_state(aProjection);
		present_tour();
		// RFC-BPR-0123 ([[BPR-2110]]). Draft replies' answer: its replies
		// go to the pull request's own drafts, once.
		if (aProjection.DraftedRepliesRun != 0U && std::exchange(DraftedRepliesSeen, aProjection.DraftedRepliesRun) != aProjection.DraftedRepliesRun) {
			// RFC-BPR-0145 ([[BPR-2572]]). The commit's words wait in the commit box.
			if (aProjection.DraftedCommit) {
				Changes->offer_message(*aProjection.DraftedCommit);
			}
			Window.feedback_replies_drafted(aProjection.DraftedReplies);
		}
		// RFC-BPR-0126 Q2 ([[BPR-2154]]). A question's start and end, for the
		// discussion's queue: its next message goes only once this one ended.
		if (aProjection.Asking != AskingSeen) {
			AskingSeen       = aProjection.Asking;
			const auto stop  = !AskingSeen && std::exchange(StopAsked, false);
			const auto fails = !AskingSeen && !aProjection.AskFailure.empty();
			if (AskingObserver) {
				AskingObserver(AskingSeen, fails, stop);
			}
		}
		// Created here: the window becomes the pull request.
		if (aProjection.Draft) {
			const auto& draft          = *aProjection.Draft;
			const auto* link           = draft.Publication && draft.Publication->Journal.Link ? &*draft.Publication->Journal.Link : nullptr;
			const auto  linked         = link != nullptr && draft.Publication->Journal.Phase == core::local_publication_phase::linked;
			const auto  seen           = LinkedSeen.find(draft.Id.Value);
			const auto  became         = seen != LinkedSeen.end() && !seen->second && linked;
			LinkedSeen[draft.Id.Value] = linked;
			if (became && OpenPullRequest && Window.showing_local_draft()) {
				const auto& repository = draft.Target.Target.Repository;
				OpenPullRequest(repository.Host, repository.Owner, repository.Name, link->Number);
			}
		}
		if (const auto refreshed = aProjection.Busy ? std::nullopt : std::exchange(CheckWhenRefreshed, std::nullopt); refreshed && aProjection.Draft && aProjection.Draft->Id.Value == *refreshed) {
			// Once this presentation is over: the check presents again.
			QMetaObject::invokeMethod(
				&Window,
				[this] {
					if (!Closing) {
						check_github();
					}
				},
				Qt::QueuedConnection);
		}
		if (!aProjection.Busy) {
			TourEditInFlight = false;
			flush_tour_edits();
		}
		// [[BPR-2674]]. A question or a read that held the worktree's
		// following back has ended.
		follow_worktree();
	}

	void local_draft_desktop::refresh_sources()
	{
		if (Closing || !tour_shown()) {
			return;
		}
		// The author's own Refresh: the worktree is read and what it proposes
		// is captured (RFC-BPR-0108's accepted refresh), and GitHub's branch
		// is read again through the author's Git. Nothing is written to
		// either.
		Host->refresh();
		const auto& changes = Changes->projection();
		if (changes.Active && (changes.Running == application::local_changes_operation::none || changes.Running == application::local_changes_operation::reading)) {
			Changes->check_again();
		}
	}

	void local_draft_desktop::open_on_disk(const std::string& aPath)
	{
		const auto& draft = View->projection().Draft;
		if (Closing || aPath.empty() || !draft || !core::draft_on_github(*draft) || !Changes->projection().Active) {
			return;
		}
		Changes->open_file_in(core::local_comparison::whole_pull_request, aPath);
	}

	void local_draft_desktop::returned()
	{
		if (Closing || View == nullptr || !tour_shown()) {
			return;
		}
		// Only a settled worktree of a draft in front, with no run changing
		// it: the read is the author's Git reading its own files.
		const auto& changes = Changes->projection();
		if (changes.Active && changes.Observed && changes.Running == application::local_changes_operation::none && !application::running(ChangeRuns->projection())) {
			Changes->refresh();
		}
	}

	void local_draft_desktop::follow_worktree()
	{
		if (Closing || View == nullptr || !tour_shown()) {
			return;
		}
		// Only what the author's own Git read, settled: not while it writes,
		// not while a change run is changing the worktree, and not while the
		// draft is asked or read. Each of those ends in a projection, which
		// comes here again.
		const auto& changes = Changes->projection();
		const auto& draft   = View->projection();
		if (!changes.Active || !changes.Observed || changes.Running != application::local_changes_operation::none || !changes.Excluded.empty() || application::running(ChangeRuns->projection())
			|| draft.Busy || draft.Asking || !draft.Draft || changes.Subject.Worktree != draft.Draft->Worktree.Location) {
			return;
		}
		Host->follow(changes.Status.Head);
	}

	auto local_draft_desktop::tour_shown() const -> bool
	{
		return !Closing && View != nullptr && Window.showing_local_draft() && View->projection().Draft.has_value();
	}

	void local_draft_desktop::present_tour()
	{
		auto* const editor = Window.tour_editor();
		if (!tour_shown() || editor == nullptr) {
			return;
		}
		const auto& projection = View->projection();
		PublishOffered         = publish_offered();
		auto asking            = std::optional<core::local_tour_asking>{ };
		if (projection.Asking) {
			asking = core::local_tour_asking{ .Thread = projection.AskingThread, .Text = projection.AskingText, .Steered = projection.AskingSteered };
		}
		auto view = core::view_local_tour(*projection.Draft, asking);
		present_checks(view);
		auto shown          = application::tour_presentation{ };
		shown.Draft         = std::make_shared<const core::review_tour>(view.Tour);
		shown.SavedRevision = view.Tour.Revision;
		shown.ChangedFiles  = view.Files;
		shown.Saving        = !TourEdits.empty() || TourEditInFlight;
		// The draft's own words: a candidate, never a commit; its reasons.
		auto reasons = std::make_shared<std::vector<std::pair<std::uint64_t, core::local_stop_reason>>>(view.Reasons);
		auto stops   = std::make_shared<std::vector<core::local_tour_stop>>(projection.Draft->Preparation.Tour.Stops);
		editor->set_local_words(qt::tour_local_words{
			.Reason =
				[reasons](const core::tour_stop_id aStop) {
					const auto found = std::ranges::find(*reasons, aStop.value(), &std::pair<std::uint64_t, core::local_stop_reason>::first);
					if (found == reasons->end() || found->second == core::local_stop_reason::not_accepted || found->second == core::local_stop_reason::none) {
						return QString{ };
					}
					return QStringLiteral("Changed since accepted: %1.").arg(QString::fromUtf8(core::name(found->second).data(), static_cast<qsizetype>(core::name(found->second).size())));
				},
			.Source =
				[stops](const core::tour_stop_id aStop) {
					const auto found = std::ranges::find(*stops, aStop.value(), &core::local_tour_stop::Id);
					if (found == stops->end()) {
						return QString{ };
					}
					const auto& source = found->Source;
					return QStringLiteral("%1 · lines %2–%3 · candidate %4").arg(QString::fromStdString(source.Path)).arg(source.FirstLine).arg(source.LastLine).arg(source.Candidate);
				},
			// [[BPR-2591]]. A draft on GitHub whose pull request the window holds.
			.Publish    = PublishOffered ? std::function<void()>{ [this] { publish_tour(); } } : std::function<void()>{ },
			.PublishTip = PublishOffered ? QStringLiteral("Put the stops on code you pushed on pull request #%1’s tour, ready to publish there.").arg(core::draft_pull_request_number(*projection.Draft))
										 : QString{ },
		});
		editor->present(shown);
		editor->present_tour_session(view.Session, view.Proposal);
		// [[BPR-2509]], owner 2026-12-04: "when we click draft tour there is
		// currently no feedback". Draft Tour's question started, ended (how
		// it ended), or another question put its outcome away.
		// Another draft shown: its own Draft Tour, never this one's line.
		if (DraftProgressOf != projection.Draft->Id.Value) {
			DraftProgressOf = projection.Draft->Id.Value;
			DraftProgress   = core::draft_tour_progress{ };
		}
		const auto pending     = !view.Proposal ? std::size_t{ 0U }
												: static_cast<std::size_t>(std::ranges::count(view.Proposal->Items, core::tour_proposal_decision::pending, &core::tour_proposal_item::Decision));
		const auto wasDrafting = core::draft_tour_running(DraftProgress);
		if (DraftAsking && projection.Asking) {
			advance_draft(core::draft_tour_event::started);
		} else if (core::draft_tour_running(DraftProgress) && !projection.Asking) {
			if (StopAsked) {
				advance_draft(core::draft_tour_event::stopped);
			} else if (!projection.AskFailure.empty()) {
				advance_draft(core::draft_tour_event::failed, 0U, projection.AskFailure);
			} else {
				advance_draft(core::draft_tour_event::answered, pending);
			}
		} else if (!DraftAsking && projection.Asking && !core::draft_tour_running(DraftProgress)) {
			advance_draft(core::draft_tour_event::put_away);
		}
		if (DraftProgress.Phase == core::draft_tour_phase::proposed && pending == 0U) {
			advance_draft(core::draft_tour_event::put_away);
		}
		const auto drafting = core::draft_tour_running(DraftProgress);
		editor->set_tour_running(std::nullopt, drafting, projection.Asking, true);
		// Its live line names the agent the question went to.
		if (drafting && !wasDrafting) {
			editor->present_run_status(qt::agent_run_status{ .Agent = QString::fromStdString(agent_name()), .Stage = qt::agent_run_stage::thinking });
		} else if (wasDrafting && !drafting) {
			editor->present_run_status(std::nullopt);
		}
		editor->present_draft_tour(DraftProgress);
		// A local draft's runs are its own lane's: the chat may send whenever none runs.
		editor->set_tour_host_idle(!projection.Asking);
		if (!projection.AskFailure.empty()) {
			editor->show_writing_notice(QString::fromStdString(projection.AskFailure));
		}
		TourView = std::move(view);
		if (TourObserver) {
			TourObserver();
		}
	}

	auto local_draft_desktop::shown_draft() const -> std::string { return tour_shown() ? View->projection().Draft->Id.Value : std::string{ }; }

	auto local_draft_desktop::asking() const -> bool { return Host && Host->projection().Asking; }

	auto local_draft_desktop::asking_question() const -> std::optional<std::pair<core::tour_thread, std::uint64_t>>
	{
		if (!Host || !tour_shown()) {
			return std::nullopt;
		}
		const auto& projection = Host->projection();
		if (!projection.Asking || projection.AskingRun == 0U || projection.Checking != application::local_check_mode::none) {
			return std::nullopt;
		}
		return std::pair{ core::local_tour_thread(projection.AskingThread), projection.AskingRun };
	}

	auto local_draft_desktop::answered_steers() const -> std::pair<std::uint64_t, std::vector<application::local_draft_steered>>
	{
		if (!Host) {
			return { };
		}
		return { Host->projection().AnsweredRun, Host->projection().AnsweredSteers };
	}

	auto local_draft_desktop::agent_ready() const -> bool
	{
		return AgentReady ? AgentReady() : AgentChooser && AgentChooser().has_value();
	}

	auto local_draft_desktop::agent_name() const -> std::string
	{
		const auto choice = AgentChooser ? AgentChooser() : std::nullopt;
		return choice ? choice->Name : std::string{ };
	}

	// --- RFC-BPR-0120: a check ------------------------------------------------------

	void local_draft_desktop::present_checks(core::local_tour_view& aView)
	{
		auto* const editor = Window.tour_editor();
		if (editor == nullptr || editor->side_chat() == nullptr) {
			return;
		}
		const auto& projection = View->projection();
		const auto& draft      = *projection.Draft;
		if (CheckAgent.empty()) {
			for (const auto& conversation : draft.Preparation.Conversations) {
				if (conversation.Thread == core::local_change_thread) {
					CheckAgent     = conversation.Agent;
					CheckAgentName = conversation.AgentName;
				}
			}
		}
		const auto grants = core::grants_for(draft.Preparation.CheckGrants, CheckAgent);
		// The core decides whether each plan card's Run is available, and why not.
		for (auto& run : aView.Session.Runs) {
			if (run.Check && run.Check->Plan) {
				const auto block = core::decide_check_run(*run.Check->Plan, { .Grants = grants, .Running = projection.Asking, .Candidate = core::latest_candidate(draft) != nullptr });
				run.CheckBlocked = block == core::local_check_block::discarded || block == core::local_check_block::ran ? std::string{ } : core::check_block_words(block);
			}
		}
		auto* const chat = editor->side_chat();
		// A local draft's discussion is one conversation: no History, and
		// Copy conversation in its place.
		chat->set_sessions_offered(false);
		if (projection.ChecksAvailable) {
			chat->set_check_dispatch({ .Plan    = [this](const QString& aWords) { plan_check(aWords); },
									   .Run     = [this](const core::tour_agent_run_id aRun) { run_check(aRun, false); },
									   .Discard = [this](const core::tour_agent_run_id aRun) {
										   if (tour_shown()) {
											   Host->discard_check(aRun.value() / 1024U, static_cast<std::size_t>(aRun.value() % 1024U));
										   } },
									   .Open    = [this](const core::tour_agent_run_id aRun) { open_check_report(aRun); },
									   .Again   = [this](const core::tour_agent_run_id aRun) { run_check(aRun, true); },
									   .Grants  = [this](const bool aScratch, const bool aBuilds) { check_grants(aScratch, aBuilds); } });
		} else {
			chat->set_check_dispatch({ });
		}
		chat->set_check_state(grants.Scratch, grants.Builds, projection.ChecksAvailable && !projection.Asking,
							  projection.Asking ? QStringLiteral("A question or a check is with the agent. Plan the next check when it ends.") : QString{ });
		// RFC-BPR-0115 ([[BPR-2068]]). Change runs, only while the draft is on
		// its own worktree, and only where the author's Git is qualified
		// ([[BPR-2588]]): without Ask, Ask for a change… and the grant are absent.
		if (author_git_qualified && ChangeRuns->projection().Active && projection.AgentAvailable) {
			chat->set_change_dispatch({ .Ask    = [this](const QString& aWords) { ask_change(aWords); },
										.Grant  = [this](const bool aOn) {
											 const auto choice = AgentChooser ? AgentChooser() : std::nullopt;
											 if (!choice) {
												 present_change_state();
												 return;
											 }
											 if (aOn) {
												 const auto words = core::worktree_grant_question(choice->Name, ChangeRuns->projection().Subject.Worktree, core::grants_for(View->projection().Draft->Preparation.CheckGrants, choice->Identity).Builds);
												 const auto yes   = GrantQuestion ? GrantQuestion(words)
																				  : QMessageBox::question(Window.tour_editor(), QStringLiteral("Allow edits to this worktree"), QString::fromStdString(words)) == QMessageBox::Yes;
												 if (!yes) {
													 present_change_state();
													 return;
												 }
											 }
											 ChangeRuns->set_grant(choice->Identity, aOn); },
										.Keep   = [this](const std::string& aPath) { ChangeRuns->keep(aPath); },
										.Revert = [this](const std::string& aPath) { ChangeRuns->revert(aPath); },
										.Show   = [this](const std::string& aPath) { ChangeRuns->show(aPath); } });
		} else {
			chat->set_change_dispatch({ });
		}
		// RFC-BPR-0115 ([[BPR-2069]]). Review my change and its finding cards.
		if (projection.AgentAvailable) {
			chat->set_finding_dispatch({ .Review = [this] { review_change(); },
										 .Kept   = [this](const core::tour_agent_run_id aRun, const std::uint32_t aOrdinal) {
											 const auto& current = View->projection().Draft;
											 return current && core::kept_from(*current, { .Run = aRun.value(), .Ordinal = aOrdinal }) != nullptr; },
										 .Keep   = [this](const core::tour_agent_run_id aRun, const std::vector<core::local_finding>& aFindings, const std::vector<std::uint32_t>& aOrdinals) { return keep_findings(aRun, aFindings, aOrdinals); },
										 .Unkeep = [this](const core::tour_agent_run_id aRun, const std::vector<std::uint32_t>& aOrdinals) -> std::size_t {
											 auto sources = std::vector<core::local_note_source>{ };
											 for (const auto ordinal : aOrdinals) {
												 sources.push_back({ .Run = aRun.value(), .Ordinal = ordinal });
											 }
											 const auto removed = Host->unkeep_local(std::move(sources));
											 return removed ? *removed : 0U; },
										 // [[BPR-2588]]. Without it a finding card's Fix is absent.
										 .Fix    = author_git_qualified ? std::function<void(const core::local_finding&)>{ [this](const core::local_finding& aFinding) { start_fix({ .Kind = core::change_run_kind::fix_finding, .Subject = core::fix_subject_of(aFinding), .Path = aFinding.Path, .FirstLine = aFinding.FirstLine, .LastLine = aFinding.LastLine }); } } : nullptr,
										 .Reveal = [this](const core::local_finding& aFinding) {
											 if (!aFinding.Path.empty()) {
												 View->reveal(aFinding.Path, aFinding.FirstLine, aFinding.LastLine);
											 } } });
		} else {
			chat->set_finding_dispatch({ });
		}
		chat->set_review_state(projection.AgentAvailable && !projection.Asking,
							   projection.Asking ? QStringLiteral("A question or a check is with the agent. Review your change when it ends.") : QString{ });
		chat->refresh_findings();
		present_change_state();
	}

	auto local_draft_desktop::change_facts() const -> core::change_run_facts
	{
		auto facts = core::change_run_facts{ .LocalDraft = View != nullptr && tour_shown(), .AuthorGit = author_git_qualified };
		if (View == nullptr || !View->projection().Draft) {
			facts.LocalDraft = false;
			return facts;
		}
		const auto&       projection = View->projection();
		const auto&       draft      = *projection.Draft;
		const auto* const latest     = core::latest_candidate(draft);
		facts.Worktree               = !projection.WorktreeMissing && ChangeRuns->projection().Active;
		facts.Asking                 = projection.Asking;
		facts.RefreshPending         = projection.RefreshOffered;
		facts.Branch                 = projection.Branch;
		facts.SourceBranch           = draft.Branch;
		facts.UnsavedEdits           = View->unsaved_edits();
		facts.Head                   = projection.Head;
		facts.CandidateHead          = latest != nullptr ? std::optional{ latest->Head } : std::nullopt;
		facts.CandidateUncommitted   = latest != nullptr && !latest->Included.empty();
		const auto& status           = Changes->projection().Status;
		facts.TrackedChanges         = !status.Staged.empty() || std::ranges::any_of(status.Unstaged, [](const core::local_status_entry& aEntry) { return aEntry.Status != core::local_file_status::untracked; });
		// [[BPR-2664]]. GitHub's branch has commits this one lacks: a feedback
		// fix made here could not be pushed, so none starts.
		const auto push        = Changes->projection().Push.State;
		facts.PullRequestAhead = push == core::local_push_state::behind || push == core::local_push_state::diverged || push == core::local_push_state::unknown_tip;
		return facts;
	}

	auto local_draft_desktop::update_facts() const -> core::update_from_target_facts
	{
		auto facts = core::update_from_target_facts{ .AuthorGit = author_git_qualified };
		if (Closing || View == nullptr || !View->projection().Draft || !tour_shown()) {
			return facts;
		}
		const auto& projection = View->projection();
		const auto& draft      = *projection.Draft;
		facts.OwnPullRequest   = core::draft_on_github(draft) && core::draft_pull_request_number(draft) != 0U;
		facts.Worktree         = !projection.WorktreeMissing && ChangeRuns->projection().Active && projection.AgentAvailable;
		facts.TargetRef        = draft.Target.Target.Branch;
		return facts;
	}

	auto local_draft_desktop::pull_request_update_facts(const application::author_worktree_projection& aWorktree) const -> core::update_from_target_facts
	{
		// The pull request shows, not its draft: the worktree set up for it
		// (Author's Open Worktree) is where the update would run.
		auto facts = core::update_from_target_facts{ .AuthorGit = author_git_qualified };
		if (Closing || !aWorktree.PullRequest) {
			return facts;
		}
		facts.OwnPullRequest = true;
		facts.Worktree       = aWorktree.Associated.has_value() && aWorktree.Offer.Open && Host->projection().AgentAvailable;
		facts.TargetRef      = aWorktree.PullRequest->BaseRef;
		return facts;
	}

	auto local_draft_desktop::update_from_target_offered() const -> bool
	{
		if (tour_shown()) {
			return core::update_from_target_offered(update_facts());
		}
		return Worktrees && core::update_from_target_offered(pull_request_update_facts(Worktrees->projection()));
	}

	void local_draft_desktop::present_update(const core::change_run_facts& aFacts, const std::optional<agent_choice>& aChoice)
	{
		const auto facts   = update_facts();
		const auto offered = core::update_from_target_offered(facts);
		note_update_offered(offered);
		if (!offered) {
			// A shortcut whose worktree shows without the update is let go.
			if (ChangeRuns->projection().Active) {
				UpdatePending = false;
			}
			Window.set_author_update({ });
			return;
		}
		const auto block   = core::decide_change_run(core::change_run_kind::update_from_target, aFacts);
		const auto running = application::running(ChangeRuns->projection()) && ChangeRuns->projection().Kind == core::change_run_kind::update_from_target;
		const auto name    = aChoice ? aChoice->Name : std::string{ "The agent" };
		Window.set_author_update({ .Target          = facts.TargetRef,
								   .Enabled         = block == core::change_run_block::none,
								   .Why             = QString::fromStdString(core::change_run_block_words(block, aFacts.SourceBranch)),
								   .Tip             = QString::fromStdString(core::update_from_target_tooltip(name, facts.TargetRef)),
								   .Running         = running,
								   .Start           = [this] { update_from_target(); },
								   .PushWhenDone    = UpdatePushWhenDone,
								   .SetPushWhenDone = [this](const bool aOn) { UpdatePushWhenDone = aOn; },
								   .Outcome         = QString::fromStdString(core::update_push_words(UpdateStep, facts.TargetRef)) });
		if (std::exchange(UpdatePending, false)) {
			// Status's shortcut opened this worktree: Author shows it and
			// starts the update, or says why it cannot start yet.
			QMetaObject::invokeMethod(
				&Window,
				[this] {
					if (!Closing) {
						static_cast<void>(Window.start_author_update());
					}
				},
				Qt::QueuedConnection);
		}
	}

	void local_draft_desktop::note_update_offered(const bool aOffered)
	{
		if (std::exchange(UpdateOfferedSeen, aOffered) == aOffered || !UpdateObserver) {
			return;
		}
		QMetaObject::invokeMethod(
			&Window,
			[this] {
				if (!Closing && UpdateObserver) {
					UpdateObserver();
				}
			},
			Qt::QueuedConnection);
	}

	void local_draft_desktop::update_from_target_shortcut()
	{
		if (Closing || !update_from_target_offered()) {
			return;
		}
		if (tour_shown()) {
			static_cast<void>(Window.start_author_update());
			return;
		}
		const auto& worktree = Worktrees->projection();
		UpdatePending        = true;
		BringForward         = true;
		Host->resume(*worktree.Associated);
	}

	void local_draft_desktop::update_from_target()
	{
		if (Closing || !tour_shown() || !core::update_from_target_offered(update_facts())) {
			return;
		}
		const auto choice = AgentChooser ? AgentChooser() : std::nullopt;
		if (!choice) {
			return;
		}
		const auto& projection = View->projection();
		const auto& draft      = *projection.Draft;
		const auto& target     = draft.Target.Target;
		auto        repository = target.Repository.Host + "/" + target.Repository.Owner + "/" + target.Repository.Name;
		if (!target.Remote.empty()) {
			repository += " (remote " + target.Remote + " in this worktree's clone)";
		}
		// A new run: its own choice, off until the author turns it on.
		UpdatePushWhenDone = false;
		UpdateAwaitingRead = false;
		UpdatePushing      = false;
		UpdatePushStarted  = false;
		UpdateStep         = core::update_push_step::none;
		UpdateWatching     = true;
		start_fix({ .Kind             = core::change_run_kind::update_from_target,
					.PullRequest      = core::draft_pull_request_number(draft),
					.TargetRepository = std::move(repository),
					.TargetRef        = target.Branch,
					.ExpectedHead     = projection.Head ? std::string{ core::canonical_hex(*projection.Head).view() } : std::string{ },
					.Guidance         = choice->UpdateFromTarget });
	}

	void local_draft_desktop::follow_update_end(const application::local_change_projection& aProjection)
	{
		if (!UpdateWatching || aProjection.Stage != application::local_change_stage::idle) {
			return;
		}
		UpdateWatching = false;
		if (aProjection.Ended != core::change_run_kind::update_from_target) {
			// Declined, refused before it ran, or another run: no result.
			return;
		}
		if (!aProjection.Settled) {
			UpdateStep = core::update_push_step::unfinished;
			return;
		}
		// A clean merge. GitHub's branch is read again before anything is
		// offered or pushed: Push's own recheck, the same read as Compare
		// with GitHub.
		UpdateAwaitingRead = true;
		UpdateReadAfter    = Changes->projection().Revision;
		Changes->check_again();
	}

	void local_draft_desktop::follow_update_push(const application::local_changes_projection& aProjection)
	{
		if (UpdateAwaitingRead && aProjection.Revision > UpdateReadAfter && aProjection.Running == application::local_changes_operation::none) {
			UpdateAwaitingRead = false;
			UpdateStep         = core::decide_update_push(true, UpdatePushWhenDone, aProjection.Push);
			if (UpdateStep == core::update_push_step::none) {
				// GitHub could not be read: the push row offers to compare.
				UpdateStep = core::update_push_step::offer;
			}
			if (UpdateStep == core::update_push_step::push) {
				UpdatePushing     = true;
				UpdatePushStarted = false;
				QMetaObject::invokeMethod(
					&Window,
					[this] {
						if (!Closing && UpdatePushing) {
							Changes->push();
						}
					},
					Qt::QueuedConnection);
			}
			present_change_state();
			return;
		}
		if (!UpdatePushing) {
			return;
		}
		if (aProjection.Running == application::local_changes_operation::pushing) {
			UpdatePushStarted = true;
			return;
		}
		if (aProjection.Declined || (!UpdatePushStarted && !aProjection.ConsentNeeded && aProjection.Failure)) {
			// The one-time question was declined, or Push refused before
			// running: Author's push row says what to do.
			UpdatePushing = false;
			UpdateStep    = aProjection.Declined ? core::update_push_step::offer : core::update_push_step::refused;
			present_change_state();
			return;
		}
		if (UpdatePushStarted && aProjection.Running == application::local_changes_operation::none) {
			UpdatePushing = false;
			UpdateStep    = aProjection.Failure ? core::update_push_step::push_failed : core::update_push_step::pushed;
			present_change_state();
		}
	}

	void local_draft_desktop::present_change_state()
	{
		if (!tour_shown()) {
			note_update_offered(update_from_target_offered());
			Window.set_author_update({ });
			return;
		}
		auto* const editor = Window.tour_editor();
		if (editor == nullptr || editor->side_chat() == nullptr) {
			return;
		}
		const auto choice  = AgentChooser ? AgentChooser() : std::nullopt;
		const auto granted = choice && ChangeRuns->granted(choice->Identity);
		auto       facts   = change_facts();
		facts.Agent        = choice.has_value();
		facts.Running      = application::running(ChangeRuns->projection());
		const auto block   = core::decide_change_run(core::change_run_kind::ask_for_change, facts);
		const auto name    = choice ? choice->Name : std::string{ "The agent" };
		// [[BPR-2602]]. Author's Update from target row follows the same facts.
		present_update(facts, choice);
		editor->side_chat()->set_change_state(granted, block == core::change_run_block::none, QString::fromStdString(core::change_run_block_words(block, facts.SourceBranch)),
											  QString::fromStdString(core::worktree_grant_tooltip(name, granted)));
		const auto historyBlock = core::decide_change_run(core::change_run_kind::merge_target, facts);
		editor->side_chat()->set_history_state([this](core::change_run_kind aKind) {
			if (Closing || !tour_shown() || !View->projection().Draft || !Changes->projection().Active) {
				return;
			}
			if (auto bound = core::plan_history(*View->projection().Draft, Changes->projection().Hosted)) {
				start_fix({ .Kind = aKind, .History = std::move(bound) });
			}
		},
											   QString::fromStdString(core::change_run_block_words(historyBlock, facts.SourceBranch)));
		// RFC-BPR-0115 ([[BPR-2069]]). Fix on a Local comment or a finding is
		// a change run; Check the fix is a read-only question.
		const auto fix      = core::decide_change_run(core::change_run_kind::fix_note, facts);
		const auto fixWhy   = fix == core::change_run_block::none ? QString{ } : QString::fromStdString(core::change_run_block_words(fix, facts.SourceBranch));
		const auto asking   = View->projection().Asking;
		const auto checking = choice.has_value() && View->projection().AgentAvailable && !asking;
		View->set_note_agent_state(fix == core::change_run_block::none, fixWhy, checking,
								   asking ? QStringLiteral("A question or a check is with the agent. Check the fix when it ends.") : QString{ });
		for (auto* const cards : editor->side_chat()->finding_cards()) {
			cards->refresh(fix == core::change_run_block::none, fixWhy);
		}
		// RFC-BPR-0123 ([[BPR-2109]]). Feedback's fix run follows the same facts.
		const auto feedbackFix = core::decide_change_run(core::change_run_kind::fix_feedback, facts);
		Window.present_feedback_fix(ChangeRuns->projection(), feedbackFix == core::change_run_block::none && choice.has_value(),
									feedbackFix == core::change_run_block::none ? (choice ? QString{ } : QStringLiteral("Choose an agent in the status bar to fix items."))
																				: QString::fromStdString(core::change_run_block_words(feedbackFix, facts.SourceBranch)));
	}

	void local_draft_desktop::ask_change(const QString& aWords)
	{
		const auto choice = AgentChooser ? AgentChooser() : std::nullopt;
		if (!choice || !tour_shown()) {
			return;
		}
		start_fix({ .Kind = core::change_run_kind::ask_for_change, .Words = aWords.toStdString() });
	}

	void local_draft_desktop::start_fix(application::local_change_ask aAsk)
	{
		const auto choice = AgentChooser ? AgentChooser() : std::nullopt;
		if (!choice || !tour_shown()) {
			return;
		}
		const auto        builds = core::grants_for(View->projection().Draft->Preparation.CheckGrants, choice->Identity).Builds;
		const auto* const kept   = core::current_conversation(*View->projection().Draft, core::local_changes_thread, choice->Identity);
		ChangeRuns->start(std::move(aAsk), { .Agent = choice->Identity, .AgentName = choice->Name, .Profile = choice->Profile, .Delivery = choice->Delivery, .Builds = builds, .Handle = kept != nullptr ? kept->Handle : std::string{ } });
	}

	void local_draft_desktop::fix_note(const std::uint64_t aNote)
	{
		if (!tour_shown()) {
			return;
		}
		const auto& notes = View->projection().Draft->Notes;
		const auto  found = std::ranges::find(notes, aNote, &core::local_draft_note::Id);
		if (found == notes.end()) {
			return;
		}
		start_fix({ .Kind = core::change_run_kind::fix_note, .Subject = found->Text, .Path = found->Path, .FirstLine = found->FirstLine, .LastLine = found->LastLine, .Note = aNote });
	}

	void local_draft_desktop::check_fix(const std::uint64_t aNote)
	{
		if (!tour_shown()) {
			return;
		}
		const auto decided = core::decide_check_fix(*View->projection().Draft, aNote, Host->projection().Asking);
		if (!decided) {
			if (auto* const editor = Window.tour_editor(); editor != nullptr) {
				editor->show_notice(QString::fromStdString(core::check_fix_block_words(decided.error())));
			}
			return;
		}
		auto question = application::local_draft_question{ .Text = decided->Text, .CheckNote = decided->Note };
		if (!decided->Path.empty() && decided->FirstLine != 0U) {
			question.Subject   = core::local_subject::lines;
			question.LinesPath = decided->Path;
			question.FirstLine = decided->FirstLine;
			question.LastLine  = decided->LastLine;
		}
		ask_local(std::move(question));
	}

	void local_draft_desktop::evaluate_feedback(core::feedback_evaluation_brief aBrief)
	{
		const auto choice = AgentChooser ? AgentChooser() : std::nullopt;
		if (!choice || View == nullptr || !View->projection().Draft) {
			return;
		}
		// RFC-BPR-0123 ([[BPR-2108]]). Its own conversation and prompt; the
		// reviewers' words go as quoted data, kept on no turn.
		ask_local({ .Thread          = std::string{ core::local_feedback_thread },
					.Text            = std::move(aBrief.Question),
					.Instructions    = application::with_flow_contract(core::flow_prompt::local_feedback_evaluate, choice->FeedbackEvaluate),
					.Version         = choice->FeedbackEvaluateVersion,
					.Brief           = core::feedback_evaluation_details(choice->FeedbackEvaluateBuiltIn, choice->FeedbackEvaluateVersion),
					.Data            = std::move(aBrief.Data),
					.Evaluation      = std::move(aBrief.Asked),
					.EvaluationWords = std::move(aBrief.Words) });
	}

	void local_draft_desktop::suggest_feedback(core::feedback_suggestion_plan aPlan, core::feedback_evaluation_brief aBrief)
	{
		const auto choice = AgentChooser ? AgentChooser() : std::nullopt;
		if (!choice || View == nullptr || !View->projection().Draft || aPlan.Items.empty()) {
			return;
		}
		// [[BPR-2634]]. Evaluate feedback's own conversation, prompt and
		// read-only path, about the items the core's plan names. The host
		// begins the request and joins its answer to the evaluation.
		ask_local({ .Thread          = std::string{ core::local_feedback_thread },
					.Text            = std::move(aBrief.Question),
					.Instructions    = application::with_flow_contract(core::flow_prompt::local_feedback_evaluate, choice->FeedbackEvaluate),
					.Version         = choice->FeedbackEvaluateVersion,
					.Brief           = core::feedback_evaluation_details(choice->FeedbackEvaluateBuiltIn, choice->FeedbackEvaluateVersion),
					.Data            = std::move(aBrief.Data),
					.Evaluation      = std::move(aBrief.Asked),
					.EvaluationWords = std::move(aBrief.Words),
					.Suggestion      = aPlan.Scope });
	}

	void local_draft_desktop::fix_feedback(core::feedback_fix_brief aBrief)
	{
		if (!tour_shown() || aBrief.Asked.empty()) {
			return;
		}
		FeedbackFixAsked = std::move(aBrief.Asked);
		// RFC-BPR-0145 ([[BPR-2572]]). Iterate… on the result: a further turn
		// of the same Changes session that leaves what I edited by hand.
		FeedbackFixWords     = aBrief.Words;
		const auto iterating = aBrief.Words.has_value();
		start_fix({ .Kind           = core::change_run_kind::fix_feedback,
					.Subject        = std::move(aBrief.Question),
					.Data           = std::move(aBrief.Data),
					.LeaveHandEdits = iterating,
					.Chosen         = std::move(aBrief.Chosen) });
	}

	void local_draft_desktop::check_feedback(core::feedback_check_question aQuestion)
	{
		if (!tour_shown() || aQuestion.Items.empty() || Host->projection().Asking) {
			return;
		}
		// A read-only question on the feedback's own conversation, about the
		// latest candidate, which holds the fix.
		ask_local({ .Thread = std::string{ core::local_feedback_thread }, .Text = std::move(aQuestion.Question), .Data = std::move(aQuestion.Data), .FeedbackCheck = std::move(aQuestion.Items) });
	}

	void local_draft_desktop::draft_replies(core::feedback_reply_brief aBrief)
	{
		const auto choice = AgentChooser ? AgentChooser() : std::nullopt;
		if (!choice || !tour_shown() || aBrief.Asked.empty() || Host->projection().Asking) {
			return;
		}
		// RFC-BPR-0123 ([[BPR-2110]]). On the feedback's own conversation,
		// with its own prompt; the reviewers' words and what was done go as
		// quoted data, kept on no turn.
		ask_local({ .Thread          = std::string{ core::local_feedback_thread },
					.Text            = std::move(aBrief.Question),
					.Instructions    = choice->FeedbackReply,
					.Version         = choice->FeedbackReplyVersion,
					.Brief           = core::feedback_reply_details(choice->FeedbackReplyBuiltIn, choice->FeedbackReplyVersion),
					.Data            = std::move(aBrief.Data),
					.FeedbackReplies = std::move(aBrief.Asked) });
	}

	void local_draft_desktop::review_change()
	{
		const auto choice = AgentChooser ? AgentChooser() : std::nullopt;
		if (!choice || !tour_shown()) {
			return;
		}
		ask_local({ .Text         = std::string{ core::self_review_question },
					.Instructions = application::with_flow_contract(core::flow_prompt::local_self_review, choice->SelfReview),
					.Version      = choice->SelfReviewVersion,
					.Brief        = core::self_review_details(choice->SelfReviewBuiltIn, choice->SelfReviewVersion) });
	}

	auto local_draft_desktop::keep_findings(const core::tour_agent_run_id aRun, const std::vector<core::local_finding>& aFindings, const std::vector<std::uint32_t>& aOrdinals)
		-> std::expected<std::size_t, QString>
	{
		auto inputs = std::vector<core::local_comment_input>{ };
		for (const auto ordinal : aOrdinals) {
			if (ordinal < aFindings.size()) {
				inputs.push_back(core::local_comment_of(aFindings[ordinal], { .Run = aRun.value(), .Ordinal = ordinal }));
			}
		}
		auto kept = Host->keep_local(std::move(inputs));
		if (!kept) {
			return std::unexpected(QStringLiteral("The draft did not keep them (%1).").arg(QString::fromUtf8(core::name(kept.error()))));
		}
		return *kept;
	}

	void local_draft_desktop::publish(const application::local_change_projection& aProjection)
	{
		if (Closing || View == nullptr) {
			return;
		}
		// AC02. While a run runs, Save, Commit… and Push say why they are unavailable.
		Changes->set_excluded(application::running(aProjection) ? std::string{ core::change_run_exclusion_words } : std::string{ });
		if (auto* const editor = Window.tour_editor(); editor != nullptr && editor->side_chat() != nullptr && tour_shown()) {
			editor->side_chat()->present_changes(aProjection);
		}
		if (aProjection.Presented && aProjection.Revision != ChangeAsked) {
			Window.present_local_comparison(aProjection.Presented);
		}
		ChangeAsked = aProjection.Revision;
		follow_update_end(aProjection);
		present_change_state();
		// The questions are asked once each, after this projection is out.
		if (aProjection.Stage == application::local_change_stage::granting) {
			QMetaObject::invokeMethod(
				&Window,
				[this, question = aProjection.GrantQuestion] {
					if (Closing || ChangeRuns->projection().Stage != application::local_change_stage::granting) {
						return;
					}
					const auto yes = GrantQuestion ? GrantQuestion(question)
												   : QMessageBox::question(Window.tour_editor(), QStringLiteral("Allow edits to this worktree"), QString::fromStdString(question)) == QMessageBox::Yes;
					ChangeRuns->answer_grant(yes);
				},
				Qt::QueuedConnection);
		} else if (aProjection.Stage == application::local_change_stage::confirming) {
			QMetaObject::invokeMethod(
				&Window,
				[this, question = aProjection.ConfirmQuestion] {
					if (Closing || ChangeRuns->projection().Stage != application::local_change_stage::confirming) {
						return;
					}
					const auto yes = ConfirmQuestion ? ConfirmQuestion(question)
													 : QMessageBox::question(Window.tour_editor(), QStringLiteral("Start the run?"), QString::fromStdString(question)) == QMessageBox::Yes;
					ChangeRuns->answer_confirm(yes);
				},
				Qt::QueuedConnection);
		}
	}

	void local_draft_desktop::record(const application::local_change_turn& aTurn)
	{
		if (!Closing) {
			// RFC-BPR-0115 ([[BPR-2069]]). A Fix on a Local comment is recorded
			// on it with the turns: the next candidate captured holds its result.
			// RFC-BPR-0123 ([[BPR-2109]]). A feedback fix's report per item, in
			// the same write; the turn keeps its prose.
			// [[BPR-2664]]. A run that never started is kept as a turn in
			// BetterPullReview's own words: no item of it was attempted, so
			// none is recorded as fixed, unfixed or unreported.
			if (aTurn.NotStarted) {
				if (aTurn.Kind == core::change_run_kind::fix_feedback) {
					FeedbackFixAsked.clear();
					FeedbackFixWords.reset();
				}
				Host->record_change_turns(aTurn.Agent, aTurn.AgentName, aTurn.Question, aTurn.Answer, { }, std::nullopt, 0U, { }, std::nullopt, std::nullopt);
				return;
			}
			if (aTurn.Kind == core::change_run_kind::fix_feedback) {
				auto read = core::read_feedback_fix(aTurn.Answer, FeedbackFixAsked);
				FeedbackFixAsked.clear();
				Host->record_change_turns(aTurn.Agent, aTurn.AgentName, aTurn.Question, read.Prose, aTurn.Handle, aTurn.CostMicros, 0U, std::move(read.Items), std::exchange(FeedbackFixWords, std::nullopt), std::nullopt, aTurn.FeedbackFiles);
				// [[BPR-2574]] A run edits the worktree outside the ordinary
				// file editor. The result must have the current unstaged paths
				// before the author presses Push and post replies.
				Changes->refresh();
				return;
			}
			Host->record_change_turns(aTurn.Agent, aTurn.AgentName, aTurn.Question, aTurn.Answer, aTurn.Handle, aTurn.CostMicros, aTurn.Note, { }, std::nullopt, aTurn.History);
			if (aTurn.History) {
				Changes->refresh();
			}
		}
	}

	void local_draft_desktop::keep(const std::string& aPath)
	{
		// Keep selects the file: the draft's ordinary refresh then offers it.
		if (!Closing) {
			Host->observe_saved(aPath);
		}
	}

	void local_draft_desktop::reverted(const std::string& aPath)
	{
		if (!Closing) {
			if (ChangeRuns->projection().Ended == core::change_run_kind::fix_feedback) {
				Host->reverted_feedback_file(aPath);
			}
			Changes->refresh();
		}
	}

	auto local_draft_desktop::change_runs() noexcept -> application::local_draft_change_host&
	{
		return *ChangeRuns;
	}

	void local_draft_desktop::set_change_questions(std::function<bool(const std::string&)> aGrant, std::function<bool(const std::string&)> aConfirm)
	{
		GrantQuestion   = std::move(aGrant);
		ConfirmQuestion = std::move(aConfirm);
	}

	auto local_draft_desktop::check_question(const std::string& aWords) -> std::optional<application::local_check_question>
	{
		const auto choice = AgentChooser ? AgentChooser() : std::nullopt;
		if (!choice) {
			return std::nullopt;
		}
		CheckAgent     = choice->Identity;
		CheckAgentName = choice->Name;
		return application::local_check_question{ .Words        = aWords,
												  .Agent        = choice->Identity,
												  .AgentName    = choice->Name,
												  .Profile      = choice->Profile,
												  .Instructions = choice->Check,
												  .Version      = choice->CheckVersion,
												  .Delivery     = choice->Delivery };
	}

	void local_draft_desktop::plan_check(const QString& aWords)
	{
		if (!tour_shown()) {
			return;
		}
		if (auto question = check_question(aWords.toStdString())) {
			CheckStartedMs = 0;
			Host->plan_check(std::move(*question));
		}
	}

	void local_draft_desktop::run_check(const core::tour_agent_run_id aRun, const bool aAgain)
	{
		if (!tour_shown()) {
			return;
		}
		if (auto question = check_question({ })) {
			CheckStartedMs = 0;
			Host->run_check(aRun.value() / 1024U, static_cast<std::size_t>(aRun.value() % 1024U), std::move(*question), aAgain);
		}
	}

	void local_draft_desktop::check_grants(const bool aScratch, bool aBuilds)
	{
		if (!tour_shown() || CheckAgent.empty()) {
			return;
		}
		auto grants = core::grants_for(View->projection().Draft->Preparation.CheckGrants, CheckAgent);
		// RFC-BPR-0104: the first build in a draft asks.
		if (aBuilds && !grants.Builds && !grants.Asked) {
			const auto allowed = BuildQuestion ? BuildQuestion()
											   : QMessageBox::question(Window.tour_editor(), QStringLiteral("Allow build and run tests"), QString::fromUtf8(core::local_check_build_question.data(), static_cast<qsizetype>(core::local_check_build_question.size())))
					== QMessageBox::Yes;
			if (!allowed) {
				aBuilds = false;
				if (auto* const editor = Window.tour_editor(); editor != nullptr && editor->side_chat() != nullptr) {
					editor->side_chat()->set_check_state(grants.Scratch, grants.Builds, true, { }, true);
				}
			} else {
				grants.Asked = true;
			}
		}
		grants.Scratch = aScratch;
		grants.Builds  = aBuilds;
		Host->set_check_grants(std::move(grants));
	}

	void local_draft_desktop::open_check_report(const core::tour_agent_run_id aRun)
	{
		if (!tour_shown()) {
			return;
		}
		const auto& draft         = *View->projection().Draft;
		const auto& conversations = draft.Preparation.Conversations;
		const auto  found         = std::ranges::find(conversations, aRun.value() / 1024U, &core::local_conversation::Id);
		const auto  turn          = static_cast<std::size_t>(aRun.value() % 1024U);
		if (found == conversations.end() || turn >= found->Turns.size() || turn == 0U || !found->Turns[turn].Check || !found->Turns[turn].Check->Report) {
			return;
		}
		const auto& report = *found->Turns[turn].Check->Report;
		const auto* latest = core::latest_candidate(draft);
		ReportCandidate    = report.Candidate;
		auto document      = qt::agent_report_document{ };
		document.Turn      = aRun.value();
		document.Title     = QStringLiteral("Check: %1").arg(QString::fromUtf8(core::outcome_words(report.Outcome).data(), static_cast<qsizetype>(core::outcome_words(report.Outcome).size())));
		document.Markdown  = QString::fromStdString(core::render_check_report(report, latest == nullptr ? report.Candidate : latest->Ordinal));
		document.Question  = QString::fromStdString(found->Turns[turn - 1U].Text);
		Window.open_report("check:" + draft.Id.Value + ":" + std::to_string(aRun.value()), document);
	}

	auto local_draft_desktop::follow_check_reference(const std::string& aLink) -> bool
	{
		const auto reference = core::read_check_reference_link(aLink);
		if (!reference || !tour_shown()) {
			return false;
		}
		const auto* latest = core::latest_candidate(*View->projection().Draft);
		const auto  line   = std::max<std::uint32_t>(reference->Line, 1U);
		View->reveal(reference->Path, line, line, latest != nullptr && latest->Ordinal == ReportCandidate ? 0U : ReportCandidate);
		return true;
	}

	void local_draft_desktop::publish_check_activity(const std::optional<core::agent_turn_activity>& aActivity)
	{
		auto* const editor = Window.tour_editor();
		if (Closing || editor == nullptr || !tour_shown()) {
			return;
		}
		if (!aActivity) {
			editor->present_run_status(std::nullopt);
			return;
		}
		if (CheckStartedMs == 0) {
			CheckStartedMs = qt::agent_activity_clock_ms();
		}
		editor->present_run_status(qt::agent_run_status{ .Agent = QString::fromStdString(CheckAgentName), .Stage = qt::agent_run_stage::thinking, .Activity = aActivity, .ActivityStartedMs = CheckStartedMs });
	}

	void local_draft_desktop::set_check_copies(std::unique_ptr<application::local_check_copy_port> aCopies, std::function<std::uint64_t()> aLimitBytes)
	{
		CheckCopies = std::move(aCopies);
		Host->set_check_copies(CheckCopies.get(), std::move(aLimitBytes));
	}

	void local_draft_desktop::set_build_question(std::function<bool()> aQuestion)
	{
		BuildQuestion = std::move(aQuestion);
	}

	void local_draft_desktop::queue_tour_edit(std::string aKey, std::function<void()> aApply)
	{
		if (!aKey.empty() && !TourEdits.empty() && TourEdits.back().Key == aKey) {
			TourEdits.back().Apply = std::move(aApply);
		} else {
			TourEdits.push_back({ .Key = std::move(aKey), .Apply = std::move(aApply) });
		}
		flush_tour_edits();
	}

	void local_draft_desktop::flush_tour_edits()
	{
		if (Closing || TourEditInFlight || TourEdits.empty() || Host->projection().Busy) {
			return;
		}
		auto edit = std::move(TourEdits.front());
		TourEdits.pop_front();
		TourEditInFlight = true;
		edit.Apply();
	}

	void local_draft_desktop::tour_command(const core::tour_command& aCommand)
	{
		if (!tour_shown()) {
			return;
		}
		for (auto& edit : core::translate_local_tour_command(*View->projection().Draft, aCommand)) {
			switch (edit.Kind) {
			case core::local_tour_edit_kind::stop_text:
				queue_tour_edit("stop:" + std::to_string(edit.Stop), [this, edit] { Host->edit_stop(edit.Stop, edit.Title, edit.Text); });
				break;
			case core::local_tour_edit_kind::accept:   queue_tour_edit({ }, [this, stop = edit.Stop] { Host->accept_stop(stop); }); break;
			case core::local_tour_edit_kind::unaccept: queue_tour_edit({ }, [this, stop = edit.Stop] { Host->unaccept_stop(stop); }); break;
			case core::local_tour_edit_kind::remove:   queue_tour_edit({ }, [this, stop = edit.Stop] { Host->remove_stop(stop); }); break;
			case core::local_tour_edit_kind::move:     queue_tour_edit({ }, [this, stop = edit.Stop, index = edit.Index] { Host->move_stop(stop, index); }); break;
			case core::local_tour_edit_kind::none:     break;
			}
		}
	}

	void local_draft_desktop::tour_action(const qt::tour_editor_action aAction)
	{
		auto* const editor = Window.tour_editor();
		if (!tour_shown() || editor == nullptr) {
			return;
		}
		const auto* const stop      = editor->selected_stop();
		const auto        draftStop = [&]() -> const core::local_tour_stop* {
			if (stop == nullptr) {
				return nullptr;
			}
			const auto& stops = View->projection().Draft->Preparation.Tour.Stops;
			const auto  found = std::ranges::find(stops, stop->Id.value(), &core::local_tour_stop::Id);
			return found == stops.end() ? nullptr : &*found;
		}();
		switch (aAction) {
		case qt::tour_editor_action::add_stop:
		case qt::tour_editor_action::insert_after:
			// A stop on the lines selected in the latest candidate's comparison.
			if (const auto lines = View->selected_lines()) {
				// RFC-BPR-0133 (question 6: B). The stop is written in the
				// tour's tab, which comes in front at it.
				Window.open_tour_tab(core::tour_entry_point::add_stop);
				queue_tour_edit({ }, [this, chosen = *lines] { Host->add_stop(chosen.Path, chosen.First, chosen.Last, { }, { }); });
			} else {
				editor->show_notice(QStringLiteral("Select lines of the latest candidate in Review, then add the stop."));
			}
			return;
		case qt::tour_editor_action::retarget_stop:
			if (draftStop == nullptr) {
				return;
			}
			if (const auto lines = View->selected_lines()) {
				queue_tour_edit({ }, [this, id = draftStop->Id, title = draftStop->Title, text = draftStop->Text, chosen = *lines] { Host->edit_stop(id, title, text, chosen.Path, chosen.First, chosen.Last); });
			} else {
				editor->show_notice(QStringLiteral("Select lines of the latest candidate in Review first."));
			}
			return;
		case qt::tour_editor_action::navigate_stop:
			if (draftStop != nullptr) {
				// Its lines where they are exactly on the latest candidate, else where it was bound.
				const auto exact = draftStop->Current.Correspondence == core::local_correspondence::exact;
				View->reveal(draftStop->Source.Path, exact ? draftStop->Current.FirstLine : draftStop->Source.FirstLine, exact ? draftStop->Current.LastLine : draftStop->Source.LastLine,
							 exact ? std::uint64_t{ 0U } : draftStop->Source.Candidate);
			}
			return;
		case qt::tour_editor_action::ask_code:
			editor->ask_about_code(std::nullopt);
			return;
		default:
			// Publication, import, conflicts and undo belong to a pull
			// request's tour; a local draft has none of them.
			return;
		}
	}

	void local_draft_desktop::ask_local(application::local_draft_question aQuestion)
	{
		const auto choice = AgentChooser ? AgentChooser() : std::nullopt;
		if (!choice) {
			if (auto* const editor = Window.tour_editor(); editor != nullptr) {
				editor->show_notice(QStringLiteral("Choose an agent in the status bar to ask about this draft."));
			}
			return;
		}
		const auto describing = aQuestion.Subject == core::local_subject::title || aQuestion.Subject == core::local_subject::description;
		aQuestion.Agent       = choice->Identity;
		aQuestion.AgentName   = choice->Name;
		aQuestion.Profile     = choice->Profile;
		// Review my change brings its own prompt (the Self-review); every
		// other question takes its purpose's.
		// Only an ordinary discussion invites proposals. A description, a
		// self-review or a feedback operation has its own output contract.
		aQuestion.AcceptsProposals = !describing && aQuestion.Instructions.empty() && aQuestion.Thread != core::local_feedback_thread;
		if (aQuestion.Instructions.empty()) {
			aQuestion.Instructions = describing ? choice->Description : choice->Discussion;
			aQuestion.Version      = describing ? choice->DescriptionVersion : choice->DiscussionVersion;
		}
		aQuestion.Delivery = choice->Delivery;
		Host->ask(std::move(aQuestion));
	}

	void local_draft_desktop::ask_for_action(const std::string& aAction)
	{
		const auto& projection = Host->projection();
		const auto  action     = std::ranges::find(projection.Workflow.Actions, aAction, [](const application::local_draft_workflow_action_view& aView) { return aView.Action.Id; });
		const auto  choice     = AgentChooser ? AgentChooser() : std::nullopt;
		// The action runs as the agent it is bound to: the window's choice must be that one.
		if (action == projection.Workflow.Actions.end() || !choice || choice->Name != action->AgentName) {
			if (auto* const editor = Window.tour_editor(); editor != nullptr && action != projection.Workflow.Actions.end()) {
				editor->show_notice(QStringLiteral("This action runs as %1. Choose it in the status bar, then ask again.").arg(QString::fromStdString(action->AgentName)));
			}
			return;
		}
		Host->ask_for_action(aAction, { .Agent = choice->Identity, .AgentName = choice->Name, .Profile = choice->Profile, .Instructions = choice->Description, .Version = choice->DescriptionVersion, .Delivery = choice->Delivery });
	}

	void local_draft_desktop::reload_workflows()
	{
		if (Host) {
			Host->reload_workflows();
		}
	}

	void local_draft_desktop::tour_ask(const qt::tour_ask& aAsk)
	{
		if (!tour_shown()) {
			return;
		}
		auto       question = application::local_draft_question{ .Thread = core::local_thread_of(aAsk.Thread), .Subject = core::local_subject_of(aAsk.Thread), .Stop = aAsk.Thread.Kind == core::tour_thread_kind::stop ? aAsk.Thread.Stop.value() : 0U };
		auto       text     = aAsk.Question.toStdString();
		const auto part     = aAsk.Thread.Kind == core::tour_thread_kind::stop ? std::string{ "stop" } : std::string{ "tour" };
		if (aAsk.Fresh) {
			// Enhance: a rewrite of the part, proposed for the author to accept.
			text = "Rewrite this " + part + " so it reads clearly and accurately. Propose the rewrite; do not change anything else.";
		} else if (aAsk.Update) {
			text = "Rewrite this " + part + " from our conversation. Propose the rewrite.";
		}
		if (aAsk.Passage) {
			if (aAsk.Passage->Field == core::tour_passage_field::stop_code && !aAsk.Passage->Path.empty()) {
				question.Subject   = core::local_subject::lines;
				question.LinesPath = aAsk.Passage->Path;
				question.FirstLine = aAsk.Passage->FirstLine;
				question.LastLine  = aAsk.Passage->LastLine;
			} else if (!aAsk.Passage->Text.empty()) {
				text += "\n\nAbout this passage:\n> " + aAsk.Passage->Text;
			}
		}
		if (text.empty()) {
			return;
		}
		question.Text   = std::move(text);
		const auto self = std::exchange(WritingAsk, false);
		ask_local(std::move(question));
		AskingForWriting = self && Host->projection().Asking;
	}

	void local_draft_desktop::tour_draft()
	{
		if (!tour_shown()) {
			return;
		}
		if (auto* const editor = Window.tour_editor(); editor != nullptr) {
			editor->clear_tour_draft_failure();
		}
		DraftAsking = true;
		tour_ask({ .Thread = core::tour_thread{ }, .Question = QStringLiteral("Draft the tour: propose stops on this candidate's lines.") });
		DraftAsking = false;
		if (core::draft_tour_running(DraftProgress)) {
			return;
		}
		// Nothing went to the agent: say why where it was asked.
		if (auto* const editor = Window.tour_editor(); editor != nullptr && tour_shown()) {
			editor->show_tour_draft_failure(!agent_ready()                  ? QStringLiteral("Choose an agent in the status bar to draft the tour.")
												: Host->projection().Asking ? QStringLiteral("A question is with the agent. Draft again once it has ended, or stop it.")
																			: QStringLiteral("This draft has no candidate to draft the tour from yet."));
		}
	}

	void local_draft_desktop::advance_draft(const core::draft_tour_event aEvent, const std::size_t aProposed, const std::string_view aFailure)
	{
		if (auto next = core::advance_draft_tour(DraftProgress, aEvent, aProposed, aFailure)) {
			DraftProgress = std::move(*next);
		}
	}

	void local_draft_desktop::tour_writing(const core::writing_hook /*aHook*/)
	{
		if (!tour_shown()) {
			return;
		}
		auto ask = qt::tour_ask{ .Thread = core::tour_thread{ }, .Fresh = true };
		if (auto* const editor = Window.tour_editor(); editor != nullptr && editor->selected_stop() != nullptr) {
			ask.Thread = core::tour_thread{ .Kind = core::tour_thread_kind::stop, .Stop = editor->selected_stop()->Id };
		}
		WritingAsk = true;
		tour_ask(ask);
		WritingAsk = false;
	}

	void local_draft_desktop::writing_stop()
	{
		// [[BPR-2154]]. Only the one-shot writing request's question: a
		// question of the discussion goes on, as the pull request's tour
		// chat's does (the tour editor lets writing go on every hide,
		// refresh and focus change).
		if (tour_shown() && Host->projection().Checking == application::local_check_mode::none && AskingForWriting && Host->projection().Asking) {
			StopAsked = true;
			Host->stop_asking();
		}
	}

	void local_draft_desktop::tour_stop()
	{
		if (tour_shown()) {
			StopAsked = Host->projection().Asking;
			// [[BPR-2509]]. Stopping… until the question has ended.
			if (StopAsked && core::draft_tour_stoppable(DraftProgress)) {
				advance_draft(core::draft_tour_event::stop_asked);
				if (auto* const editor = Window.tour_editor(); editor != nullptr) {
					editor->present_draft_tour(DraftProgress);
				}
			}
			Host->stop_asking();
		}
	}

	void local_draft_desktop::tour_decide(const std::size_t aIndex, const core::tour_proposal_decision aDecision, const QString& aText)
	{
		if (!tour_shown() || !TourView || aIndex >= TourView->ProposalItems.size() || aDecision == core::tour_proposal_decision::pending) {
			return;
		}
		const auto proposal = TourView->ProposalItems[aIndex];
		const auto accepted = aDecision == core::tour_proposal_decision::accepted;
		queue_tour_edit({ }, [this, proposal, accepted] { Host->decide_proposal(proposal, accepted); });
		// The author's edit of the proposed text, after it is accepted.
		const auto& item = TourView->Proposal->Items[aIndex];
		const auto  text = aText.toStdString();
		if (!accepted || aText.isNull() || text == item.Text) {
			return;
		}
		if (item.Part == core::tour_proposal_part::stop_text) {
			queue_tour_edit({ }, [this, stop = item.StopId.value(), title = item.Stop.Title, text] { Host->edit_stop(stop, title, text); });
		}
	}

	void local_draft_desktop::save_description(const std::string& aBody)
	{
		if (tour_shown()) {
			Host->save_description(View->projection().Draft->Title, aBody);
		}
	}

	void local_draft_desktop::set_pull_request_opener(pull_request_opener aOpener)
	{
		OpenPullRequest = std::move(aOpener);
	}

	void local_draft_desktop::set_pull_request_tour(pull_request_tour aTour)
	{
		PullRequestTour = std::move(aTour);
		pull_request_tour_changed();
	}

	void local_draft_desktop::set_publish_question(publish_question aQuestion)
	{
		PublishQuestion = std::move(aQuestion);
	}

	auto local_draft_desktop::publish_offered() const -> bool
	{
		// [[BPR-2591]]. Only a draft already on GitHub, and only while the
		// window holds that pull request's tour: Publish… writes there.
		if (!tour_shown() || !PullRequestTour.Target || !PullRequestTour.Apply) {
			return false;
		}
		const auto& draft = *View->projection().Draft;
		return core::draft_on_github(draft) && PullRequestTour.Target(draft).has_value();
	}

	void local_draft_desktop::pull_request_tour_changed()
	{
		if (!Closing && tour_shown() && publish_offered() != PublishOffered) {
			present_tour();
		}
	}

	void local_draft_desktop::publish_tour()
	{
		auto* const editor = Window.tour_editor();
		if (Closing || !tour_shown() || editor == nullptr) {
			return;
		}
		const auto& draft  = *View->projection().Draft;
		const auto  number = core::draft_pull_request_number(draft);
		auto        target = PullRequestTour.Target ? PullRequestTour.Target(draft) : std::nullopt;
		if (!target) {
			editor->show_notice(QStringLiteral("Open pull request #%1 to publish its tour.").arg(number));
			return;
		}
		Host->plan_tour_publication(std::move(*target), [this, number](core::local_tour_publication_plan aPlan) { decide_tour_publication(number, std::move(aPlan)); });
	}

	void local_draft_desktop::decide_tour_publication(const std::uint64_t aNumber, core::local_tour_publication_plan aPlan)
	{
		auto* const editor = Window.tour_editor();
		if (Closing || !tour_shown() || editor == nullptr) {
			return;
		}
		if (aPlan.Block != core::local_tour_publish_block::none) {
			editor->show_notice(qt::local_tour_publish_block_text(aPlan.Block, aNumber));
			return;
		}
		// The owner, 2026-12-09: "Warn first and offer to push."
		if (!aPlan.Kept.empty()) {
			const auto question = qt::local_tour_publish_question{
				.Number      = aNumber,
				.Publishing  = aPlan.Publishing.size(),
				.Kept        = aPlan.Kept,
				.PushOffered = Changes && Changes->projection().Active && Changes->projection().Push.Offered && Changes->projection().Excluded.empty(),
				.Replaced    = aPlan.Replaced,
			};
			const auto answer = PublishQuestion ? PublishQuestion(question) : qt::ask_local_tour_publication(&Window, question);
			if (Closing || !tour_shown()) {
				return;
			}
			if (answer == qt::local_tour_publish_answer::push_first && qt::local_tour_push_first_offered(question)) {
				TourPush        = true;
				TourPushRunning = false;
				TourPushNumber  = aNumber;
				editor->show_notice(QStringLiteral("Pushing to pull request #%1…").arg(aNumber));
				Changes->push();
				return;
			}
			if (answer != qt::local_tour_publish_answer::publish || aPlan.Publishing.empty()) {
				return;
			}
		}
		PullRequestTour.Apply(std::move(aPlan.Tour), std::move(aPlan.Kept));
	}

	void local_draft_desktop::follow_tour_push(const application::local_changes_projection& aProjection)
	{
		if (!TourPush) {
			return;
		}
		if (aProjection.Running == application::local_changes_operation::pushing) {
			TourPushRunning = true;
			return;
		}
		if (!TourPushRunning) {
			// The one-time question comes first and the push waits for its
			// answer; declined, the author runs the push by hand.
			if (aProjection.Declined) {
				TourPush = false;
			}
			return;
		}
		TourPush          = false;
		TourPushRunning   = false;
		auto* const shown = tour_shown() ? Window.tour_editor() : nullptr;
		if (aProjection.Failure && aProjection.Failure->Operation == application::local_changes_operation::pushing) {
			if (shown != nullptr) {
				shown->show_notice(QStringLiteral("The push stopped, so nothing was published: %1").arg(QString::fromStdString(aProjection.Failure->Message)));
			}
			return;
		}
		if (shown != nullptr) {
			shown->show_notice(QStringLiteral("Pushed. Reading pull request #%1 again; then Publish… takes the stops on what you pushed.").arg(TourPushNumber));
		}
		if (PullRequestTour.Refresh) {
			PullRequestTour.Refresh();
		}
	}

	void local_draft_desktop::open_publication()
	{
		if (!tour_shown()) {
			return;
		}
		Window.show_local_publication();
		check_github();
	}

	void local_draft_desktop::check_github()
	{
		const auto& view = View->projection().Publishing;
		// [[BPR-2507]]. A draft on GitHub already (associated with a pull
		// request opened from GitHub, or linked) has nothing to check.
		const auto& draft = View->projection().Draft;
		if (view.Checking || view.Creating || !draft || core::draft_on_github(*draft)) {
			return;
		}
		Host->check_publication(!draft->Preparation.Tour.Stops.empty());
		// The worktree against the same branch, so that Push is offered for
		// the commits GitHub lacks. A write under way reads it when it ends.
		const auto& changes = Changes->projection();
		if (changes.Active && (changes.Running == application::local_changes_operation::none || changes.Running == application::local_changes_operation::reading)) {
			Changes->check_again();
		}
	}

	void local_draft_desktop::follow_draft_push(const application::local_changes_projection& aProjection)
	{
		if (aProjection.Running == application::local_changes_operation::pushing) {
			if (!DraftPushing && View->projection().Draft) {
				DraftPushing = View->projection().Draft->Id.Value;
			}
			return;
		}
		if (!DraftPushing || aProjection.Running != application::local_changes_operation::none) {
			return;
		}
		const auto pushed = std::exchange(DraftPushing, std::nullopt);
		// A push that stopped may have reached GitHub all the same, and the
		// Changes host read the branch again after it; the step says what Git
		// said, and nothing is planned from it until the author checks.
		const auto& draft = View->projection().Draft;
		if (aProjection.Failure || !draft || draft->Id.Value != *pushed || core::draft_on_github(*draft)) {
			return;
		}
		Host->check_publication(!draft->Preparation.Tour.Stops.empty());
	}

	void local_draft_desktop::follow_author_state(const application::local_draft_workbench_projection& aProjection)
	{
		// Author state is the window on the author's own worktree: a draft
		// whose worktree is where it was, on its branch.
		const auto* const draft  = aProjection.Draft ? &*aProjection.Draft : nullptr;
		const auto        author = draft != nullptr && aProjection.Stage == application::local_draft_stage::open && !aProjection.WorktreeMissing && aProjection.Match == core::worktree_match::same;
		if (!author) {
			if (Changes->projection().Active) {
				Changes->close();
			}
			// [[BPR-2664]]. A run in flight on this same draft is not let go
			// because the draft is being read again or the run itself moved
			// the branch: it ends, is read and is recorded, and its report
			// says what it found. Leaving the draft still stops it.
			const auto& run      = ChangeRuns->projection();
			const auto  inFlight = run.Stage == application::local_change_stage::recording || run.Stage == application::local_change_stage::running || run.Stage == application::local_change_stage::observing;
			if (run.Active && !(inFlight && draft != nullptr && run.Subject.Draft == draft->Id.Value)) {
				ChangeRuns->close();
			}
			return;
		}
		ChangeRuns->open({ .Draft = draft->Id.Value, .Worktree = draft->Worktree.Location, .SourceBranch = draft->Branch, .Title = draft->Title });
		const auto* const latest     = core::latest_candidate(*draft);
		const auto&       repository = draft->Target.Target.Repository;
		auto              subject    = application::local_changes_subject{
			.Worktree = draft->Worktree.Location,
			.Branch   = draft->Branch,
			// [[BPR-2510]]. A pull request's head checked out under another
			// local name is compared with, and pushed to, the head's own name.
			.HostedBranch = draft->Association && draft->Association->HeadRef != draft->Branch ? draft->Association->HeadRef : std::string{ },
			.Clone        = draft->Chain.empty() ? draft->Worktree.Location : draft->Chain.back().Location,
			.Remote       = draft->Target.Target.Remote,
			.FallbackUrl  = "https://" + repository.Host + "/" + repository.Owner + "/" + repository.Name + ".git",
			.Target       = draft->Target.Target.Branch,
			.Base         = latest != nullptr ? std::optional{ latest->Base } : std::nullopt,
			.PullRequest  = draft->Association ? std::optional{ draft->Association->Number } : std::nullopt,
			.ConsentKey   = draft->Id.Value,
		};
		if (!Changes->projection().Active || Changes->projection().Subject != subject) {
			Changes->open(std::move(subject));
		}
	}

	void local_draft_desktop::recheck_hosted_branch(std::function<void()> aThen)
	{
		// What a recheck waits for is one read of GitHub's branch by the
		// Changes host; where none can start, the start is decided from what
		// is already known.
		if (Closing || !Changes->projection().Active || Changes->projection().Running != application::local_changes_operation::none) {
			aThen();
			return;
		}
		HostedRecheck = std::move(aThen);
		Changes->check_again();
		if (HostedRecheck && Changes->projection().Running == application::local_changes_operation::none) {
			std::exchange(HostedRecheck, nullptr)();
		}
	}

	void local_draft_desktop::publish(const application::local_changes_projection& aProjection)
	{
		// [[BPR-2664]]. The read a feedback fix waited for has ended.
		if (HostedRecheck && aProjection.Running == application::local_changes_operation::none) {
			std::exchange(HostedRecheck, nullptr)();
		}
		// And the worktree row offers Fetch and Update beside Open while
		// the shown draft's branch is behind its pull request.
		if (!Closing && Worktrees) {
			const auto head   = core::feedback_head_of(aProjection.Status, aProjection.Hosted);
			const auto behind = aProjection.Active && (head.State == core::feedback_head_state::behind || head.State == core::feedback_head_state::head_missing);
			Worktrees->set_behind(behind ? std::optional{ aProjection.Subject.Worktree } : std::nullopt);
		}
		if (!Closing && View != nullptr) {
			Window.present_local_changes(aProjection);
			follow_tour_push(aProjection);
			follow_update_push(aProjection);
			follow_draft_push(aProjection);
			// RFC-BPR-0113 AC04. A save is a worktree change: the draft reads
			// the worktree again with the saved file selected, so Refresh
			// offers a successor holding the saved bytes.
			if (aProjection.Saves != SavesSeen) {
				SavesSeen = aProjection.Saves;
				if (!aProjection.Saved.empty()) {
					Host->observe_saved(aProjection.Saved);
				}
			}
			// [[BPR-2674]]. A commit, a push, a fetch or a commit made in a
			// terminal moved the branch: the draft's captured comparison is
			// read against it, so the diff is not left at an earlier commit.
			follow_worktree();
		}
	}

	void local_draft_desktop::associate_for_look(const std::uint64_t aNumber)
	{
		const auto& shown = View->projection();
		if (!shown.Draft) {
			return;
		}
		auto store = adapters::sqlite::open_local_draft_store(ConsentFile.parent_path());
		auto draft = store ? store->find(shown.Draft->Id) : std::unexpected{ application::local_draft_store_error{ } };
		if (!draft) {
			return;
		}
		const auto& repository = draft->Target.Target.Repository;
		auto        associated = core::associate_draft(*draft, draft->Version,
													   { .Host = repository.Host, .Owner = repository.Owner, .Name = repository.Name, .Number = aNumber, .HeadRef = draft->Branch },
													   draft->Target.Target.Branch, static_cast<std::int64_t>(QDateTime::currentSecsSinceEpoch()));
		if (associated && store->put(*associated, draft->Version, { })) {
			BringForward = true;
			Host->resume(associated->Id);
		}
	}

	auto local_draft_desktop::author_git_lane() noexcept -> application::effect_executor&
	{
		return *AuthorGitLane;
	}

	auto local_draft_desktop::publication_lane() noexcept -> application::effect_executor*
	{
		return PublishLane.get();
	}

	auto local_draft_desktop::changes() noexcept -> application::local_changes_host&
	{
		return *Changes;
	}

	void local_draft_desktop::set_consent_question(std::function<bool()> aQuestion)
	{
		View->local_changes()->set_consent_question(std::move(aQuestion));
	}

	void local_draft_desktop::publish(const application::local_draft_home_projection& aHome)
	{
		if (!Closing) {
			Window.present_local_drafts(aHome);
			HomeSeen = aHome;
			follow_worktree_association();
		}
	}

	void local_draft_desktop::publish(const application::author_worktree_projection& aProjection)
	{
		if (!Closing) {
			Window.present_author_worktree(aProjection);
			// [[BPR-2602]]. A worktree set up for the shown pull request makes
			// Overview Status's update shortcut available.
			if (!tour_shown()) {
				note_update_offered(core::update_from_target_offered(pull_request_update_facts(aProjection)));
			}
		}
	}

	void local_draft_desktop::adopted(const core::local_draft_id& aDraft, std::optional<application::local_draft_discovery> aObserved)
	{
		if (Closing) {
			return;
		}
		// The worktree's draft, associated with the pull request: the window
		// shows it, in Author, as it shows any draft that became one, from
		// what accepting it read ([[BPR-2593]]).
		// [[BPR-2664]]. The draft already shown (Fetch and Update from its
		// own Feedback report) is read again where the author is: the report
		// stays in front.
		const auto shown = View != nullptr && tour_shown() && View->projection().Draft && View->projection().Draft->Id == aDraft;
		if (shown) {
			// Its worktree is read again in place, as after a save: the draft
			// offers Refresh for the commits that came in, and GitHub's
			// branch is read again. Opening it anew would take the report away.
			static_cast<void>(aObserved);
			Host->observe_saved({ });
			Changes->check_again();
			Host->refresh_home();
			return;
		}
		BringForward = true;
		Host->resume(aDraft, std::move(aObserved));
		Host->refresh_home();
	}

	void local_draft_desktop::set_pull_request_checkout(std::optional<core::pull_request_checkout> aPullRequest)
	{
		if (Closing || !Worktrees) {
			return;
		}
		Worktrees->set_pull_request(std::move(aPullRequest));
		follow_worktree_association();
	}

	void local_draft_desktop::follow_worktree_association()
	{
		if (!Worktrees) {
			return;
		}
		// A draft already associated with the shown pull request, on its own
		// host: the row opens it instead of offering to set one up again.
		// [[BPR-2510]]. Every such draft, in Home's order: the host checks
		// each is still there, on its branch, before it is offered.
		auto        associated  = std::vector<application::associated_worktree>{ };
		const auto& pullRequest = Worktrees->projection().PullRequest;
		if (pullRequest) {
			for (const auto& mark : HomeSeen.Marks) {
				auto repository  = core::remote_location{ };
				repository.Host  = mark.Host;
				repository.Owner = mark.Owner;
				repository.Name  = mark.Name;
				if (mark.Number == pullRequest->Number && core::same_hosted_repository(repository, pullRequest->Repository)) {
					associated.push_back({ .Draft = mark.Id, .Location = mark.Location, .Branch = mark.Branch });
				}
			}
		}
		Worktrees->set_associated(std::move(associated));
	}

	void local_draft_desktop::set_clone_lookup(std::function<std::optional<application::clone_lookup>()> aClones)
	{
		if (!Closing && Worktrees) {
			Worktrees->set_clone_lookup(std::move(aClones));
		}
	}

	void local_draft_desktop::clone_links_changed()
	{
		if (!Closing && Worktrees) {
			Worktrees->look_again();
		}
	}

	auto local_draft_desktop::worktrees() noexcept -> application::author_worktree_host&
	{
		return *Worktrees;
	}

	void local_draft_desktop::open_location(const std::string& aLocation, std::optional<std::string> aContext)
	{
		BringForward = true;
		Host->open_location(aLocation, std::move(aContext));
	}

	void local_draft_desktop::set_folder_chooser(folder_chooser aChooser)
	{
		Chooser = std::move(aChooser);
	}

	void local_draft_desktop::show_draft(const core::local_draft_id& aId)
	{
		if (Closing) {
			return;
		}
		BringForward = true;
		Host->resume(aId);
		Window.raise();
		Window.activateWindow();
		Host->refresh_home();
	}

	void local_draft_desktop::set_code_font(const QFont& aFont)
	{
		View->set_code_font(aFont);
	}

	void local_draft_desktop::set_publishing(publication_account aAccount)
	{
		if (!PublishLane) {
			PublishLane = std::make_unique<worker_executor>();
		}
		Host->set_publishing(std::move(aAccount), PublishLane.get());
		View->workflow()->set_publication_dispatch({
			.Check = [this] { check_github(); },
			.Refresh =
				[this] {
					if (const auto& draft = View->projection().Draft) {
						CheckWhenRefreshed = draft->Id.Value;
						Host->refresh();
					}
				},
			.Create    = [this](const std::string& aDigest) { Host->create_pull_request(aDigest); },
			.Recover   = [this] { Host->recover_publication(); },
			.Associate = [this](const std::uint64_t aNumber) { Host->associate_pull_request(aNumber); },
			.Copy =
				[this](const std::string& aCommand) {
					if (Copier) {
						Copier(aCommand);
					} else if (auto* const clipboard = QGuiApplication::clipboard()) {
						clipboard->setText(QString::fromStdString(aCommand));
					}
				},
		});
	}

	void local_draft_desktop::set_copier(std::function<void(const std::string&)> aCopier)
	{
		Copier = std::move(aCopier);
	}

	void local_draft_desktop::set_agent(application::local_draft_agent_runner aRunner, application::effect_executor* const aLane, agent_chooser aChooser, std::function<bool()> aReady)
	{
		AgentChooser = std::move(aChooser);
		AgentReady   = std::move(aReady);
		// The commit message is one fresh, tool-free run of the same agent:
		// the request is its only input, and nothing resumes.
		auto commit = aRunner ? application::local_commit_message_runner{ [aRunner](const application::local_commit_message_agent& aAgent, const std::string& aPrompt,
																					const std::stop_token aStop) -> std::expected<std::string, std::string> {
			auto answer = aRunner({ .Agent = aAgent.Agent, .AgentName = aAgent.AgentName, .Profile = aAgent.Profile, .Prompt = aPrompt, .Instructions = aAgent.Instructions, .Path = core::agent_run_path::local_commit_message, .Delivery = aAgent.Delivery }, aStop);
			if (!answer.Answered) {
				return std::unexpected{ answer.Failure.empty() ? std::string{ "The agent did not answer." } : answer.Failure };
			}
			return answer.Text;
		} }
							  : application::local_commit_message_runner{ };
		if (!CommitAgentLane) {
			CommitAgentLane = std::make_unique<worker_executor>();
		}
		Changes->set_agent(std::move(commit), CommitAgentLane.get());
		View->local_changes()->set_agent_name(QStringLiteral("the agent"));
		// RFC-BPR-0115. Change runs go to the same runner, on the same lane.
		ChangeRuns->set_agent(aRunner, aLane, [this] { return change_facts(); });
		// [[BPR-2664]]. A feedback fix reads GitHub's branch again first.
		ChangeRuns->set_recheck([this](std::function<void()> aThen) { recheck_hosted_branch(std::move(aThen)); });
		Host->set_agent(std::move(aRunner), aLane);
	}

	auto local_draft_desktop::host() noexcept -> application::local_draft_workbench&
	{
		return *Host;
	}

	auto local_draft_desktop::view() noexcept -> qt::local_draft_parts*
	{
		return View;
	}

	void local_draft_desktop::search(const int aGesture)
	{
		if (Closing || !Find) {
			return;
		}
		const auto gesture = static_cast<qt::source_find_gesture>(aGesture);
		if (gesture == qt::source_find_gesture::document_changed) {
			Find->open();
		} else if (gesture == qt::source_find_gesture::next || gesture == qt::source_find_gesture::previous) {
			Find->navigate(gesture == qt::source_find_gesture::next ? core::change_navigation_direction::next : core::change_navigation_direction::previous);
		} else {
			Find->dispatch(gesture);
		}
	}

	void local_draft_desktop::attach_search()
	{
		if (Find) {
			Find->attach();
			Find->observe_scope();
		}
	}

	void local_draft_desktop::adopt_appearance(const qt::appearance_profile& aProfile)
	{
		if (View != nullptr) {
			View->adopt_appearance(aProfile);
		}
	}

	void local_draft_desktop::want_syntax(const std::string& aPath, const std::string& aDocument)
	{
		if (Closing || !SyntaxHost) {
			return;
		}
		auto       document = std::make_shared<const std::string>(aDocument);
		const auto bytes    = std::span{ reinterpret_cast<const std::uint8_t*>(document->data()), document->size() };
		const auto blob     = core::git_blob_identity(bytes, core::git_hash_algorithm::sha1);
		if (!blob) {
			return;
		}
		auto wanted = wanted_syntax{ .Key = { .Blob = *blob, .Definition = SyntaxDefinitions->definition_for_path(aPath) }, .Document = std::move(document) };
		if ((SyntaxClassifying && SyntaxClassifying->Key == wanted.Key) || std::ranges::find(SyntaxWanted, wanted.Key, &wanted_syntax::Key) != SyntaxWanted.end()) {
			return;
		}
		// A known answer is adopted at once.
		if (auto spans = SyntaxHost->cached(wanted.Key)) {
			Window.adopt_local_syntax(*wanted.Document, spans);
			return;
		}
		// The newest texts are the ones on screen; the oldest waiting gives way.
		constexpr auto waiting = std::size_t{ 6U };
		if (SyntaxWanted.size() >= waiting) {
			SyntaxWanted.pop_front();
		}
		SyntaxWanted.push_back(std::move(wanted));
		submit_syntax();
	}

	void local_draft_desktop::submit_syntax()
	{
		if (Closing || !SyntaxHost || SyntaxClassifying || SyntaxWanted.empty()) {
			return;
		}
		SyntaxClassifying = std::move(SyntaxWanted.front());
		SyntaxWanted.pop_front();
		SyntaxTexts->hold(SyntaxClassifying->Key.Blob, SyntaxClassifying->Document);
		SyntaxHost->classify(SyntaxClassifying->Key);
	}

	void local_draft_desktop::syntax_done(const application::token_span_publication* const aSpans)
	{
		if (SyntaxClassifying) {
			SyntaxTexts->release(SyntaxClassifying->Key.Blob);
			if (!Closing && aSpans != nullptr && aSpans->Key == SyntaxClassifying->Key) {
				Window.adopt_local_syntax(*SyntaxClassifying->Document, aSpans->Spans);
			}
		}
		SyntaxClassifying.reset();
		submit_syntax();
	}

	void local_draft_desktop::shutdown()
	{
		Closing = true;
		// The page outlives this desktop in the window; a gesture it sends
		// while it is torn down (a title losing focus) reaches nothing.
		// A window already gone took the page with it: nothing to detach.
		if (View != nullptr) {
			Window.set_local_syntax_dispatch({ });
			Window.set_local_change_dispatch({ });
			View->set_dispatch({ });
			View->workflow()->set_publication_dispatch({ });
			View->workflow()->set_dispatch({ });
			View->local_changes()->set_dispatch({ });
			Window.set_local_draft_entry_dispatch({ }, { });
			Window.set_author_worktree_dispatch({ });
			Window.set_leave_guard({ });
			Window.set_local_refresh_dispatch({ });
		}
		if (Worktrees) {
			Worktrees->shutdown();
		}
		if (SyntaxHost) {
			SyntaxHost->shutdown();
		}
		if (Find) {
			Find->shutdown();
		}
		if (ChangeRuns) {
			ChangeRuns->shutdown();
		}
		if (Changes) {
			Changes->shutdown();
		}
		if (Reveals) {
			Reveals->shutdown();
		}
		if (Host) {
			Host->shutdown();
		}
	}

	void local_draft_desktop::reveal(const std::string& aPath)
	{
		// The worktree is the one the Changes host is on, never a path the
		// window holds; the host refuses one it is not on.
		const auto& local = Changes->projection();
		Reveals->reveal({ .Root = local.Active ? local.Subject.Worktree : std::string{ }, .Path = aPath });
	}

	auto local_draft_desktop::is_quiescent() const noexcept -> bool
	{
		return (!Host || Host->is_quiescent()) && (!Changes || Changes->is_quiescent()) && (!ChangeRuns || ChangeRuns->is_quiescent()) && (!Find || Find->is_quiescent()) && (!Worktrees || Worktrees->is_quiescent()) && (!Reveals || Reveals->quiescent());
	}
}
