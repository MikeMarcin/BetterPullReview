/// \file
/// \brief [[BPR-2286]] (owner, 2026-11-19). Ask follow-up on a finding (a
/// report's or an Agent tab card's) and Ask about this on a thread or a draft
/// composer: the item read from what the window holds, the follow-up host's
/// rounds shown in the item's side chat beside the report or the code
/// ([[BPR-2322]], owner 2026-11-20: "something akin to the side chat from the
/// tour onto the report tab"), and Use putting the proposal in place (the
/// finding's suggested comment, the draft's field, the thread's reply
/// composer). Nothing is posted: the reviewer publishes, as ever.

#include "github_application/window_composition.hpp"

#include "bpr/application/review_brief.hpp"
#include "bpr/application/skill_guidance.hpp"
#include "bpr/core/agent_follow_up.hpp"
#include "bpr/core/feedback_report.hpp"
#include "bpr/qt/agent_report_view.hpp"
#include "bpr/qt/agent_tab_view.hpp"
#include "bpr/qt/ask_menu.hpp"
#include "bpr/qt/conversation_cards_view.hpp"
#include "bpr/qt/github_conversation_panel.hpp"
#include "bpr/qt/item_side_chat.hpp"

#include <QStatusBar>

#include <array>
#include <string_view>

namespace bpr::app {
#if defined(BPR_AGENT_INTEGRATIONS)
	namespace {
		/// A finding card's follow-up key: its delivery and place, which a
		/// report's finding at the card's place shares.
		[[nodiscard]] auto card_key(const std::uint64_t aSession, const std::size_t aOrdinal) -> std::string { return "finding:" + std::to_string(aSession) + ":" + std::to_string(aOrdinal); }

		/// A report finding's key: its card's, or the report's turn and row.
		[[nodiscard]] auto report_key(const std::uint64_t aTurn, const qt::report_draft& aDraft) -> std::string
		{
			if (aDraft.Card) {
				return card_key(aDraft.Card->Session, aDraft.Card->Ordinal);
			}
			return "report:" + std::to_string(aTurn) + ":" + std::to_string(aDraft.Outline);
		}

		/// A whole decimal number, or none.
		[[nodiscard]] auto number_of(const std::string_view aDigits) -> std::optional<std::uint64_t>
		{
			if (aDigits.empty() || aDigits.size() > 19U) {
				return std::nullopt;
			}
			auto value = std::uint64_t{ 0U };
			for (const auto digit : aDigits) {
				if (digit < '0' || digit > '9') {
					return std::nullopt;
				}
				value = value * 10U + static_cast<std::uint64_t>(digit - '0');
			}
			return value;
		}

		/// The delivery and place a card key names.
		[[nodiscard]] auto card_of(const std::string_view aKey) -> std::optional<std::pair<std::uint64_t, std::size_t>>
		{
			constexpr auto prefix = std::string_view{ "finding:" };
			if (!aKey.starts_with(prefix)) {
				return std::nullopt;
			}
			const auto rest    = aKey.substr(prefix.size());
			const auto colon   = rest.find(':');
			const auto session = colon == std::string_view::npos ? std::nullopt : number_of(rest.substr(0U, colon));
			const auto ordinal = colon == std::string_view::npos ? std::nullopt : number_of(rest.substr(colon + 1U));
			if (!session || !ordinal) {
				return std::nullopt;
			}
			return std::pair{ *session, static_cast<std::size_t>(*ordinal) };
		}
		/// Why no round was sent: the agent chosen cannot read the code.
		[[nodiscard]] auto follow_up_agent_words() -> QString
		{
			return QStringLiteral("The side chat reads the pull request's code, so it needs an agent with a read-only mode. Choose Claude or Codex with the agent picker in the window's footer. Nothing was sent.");
		}
	} // namespace

	/// [[BPR-2370]] (owner: "Why does the report side chat not have access to
	/// the code? How am I supposed to ask serious follow-ups if it cant read
	/// the workspace?"). The item side chat's own session, composed as the
	/// tour session is: its rounds are fresh, read-only runs in the pull
	/// request's workspace, and nothing of them reaches the Agent tab or the
	/// tour.
	void github_application::implementation::compose_follow_up_session(const std::vector<core::agent_profile>& aProfiles, const std::shared_ptr<const application::agent_host_policy_source>& aPolicies)
	{
		FollowUpEffects = std::make_unique<worker_executor>();
		FollowUpProcess = std::make_unique<adapters::agent::agent_process_launcher>();
	#if defined(BPR_BUILD_TESTING)
		FollowUpProcessProbe = std::make_unique<composition_agent_process_launcher_probe>(*FollowUpProcess);
		// [[BPR-2177]]. A tests-on build's rounds keep to the fixture agent.
		if (Fixture) {
			FollowUpProcessProbe->set_admission(fixture_agent_admission(), fixture_agent_admission(true));
		}
		auto& launcher = static_cast<application::agent_process_port&>(*FollowUpProcessProbe);
	#else
		auto& launcher = static_cast<application::agent_process_port&>(*FollowUpProcess);
	#endif
		FollowUpClaudeProcess    = std::make_unique<application::wrapped_claude_process>(launcher, ClaudeWrapperSource, &adapters::agent::inspect_claude_process_wrapper, locate_claude());
		FollowUpLocatedProcess   = std::make_unique<application::located_agent_process>(*FollowUpClaudeProcess, AgentProgramSource, &adapters::agent::inspect_claude_process_wrapper, locate_agent_program());
		FollowUpEntryProcess     = std::make_unique<application::agent_entry_process>(launcher, *FollowUpLocatedProcess, AgentEntries, &adapters::agent::inspect_claude_process_wrapper, locate_claude(),
																					  locate_agent_program());
		FollowUpDiagnosedProcess = std::make_unique<application::diagnosed_agent_process>(*FollowUpEntryProcess, DiagnosticLog);
		FollowUpProjection       = std::make_unique<tour_session_projection>(
			[](const application::agent_invocation_projection_identity&) { },
			[](const application::agent_invocation_projection_identity&, const application::prepared_workspace&) { },
			[this](const application::agent_invocation_projection_identity& aIdentity, const application::agent_run_result& aResult) { follow_up_round_finished(aIdentity, aResult); },
			[this](const std::string_view aReason) {
				answer_follow_up_round(std::unexpected{ aReason == "agent_invocation_already_running" ? std::string{ "The side chat is still answering another item. Ask again when it ends; nothing was sent." }
																									  : "The side chat could not start (" + std::string{ aReason } + "). Nothing was sent." });
			});
		FollowUpSession = std::make_unique<application::agent_invocation_host>(
			aProfiles, aPolicies, AgentWorkspaceNeighbourhood, *this, *EpochHost, *FollowUpDiagnosedProcess,
			[](const std::string& aName) -> std::optional<std::string> {
				if (!qEnvironmentVariableIsSet(aName.c_str())) {
					return std::nullopt;
				}
				return qEnvironmentVariable(aName.c_str()).toStdString();
			},
			*FollowUpEffects, DecisionLane, *FollowUpProjection, nullptr, NativeAgentSessions.get(), DiagnosticLog.get());
		FollowUpSession->set_antigravity_qualifications(antigravity_qualified(), application::current_agent_host_platform(), antigravity_settings_folder());
		FollowUpSession->set_insights_observer(Profile->InsightsRecorder);
		// A round asked while the last one retired starts once it has.
		FollowUpSession->set_retired_observer([this] {
			if (!Closing) {
				start_follow_up_round();
			}
		});
		// RFC-BPR-0130 stage 7. An item's chat keeps its sessions as a tour
		// part's chat does: read-only, in the pull request's shared
		// workspace, which a deleted session removes only when nothing else
		// uses it.
		FollowUpSession->set_retained_workspace_files(RetainedWorkspaceFiles.get());
		FollowUpProjection->NativeHistory = [this](const application::native_agent_history_projection& aView) { present_follow_up_history(aView); };
		FollowUpProjection->NativeSession = [this](const core::agent_session& aSession) {
			if (!Closing && Window != nullptr) {
				FollowUpNativeSession = aSession;
				present_follow_up_continuation();
			}
		};
	}

	auto github_application::implementation::follow_up_scope() const -> std::string
	{
		if (FollowUp == nullptr || !FollowUp->projection().Open || tour_native_agent().empty()) {
			return { };
		}
		return application::item_chat_native_scope(FollowUp->projection().Open->Subject.Key);
	}

	void github_application::implementation::observe_follow_up_history(std::optional<std::string> aChoice)
	{
		const auto scope = follow_up_scope();
		if (Closing || Window == nullptr || !FollowUpSession || !writing_agent() || scope.empty()) {
			return;
		}
		if (aChoice) {
			// The chosen session's rounds become the chat's; a Continue chosen
			// on the last one's card does not carry over to it.
			FollowUpAdopt = true;
			FollowUpContinuation.reset();
			FollowUpNativeSession.reset();
		}
		FollowUpAgent = tour_native_agent();
		FollowUpSession->restore_native(*writing_agent(), FollowUpAgent, scope, std::move(aChoice));
	}

	void github_application::implementation::observe_follow_up_agent()
	{
		const auto* const open = FollowUp != nullptr && FollowUp->projection().Open ? &*FollowUp->projection().Open : nullptr;
		// Told on every setup and revision change: only another agent counts.
		if (Closing || open == nullptr || open->Phase != core::follow_up_phase::idle || follow_up_scope().empty() || FollowUpAgent.empty() || FollowUpAgent == tour_native_agent()) {
			return;
		}
		FollowUpAdopt = true;
		FollowUpNativeSession.reset();
		FollowUpContinuation.reset();
		observe_follow_up_history();
	}

	/// RFC-BPR-0130 stage 7. The open item's sessions: History's rows, the
	/// open session's notice, and, when the chat was opened or a session
	/// chosen, that session's rounds as the chat's.
	void github_application::implementation::present_follow_up_history(const application::native_agent_history_projection& aView)
	{
		if (Closing || Window == nullptr || aView.ReadOnly || aView.Scope != follow_up_scope()) {
			return;
		}
		Window->item_side_chat()->present_native_history(aView);
		if (aView.Loading) {
			return;
		}
		// Another session open: its own binding and card, once the store names it.
		if (FollowUpHistory.Scope != aView.Scope || FollowUpHistory.Selected != aView.Selected) {
			FollowUpContinuation.reset();
			FollowUpNativeSession.reset();
		}
		FollowUpHistory = aView;
		if (!aView.Failure.empty()) {
			FollowUpAdopt = false;
			Window->item_side_chat()->show_status(QString::fromStdString(aView.Failure));
			return;
		}
		if (std::exchange(FollowUpAdopt, false) && FollowUp != nullptr) {
			auto rounds = std::vector<core::follow_up_round>{ };
			// [[BPR-2465]]. A stored answer about a report's finding may end
			// in the block it proposed a change with: the chat shows its
			// words, as it did when it was answered. The proposal itself was
			// applied or discarded then, and does not come back.
			const auto finding = FollowUp->projection().Open && FollowUp->projection().Open->Subject.Finding;
			for (const auto& turn : aView.Turns) {
				if (turn.Outcome == core::agent_turn_outcome::answered) {
					auto said = finding ? core::read_finding_edit_answer(turn.Answered).Prose : turn.Answered;
					rounds.push_back({ .Question = turn.Asked, .Answer = said.empty() ? std::string{ "I proposed a change." } : std::move(said) });
				}
			}
			static_cast<void>(FollowUp->restore(std::move(rounds)));
		}
		present_follow_up_continuation();
	}

	/// RFC-BPR-0130 stage 7. Renames (`aName` set) or deletes one of the open
	/// item's sessions, through the host calls the other chats use.
	void github_application::implementation::edit_follow_up_session(const std::string& aId, std::optional<std::string> aName)
	{
		const auto scope = follow_up_scope();
		if (Closing || Window == nullptr || !FollowUpSession || !writing_agent() || scope.empty()) {
			return;
		}
		const auto renaming = aName.has_value();
		auto       answer   = [this, renaming](const application::agent_session_edit_receipt& aReceipt) {
			if (!Closing && Window != nullptr) {
				Window->item_side_chat()->present_session_edit(qt::agent_session_edit_words(aReceipt, renaming));
			}
		};
		// A deleted open session leaves the chat for the one History opens next.
		if (!renaming && (aId.empty() || aId == FollowUpHistory.Selected)) {
			FollowUpAdopt = true;
		}
		if (renaming) {
			FollowUpSession->rename_native_session(*writing_agent(), tour_native_agent(), scope, aId, std::move(*aName), std::move(answer));
		} else if (aId.empty()) {
			FollowUpSession->delete_all_native_sessions(*writing_agent(), tour_native_agent(), scope, std::move(answer));
		} else {
			FollowUpSession->delete_native_session(*writing_agent(), tour_native_agent(), scope, aId, std::move(answer));
		}
	}

	auto github_application::implementation::continued_follow_up_session() const -> std::optional<core::agent_session>
	{
		if (FollowUpContinuation && FollowUpContinuation->Scope == follow_up_scope() && FollowUpContinuation->Conversation == FollowUpHistory.Selected && FollowUpNativeSession
			&& FollowUpContinuation->Session == *FollowUpNativeSession && tour_observed_binding() == std::optional{ FollowUpContinuation->Observed }) {
			return FollowUpNativeSession;
		}
		return std::nullopt;
	}

	/// Continue on the pinned-revision card: the open session goes on at the
	/// revision it read.
	void github_application::implementation::choose_follow_up_continuation()
	{
		const auto observed = tour_observed_binding();
		const auto running  = FollowUp != nullptr && FollowUp->projection().Open && FollowUp->projection().Open->Phase != core::follow_up_phase::idle;
		if (!Closing && !running && FollowUpNativeSession && !FollowUpHistory.Selected.empty() && observed) {
			const auto offer = core::offer_agent_continuations(*FollowUpNativeSession, *observed);
			if (offer.Required && offer.Status.Staleness != core::agent_session_staleness::different_review) {
				FollowUpContinuation = follow_up_continuation{ follow_up_scope(), FollowUpHistory.Selected, *FollowUpNativeSession, *observed };
			}
		}
		present_follow_up_continuation();
	}

	void github_application::implementation::present_follow_up_continuation()
	{
		if (Closing || Window == nullptr) {
			return;
		}
		const auto observed = tour_observed_binding();
		if (FollowUpContinuation && observed != std::optional{ FollowUpContinuation->Observed }) {
			FollowUpContinuation.reset();
		}
		const auto offer = FollowUpNativeSession && observed ? std::optional{ core::offer_agent_continuations(*FollowUpNativeSession, *observed) } : std::nullopt;
		Window->item_side_chat()->present_revision_continuation(offer, continued_follow_up_session().has_value());
	}

	void github_application::implementation::answer_follow_up_round(std::expected<std::string, std::string> aAnswer)
	{
		if (!FollowUpRound) {
			return;
		}
		auto round = std::move(*FollowUpRound);
		FollowUpRound.reset();
		round.Stop.reset();
		if (round.Answer) {
			round.Answer(std::move(aAnswer));
		}
	}

	/// [[BPR-2370]]. A round goes as a tour part's chat turn does: the
	/// follow-up's message is the prompt, its instructions the system prompt,
	/// and the run reads the pull request's workspace with read-only tools.
	/// It is fresh: the message carries the item and the earlier rounds.
	void github_application::implementation::launch_follow_up_round(const application::follow_up_agent& aAgent, const std::string& aMessage, std::stop_token aStop, application::follow_up_answer aAnswer)
	{
		if (Closing || FollowUpSession == nullptr || FollowUpRound) {
			aAnswer(std::unexpected{ FollowUpRound ? std::string{ "The side chat is still answering another item. Ask again when it ends; nothing was sent." }
												   : std::string{ "The side chat cannot ask an agent now. Nothing was sent." } });
			return;
		}
		if (aStop.stop_requested()) {
			aAnswer(std::unexpected{ std::string{ "Stopped." } });
			return;
		}
		// The skills the question named go with the round, and the prompt ends by
		// saying what they are, as on the tool-free runner before; the round
		// keeps the Writing style it was asked with.
		auto launched = tour_launch{ .ReadOnly = true, .Path = core::agent_run_path::follow_up, .SystemInstructions = aAgent.Instructions, .FollowUp = true, .WritingStyle = aAgent.WritingStyle };
		auto prompt   = aMessage;
		if (!aAgent.Skills.empty()) {
			launched.Skills.Inline = aAgent.Skills;
			prompt += application::inline_skill_directive();
		}
		// RFC-BPR-0130 stage 7. A round of an item's chat is a turn of the
		// session its History opened, continued at the revision it read when
		// the reviewer chose that on its card.
		launched.NativeScope    = aAgent.Session;
		launched.NativeQuestion = aAgent.Asked;
		const auto continued    = aAgent.Session.empty() ? std::nullopt : continued_follow_up_session();
		FollowUpRound           = follow_up_round{ .Answer = std::move(aAnswer), .Stop = nullptr, .Start = [this, profile = core::agent_profile_id{ aAgent.Profile }, message = std::move(prompt), launch = std::move(launched), continued] {
											return dispatch_agent_invocation(profile, { }, { }, false, message, continued, core::agent_entry_point::ask_about_selection, { }, true, launch);
										} };
		// Stop ends the run, or the round still waiting for the session; its
		// ending answers the round as stopped.
		FollowUpRound->Stop = std::make_unique<std::stop_callback<std::function<void()>>>(std::move(aStop), std::function<void()>{ [this] {
																							  if (FollowUpRound && FollowUpRound->Start) {
																								  answer_follow_up_round(std::unexpected{ std::string{ "Stopped." } });
																							  } else if (FollowUpSession) {
																								  FollowUpSession->cancel();
																							  }
																						  } });
		// The session's last round may still be retiring (its workspace
		// removed, its helpers settled): this one starts when it has.
		if (FollowUpRound && FollowUpSession->is_quiescent()) {
			start_follow_up_round();
		}
	}

	void github_application::implementation::start_follow_up_round()
	{
		if (!FollowUpRound || !FollowUpRound->Start) {
			return;
		}
		auto start = std::exchange(FollowUpRound->Start, nullptr);
		if (Closing || !start()) {
			answer_follow_up_round(std::unexpected{ std::string{ "The side chat could not start: the pull request's review is not ready. Nothing was sent." } });
		}
	}

	void github_application::implementation::follow_up_round_finished(const application::agent_invocation_projection_identity& aIdentity, const application::agent_run_result& aResult)
	{
		// RFC-BPR-0130 stage 7. The session's turns and cost changed (and a
		// new session got its name); a session read at an earlier head was
		// refused with its card's choices.
		if (!Closing && Window != nullptr && !FollowUpHistory.Scope.empty()) {
			if (aResult.PinnedSession) {
				FollowUpNativeSession = *aResult.PinnedSession;
			}
			QTimer::singleShot(0, Window.get(), [this, alive = std::weak_ptr<const int>{ WindowLifetime }] {
				if (!alive.expired() && !Closing) {
					observe_follow_up_history();
					present_follow_up_continuation();
				}
			});
		}
		if (aResult.Outcome == application::agent_run_outcome::success && !aResult.AssistantItems.empty()) {
			// The answer is the run's last message; what it said while it
			// read is its working, as a tour part's chat keeps it.
			answer_follow_up_round(aResult.AssistantItems.back());
			return;
		}
		if (aResult.Outcome == application::agent_run_outcome::cancelled) {
			answer_follow_up_round(std::unexpected{ std::string{ "Stopped." } });
			return;
		}
		const auto name = Closing || Window == nullptr ? QStringLiteral("The agent") : agent_display_name(aIdentity.Session.Profile);
		const auto why  = aResult.RefusalReason.empty() ? qt::agent_tab_view::run_failure_words(aResult.Outcome, name) : QString::fromStdString(aResult.RefusalReason);
		answer_follow_up_round(std::unexpected{ why.toStdString() });
	}

	void github_application::implementation::bind_follow_up()
	{
		if (Window == nullptr || Window->agent_tab() == nullptr) {
			return;
		}
		Window->agent_tab()->set_follow_up_dispatch([this](const qt::agent_finding_card_request& aRequest) {
			auto subject  = core::follow_up_subject{ };
			subject.Kind  = core::follow_up_subject_kind::suggested_comment;
			subject.Key   = card_key(aRequest.Session, aRequest.Ordinal);
			subject.Path  = aRequest.Finding.Path;
			subject.First = aRequest.Finding.Lines.Begin + 1U;
			subject.Last  = std::max(subject.First, aRequest.Finding.Lines.End);
			subject.Title = aRequest.Finding.Claim;
			subject.Text  = aRequest.Finding.SuggestedComment.value_or(aRequest.Finding.Claim);
			open_follow_up(std::move(subject));
		});
		if (auto* const report = Window->report_view(); report != nullptr) {
			report->set_revision_source([this, report](const qt::report_draft& aDraft) -> std::optional<QString> {
				const auto found = FollowUpRevisions.find(report_key(report->document().Turn, aDraft));
				return found == FollowUpRevisions.end() ? std::nullopt : std::optional{ QString::fromStdString(found->second) };
			});
			report->set_follow_up_dispatch([this](const qt::report_draft& aDraft) { open_follow_up(report_finding_subject(aDraft)); });
			// The drawer beside a report lists its findings' chats by the key
			// Ask follow-up opens them with, and a row opens its chat again.
			Window->set_report_chat_keys([report](const qt::report_draft& aDraft) { return report_key(report->document().Turn, aDraft); });
			Window->set_report_chat_dispatch([this](const std::string& aKey) {
				if (Closing || FollowUp == nullptr) {
					return;
				}
				// [[BPR-2634]]. A feedback item's chat opens on the item as
				// Feedback's report holds it now: a reviewer may have
				// answered since the chat last showed.
				if (core::feedback_chat_item(aKey)) {
					if (auto subject = Window->feedback_chat_subject(aKey)) {
						open_follow_up(std::move(*subject));
					} else if (const auto* const held = FollowUp->held(aKey); held != nullptr) {
						open_follow_up(held->Subject);
					}
					return;
				}
				if (const auto* const held = FollowUp->held(aKey); held != nullptr) {
					// [[BPR-2465]]. The finding as the report holds it now:
					// it may have been restored since the chat last showed.
					if (auto* const shown = Window != nullptr ? Window->report_view() : nullptr; shown != nullptr) {
						for (const auto& finding : shown->findings()) {
							if (const auto request = shown->finding_request(finding.Outline); request && report_key(shown->document().Turn, *request) == aKey) {
								open_follow_up(report_finding_subject(*request));
								return;
							}
						}
					}
					open_follow_up(held->Subject);
				}
			});
		}
		// [[BPR-2634]]. Chat on an item of Feedback's report: the item's side
		// chat, the same host and rounds as a report finding's, with the
		// feedback item as its subject.
		Window->set_feedback_chat_dispatch([this](core::follow_up_subject aSubject) { open_follow_up(std::move(aSubject)); });
		// Update draft on a finding card whose changed draft was kept when a
		// follow-up updated its suggested comment.
		Window->agent_tab()->set_draft_update_dispatch([this](const std::uint64_t aSession, const std::size_t aOrdinal) {
			if (const auto found = FollowUpRevisions.find(card_key(aSession, aOrdinal)); found != FollowUpRevisions.end()) {
				update_card_draft(aSession, aOrdinal, found->second);
			}
		});
		Window->item_side_chat()->set_intents({
			.Ask         = [this](const QString& aQuestion) { ask_follow_up(aQuestion); },
			.Propose     = [this](const core::follow_up_apply aApply) { propose_follow_up(aApply); },
			.Use         = [this](const std::uint64_t aProposal) { use_follow_up(aProposal); },
			.Discard     = [this](const std::uint64_t aProposal) { static_cast<void>(FollowUp != nullptr && FollowUp->discard(aProposal)); },
			.ApplyEdit   = [this](const std::uint64_t aProposal, const core::finding_edit_scope aScope) { apply_follow_up_edit(aProposal, aScope); },
			.DiscardEdit = [this](const std::uint64_t aProposal) { static_cast<void>(FollowUp != nullptr && !Closing && FollowUp->discard_edit(aProposal)); },
			.Stop        = [this] {
				if (FollowUp != nullptr) {
					FollowUp->stop();
				} },
			.Closed      = [this] {
				if (FollowUp != nullptr && !Closing) {
					FollowUp->close();
				} },
			.Reveal      = [this](const core::follow_up_subject& aSubject) {
				// [[BPR-2634]]. A feedback item's lines are the candidate's,
				// shown as its card's own place shows them.
				if (!Closing && Window != nullptr && core::feedback_chat_item(aSubject.Key)) {
					Window->reveal_feedback_chat(aSubject.Key);
					return;
				}
				if (!Closing && Window != nullptr && !aSubject.Path.empty() && aSubject.First != 0U) {
					static_cast<void>(Window->go_to_file_line(QString::fromStdString(aSubject.Path), aSubject.First, false, aSubject.Last));
				} },
			.History     = [this](std::optional<std::string> aChoice) { observe_follow_up_history(std::move(aChoice)); },
			.EditSession = [this](const std::string& aId, std::optional<std::string> aName) { edit_follow_up_session(aId, std::move(aName)); },
			.Continue    = [this] { choose_follow_up_continuation(); },
		});
		Window->conversation_panel()->cards()->set_ask_about_dispatch([this](const std::string& aIdentity, const QString& aText) { follow_up_conversation(aIdentity, aText); });
	}

	/// Ask about this on a composer or a thread's Ask menu: the text in the
	/// field makes it a draft (Update draft); an empty reply field makes it the
	/// thread (Draft reply).
	void github_application::implementation::follow_up_conversation(const std::string& aIdentity, const QString& aText)
	{
		if (Closing || Window == nullptr || !WindowRead->accepted_snapshot()) {
			return;
		}
		auto subject = core::follow_up_subject{ };
		subject.Key  = aIdentity;
		subject.Text = aText.toStdString();
		if (const auto* const thread = accepted_thread(aIdentity); thread != nullptr) {
			const auto input = application::read_conversation(*thread);
			subject.Path     = input.Path;
			subject.First    = input.StartLine.value_or(input.Line.value_or(0U));
			subject.Last     = input.Line.value_or(0U);
			for (const auto& comment : input.Comments) {
				subject.Thread.push_back({ .Author = comment.Author, .Body = comment.Body });
			}
			if (!input.Comments.empty()) {
				subject.Title = input.Comments.front().Body.substr(0U, 160U);
			}
			if (aText.trimmed().isEmpty()) {
				subject.Kind    = core::follow_up_subject_kind::thread;
				subject.Replies = thread->ViewerReplyPermission != application::github_permission_state::denied;
				subject.Text.clear();
			} else {
				subject.Kind = core::follow_up_subject_kind::draft;
			}
		} else {
			// The draft being written: a new comment on its lines.
			subject.Kind = core::follow_up_subject_kind::draft;
			if (SelectedDiffPublication) {
				subject.Path = SelectedDiffPublication->Request.File.PresentationPath;
			}
			if (ReviewDraft && !ReviewDraft->ReplyToThread) {
				subject.Last  = ReviewDraft->Anchor.Line + 1U;
				subject.First = ReviewDraft->StartLine ? *ReviewDraft->StartLine + 1U : subject.Last;
			}
		}
		if (subject.Kind == core::follow_up_subject_kind::draft && aText.trimmed().isEmpty()) {
			Window->agent_panel()->refuse("Write something in the comment first, then Ask about this.");
			return;
		}
		open_follow_up(std::move(subject));
	}

	/// Opens the item's side chat beside the report or the code. Asked from
	/// the Agent tab while neither shows, the code at the item's place is
	/// brought up so the chat stands beside it.
	void github_application::implementation::open_follow_up(core::follow_up_subject aSubject)
	{
		if (Closing || Window == nullptr || FollowUp == nullptr) {
			return;
		}
		auto       path  = QString::fromStdString(aSubject.Path);
		const auto first = aSubject.First;
		const auto last  = aSubject.Last;
		if (!FollowUp->open(std::move(aSubject))) {
			return;
		}
		// RFC-BPR-0130 stage 7. The item's sessions are read; a chat that has
		// shown nothing yet this window shows its open session's rounds.
		if (const auto scope = follow_up_scope(); !scope.empty() && FollowUpSession) {
			const auto& open = *FollowUp->projection().Open;
			if (scope != FollowUpHistory.Scope) {
				// Another item's sessions: read afresh, never taken for these.
				FollowUpHistory = application::native_agent_history_projection{ };
				FollowUpNativeSession.reset();
				FollowUpContinuation.reset();
				FollowUpSession->native_history_changed();
			}
			FollowUpAdopt = open.Rounds.empty() && open.Phase == core::follow_up_phase::idle && !open.InSession;
			observe_follow_up_history();
		}
		// With a report in front the chat opens in the Comments drawer beside
		// it; otherwise beside the code, brought up if nothing shows it.
		if (!Window->open_item_side_chat() && !path.isEmpty() && first != 0U) {
			static_cast<void>(Window->go_to_file_line(path, first, false, last));
			static_cast<void>(Window->open_item_side_chat());
		}
	}

	void github_application::implementation::present_follow_up(const application::follow_up_projection& aProjection)
	{
		if (Closing || Window == nullptr) {
			return;
		}
		// Every chat in brief: the drawer beside a report lists its own.
		Window->present_item_chats(aProjection.Chats);
		if (!aProjection.Open) {
			return;
		}
		const auto profile = writing_agent();
		Window->item_side_chat()->present(*aProjection.Open, profile ? agent_display_name(*profile) : QString{ }, QString::fromStdString(aProjection.RunFailure));
	}

	/// [[BPR-2370]]. An agent the side chat can ask reads the workspace with
	/// read-only tools, as a tour part's chat's must.
	auto github_application::implementation::follow_up_agent() -> std::optional<application::follow_up_agent>
	{
		const auto  profile = writing_agent();
		const auto& prefs   = Profile->WorkbenchPreferences->accepted();
		if (!profile || !prefs || !reads_read_only(*profile)) {
			return std::nullopt;
		}
		auto agent = application::follow_up_agent{
			.Agent        = "profile-" + std::to_string(profile->value()),
			.AgentName    = agent_display_name(*profile).toStdString(),
			.Profile      = profile->value(),
			.Instructions = std::string{ core::follow_up_instructions },
			.WritingStyle = application::writing_style_for(prefs->WritingHooks, true),
			// RFC-BPR-0130 stage 7: the open item's session.
			.Session = follow_up_scope(),
		};
		// [[BPR-2323]]. The protocol its side chat lines name.
		agent.Protocol = *profile == core::claude_stream_json_profile_id ? core::agent_protocol::claude_stream_json
			: *profile == core::codex_jsonl_profile_id                   ? core::agent_protocol::codex_jsonl_exec
			: *profile == core::codex_app_server_profile_id              ? core::agent_protocol::codex_app_server
																		 : std::optional<core::agent_protocol>{ };
		if (AgentSetup) {
			if (const auto* const entry = core::entry_of_profile(AgentSetup->projection().Preferences.Agents, *profile); entry != nullptr) {
				agent.Delivery = entry->Instructions;
				agent.Protocol = entry->Protocol;
			}
		}
		return agent;
	}

	void github_application::implementation::ask_follow_up(const QString& aQuestion)
	{
		if (Closing || FollowUp == nullptr || Window == nullptr) {
			return;
		}
		auto agent = follow_up_agent();
		if (!agent || !FollowUp->available()) {
			Window->item_side_chat()->show_status(follow_up_agent_words());
			return;
		}
		const auto question = aQuestion.toStdString();
		const auto texts    = std::array{ std::string_view{ question } };
		auto       skills   = prepare_skill_run(SkillLibrary, texts);
		agent->Skills       = std::move(skills.Inline);
		if (FollowUp->ask(std::move(*agent), question) == core::follow_up_refusal::none && skills.Note) {
			Window->item_side_chat()->show_status(QString::fromStdString(*skills.Note));
		}
	}

	/// The text an apply would replace, as it is now: the finding's suggested
	/// comment (as a follow-up last updated it), or the draft's field; none
	/// when the draft is no longer the one open.
	auto github_application::implementation::follow_up_target(const core::follow_up_state& aState, const core::follow_up_apply aApply) const -> std::optional<std::string>
	{
		switch (aApply) {
		case core::follow_up_apply::update_suggestion: {
			const auto found = FollowUpRevisions.find(aState.Subject.Key);
			return found != FollowUpRevisions.end() ? found->second : aState.Subject.Text;
		}
		case core::follow_up_apply::edit_finding: return std::nullopt;
		case core::follow_up_apply::update_draft:
		case core::follow_up_apply::draft_reply:  {
			// [[BPR-2634]]. A feedback item's reply waits unsent in Replies.
			if (aApply == core::follow_up_apply::draft_reply && core::feedback_chat_item(aState.Subject.Key)) {
				return Window->feedback_chat_reply_text(aState.Subject.Key);
			}
			const auto text = Window->conversation_panel()->cards()->field_text(aState.Subject.Key);
			if (!text) {
				return aApply == core::follow_up_apply::draft_reply ? std::optional{ std::string{ } } : std::nullopt;
			}
			return text->toStdString();
		}
		}
		return std::nullopt;
	}

	void github_application::implementation::propose_follow_up(const core::follow_up_apply aApply)
	{
		if (Closing || FollowUp == nullptr || Window == nullptr || !FollowUp->projection().Open) {
			return;
		}
		auto agent = follow_up_agent();
		if (!agent || !FollowUp->available()) {
			Window->item_side_chat()->show_status(follow_up_agent_words());
			return;
		}
		auto base = follow_up_target(*FollowUp->projection().Open, aApply);
		if (!base) {
			Window->item_side_chat()->show_status(QStringLiteral("Open the draft in Comments to update it. Nothing was sent."));
			return;
		}
		static_cast<void>(FollowUp->propose(std::move(*agent), aApply, std::move(*base)));
	}

	void github_application::implementation::use_follow_up(const std::uint64_t aProposal)
	{
		if (Closing || FollowUp == nullptr || Window == nullptr || !FollowUp->projection().Open || !FollowUp->projection().Open->Proposal) {
			return;
		}
		const auto apply   = FollowUp->projection().Open->Proposal->Apply;
		const auto current = follow_up_target(*FollowUp->projection().Open, apply);
		if (!current) {
			Window->item_side_chat()->show_status(QStringLiteral("Open the draft in Comments to update it. Nothing was replaced."));
			return;
		}
		const auto base    = FollowUp->projection().Open->Proposal->Base;
		const auto decided = FollowUp->apply(aProposal, *current);
		if (decided.Refusal != core::follow_up_refusal::none) {
			return;
		}
		const auto text = QString::fromStdString(decided.Text);
		switch (decided.Apply) {
		case core::follow_up_apply::edit_finding:      return;
		case core::follow_up_apply::update_suggestion: {
			FollowUpRevisions[decided.Key] = decided.Text;
			// [[BPR-2465]]. A report finding's updated comment is kept
			// with its other edits, past a restart.
			if (const auto found = FollowUpFindings.find(decided.Key); found != FollowUpFindings.end() && FindingEdits && FollowUp->projection().Open && FollowUp->projection().Open->Subject.Finding) {
				static_cast<void>(FindingEdits->remember(core::finding_edit_record_of(found->second.Key.Findings, found->second.Key.Ordinal, found->second.Written, *FollowUp->projection().Open->Subject.Finding)));
				if (auto* const report = Window->report_view(); report != nullptr) {
					report->refresh_edits();
				}
			}
			const auto card = card_of(decided.Key);
			if (card) {
				static_cast<void>(Window->agent_tab()->revise_finding(card->first, card->second, text));
			}
			// [[BPR-2376]]. The report finding's draft follows the update
			// while the reviewer has not changed it.
			auto draft = core::finding_draft_revision_kind::none;
			auto held  = false;
			if (auto* const report = Window->report_view(); report != nullptr) {
				for (const auto& finding : report->findings()) {
					if (const auto request = report->finding_request(finding.Outline); request && report_key(report->document().Turn, *request) == decided.Key) {
						held  = true;
						draft = revise_finding_draft(*request, *current);
					}
				}
				report->refresh_keeps();
			}
			// A finding card that no open report holds: the draft its Draft
			// made follows the update the same way, and one the reviewer
			// changed is kept, its card offering Update draft.
			if (card && !held) {
				draft = revise_card_draft(card->first, card->second, *current, decided.Text);
			}
			Window->item_side_chat()->show_status(draft == core::finding_draft_revision_kind::replace ? QStringLiteral("Suggested comment and its draft updated. Nothing is posted.")
													  : draft == core::finding_draft_revision_kind::edited
													  ? QStringLiteral("Suggested comment updated. Its draft, which you changed, was left as it is: Update draft on the finding replaces it. Nothing is posted.")
													  : QStringLiteral("Suggested comment updated. Draft comment drafts it from now on; nothing is posted."));
			return;
		}
		case core::follow_up_apply::update_draft:
			if (Window->conversation_panel()->cards()->replace_field_text(decided.Key, QString::fromStdString(base), text)) {
				Window->item_side_chat()->show_status(QStringLiteral("Draft updated. Undo in the comment takes it back; nothing is posted."));
			} else {
				Window->item_side_chat()->show_status(QStringLiteral("The draft cannot be edited now, so nothing was replaced."));
			}
			return;
		case core::follow_up_apply::draft_reply:
			// [[BPR-2634]]. A feedback item's reply joins the pull request's
			// unsent replies, where Draft replies puts the agent's.
			if (core::feedback_chat_item(decided.Key)) {
				Window->item_side_chat()->show_status(Window->draft_feedback_chat_reply(decided.Key, text)
														  ? QStringLiteral("The reply waits unsent with this pull request's replies. Nothing is posted until you publish it.")
														  : QStringLiteral("The reply could not be kept as a draft, so nothing was replaced."));
				return;
			}
			Window->draft_thread_reply(decided.Key, text, [this, alive = std::weak_ptr<const int>{ WindowLifetime }](const bool aWritten) {
				if (alive.expired() || Closing || Window == nullptr) {
					return;
				}
				Window->item_side_chat()->show_status(aWritten ? QStringLiteral("The reply is in the conversation's reply composer. Nothing is posted until you publish it.")
															   : QStringLiteral("The reply composer did not open; the words are on the clipboard."));
			});
			return;
		}
	}

	/// [[BPR-2465]]. A report's finding as an item: its comment, as before,
	/// and the finding itself as it stands, which its chat may propose
	/// changes to; with the lines of its comment's file GitHub attaches a
	/// comment on, where the window has read them.
	auto github_application::implementation::report_finding_subject(const qt::report_draft& aDraft) -> core::follow_up_subject
	{
		auto* const report  = Window != nullptr ? Window->report_view() : nullptr;
		auto        subject = core::follow_up_subject{ };
		subject.Kind        = core::follow_up_subject_kind::suggested_comment;
		subject.Key         = report_key(report != nullptr ? report->document().Turn : 0U, aDraft);
		subject.Path        = aDraft.Path.toStdString();
		subject.First       = aDraft.First;
		subject.Last        = aDraft.Last;
		subject.Title       = aDraft.Card ? aDraft.Card->Finding.Claim : std::string{ };
		subject.Text        = aDraft.Comment.toStdString();
		if (!aDraft.Finding || !aDraft.Written) {
			return subject;
		}
		subject.Finding          = aDraft.Finding;
		subject.Finding->Comment = subject.Text;
		// The item is where the finding stands; its comment may be elsewhere.
		subject.Path  = subject.Finding->Place.Path;
		subject.First = subject.Finding->Place.First;
		subject.Last  = subject.Finding->Place.Last;
		if (subject.Title.empty()) {
			subject.Title = subject.Finding->Title;
		}
		FollowUpFindings.insert_or_assign(subject.Key, follow_up_finding{ .Key = aDraft.Key, .Written = *aDraft.Written });
		if (const auto& place = subject.Finding->CommentPlace; !place.Path.empty()) {
			const auto facts = target_facts_of(place);
			if (facts.BaseToHead) {
				subject.CommentableKnown = true;
				for (const auto& [first, end] : core::commentable_spans(*facts.BaseToHead, core::diff_side::right)) {
					subject.Commentable.emplace_back(first + 1U, end);
				}
			}
		}
		return subject;
	}

	auto github_application::implementation::target_facts_of(const core::finding_place& aPlace) -> core::finding_target_facts
	{
		auto facts = core::finding_target_facts{ };
		if (Closing || WindowRead == nullptr || !WindowRead->accepted_snapshot()) {
			return facts;
		}
		const auto& files       = WindowRead->accepted_snapshot()->Files;
		facts.FileInPullRequest = std::ranges::any_of(files, [&aPlace](const auto& aFile) { return aFile.Path == aPlace.Path; });
		if (!facts.FileInPullRequest || !whole_diff_commits()) {
			return facts;
		}
		request_github_diff_lines({ aPlace.Path });
		if (const auto source = whole_diff_source(aPlace.Path); source && source->BaseToHead) {
			facts.BaseToHead = source->BaseToHead;
			return facts;
		}
		// Asked and not yet answered: the answer comes (`judge_finding_edits`).
		const auto asked = GitHubDiffLines.find(aPlace.Path);
		facts.Reading    = asked != GitHubDiffLines.end() && !asked->second.Answer;
		return facts;
	}

	void github_application::implementation::judge_finding_edits()
	{
		if (!Closing && FollowUp != nullptr) {
			FollowUp->judge_edits();
		}
	}

	/// [[BPR-2465]]. Apply on a proposed change: the core decided what
	/// changes; here it is kept (the finding's edit, over the agent's own
	/// text), the report draws it, and the draft the finding made follows its
	/// comment: moved to the new lines, and given the new words where the
	/// reviewer had not changed it. Nothing is posted.
	void github_application::implementation::apply_follow_up_edit(const std::uint64_t aProposal, const core::finding_edit_scope aScope)
	{
		if (Closing || FollowUp == nullptr || Window == nullptr || !FollowUp->projection().Open || !FollowUp->projection().Open->Edit) {
			return;
		}
		const auto key      = FollowUp->projection().Open->Subject.Key;
		const auto previous = FollowUp->projection().Open->Edit->Before.Comment;
		const auto found    = FollowUpFindings.find(key);
		if (found == FollowUpFindings.end() || !FindingEdits) {
			Window->item_side_chat()->show_status(QStringLiteral("This finding's report is no longer open, so the change cannot be kept. Nothing changed."));
			return;
		}
		const auto decided = FollowUp->apply_edit(aProposal, aScope);
		if (decided.Refusal != core::finding_edit_refusal::none) {
			return;
		}
		const auto finding = found->second;
		static_cast<void>(FindingEdits->remember(core::finding_edit_record_of(finding.Key.Findings, finding.Key.Ordinal, finding.Written, decided.Result)));
		if (decided.CommentReworded) {
			FollowUpRevisions[key] = decided.Result.Comment;
			if (const auto card = card_of(key)) {
				static_cast<void>(Window->agent_tab()->revise_finding(card->first, card->second, QString::fromStdString(decided.Result.Comment)));
			}
		}
		// The report draws the finding as it stands, and its keep action
		// goes where its comment now goes.
		auto request = std::optional<qt::report_draft>{ };
		if (auto* const report = Window->report_view(); report != nullptr) {
			report->refresh_edits();
			for (const auto& each : report->findings()) {
				const auto now = report->finding_request(each.Outline);
				if (now && report_key(report->document().Turn, *now) == key) {
					request = now;
					break;
				}
			}
		}
		const auto what       = decided.FindingChanged && (decided.CommentMoved || decided.CommentReworded) ? QStringLiteral("The finding and its comment were changed.")
			: decided.FindingChanged                                                                        ? QStringLiteral("The finding was changed; its comment is as it was.")
																											: QStringLiteral("The comment was changed; the finding in the report is as it was.");
		const auto unattached = decided.CommentMoved && decided.Target.Standing == core::finding_target_standing::unattachable
			? QStringLiteral(" GitHub can't attach a comment to the new line: its draft says so and offers its fixes.")
			: QString{ };
		const auto say        = [this, alive = std::weak_ptr<const int>{ WindowLifetime }](const QString& aText) {
			if (!alive.expired() && !Closing && Window != nullptr) {
				Window->item_side_chat()->show_status(aText);
			}
		};
		// The draft the finding made follows its comment.
		const auto kept    = request && AgentFindingCards ? AgentFindingCards->memory().recall(request->Key.Findings, request->Key.Ordinal) : core::agent_finding_card_record{ };
		const auto drafted = request && request->Keep == core::report_keep::draft_comment && kept.State == core::agent_finding_card_disposition::drafted && kept.Note != 0U;
		if (!request || !(decided.CommentMoved || decided.CommentReworded) || !drafted) {
			const auto later = (decided.CommentMoved || decided.CommentReworded) && request && kept.State != core::agent_finding_card_disposition::drafted
				? (request->Keep == core::report_keep::draft_comment ? QStringLiteral(" Draft comment drafts it there from now on.") : QStringLiteral(" Keep local keeps it from now on."))
				: QString{ };
			say(what + later + unattached + QStringLiteral(" Nothing is posted."));
			return;
		}
		if (!decided.CommentMoved) {
			const auto draft = revise_finding_draft(*request, previous);
			Window->report_view()->refresh_keeps();
			say(what
				+ (draft == core::finding_draft_revision_kind::replace      ? QStringLiteral(" Its draft has the new words.")
					   : draft == core::finding_draft_revision_kind::edited ? QStringLiteral(" Its draft, which you changed, was left as it is: Update draft on the finding replaces it.")
																			: QString{ })
				+ QStringLiteral(" Nothing is posted."));
			return;
		}
		// Moved: the words the draft carries are the reviewer's where they
		// changed it, else the comment as it now is.
		const auto now  = decide_finding_draft(kept.Note, previous, request->Comment.toStdString());
		const auto mine = now && now->Decided.Kind == core::finding_draft_revision_kind::edited;
		if (!now || now->Decided.Kind == core::finding_draft_revision_kind::none) {
			say(what + QStringLiteral(" Its draft is no longer being written, so it was left where it is. Nothing is posted."));
			return;
		}
		auto body = mine ? (ReviewDraft && ReviewDraft->Id.value() == kept.Note ? ReviewDraft->Body : now->Draft.Draft.Body) : request->Comment.toStdString();
		say(what + QStringLiteral(" Moving its draft\u2026"));
		move_finding_draft(*request, kept.Note, std::move(body), [this, say, what, unattached, offersUpdate = mine && decided.CommentReworded, outlineKey = request->Key, comment = request->Comment.toStdString(), alive = std::weak_ptr<const int>{ WindowLifetime }](const bool aMoved, const QString& aWhy) {
			if (alive.expired() || Closing || Window == nullptr) {
				return;
			}
			if (offersUpdate && aMoved && AgentFindingCards && std::ranges::find(OutdatedFindingDrafts, outlineKey) == OutdatedFindingDrafts.end()) {
				// The reviewer's own words moved with it, and the comment's
				// changed: the finding offers the comment as it now is
				// (Update draft).
				const auto record  = AgentFindingCards->memory().recall(outlineKey.Findings, outlineKey.Ordinal);
				const auto differs = decide_finding_draft(record.Note, std::nullopt, comment);
				if (differs && differs->Decided.Kind == core::finding_draft_revision_kind::edited) {
					OutdatedFindingDrafts.push_back(outlineKey);
				}
			}
			if (Window->report_view() != nullptr) {
				Window->report_view()->refresh_keeps();
			}
			say(aMoved ? what + QStringLiteral(" Its draft moved with it.") + unattached + QStringLiteral(" Nothing is posted.")
					   : what + QStringLiteral(" Its draft could not be moved (%1), so it is still where it was. Nothing is posted.").arg(aWhy.isEmpty() ? QStringLiteral("no draft could be made on the new line") : aWhy));
		});
	}

	/// [[BPR-2465]]. Restore original: the finding reads as its agent wrote
	/// it again. A draft already made is the reviewer's and stays where it is.
	void github_application::implementation::restore_finding(const qt::report_draft& aFinding)
	{
		auto* const report = Window != nullptr ? Window->report_view() : nullptr;
		if (Closing || report == nullptr || !FindingEdits) {
			return;
		}
		auto none     = core::finding_edit_record{ };
		none.Findings = aFinding.Key.Findings;
		none.Ordinal  = aFinding.Key.Ordinal;
		// [[BPR-2323]]. What is undone, and the comment's length either side.
		const auto key     = report_key(report->document().Turn, aFinding);
		const auto updated = FollowUpRevisions.contains(key);
		const auto before  = core::character_count(aFinding.Comment.toStdString());
		static_cast<void>(FindingEdits->remember(none));
		FollowUpRevisions.erase(key);
		std::erase(OutdatedFindingDrafts, aFinding.Key);
		report->refresh_edits();
		const auto restored = report->finding_request(aFinding.Outline);
		note_side_chat(core::operation_action::side_chat_restore, key,
					   { .Item        = core::follow_up_subject_kind::suggested_comment,
						 .Apply       = updated ? core::follow_up_apply::update_suggestion : core::follow_up_apply::edit_finding,
						 .BeforeChars = before,
						 .AfterChars  = restored ? core::character_count(restored->Comment.toStdString()) : 0U });
		// Its chat, when it is the one open, is about the finding as it now is.
		if (FollowUp != nullptr && FollowUp->projection().Open && FollowUp->projection().Open->Subject.Key == key) {
			if (const auto now = report->finding_request(aFinding.Outline)) {
				static_cast<void>(FollowUp->open(report_finding_subject(*now)));
			}
		}
		Window->statusBar()->showMessage(QStringLiteral("The finding is as its agent wrote it again. A draft already made from it was left where it is."), 8000);
	}

	auto github_application::implementation::report_side_chat_key(const qt::report_draft& aFinding) const -> std::string
	{
		const auto* const report = Window != nullptr ? Window->report_view() : nullptr;
		return report_key(report != nullptr ? report->document().Turn : 0U, aFinding);
	}

	auto github_application::implementation::card_side_chat_key(const std::uint64_t aSession, const std::size_t aOrdinal) -> std::string { return card_key(aSession, aOrdinal); }

	void github_application::implementation::note_side_chat(const core::operation_action aAction, const std::string& aKey, const core::side_chat_trace& aTrace) const
	{
		if (FollowUp != nullptr) {
			FollowUp->note(aAction, aKey, aTrace);
		}
	}
#endif
} // namespace bpr::app
