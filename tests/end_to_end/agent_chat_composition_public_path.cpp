/// \file
/// \brief RFC-BPR-0012's side-chat session, driven through the shipped window.
///
/// \details Modelled on `agent_finding_composition_public_path.cpp` and
/// deliberately the same shape: one real fixture-served review, real gestures,
/// and a construction cut that leaves the gesture and removes its effect.
///
/// What these courses are for, in one sentence each. **positive**: one send
/// typed into the shipped side-chat panel reaches exactly one agent turn on
/// the launch path that already existed, and exactly one delivered reply
/// arrives back through the finding-delivery bounds, with zero GitHub mutation
/// calls anywhere, and the message the reviewer typed appears exactly once in
/// the frame the agent was handed - counted by the agent itself and echoed
/// back. **stale**: after the head moves, a send against the session the chat
/// is still holding is refused by the core's own verdict and the refusal is
/// named on screen; choosing `start_new_session` on the Agent tab's card
/// then starts exactly one
/// session and starts no process. **continued**: from the same stale state,
/// choosing `continue_against_old_revision` on the Agent tab's card starts no
/// session at all; entering Review after the comparison moved keeps that
/// session and asks again, and the next send produces one turn under the
/// session the chat kept - still bound
/// to the revision it was asked about, which the revision under review has
/// moved away from, and composed from that revision: the binding the MCP
/// helper is pinned to, the binding record the frozen snapshot carries on
/// disk, and the kept session's own binding are one value, and it is not the
/// head the reviewer moved to. **anchored-continuation**: the same turn, sent
/// only once the accepted comparison has moved to the new pair, so the
/// re-alignment the continued turn asks for is a real retarget - and what it
/// freezes is byte-for-byte the alignment the shipped diff path independently
/// computed for that same revision before the review left it.
/// **construction-cut**: with the chat host's construction
/// removed, the same send gesture is still made and still observed, its turn
/// count is zero, and the positive marker is false. **custom-agent**
/// ([[BPR-1817]]): with no built-in program offered, a custom agent added in
/// Settings and chosen in the composer's agent menu is the one a send asks,
/// through the Agent tab's own Send, and a send refused before it is made is
/// said beside the composer. **setup-list** (owner report: "If I add an agent
/// through agent settings, the agent setup wizard doesn't update to show
/// it"): with the setup open at its Agent step, an agent added, edited or
/// removed in Settings is what the step shows at once, and one added by the
/// step's Custom agent… is in Settings' list. **head-move-send** (the
/// pinned-session implementer's report, 2026-11-24): after the head moves and
/// the reviewer picks the previous upload to the latest, the first question
/// from a new session is answered under that comparison, not refused as
/// `stale_or_mismatched_agent_context`.

#include "composition_source.hpp"
#include "private_data_root.hpp"
#include "public_path_poll.hpp"
#include "right_side_change.hpp"

#include "../../src/app/src/github_application_fixture_access.hpp"

#include "bpr/adapters/mcp/mcp_context_helper.hpp"
#include "bpr/adapters/sqlite/agent_setup_store.hpp"
#include "bpr/qt/agent_launch_panel.hpp"
#include "bpr/qt/agent_run_status.hpp"
#include "bpr/qt/agent_setup_settings.hpp"
#include "bpr/qt/agent_setup_view.hpp"
#include "bpr/qt/agent_tab_view.hpp"
#include "bpr/qt/conversation_cards_view.hpp"
#include "bpr/qt/diff_workbench.hpp"
#include "bpr/qt/epoch_comparison_control.hpp"
#include "bpr/qt/feedback_label_controls.hpp"
#include "bpr/qt/finding_queue_view.hpp"
#include "bpr/qt/github_conversation_panel.hpp"
#include "bpr/qt/overview_status_drawer.hpp"
#include "bpr/qt/review_draft_editor.hpp"
#include "bpr/qt/review_tour_editor.hpp"
#include "bpr/qt/side_chat_panel.hpp"
#include "bpr/qt/tour_agent_panel.hpp"
#include "bpr/qt/tour_side_chat.hpp"
#include "bpr/qt/workbench_drawer.hpp"

#include <QAbstractButton>
#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QDir>
#include <QItemSelectionModel>
#include <QKeyEvent>
#include <QLineEdit>
#include <QListView>
#include <QListWidget>
#include <QMenu>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSpinBox>
#include <QTabBar>
#include <QTemporaryDir>

#include <array>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <iterator>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {
	using namespace bpr;

	using e2e::default_agent_budget;
	using e2e::extended_agent_budget;
	using e2e::wait_terms;

	/// Exactly what the reviewer types into the composed panel's composer.
	constexpr std::string_view chat_message
		= "BPR_CHAT_SEND_0514 what does this retry budget do?";

	/// The second question, asked of the session the reviewer chose to keep.
	/// Distinct bytes from the first, so a turn that re-sent the earlier
	/// message would not satisfy the echo below.
	constexpr std::string_view continued_message
		= "BPR_CHAT_SEND_0517 which retry did the old revision exhaust?";

	/// \brief What the fixture agent must report having received, and once.
	///
	/// \details The count is the agent's own, taken over the whole frame it was
	/// handed rather than over the fields it parsed, so a message placed both
	/// in the supplement and beside it in the framing reads as two.
	[[nodiscard]] auto exactly_once_echo(const std::string_view aMessage)
		-> std::string
	{
		return "BPR_CHAT_ECHO_0517 count=1 text=" + std::string{ aMessage };
	}

	template <typename Predicate>
	[[nodiscard]] auto wait_until_reporting(
		wait_terms&                     aTerms,
		Predicate                       aPredicate,
		const std::chrono::milliseconds aBudget = default_agent_budget) -> bool
	{
		return e2e::wait_until(aTerms, aPredicate, aBudget);
	}

	[[nodiscard]] auto shutdown(app::github_application& aApplication) -> bool
	{
		aApplication.begin_shutdown();
		auto terms = wait_terms{ };
		return wait_until_reporting(
			terms,
			[&aApplication](wait_terms& aTerms) {
				QApplication::processEvents();
				return aTerms.require(
					"shutdown-complete", aApplication.status().ShutdownComplete);
			},
			extended_agent_budget);
	}

	[[nodiscard]] auto fail(
		app::github_application& aApplication,
		const std::string_view   aReason,
		const std::string_view   aState = { }) -> int
	{
		std::cerr << "agent-chat-composition-failure:" << aReason;
		if (!aState.empty()) {
			std::cerr << ' ' << aState;
		}
		std::cerr << '\n';
		static_cast<void>(shutdown(aApplication));
		return EXIT_FAILURE;
	}

	/// \brief Details the delivered finding so its claim is readable.
	///
	/// \details A Qt-local navigation on the composed queue, exactly what
	/// `agent_finding_composition_public_path` does and for the same reason:
	/// the queue shows a row's detail when a row is selected, and nothing is
	/// sent, published, or promoted by looking at one.
	void detail_queued_finding(app::github_application& aApplication)
	{
		auto* const queue
			= app::detail::github_application_fixture_access::finding_queue(
				aApplication);
		if (queue != nullptr && queue->finding_count() != 0U) {
			queue->select(0U);
			QApplication::processEvents();
		}
	}

	/// \brief Reads the binding record the frozen snapshot carries on disk.
	///
	/// \details The first line of the snapshot root's `binding` file - exactly
	/// what `adapters::mcp::mcp_context_helper` reads before it serves anything
	/// and compares its own pin against. Read from disk rather than asked of the
	/// composition, because the question is what the helper would find there.
	[[nodiscard]] auto snapshot_binding_record(
		const std::filesystem::path& aSnapshotRoot) -> std::string
	{
		auto file = std::ifstream{ aSnapshotRoot / "binding", std::ios::binary };
		auto line = std::string{ };
		std::getline(file, line);
		return line;
	}

	/// \brief The per-path identities the frozen snapshot carries on disk.
	///
	/// \details The `alignment` file beside the binding record, in the
	/// `name<TAB>value` shape `freeze_mcp_snapshot` wrote and the MCP helper
	/// serves. Read from disk for the same reason the binding record is: the
	/// question is what a reader of the snapshot would find there, not what
	/// the composition believes it wrote.
	struct frozen_alignment_record
	{
		std::size_t              Files = 0U;
		std::string              Path;
		std::string              Comparison;
		std::string              LeftLineCount;
		std::string              RightLineCount;
		std::vector<std::string> Segments;
		std::vector<std::string> Groups;
		std::vector<std::string> Moves;
	};

	[[nodiscard]] auto snapshot_alignment_record(
		const std::filesystem::path& aSnapshotRoot) -> frozen_alignment_record
	{
		auto record = frozen_alignment_record{ };
		auto file   = std::ifstream{ aSnapshotRoot / "alignment", std::ios::binary };
		auto line   = std::string{ };
		while (std::getline(file, line)) {
			const auto tab = line.find('\t');
			if (tab == std::string::npos) {
				continue;
			}
			const auto name  = line.substr(0U, tab);
			auto       value = line.substr(tab + 1U);
			if (name == "file") {
				++record.Files;
				record.Path = std::move(value);
			} else if (name == "comparison") {
				record.Comparison = std::move(value);
			} else if (name == "left_line_count") {
				record.LeftLineCount = std::move(value);
			} else if (name == "right_line_count") {
				record.RightLineCount = std::move(value);
			} else if (name == "segment") {
				record.Segments.push_back(std::move(value));
			} else if (name == "group") {
				record.Groups.push_back(std::move(value));
			} else if (name == "move") {
				record.Moves.push_back(std::move(value));
			}
		}
		return record;
	}

	/// \brief Counts one exact token in the composition source.
	[[nodiscard]] auto occurrences(
		const std::string& aSource, const std::string_view aToken) -> std::size_t
	{
		auto count = std::size_t{ 0U };
		auto at    = aSource.find(aToken);
		while (at != std::string::npos) {
			++count;
			at = aSource.find(aToken, at + aToken.size());
		}
		return count;
	}
} // namespace

namespace {
	/// \brief Presses one choice of the Agent tab's pinned-revision card, as
	/// a reviewer does: the tab shown, the card asking, the choice in view.
	/// \return Empty once pressed; otherwise what stood in the way.
	[[nodiscard]] auto press_tab_card(qt::workbench_window& aWindow, const core::agent_continuation aChoice) -> std::string
	{
		aWindow.tray_tabs()->setCurrentIndex(2);
		QApplication::processEvents();
		auto* const tab    = aWindow.agent_tab();
		const auto  goOn   = aChoice == core::agent_continuation::continue_against_old_revision;
		auto* const choice = goOn ? tab->banner_first_button() : tab->banner_second_button();
		const auto  words  = choice->text();
		if (tab->state() != qt::agent_tab_state::head_moved || !choice->isVisibleTo(tab) || !choice->isEnabled()
			|| (goOn ? !words.startsWith(QStringLiteral("Continue at ")) : words != QStringLiteral("New session"))) {
			const auto* const setup = tab->setup_view();
			return "state=" + std::to_string(static_cast<int>(tab->state())) + " shown=" + std::to_string(choice->isVisibleTo(tab)) + " enabled=" + std::to_string(choice->isEnabled())
				+ " words=" + words.toStdString() + " setup=" + (setup != nullptr && setup->needed() ? setup->step_text().left(80).toStdString() : std::string{ "none" });
		}
		choice->click();
		QApplication::processEvents();
		return { };
	}

	/// \brief The opt-in installed-Claude course; see `main`.
	[[nodiscard]] auto live_claude_course(const char* const aClaude) -> int
	{
		auto       data = QTemporaryDir{ };
		const auto root = data.isValid() ? e2e::private_data_root(data) : std::nullopt;
		if (!root) {
			return EXIT_FAILURE;
		}
		// Claude added in the agent setup, as a reviewer adds it, so the Agent
		// tab's turns continue one native session.
		{
			auto preferences        = application::agent_setup_preferences{ };
			preferences.AgentsMoved = true;
			auto entry              = core::agent_entry{ };
			entry.Id                = 1U;
			entry.Name              = "Claude Code";
			entry.Protocol          = core::agent_protocol::claude_stream_json;
			entry.Program           = aClaude;
			entry.Identity          = std::string(32U, 'c');
			preferences.Agents.push_back(std::move(entry));
			preferences.PreferredAgent = 1U;
			if (!adapters::sqlite::make_agent_setup_store(*root)->store(preferences)) {
				return EXIT_FAILURE;
			}
		}
		std::unique_ptr<app::github_application> application;
		auto                                     terminal = false;
		auto                                     startup  = app::detail::github_application_fixture_access::start(
			app::detail::github_public_path_fixture::nested_folders_v1,
			{ .ApplicationDataRoot = root, .ClaudeAgentExecutable = std::filesystem::path{ aClaude } },
			[&](auto aResult) {
				terminal = true;
				if (aResult) {
					application = std::move(*aResult);
				}
			});
		const auto minutes = [](const int aMinutes) { return std::chrono::milliseconds{ aMinutes * 60'000 }; };
		if (!e2e::wait_until_plain([&] { return terminal && startup && startup->is_quiescent(); }, minutes(1)) || !application) {
			std::cerr << "live-claude: startup\n";
			return EXIT_FAILURE;
		}
		application->show();
		auto& window = application->window();
		window.resize(1'280, 860);
		window.github_connect_action()->trigger();
		if (!e2e::wait_until_plain([&] { return window.github_open_action()->isEnabled(); }, minutes(1))) {
			return fail(*application, "live-connect");
		}
		window.home_open_bar()->setText(QStringLiteral("bpr-fixtures/nested-folders#21"));
		window.home_open_action()->trigger();
		auto* const panel = window.agent_panel();
		if (!e2e::wait_until_plain([&] { return window.files_drawer()->contents_view()->model()->rowCount() >= 5 && panel->profile_selector()->count() > 0; }, minutes(1))) {
			return fail(*application, "live-open");
		}
		const auto claude = panel->profile_selector()->findData(QVariant::fromValue<qulonglong>(core::entry_profile_id(core::agent_protocol::claude_stream_json, 1U).value()));
		if (claude < 0) {
			return fail(*application, "live-claude-offered");
		}
		panel->profile_selector()->setCurrentIndex(claude);
		auto* const tab = window.agent_tab();
		// The cheapest model the installed Claude offers, so the course costs
		// cents; the rules under test do not depend on the model.
		static_cast<void>(tab->run_slash_command(QStringLiteral("/model haiku")));
		auto* const files = window.files_drawer()->contents_view();
		files->selectionModel()->setCurrentIndex(files->model()->index(0, 0), QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
		window.choose_modality(qt::review_modality::review);
		auto* const surface = window.comparison_surface();
		if (!e2e::wait_until_plain([&] { return surface->current_result() != nullptr && !window.showing_overview(); }, minutes(1))) {
			return fail(*application, "live-file-open");
		}
		const auto open = window.files_drawer()->contents_view()->model()->index(0, 0).data().toString();
		window.tray_tabs()->setCurrentIndex(2);
		QApplication::processEvents();
		auto       costs  = std::vector<std::optional<core::agent_cost>>{ };
		const auto answer = [&](const std::function<void()>& aSend, const std::string_view aStep) -> bool {
			// The previous run has finished cleaning up before the next send.
			static_cast<void>(e2e::wait_until_plain([&] { return app::detail::github_application_fixture_access::agent_invocation_evidence(*application).Quiescent; }, minutes(2)));
			const auto before = tab->turn_count();
			aSend();
			if (!e2e::wait_until_plain([&] { return tab->turn_count() == before + 1U || tab->send_refusal() != core::agent_send_refusal::none; }, minutes(1))
				|| tab->send_refusal() != core::agent_send_refusal::none) {
				std::cout << "live-claude " << aStep << ": not started refusal=\"" << tab->send_refusal_text().toStdString() << "\" panel=\"" << panel->status_text().toStdString() << "\" state=" << static_cast<int>(tab->state()) << '\n'
						  << std::flush;
				return false;
			}
			const auto done = e2e::wait_until_plain(
				[&] {
					return tab->turn_count() == before + 1U && tab->state() != qt::agent_tab_state::working && tab->turn_outcome(before).has_value();
				},
				minutes(10));
			costs.push_back(panel->last_turn_cost());
			std::cout << "live-claude " << aStep << ": outcome=" << (tab->turn_outcome(before) ? core::stable_name(*tab->turn_outcome(before)) : std::string_view{ "none" }) << " footer=\"" << tab->turn_footer(before).toStdString()
					  << "\" reported=" << panel->last_reported_cost().toStdString() << " session=\"" << (tab->session_cost() ? core::agent_cost_words(*tab->session_cost()) : std::string{ }) << "\"" << '\n'
					  << std::flush;
			return done && tab->turn_outcome(before) == core::agent_turn_outcome::answered;
		};
		if (!answer([&] { tab->send_prompt(QStringLiteral("Review this pull request")); }, "review")) {
			return fail(*application, "live-review", tab->turn_answer(0U).left(400).toStdString());
		}
		// AC03: the answer discusses more than the open file.
		auto named = QStringList{ };
		for (int row = 0; row < files->model()->rowCount(); ++row) {
			const auto path = files->model()->index(row, 0).data().toString();
			const auto name = path.section(QLatin1Char{ '/' }, -1);
			if (path != open && (tab->turn_answer(0U).contains(path) || tab->turn_answer(0U).contains(name))) {
				named << path;
			}
		}
		std::cout << "live-claude open=" << open.toStdString() << " other-files-discussed=" << named.size() << " (" << named.join(QStringLiteral(", ")).toStdString() << ")\n";
		std::cout << "live-claude answer-head: " << tab->turn_answer(0U).left(600).toStdString() << "\n";
		auto* const composer = window.agent_tab()->question_editor();
		const auto  typed    = [&](const QString& aWords) {
			return [&, aWords] {
				composer->setPlainText(aWords);
				auto press = QKeyEvent{ QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier, QStringLiteral("\r") };
				QApplication::sendEvent(composer, &press);
			};
		};
		if (!answer(typed(QStringLiteral("In one sentence: which changed file carries the most risk?")), "second") || !answer(typed(QStringLiteral("Reply with the single word: done")), "third")) {
			return fail(*application, "live-followups");
		}
		auto sum   = core::agent_cost{ 0U };
		auto every = true;
		for (const auto& cost : costs) {
			every = every && cost.has_value();
			sum += cost.value_or(0U);
		}
		const auto native = app::detail::github_application_fixture_access::agent_invocation_evidence(*application);
		std::cout << "live-claude native: process-starts=" << native.Statistics.ProcessStarts << " workspace-starts=" << native.Statistics.WorkspaceStarts << '\n';
		std::cout << "live-claude turn-costs=";
		for (const auto& cost : costs) {
			std::cout << (cost ? std::to_string(*cost) : std::string{ "none" }) << ' ';
		}
		std::cout << "sum=" << sum << " session-total=" << (tab->session_cost() ? std::to_string(*tab->session_cost()) : std::string{ "none" }) << " session-words=\"" << (tab->session_cost() ? core::agent_cost_words(*tab->session_cost()) : std::string{ }) << "\"\n";
		const auto passed = every && tab->session_cost() == sum && named.size() >= 2;
		if (!shutdown(*application)) {
			return EXIT_FAILURE;
		}
		std::cout << (passed ? "agent-chat-live-claude:pass\n" : "agent-chat-live-claude:fail\n");
		return passed ? EXIT_SUCCESS : EXIT_FAILURE;
	}

	/// \brief [[BPR-1995]], RFC-BPR-0100 AC03. The opt-in installed-agent
	/// course for the whole tour's chat: Draft the tour on a fixture pull
	/// request, accept it, then five fixed change requests, each sent once in
	/// the tour's chat. Each must come back in its first answer as a revision:
	/// a card in the chat with parts waiting. Each revision is discarded from
	/// its card, so every request meets the same tour.
	[[nodiscard]] auto live_tour_requests_course(const char* const aClaude, const std::string& aModel, const bool aFlagMove) -> int
	{
		auto       data = QTemporaryDir{ };
		const auto root = data.isValid() ? e2e::private_data_root(data) : std::nullopt;
		if (!root) {
			return EXIT_FAILURE;
		}
		{
			auto preferences        = application::agent_setup_preferences{ };
			preferences.AgentsMoved = true;
			auto entry              = core::agent_entry{ };
			entry.Id                = 1U;
			entry.Name              = "Claude Code";
			entry.Protocol          = core::agent_protocol::claude_stream_json;
			entry.Program           = aClaude;
			entry.Model             = aModel;
			entry.Identity          = std::string(32U, 'c');
			preferences.Agents.push_back(std::move(entry));
			preferences.PreferredAgent = 1U;
			if (!adapters::sqlite::make_agent_setup_store(*root)->store(preferences)) {
				return EXIT_FAILURE;
			}
		}
		std::unique_ptr<app::github_application> application;
		auto                                     terminal = false;
		auto                                     startup  = app::detail::github_application_fixture_access::start(
			aFlagMove ? app::detail::github_public_path_fixture::flag_move_v1 : app::detail::github_public_path_fixture::nested_folders_v1,
			{ .ApplicationDataRoot = root, .ClaudeAgentExecutable = std::filesystem::path{ aClaude } },
			[&](auto aResult) {
				terminal = true;
				if (aResult) {
					application = std::move(*aResult);
				}
			});
		const auto minutes = [](const int aMinutes) { return std::chrono::milliseconds{ aMinutes * 60'000 }; };
		if (!e2e::wait_until_plain([&] { return terminal && startup && startup->is_quiescent(); }, minutes(1)) || !application) {
			std::cerr << "live-tour-requests: startup\n";
			return EXIT_FAILURE;
		}
		application->show();
		auto& window = application->window();
		window.resize(1'440, 900);
		window.github_connect_action()->trigger();
		if (!e2e::wait_until_plain([&] { return window.github_open_action()->isEnabled(); }, minutes(1))) {
			return fail(*application, "live-tour-connect");
		}
		window.home_open_bar()->setText(aFlagMove ? QStringLiteral("bpr-fixtures/flag-move#41") : QStringLiteral("bpr-fixtures/nested-folders#21"));
		window.home_open_action()->trigger();
		auto* const panel = window.agent_panel();
		if (!e2e::wait_until_plain([&] { return window.files_drawer()->contents_view()->model()->rowCount() >= 5 && panel->profile_selector()->count() > 0; }, minutes(1))) {
			return fail(*application, "live-tour-open");
		}
		// RFC-BPR-0133. The tour is written in its own tab; the fixture's
		// account opened this pull request.
		window.open_tour_tab();
		if (!e2e::wait_until_plain([&] { return window.tour_tab_shown(); }, minutes(1))) {
			return fail(*application, "live-tour-tab");
		}
		auto* const editor = window.tour_editor();
		auto* const chat   = editor->side_chat();
		auto* const tour   = editor->tour_agent();
		if (!e2e::wait_until_plain([&] { return editor->shown().Draft && !editor->shown().Loading && tour->draft_button()->isEnabled(); }, minutes(2))) {
			return fail(*application, "live-tour-ready");
		}
		const auto idle = [&] { return app::detail::github_application_fixture_access::agent_invocation_evidence(*application).Quiescent; };
		// The fixture tour: drafted by the installed agent, accepted whole.
		tour->draft_button()->click();
		if (!e2e::wait_until_plain([&] { const auto& runs = tour->session().Runs; return !runs.empty() && runs.back().Request == core::tour_agent_request::draft_tour && runs.back().State != core::tour_agent_run_state::running; }, minutes(15))
			|| tour->session().Runs.back().State != core::tour_agent_run_state::answered) {
			return fail(*application, "live-tour-draft", tour->transcript_text().toStdString());
		}
		static_cast<void>(e2e::wait_until_plain(idle, minutes(2)));
		if (tour->accept_all_button()->isVisible()) {
			tour->accept_all_button()->click();
		}
		if (!e2e::wait_until_plain([&] { return editor->shown().Draft && editor->shown().Draft->Stops.size() >= 3U && !editor->shown().Saving; }, minutes(1))) {
			return fail(*application, "live-tour-accepted", std::to_string(editor->shown().Draft ? editor->shown().Draft->Stops.size() : 0U));
		}
		std::cout << "live-tour-requests fixture: stops=" << editor->shown().Draft->Stops.size() << " model=" << aModel << '\n'
				  << std::flush;
		// [[BPR-1996]], RFC-BPR-0100 AC08. The drafted tour of the flag-move
		// pull request, written out whole for the owner to judge.
		if (aFlagMove) {
			const auto& drafted = *editor->shown().Draft;
			auto        text    = "# Drafted tour of bpr-fixtures/flag-move#41 (" + aModel + ")\n";
			for (std::size_t index = 0U; index < drafted.Stops.size(); ++index) {
				const auto& stop   = drafted.Stops[index];
				const auto& source = stop.Mapped ? stop.Mapped : stop.Original;
				text += "\n## Stop " + std::to_string(index + 1U) + ": " + stop.Title;
				if (source) {
					text += " (" + source->Path + ", lines " + std::to_string(source->First.Line + 1U) + " to " + std::to_string(source->Last.Line + 1U) + ")";
				} else if (stop.Destination) {
					text += " (" + stop.Destination->Path + ", lines " + std::to_string(stop.Destination->FirstLine + 1U) + " to " + std::to_string(stop.Destination->LastLine + 1U) + ")";
				}
				text += "\n\n" + stop.Body + "\n";
			}
			std::cout << text << '\n'
					  << std::flush;
			if (qEnvironmentVariableIsSet("BPR_LIVE_TOUR_DRAFT_OUT")) {
				auto out = std::ofstream{ qEnvironmentVariable("BPR_LIVE_TOUR_DRAFT_OUT").toStdString() };
				out << text;
			}
			if (!shutdown(*application)) {
				return EXIT_FAILURE;
			}
			std::cout << "agent-chat-live-tour-draft-flag-move:done\n";
			return EXIT_SUCCESS;
		}
		editor->open_side_chat(core::tour_thread{ });
		const auto requests = std::array{
			QStringLiteral("Remove the last stop."),
			QStringLiteral("Reverse the order of the stops."),
			QStringLiteral("Rewrite the Problem in one sentence."),
			QStringLiteral("Make the first stop's explanation half as long."),
			QStringLiteral("Add a stop on the test that covers this change."),
		};
		auto carded = 0;
		for (const auto& request : requests) {
			static_cast<void>(e2e::wait_until_plain(idle, minutes(2)));
			const auto before = tour->session().Runs.size();
			chat->composer()->setPlainText(request);
			chat->send_button()->click();
			const auto ended = e2e::wait_until_plain(
				[&] {
					const auto& runs = tour->session().Runs;
					return runs.size() > before && runs.back().Request == core::tour_agent_request::ask && runs.back().State != core::tour_agent_run_state::running;
				},
				minutes(15));
			QApplication::processEvents();
			const auto* const run  = ended ? &tour->session().Runs.back() : nullptr;
			const auto        card = run != nullptr && chat->revision_card() != nullptr && chat->revision_discard() != nullptr;
			std::cout << "live-tour-requests \"" << request.toStdString() << "\": state=" << (run ? static_cast<int>(run->State) : -1) << " card=" << card
					  << " parts=\"" << (chat->revision_operations() ? chat->revision_operations()->text().replace(QLatin1Char('\n'), QStringLiteral(" | ")).toStdString() : std::string{ }) << "\""
					  << " refused=" << (run ? run->Proposed.Refused.size() : 0U) << " link=" << (chat->unchanged_line() != nullptr) << " reply=\"" << (run ? QString::fromStdString(run->Reply).left(200).replace(QLatin1Char('\n'), QLatin1Char(' ')).toStdString() : std::string{ }) << "\"" << '\n'
					  << std::flush;
			if (card) {
				++carded;
				chat->revision_discard()->click();
				QApplication::processEvents();
			}
		}
		if (!shutdown(*application)) {
			return EXIT_FAILURE;
		}
		std::cout << "live-tour-requests carded=" << carded << "/" << requests.size() << '\n';
		const auto passed = carded == static_cast<int>(requests.size());
		std::cout << (passed ? "agent-chat-live-tour-requests:pass\n" : "agent-chat-live-tour-requests:fail\n");
		return passed ? EXIT_SUCCESS : EXIT_FAILURE;
	}

	/// [[BPR-2004]], [[BPR-2005]], RFC-BPR-0103 AC02, AC03, AC05, AC06. The
	/// Agent tab's turn on a scripted Claude replaying the installed runtime's
	/// own frames: three background helpers, a message's result while they
	/// run, then the parts of the turn that answer them. `aUnfinished`: the
	/// runtime ends after that first result, with two helpers out.
	[[nodiscard]] auto helpers_course(const char* const aClaude, const bool aUnfinished) -> int
	{
		const auto marker = std::string{ aUnfinished ? "agent-chat-helpers-unfinished" : "agent-chat-helpers" };
		auto       data   = QTemporaryDir{ };
		const auto root   = data.isValid() ? e2e::private_data_root(data) : std::nullopt;
		if (!root) {
			return EXIT_FAILURE;
		}
		{
			auto preferences        = application::agent_setup_preferences{ };
			preferences.AgentsMoved = true;
			auto entry              = core::agent_entry{ };
			entry.Id                = 1U;
			entry.Name              = "Claude Code";
			entry.Protocol          = core::agent_protocol::claude_stream_json;
			entry.Program           = aClaude;
			entry.Identity          = std::string(32U, 'c');
			preferences.Agents.push_back(std::move(entry));
			preferences.PreferredAgent = 1U;
			if (!adapters::sqlite::make_agent_setup_store(*root)->store(preferences)) {
				return EXIT_FAILURE;
			}
		}
		std::unique_ptr<app::github_application> application;
		auto                                     terminal = false;
		auto                                     startup  = app::detail::github_application_fixture_access::start(
			app::detail::github_public_path_fixture::nested_folders_v1,
			{ .ApplicationDataRoot = root, .ClaudeAgentExecutable = std::filesystem::path{ aClaude } },
			[&](auto aResult) {
				terminal = true;
				if (aResult) {
					application = std::move(*aResult);
				}
			});
		const auto seconds = [](const int aSeconds) { return std::chrono::milliseconds{ aSeconds * 1'000 }; };
		if (!e2e::wait_until_plain([&] { return terminal && startup && startup->is_quiescent(); }, seconds(60)) || !application) {
			return EXIT_FAILURE;
		}
		application->show();
		auto& window = application->window();
		window.resize(1'280, 860);
		window.github_connect_action()->trigger();
		if (!e2e::wait_until_plain([&] { return window.github_open_action()->isEnabled(); }, seconds(60))) {
			return fail(*application, "helpers-connect");
		}
		window.home_open_bar()->setText(QStringLiteral("bpr-fixtures/nested-folders#21"));
		window.home_open_action()->trigger();
		auto* const panel = window.agent_panel();
		if (!e2e::wait_until_plain([&] { return window.files_drawer()->contents_view()->model()->rowCount() >= 5 && panel->profile_selector()->count() > 0; }, seconds(60))) {
			return fail(*application, "helpers-open");
		}
		const auto claude = panel->profile_selector()->findData(QVariant::fromValue<qulonglong>(core::entry_profile_id(core::agent_protocol::claude_stream_json, 1U).value()));
		if (claude < 0) {
			return fail(*application, "helpers-offered");
		}
		panel->profile_selector()->setCurrentIndex(claude);
		auto* const files = window.files_drawer()->contents_view();
		files->selectionModel()->setCurrentIndex(files->model()->index(0, 0), QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
		window.choose_modality(qt::review_modality::review);
		window.tray_tabs()->setCurrentIndex(2);
		auto* const tab = window.agent_tab();
		// The saved conversation loads first; a send before it is refused.
		static_cast<void>(e2e::wait_until_plain([&] { return app::detail::github_application_fixture_access::agent_invocation_evidence(*application).Quiescent; }, seconds(60)));
		if (!e2e::wait_until_plain(
				[&] {
					if (tab->turn_count() == 0U && tab->state() != qt::agent_tab_state::working) {
						tab->send_prompt(QStringLiteral("Review this pull request"));
					}
					return tab->turn_count() == 1U;
				},
				seconds(30))) {
			return fail(*application, "helpers-sent", tab->send_refusal_text().toStdString());
		}
		// While it runs: the rows, and the line naming what it does.
		auto       most       = 0;
		auto       waiting    = false;
		auto       reading    = false;
		auto       lastActive = false;
		auto       midRows    = QStringList{ };
		const auto done       = e2e::wait_until_plain(
			[&] {
				if (auto* const block = tab->turn_activity(0U); block != nullptr && block->live()) {
					if (block->helper_rows() > most) {
						most = block->helper_rows();
						// For a look at the running block: BPR_HELPERS_RENDER names a folder.
						if (const auto folder = qEnvironmentVariable("BPR_HELPERS_RENDER"); !folder.isEmpty() && most == 3) {
							static_cast<void>(window.grab().save(folder + QStringLiteral("/agent-helpers-running.png")));
						}
						midRows.clear();
						for (int row = 0; row < block->helper_rows(); ++row) {
							midRows << block->helper_row_text(row);
						}
					}
					const auto line = tab->turn_footer(0U);
					waiting         = waiting || line.contains(QStringLiteral("is waiting on 2 helpers"));
					reading         = reading || line.contains(QStringLiteral("is reading a.txt"));
					lastActive      = lastActive || line.contains(QStringLiteral("last activity"));
				}
				return tab->state() != qt::agent_tab_state::working && tab->turn_outcome(0U).has_value();
			},
			seconds(90));
		auto* const block  = tab->turn_activity(0U);
		const auto  answer = tab->turn_answer(0U);
		if (const auto folder = qEnvironmentVariable("BPR_HELPERS_RENDER"); !folder.isEmpty() && block != nullptr) {
			block->summary_button()->click();
			QApplication::processEvents();
			static_cast<void>(window.grab().save(folder + (aUnfinished ? QStringLiteral("/agent-helpers-unfinished.png") : QStringLiteral("/agent-helpers-ended.png"))));
		}
		const auto outcome = tab->turn_outcome(0U);
		std::cout << marker << ": turns=" << tab->turn_count() << " outcome=" << (outcome ? core::stable_name(*outcome) : std::string_view{ "none" }) << " most-rows=" << most << " waiting-line=" << waiting
				  << " last-activity=" << lastActive << " footer=\"" << tab->turn_footer(0U).toStdString() << "\" summary=\"" << (block != nullptr ? block->summary_text().toStdString() : std::string{ }) << "\"\n";
		for (const auto& row : midRows) {
			std::cout << marker << " row: " << row.toStdString() << '\n';
		}
		std::cout << marker << " answer: " << answer.left(1200).toStdString() << "\n";
		auto passed = done && tab->turn_count() == 1U && most == 3 && lastActive;
		if (aUnfinished) {
			// AC03. An error that names the unfinished helpers and keeps what arrived.
			passed = passed && outcome && *outcome != core::agent_turn_outcome::answered && answer.contains(QStringLiteral("I started three reviewers")) && answer.contains(QStringLiteral("stopped before its 2 remaining helpers finished"))
				&& answer.contains(QStringLiteral("Count lines in b.txt")) && answer.contains(QStringLiteral("Count lines in c.txt")) && answer.contains(QStringLiteral("What arrived is kept"));
		} else {
			// AC02. One turn, the closing message in it, one duration and one cost.
			passed = passed && outcome == core::agent_turn_outcome::answered && waiting && answer.contains(QStringLiteral("I started three reviewers")) && answer.contains(QStringLiteral("a.txt: 25 lines | b.txt: 23 lines | c.txt: 31 lines"))
				&& panel->last_reported_cost() == QStringLiteral("0.016330895") && block != nullptr && block->summary_text().contains(QStringLiteral("3 helpers")) && tab->turn_footer(0U).count(QStringLiteral("answered in")) == 1;
		}
		if (!shutdown(*application)) {
			return EXIT_FAILURE;
		}
		std::cout << marker << (passed ? ":pass\n" : ":fail\n");
		return passed ? EXIT_SUCCESS : EXIT_FAILURE;
	}

	/// [[BPR-2261]], AC2, AC3. The owner's build-68 turn: a scripted Claude
	/// replays the installed runtime's frames for three background helpers,
	/// writes its last part's message as a review report and stops after that
	/// part's result, with every helper ended and the last report back
	/// unanswered. The turn is held; the app quits while it is; reopened on
	/// the same profile, the turn is answered, with its report card, and its
	/// narration and report are separate paragraphs.
	[[nodiscard]] auto held_turn_course(const char* const aClaude) -> int
	{
		const auto marker = std::string{ "agent-chat-held-turn" };
		auto       data   = QTemporaryDir{ };
		const auto root   = data.isValid() ? e2e::private_data_root(data) : std::nullopt;
		if (!root) {
			return EXIT_FAILURE;
		}
		{
			auto preferences        = application::agent_setup_preferences{ };
			preferences.AgentsMoved = true;
			auto entry              = core::agent_entry{ };
			entry.Id                = 1U;
			entry.Name              = "Claude Code";
			entry.Protocol          = core::agent_protocol::claude_stream_json;
			entry.Program           = aClaude;
			entry.Identity          = std::string(32U, 'c');
			preferences.Agents.push_back(std::move(entry));
			preferences.PreferredAgent = 1U;
			if (!adapters::sqlite::make_agent_setup_store(*root)->store(preferences)) {
				return EXIT_FAILURE;
			}
		}
		const auto seconds = [](const int aSeconds) { return std::chrono::milliseconds{ aSeconds * 1'000 }; };
		// One window on the profile: started, connected, the pull request open
		// on the Agent tab with the scripted Claude chosen.
		const auto open = [&](std::unique_ptr<app::github_application>& aApplication, const std::string_view aStage) -> bool {
			auto terminal = false;
			auto startup  = app::detail::github_application_fixture_access::start(
				app::detail::github_public_path_fixture::nested_folders_v1,
				{ .ApplicationDataRoot = root, .ClaudeAgentExecutable = std::filesystem::path{ aClaude } },
				[&](auto aResult) {
					terminal = true;
					if (aResult) {
						aApplication = std::move(*aResult);
					}
				});
			if (!e2e::wait_until_plain([&] { return terminal && startup && startup->is_quiescent(); }, seconds(60)) || !aApplication) {
				std::cerr << marker << " failure:" << aStage << "-start\n";
				return false;
			}
			aApplication->show();
			auto& window = aApplication->window();
			window.resize(1'280, 860);
			window.github_connect_action()->trigger();
			if (!e2e::wait_until_plain([&] { return window.github_open_action()->isEnabled(); }, seconds(60))) {
				std::cerr << marker << " failure:" << aStage << "-connect\n";
				return false;
			}
			window.home_open_bar()->setText(QStringLiteral("bpr-fixtures/nested-folders#21"));
			window.home_open_action()->trigger();
			auto* const panel = window.agent_panel();
			if (!e2e::wait_until_plain([&] { return window.files_drawer()->contents_view()->model()->rowCount() >= 5 && panel->profile_selector()->count() > 0; }, seconds(60))) {
				std::cerr << marker << " failure:" << aStage << "-open\n";
				return false;
			}
			const auto claude = panel->profile_selector()->findData(QVariant::fromValue<qulonglong>(core::entry_profile_id(core::agent_protocol::claude_stream_json, 1U).value()));
			if (claude < 0) {
				std::cerr << marker << " failure:" << aStage << "-offered\n";
				return false;
			}
			panel->profile_selector()->setCurrentIndex(claude);
			auto* const files = window.files_drawer()->contents_view();
			files->selectionModel()->setCurrentIndex(files->model()->index(0, 0), QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
			window.choose_modality(qt::review_modality::review);
			window.tray_tabs()->setCurrentIndex(2);
			static_cast<void>(e2e::wait_until_plain([&] { return app::detail::github_application_fixture_access::agent_invocation_evidence(*aApplication).Quiescent; }, seconds(60)));
			return true;
		};

		auto first = std::unique_ptr<app::github_application>{ };
		if (!open(first, "first")) {
			if (first) {
				static_cast<void>(shutdown(*first));
			}
			return EXIT_FAILURE;
		}
		auto* tab = first->window().agent_tab();
		if (!e2e::wait_until_plain(
				[&] {
					if (tab->turn_count() == 0U && tab->state() != qt::agent_tab_state::working) {
						tab->send_prompt(QStringLiteral("Review this pull request"));
					}
					return tab->turn_count() == 1U;
				},
				seconds(30))) {
			return fail(*first, "held-sent", tab->send_refusal_text().toStdString());
		}
		// Held: the report is shown, every helper has ended, and the turn
		// still runs, finishing.
		const auto held       = e2e::wait_until_plain([&] { return tab->state() == qt::agent_tab_state::working && tab->turn_answer(0U).contains(QStringLiteral("# Review of the line counts")) && tab->turn_footer(0U).contains(QStringLiteral("is finishing")); }, seconds(60));
		const auto liveFooter = tab->turn_footer(0U);
		const auto stillHeld  = tab->state() == qt::agent_tab_state::working;
		if (!held) {
			return fail(*first, "held-not-held", liveFooter.toStdString());
		}
		if (!shutdown(*first)) {
			return EXIT_FAILURE;
		}
		first.reset();

		// Reopened on the same profile.
		auto second = std::unique_ptr<app::github_application>{ };
		if (!open(second, "second")) {
			if (second) {
				static_cast<void>(shutdown(*second));
			}
			return EXIT_FAILURE;
		}
		tab                = second->window().agent_tab();
		const auto loaded  = e2e::wait_until_plain([&] { return tab->turn_count() == 1U && tab->turn_outcome(0U).has_value(); }, seconds(60));
		const auto outcome = loaded ? tab->turn_outcome(0U) : std::nullopt;
		const auto answer  = loaded ? tab->turn_answer(0U) : QString{ };
		auto*      card    = loaded ? tab->turn_report_card(0U) : nullptr;
		const auto footer  = loaded ? tab->turn_footer(0U) : QString{ };
		std::cout << marker << ": held-at-quit=" << stillHeld << " live=\"" << liveFooter.toStdString() << "\" restored=" << (outcome ? core::stable_name(*outcome) : std::string_view{ "none" }) << " card=" << (card != nullptr && card->isVisibleTo(&second->window()))
				  << " footer=\"" << footer.toStdString() << "\"\n";
		std::cout << marker << " answer: " << answer.left(1200).toStdString() << "\n";
		const auto passed = loaded && outcome == core::agent_turn_outcome::answered && card != nullptr && card->isVisibleTo(&second->window()) && answer.contains(QStringLiteral("I started three reviewers"))
			&& answer.contains(QStringLiteral("\n\n# Review of the line counts")) && !footer.contains(QStringLiteral("Stopped"));
		if (!shutdown(*second)) {
			return EXIT_FAILURE;
		}
		std::cout << marker << (passed ? ":pass\n" : ":fail\n");
		return passed ? EXIT_SUCCESS : EXIT_FAILURE;
	}

	/// \brief The setup-list course, from a window whose Settings already added
	/// "Fixture agent": the setup's Agent step follows Settings' list.
	[[nodiscard]] auto setup_list_course(app::github_application& aApplication, qt::workbench_window& aWindow) -> int
	{
		auto* const setup    = aWindow.agent_setup();
		auto* const programs = aWindow.agent_programs();
		const auto  shows    = [setup](const QString& aName) { return setup->step_text().contains(aName); };
		const auto  listed   = [programs](const QString& aName) {
			for (auto row = 0; row < programs->agent_list()->count(); ++row) {
				if (programs->agent_list()->item(row)->text().startsWith(aName + QStringLiteral(" \u2014"))) {
					return row;
				}
			}
			return -1;
		};
		// Set up agent…: the setup at its Agent step, the agents looked for.
		setup->begin(core::setup_step::agent);
		auto opened = wait_terms{ };
		if (!wait_until_reporting(opened, [&](wait_terms& aTerms) {
				QApplication::processEvents();
				if (!setup->projection().Detected && !setup->projection().Detecting) {
					if (auto* const find = setup->findChild<QPushButton*>(QStringLiteral("agentSetupFindAgents")); find != nullptr && find->isEnabled()) {
						find->click();
					}
				}
				return aTerms.require("agents-looked-for", setup->projection().Detected && !setup->projection().Detecting)
					&& aTerms.require("agent-step-open", setup->open_step() == core::setup_step::agent)
					&& aTerms.require("settings-agent-in-setup", shows(QStringLiteral("Fixture agent"))); }, extended_agent_budget)) {
			return fail(aApplication, "setup-list-added", opened.render());
		}
		// Added in Settings while the setup shows.
		programs->set_editor([](const core::agent_entry& aStart, QWidget*) -> std::optional<core::agent_entry> {
			auto entry = aStart;
			entry.Name = aStart.Name.empty() ? "Spare agent" : "Fixture agent edited";
			if (aStart.Name.empty()) {
				entry.Protocol = core::agent_protocol::claude_stream_json;
				entry.Program  = "/opt/spare/bin/claude-wrapper";
				entry.Preset.reset();
			}
			return entry;
		});
		programs->add_agent(std::nullopt);
		auto added = wait_terms{ };
		if (!wait_until_reporting(added, [&](wait_terms& aTerms) {
				// The setup names a program in the platform's own separators
				// ([[BPR-2215]]: Windows shows \opt\spare\bin\claude-wrapper).
				return aTerms.require("spare-in-settings", listed(QStringLiteral("Spare agent")) >= 0)
					&& aTerms.require("spare-in-setup", shows(QStringLiteral("Spare agent")) && shows(QDir::toNativeSeparators(QStringLiteral("/opt/spare/bin/claude-wrapper"))))
					&& aTerms.require("step-kept", setup->open_step() == core::setup_step::agent);
			})) {
			return fail(aApplication, "setup-list-second", added.render());
		}
		// Edited in Settings.
		programs->agent_list()->setCurrentRow(listed(QStringLiteral("Fixture agent")));
		programs->edit_button()->click();
		auto edited = wait_terms{ };
		if (!wait_until_reporting(edited, [&](wait_terms& aTerms) {
				return aTerms.require("edit-in-setup", shows(QStringLiteral("Fixture agent edited")));
			})) {
			return fail(aApplication, "setup-list-edited", edited.render());
		}
		// Removed in Settings.
		programs->agent_list()->setCurrentRow(listed(QStringLiteral("Spare agent")));
		programs->remove_button()->click();
		// [[BPR-2318]]. Remove asks first.
		if (programs->remove_question() == nullptr) {
			return fail(aApplication, "remove-asks", "Remove opened no question");
		}
		programs->remove_question()->accept();
		auto removed = wait_terms{ };
		if (!wait_until_reporting(removed, [&](wait_terms& aTerms) {
				return aTerms.require("spare-gone-from-settings", listed(QStringLiteral("Spare agent")) < 0)
					&& aTerms.require("spare-gone-from-setup", !shows(QStringLiteral("Spare agent")))
					&& aTerms.require("edited-kept", shows(QStringLiteral("Fixture agent edited")));
			})) {
			return fail(aApplication, "setup-list-removed", removed.render());
		}
		// The reverse: Custom agent… in the setup adds to Settings' list.
		setup->set_entry_editor([](const core::agent_entry& aStart, QWidget*) -> std::optional<core::agent_entry> {
			auto entry     = aStart;
			entry.Name     = "Wizard agent";
			entry.Protocol = core::agent_protocol::claude_stream_json;
			entry.Program  = "/opt/wizard/bin/claude-wrapper";
			return entry;
		});
		auto* const custom = setup->findChild<QPushButton*>(QStringLiteral("agentSetupCustomAgent"));
		if (custom == nullptr) {
			return fail(aApplication, "setup-list-custom-button");
		}
		custom->click();
		auto reverse = wait_terms{ };
		if (!wait_until_reporting(reverse, [&](wait_terms& aTerms) {
				return aTerms.require("wizard-agent-in-settings", listed(QStringLiteral("Wizard agent")) >= 0)
					&& aTerms.require("wizard-agent-in-setup", shows(QStringLiteral("Wizard agent")));
			})) {
			return fail(aApplication, "setup-list-reverse", reverse.render());
		}
		if (!shutdown(aApplication)) {
			return EXIT_FAILURE;
		}
		std::cout << "agent-chat-setup-list:pass\n";
		return EXIT_SUCCESS;
	}

	/// \brief The comparison the window settled on is the one a send asks.
	///
	/// \details Reported by the pinned-session implementer, 2026-11-24, and
	/// reproducible without a pinned conversation: after the head moved, the
	/// session runtime kept the comparison it was lent at the move while the
	/// window settled on another at the same head, and the next Agent tab
	/// turn was refused as `stale_or_mismatched_agent_context` or ended as
	/// `stale_result`. The head moves with the shipped refresh before any
	/// question was asked; once the window's comparison has settled, one
	/// plain send is answered by one process under that comparison.
	[[nodiscard]] auto head_move_send_course(
		app::github_application&     aApplication,
		qt::workbench_window&        aWindow,
		qt::side_chat_panel&         aChat,
		const std::function<bool()>& aChooseJsonl,
		const std::function<bool()>& aJsonlKept) -> int
	{
		using access     = app::detail::github_application_fixture_access;
		const auto first = access::agent_chat_evidence(aApplication).Observed;
		if (!first.has_value()) {
			return fail(aApplication, "head-move-first-binding");
		}
		aWindow.github_refresh_action()->trigger();
		const auto bindingText = [](const std::optional<core::agent_revision_binding>& aBinding) {
			return aBinding.has_value() ? std::to_string(aBinding->LeftEpoch.value()) + "/" + std::to_string(aBinding->RightEpoch.value()) : std::string{ "none" };
		};
		// The window's own comparison at the new head, resolved and shown,
		// with nothing of its epoch work or tab restoration still pending.
		const auto settled = [&](wait_terms& aTerms) {
			QApplication::processEvents();
			const auto chat     = access::agent_chat_evidence(aApplication);
			const auto identity = access::epoch_refresh_identity(aApplication);
			aTerms.note_identifier("window", bindingText(chat.Observed));
			aTerms.note_identifier("runtime", bindingText(chat.RuntimeObserved));
			return aTerms.require("head-moved", chat.Observed.has_value() && chat.Observed->HeadOid != first->HeadOid)
				&& aTerms.require("comparison-accepted", identity.AcceptedComparison.has_value())
				&& aTerms.require("comparison-observed",
								  identity.AcceptedComparison.has_value() && chat.Observed->LeftEpoch == identity.AcceptedComparison->Left.Identity.Epoch
									  && chat.Observed->RightEpoch == identity.AcceptedComparison->Right.Identity.Epoch)
				&& aTerms.require("comparison-settled", !identity.ComparisonPending && !identity.TabPending);
		};
		auto moved = wait_terms{ };
		if (!wait_until_reporting(moved, settled, extended_agent_budget)) {
			return fail(aApplication, "head-move-settled", moved.render());
		}
		// At the new head the reviewer compares the previous upload with the
		// latest: a comparison the window settles on that the runtime, left
		// to itself, would not choose.
		const auto  atMove   = access::agent_chat_evidence(aApplication).Observed;
		auto* const previous = aWindow.epoch_selectors()->previous_upload_action();
		if (previous == nullptr || !previous->isEnabled()) {
			return fail(aApplication, "head-move-previous-upload");
		}
		previous->trigger();
		auto chosen = wait_terms{ };
		if (!wait_until_reporting(
				chosen,
				[&](wait_terms& aTerms) {
					const auto now = access::agent_chat_evidence(aApplication).Observed;
					return settled(aTerms) && aTerms.require("comparison-chosen", now.has_value() && atMove.has_value() && now != atMove);
				},
				extended_agent_budget)) {
			return fail(aApplication, "head-move-comparison", chosen.render());
		}
		// The head moving cleared the workbench selection with the comparison
		// it belonged to: the reviewer points at a change again, as the
		// continued course does, before asking about it.
		auto* const files  = aWindow.files_drawer()->contents_view();
		auto        listed = wait_terms{ };
		if (!wait_until_reporting(
				listed,
				[files](wait_terms& aTerms) {
					QApplication::processEvents();
					return aTerms.require("files-listed", files->model()->rowCount() != 0);
				},
				extended_agent_budget)) {
			return fail(aApplication, "head-move-files", listed.render());
		}
		files->selectionModel()->clearCurrentIndex();
		QApplication::processEvents();
		files->selectionModel()->setCurrentIndex(files->model()->index(0, 0), QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
		auto* const surface   = aWindow.comparison_surface();
		auto        selection = wait_terms{ };
		if (!wait_until_reporting(
				selection,
				[&](wait_terms& aTerms) {
					QApplication::processEvents();
					if (!surface->selection().has_value() && surface->current_result() != nullptr) {
						static_cast<void>(surface->navigate_change(core::change_navigation_direction::next, core::change_navigation_policy::stop));
					}
					// The chat's earlier session is about the comparison before:
					// the reviewer starts a new one, which no question used.
					if (aChat.new_session_action() != nullptr && aChat.new_session_action()->isEnabled()) {
						aChat.new_session_action()->trigger();
					}
					return aTerms.require("comparison-shown", surface->current_result() != nullptr)
						&& aTerms.require("selection-present", surface->selection().has_value()) && settled(aTerms)
						&& aTerms.require("histories-settled", !aWindow.agent_tab()->ask_button()->property("conversationLoading").toBool())
						&& aTerms.require("ask-enabled", aWindow.agent_tab()->ask_button()->isEnabled());
				},
				extended_agent_budget)) {
			return fail(aApplication, "head-move-selection", selection.render());
		}
		if (!aJsonlKept() && !aChooseJsonl()) {
			return fail(aApplication, "head-move-agent-choice");
		}
		const auto asked = access::agent_chat_evidence(aApplication).Observed;
		aWindow.agent_tab()->question_editor()->setPlainText(QString::fromUtf8(chat_message.data(), static_cast<qsizetype>(chat_message.size())));
		QApplication::processEvents();
		// The Agent tab's own Send, as the reviewer presses it.
		aWindow.agent_tab()->ask_button()->click();
		QApplication::processEvents();
		auto answered = wait_terms{ };
		if (!wait_until_reporting(
				answered,
				[&](wait_terms& aTerms) {
					QApplication::processEvents();
					const auto invocation = access::agent_invocation_evidence(aApplication);
					const auto chat       = access::agent_chat_evidence(aApplication);
					aTerms.note("process", static_cast<std::uint64_t>(invocation.Statistics.ProcessStarts));
					aTerms.note_identifier("panel", chat.AgentPanelStatusText);
					aTerms.note_identifier("window", bindingText(chat.Observed));
					aTerms.note_identifier("runtime", bindingText(chat.RuntimeObserved));
					return aTerms.require("not-refused", chat.Statistics.Refusals == 0U)
						&& aTerms.require("run-quiescent", invocation.Quiescent && invocation.Statistics.ProcessStarts == 1U)
						&& aTerms.require("reply-delivered", chat.Statistics.Replies == 1U);
				},
				extended_agent_budget)) {
			return fail(aApplication, "head-move-send", answered.render());
		}
		const auto after      = access::agent_chat_evidence(aApplication);
		const auto invocation = access::agent_invocation_evidence(aApplication);
		// One turn, admitted under the window's settled comparison at the new
		// head and answered, with no refusal and no stale ending on the way.
		const auto passed = invocation.Statistics.ProcessStarts == 1U && after.Statistics.Turns == 1U && after.Statistics.Replies == 1U
			&& after.Statistics.Refusals == 0U && after.Session.has_value() && asked.has_value() && after.Session->Binding == *asked
			&& after.RuntimeObserved == asked && after.AgentPanelStatusText.find("stale") == std::string::npos;
		if (!passed) {
			std::cerr << "agent-chat-head-move-send-evidence: session=" << bindingText(after.Session ? std::optional{ after.Session->Binding } : std::nullopt)
					  << " asked=" << bindingText(asked) << " runtime=" << bindingText(after.RuntimeObserved) << " panel=" << after.AgentPanelStatusText << '\n';
		}
		if (!shutdown(aApplication) || !passed) {
			return EXIT_FAILURE;
		}
		std::cout << "agent-chat-head-move-send:pass\n";
		return EXIT_SUCCESS;
	}
} // namespace

auto main(int argc, char** argv) -> int
{
	QApplication qtApplication{ argc, argv };
	QApplication::setQuitOnLastWindowClosed(false);
	if (argc != 3) {
		return EXIT_FAILURE;
	}
	const auto course = std::string_view{ argv[1] };
	// [[BPR-2002]] AC03, [[BPR-1999]] AC05. Opt-in, never registered with
	// ctest: an installed Claude Code (argv[2]) answers three turns in one
	// native session about a fixture pull request of 17 changed files, with
	// one file open. It spends the owner's Claude account, so only an
	// explicit run of `live-claude` reaches it.
	if (course == "live-claude") {
		return live_claude_course(argv[2]);
	}
	// [[BPR-1995]], RFC-BPR-0100 AC03. Opt-in, never registered with ctest;
	// spends the owner's Claude account. BPR_LIVE_TOUR_MODEL names the model
	// (sonnet when unset).
	if (course == "live-tour-requests") {
		return live_tour_requests_course(argv[2], qEnvironmentVariableIsSet("BPR_LIVE_TOUR_MODEL") ? qEnvironmentVariable("BPR_LIVE_TOUR_MODEL").toStdString() : std::string{ "sonnet" }, false);
	}
	// [[BPR-1996]], RFC-BPR-0100 AC08. Opt-in: the installed agent drafts a
	// tour of the flag-move fixture; BPR_LIVE_TOUR_DRAFT_OUT names a file
	// the drafted tour is written to, for the owner's judgement.
	if (course == "live-tour-draft-flag-move") {
		return live_tour_requests_course(argv[2], qEnvironmentVariableIsSet("BPR_LIVE_TOUR_MODEL") ? qEnvironmentVariable("BPR_LIVE_TOUR_MODEL").toStdString() : std::string{ "sonnet" }, true);
	}
	if (course == "helpers" || course == "helpers-unfinished") {
		return helpers_course(argv[2], course == "helpers-unfinished");
	}
	if (course == "held-turn") {
		return held_turn_course(argv[2]);
	}
	if (
		course != "positive" && course != "stale" && course != "continued"
		&& course != "anchored-continuation" && course != "construction-cut" && course != "conversation"
		&& course != "custom-agent" && course != "custom-agent-refused" && course != "subject" && course != "setup-list"
		&& course != "head-move-send") {
		return EXIT_FAILURE;
	}
	// The pinned-session implementer's report, 2026-11-24: after the head
	// moves, the first send from a conversation never used asks the agent
	// about the comparison the window settled on, and is answered.
	const auto headMoveSend = course == "head-move-send";
	// The two courses that take `continue_against_old_revision` to a further
	// turn. They differ in when that turn is sent, and in when Review is
	// entered: the anchored course before the head moves, the continued
	// course after the reviewer chose to continue.
	const auto continuing
		= course == "continued" || course == "anchored-continuation";
	const auto anchored = course == "anchored-continuation";
	// [[BPR-1817]]. The course whose only agent is one the reviewer added.
	// Re-review N2 (2026-11-11): its Codex configuration is the one under a
	// home of the course's own, which composes with BetterPullReview's grant
	// (custom-agent) or has a permissions profile of its own, which refuses
	// it (custom-agent-refused). The launch's arguments say which.
	const auto setupList    = course == "setup-list";
	const auto custom       = course == "custom-agent" || course == "custom-agent-refused" || setupList;
	const auto grantRefused = course == "custom-agent-refused";
	auto       data         = QTemporaryDir{ };
	auto       home         = QTemporaryDir{ };
	if (!data.isValid() || !home.isValid()) {
		return EXIT_FAILURE;
	}
	if (custom) {
		const auto codex = std::filesystem::path{ home.path().toStdString() } / ".codex";
		std::filesystem::create_directories(codex);
		std::ofstream{ codex / "config.toml" } << (grantRefused ? "default_permissions = \"mine\"\n[permissions.mine]\nfilesystem = { \":root\" = \"read\" }\n" : "model = \"fixture\"\n");
		qputenv("HOME", home.path().toUtf8());
	}
	// [[BPR-0812]], [[BPR-1050]]. The stores refuse a root that is not
	// owner-private, and the agent workspace neighbourhood beside the root
	// refuses a parent another principal can write.
	const auto privateRoot = e2e::private_data_root(data);
	if (!privateRoot) {
		std::cerr << "agent-chat-composition-failure:private-test-root\n";
		return EXIT_FAILURE;
	}
	const auto& dataRoot = *privateRoot;

	std::unique_ptr<app::github_application> application;
	auto                                     startupTerminal = false;
	auto                                     startup         = app::detail::github_application_fixture_access::start(
		app::detail::github_public_path_fixture::github_com,
		{
			.ApplicationDataRoot = dataRoot,
			// The continued course needs the head to move *and* the new
			// revision to be preparable, because it goes on to ask a further
			// question; the refresh recording is the only fixture path that
			// serves a second head's material.
			.EpochPhase                        = continuing || headMoveSend
				? app::detail::github_epoch_fixture_phase::seed
				: app::detail::github_epoch_fixture_phase::single,
			.DisableChatSessionHostComposition = course == "construction-cut",
			.CodexAgentExecutable              = custom ? std::nullopt : std::optional{ std::filesystem::path{ argv[2] } },
		},
		[&](auto aResult) {
			startupTerminal = true;
			if (aResult) {
				application = std::move(*aResult);
			}
		});
	auto startupTerms = wait_terms{ };
	if (!wait_until_reporting(startupTerms, [&](wait_terms& aTerms) {
			return aTerms.require("startup-terminal", startupTerminal && startup && startup->is_quiescent());
		})
		|| !application) {
		std::cerr << "application-startup-failed:" << startupTerms.render() << '\n';
		return EXIT_FAILURE;
	}
	application->show();
	auto& window = application->window();
	window.github_connect_action()->trigger();
	auto connected = wait_terms{ };
	if (!wait_until_reporting(connected, [&window](wait_terms& aTerms) {
			aTerms.note_identifier("status", window.github_status_text());
			return aTerms.require(
					   "status-is-connected",
					   window.github_status_text() == "GitHub account connected.")
				&& aTerms.require(
					"open-enabled", window.github_open_action()->isEnabled());
		})) {
		return fail(*application, "connect", connected.render());
	}
	// [[BPR-0771]]. A pull request is named in the Home bar; the locator is retired.
	window.home_open_bar()->setText(QStringLiteral("octo-org/review-repository#17"));
	window.home_open_action()->trigger();

	auto* const panel     = window.agent_panel();
	auto        offerings = wait_terms{ };
	if (!wait_until_reporting(offerings, [&window, panel, custom](wait_terms& aTerms) {
			// The menu as it stands, so a miscount says what was offered: each
			// row's profile id, or "-" for a row with none (a chosen agent
			// said as unavailable).
			auto offered = std::string{ };
			for (auto at = 0; at < panel->profile_selector()->count(); ++at) {
				const auto id = panel->profile_selector()->itemData(at);
				offered += (at == 0 ? "" : ",") + (id.isValid() ? std::to_string(id.toULongLong()) : std::string{ "-" });
			}
			aTerms.note("profiles", static_cast<std::uint64_t>(panel->profile_selector()->count()));
			aTerms.note_identifier("offered", offered);
			return aTerms.require(
					   "files-listed",
					   window.files_drawer()->contents_view()->model()->rowCount()
						   != 0)
				&& aTerms.require(
					"profiles-is-four", custom || panel->profile_selector()->count() == 4);
		})) {
		return fail(*application, "agent-offerings", offerings.render());
	}
	// [[BPR-1817]]. A send asks the agent the composer's menu shows, so the
	// course chooses the one its fixture program speaks, Codex JSONL, once.
	// [[BPR-1823]], owner ruling 2026-10-29: the menu keeps that choice
	// through every refresh, setup update and Ask agent that follows, so
	// before each later send the course checks it is still chosen.
	const auto jsonlKept = [panel] {
		return panel->selected_profile() == std::optional{ core::codex_jsonl_profile_id };
	};
	const auto chooseJsonl = [panel] {
		const auto jsonl = panel->profile_selector()->findData(QVariant::fromValue<qulonglong>(core::codex_jsonl_profile_id.value()));
		if (jsonl >= 0) {
			panel->profile_selector()->setCurrentIndex(jsonl);
		}
		return jsonl >= 0;
	};
	if (!custom && !chooseJsonl()) {
		return fail(*application, "agent-offerings-jsonl");
	}

	// [[BPR-2002]], RFC-BPR-0102. A question says what it points at, and a
	// suggestion always sends: Review this pull request from Overview with
	// nothing selected, and again with lines selected; the lines chip, its
	// close, and Escape in the diff (after the find bar when it is open). The
	// fixture agent reports the subject fields its frame carried.
	if (course == "subject") {
		auto* const tab  = window.agent_tab();
		auto* const chat = app::detail::github_application_fixture_access::side_chat_panel(*application);
		if (chat == nullptr || tab == nullptr) {
			return fail(*application, "subject-panels");
		}
		auto ready = wait_terms{ };
		if (!wait_until_reporting(ready, [&](wait_terms& aTerms) {
				QApplication::processEvents();
				// [[BPR-2533]]. The saved conversation has loaded: a send
				// before that is refused, not asked (Ubuntu Release, once).
				return aTerms.require("overview", window.showing_overview()) && aTerms.require("send-enabled", chat->send_action()->isEnabled())
					&& aTerms.require("conversation-loaded", !tab->ask_button()->property("conversationLoading").toBool());
			})) {
			return fail(*application, "subject-overview", ready.render());
		}
		window.open_overview_tab(qt::overview_drawer_tab::agent);
		QApplication::processEvents();
		// AC06: no scope list anywhere in the Agent tab.
		if (tab->isAncestorOf(window.side_chat()->scope_selector()) || window.side_chat()->scope_selector()->isVisible()) {
			return fail(*application, "subject-scope-list-shown");
		}
		// One send and its delivered reply, read back as the fixture agent
		// reported what it received.
		auto       asked = std::size_t{ 0U };
		const auto send  = [&](const std::function<void()>& aGesture, const std::string_view aStep) -> std::optional<std::string> {
			const auto before = app::detail::github_application_fixture_access::agent_chat_evidence(*application).Statistics.Replies;
			aGesture();
			QApplication::processEvents();
			auto terms = wait_terms{ };
			if (!wait_until_reporting(terms, [&](wait_terms& aTerms) {
					QApplication::processEvents();
					const auto evidence = app::detail::github_application_fixture_access::agent_chat_evidence(*application);
					const auto run      = app::detail::github_application_fixture_access::agent_invocation_evidence(*application);
					aTerms.note_identifier("panel", evidence.AgentPanelStatusText);
					aTerms.note_identifier("refusal", tab->send_refusal_text().toStdString());
					return aTerms.require("reply", evidence.Statistics.Replies == before + 1U) && aTerms.require("quiescent", run.Quiescent); }, extended_agent_budget)) {
				std::cerr << "agent-chat-subject-step:" << aStep << ' ' << terms.render() << '\n';
				return std::nullopt;
			}
			++asked;
			const auto evidence = app::detail::github_application_fixture_access::agent_chat_evidence(*application);
			const auto text     = evidence.Projection && !evidence.Projection->Replies.empty() ? evidence.Projection->Replies.back().Text : std::string{ };
			const auto at       = text.find("BPR_SUBJECT_2002");
			auto       subject  = at == std::string::npos ? std::string{ "absent" } : text.substr(at, text.find(" end", at) - at);
			std::cout << "agent-chat-subject " << aStep << ": " << subject << " entry=" << (evidence.LastTurn && evidence.LastTurn->Question ? core::stable_name(evidence.LastTurn->Question->EntryPoint) : std::string_view{ "none" }) << '\n';
			return subject;
		};
		const auto suggestion = [&](const QString& aWords) {
			return [&, aWords] {
				for (auto* const button : tab->suggestion_buttons()) {
					if (button->text() == aWords && button->isVisible() && button->isEnabled()) {
						button->click();
						return;
					}
				}
				// Not on screen (the toggle hid them): the press they make.
				tab->send_prompt(aWords);
			};
		};
		const auto typed = [&](const QString& aWords) {
			return [&, aWords] {
				window.agent_tab()->question_editor()->setPlainText(aWords);
				tab->ask_button()->click();
			};
		};
		const auto has   = [](const std::optional<std::string>& aSubject, const std::string_view aPart) { return aSubject && aSubject->find(aPart) != std::string::npos; };
		const auto entry = [&] {
			const auto evidence = app::detail::github_application_fixture_access::agent_chat_evidence(*application);
			return evidence.LastTurn && evidence.LastTurn->Question ? evidence.LastTurn->Question->EntryPoint : core::agent_entry_point::ask_about_selection;
		};
		// AC01. From Overview with nothing selected.
		const auto overview = send(suggestion(QStringLiteral("Review this pull request")), "overview-review");
		if (!has(overview, "subject=pull_request") || has(overview, "in_scope=0 ") || has(overview, "in_scope=absent") || !has(overview, "selection=0") || !has(overview, "files=0")
			|| !has(overview, "looking=absent") || entry() != core::agent_entry_point::run_ai_review) {
			return fail(*application, "subject-overview-review", overview.value_or("not sent"));
		}
		// AC02. With lines selected, the same request.
		auto* const files = window.files_drawer()->contents_view();
		files->selectionModel()->setCurrentIndex(QModelIndex{ }, QItemSelectionModel::Clear);
		QApplication::processEvents();
		files->selectionModel()->setCurrentIndex(files->model()->index(0, 0), QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
		window.choose_modality(qt::review_modality::review);
		auto* const surface = window.comparison_surface();
		auto        shown   = wait_terms{ };
		if (!wait_until_reporting(shown, [&](wait_terms& aTerms) {
				QApplication::processEvents();
				return aTerms.require("comparison", surface->current_result() != nullptr && !window.showing_overview()); }, extended_agent_budget) || !surface->navigate_change(core::change_navigation_direction::next, core::change_navigation_policy::stop) || !e2e::select_right_side_of_change(*surface)) {
			return fail(*application, "subject-selection", shown.render());
		}
		window.tray_tabs()->setCurrentIndex(2);
		tab->refresh_suggestions();
		QApplication::processEvents();
		if (tab->lines_chip()->isHidden() || tab->lines_chip_text().isEmpty()) {
			return fail(*application, "subject-chip-shown", "attached=" + std::to_string(tab->lines_attached()) + " text=" + tab->lines_chip_text().toStdString() + " suggestions=" + tab->suggestions().join(QStringLiteral("|")).toStdString());
		}
		const auto selected = send(suggestion(QStringLiteral("Review this pull request")), "selected-review");
		if (!has(selected, "subject=pull_request") || has(selected, "in_scope=0 ") || !has(selected, "selection=0") || !has(selected, "files=0") || has(selected, "looking=absent")
			|| entry() != core::agent_entry_point::run_ai_review || !surface->selection().has_value()) {
			return fail(*application, "subject-selected-review", selected.value_or("not sent"));
		}
		// AC04. A typed question carries the attached lines; the chip's close
		// sends the next with the pull request and leaves the selection.
		const auto lines = send(typed(QStringLiteral("BPR_SUBJECT_TYPED what do these lines do?")), "typed-attached");
		if (!has(lines, "subject=lines") || has(lines, "lines=absent") || !has(lines, "selection=1") || entry() != core::agent_entry_point::ask_about_selection) {
			return fail(*application, "subject-typed-lines", lines.value_or("not sent"));
		}
		tab->lines_chip_close()->click();
		QApplication::processEvents();
		if (!tab->lines_chip()->isHidden() || !surface->selection().has_value()) {
			return fail(*application, "subject-chip-detached");
		}
		const auto detached = send(typed(QStringLiteral("BPR_SUBJECT_TYPED and after detaching?")), "typed-detached");
		if (!has(detached, "subject=pull_request") || !has(detached, "selection=0") || !surface->selection().has_value()) {
			return fail(*application, "subject-typed-detached", detached.value_or("not sent"));
		}
		// AC05. With the find bar open, Escape closes it and the selection
		// stays; then Escape clears the selection and the chip.
		tab->attach_lines();
		auto* const pane = surface->right_pane();
		pane->setFocus(Qt::OtherFocusReason);
		surface->open_source_find();
		QApplication::processEvents();
		const auto escape = [pane] {
			auto press = QKeyEvent{ QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier };
			QApplication::sendEvent(pane, &press);
			QApplication::processEvents();
		};
		if (surface->source_find() == nullptr || surface->source_find()->isHidden()) {
			return fail(*application, "subject-find-open");
		}
		escape();
		if (!surface->source_find()->isHidden() || !surface->selection().has_value()) {
			return fail(*application, "subject-escape-find", "find-hidden=" + std::to_string(surface->source_find()->isHidden()) + " selection=" + std::to_string(surface->selection().has_value()));
		}
		escape();
		tab->refresh_suggestions();
		QApplication::processEvents();
		if (surface->selection().has_value() || !tab->lines_chip()->isHidden()) {
			return fail(*application, "subject-escape-clears");
		}
		// AC07. A typed question with nothing selected is sent and answered.
		const auto none = send(typed(QStringLiteral("BPR_SUBJECT_TYPED with nothing selected?")), "typed-nothing");
		if (!has(none, "subject=pull_request") || !has(none, "selection=0")) {
			return fail(*application, "subject-typed-nothing", none.value_or("not sent"));
		}
		// AC06. No suggestion or enabled control ends in the old refusal.
		for (auto* const button : tab->findChildren<QAbstractButton*>()) {
			if (button->isEnabled() && button->text().contains(QStringLiteral("Select the lines to ask about"))) {
				return fail(*application, "subject-refusing-control", button->text().toStdString());
			}
		}
		if (tab->send_refusal() != core::agent_send_refusal::none || app::detail::github_application_fixture_access::agent_chat_evidence(*application).Statistics.Refusals != 0U) {
			return fail(*application, "subject-refused", tab->send_refusal_text().toStdString());
		}
		const auto mutation = app::detail::github_application_fixture_access::review_mutation_evidence(*application);
		if (asked != 5U || mutation.Submissions != 0U || mutation.StoredComments != 0U || !shutdown(*application)) {
			return EXIT_FAILURE;
		}
		std::cout << "agent-chat-subject:pass\n";
		return EXIT_SUCCESS;
	}

	auto* const files = window.files_drawer()->contents_view();
	files->selectionModel()->setCurrentIndex(
		files->model()->index(0, 0),
		QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
	auto selectedDiff = wait_terms{ };
	if (!wait_until_reporting(
			selectedDiff,
			[&window](wait_terms& aTerms) {
				return aTerms.require(
					"comparison-shown",
					window.comparison_surface()->current_result() != nullptr);
			},
			extended_agent_budget)) {
		return fail(*application, "selected-diff", selectedDiff.render());
	}
	// A real semantic selection, because `ask_about_selection` is one of the
	// three entry points the core refuses without one. Navigating produces it;
	// nothing about navigating sends anything.
	auto* const surface = window.comparison_surface();
	if (!surface->navigate_change(
			core::change_navigation_direction::next,
			core::change_navigation_policy::stop)) {
		return fail(*application, "semantic-selection-action");
	}
	auto semantic = wait_terms{ };
	if (!wait_until_reporting(semantic, [surface](wait_terms& aTerms) {
			return aTerms.require(
				"selection-present", surface->selection().has_value());
		})) {
		return fail(*application, "semantic-selection", semantic.render());
	}
	// [[BPR-1245]]. The course promotes the reply into Comment's draft, which
	// needs a right-side line ([[BPR-0587]]); the first change is a deletion.
	if (!e2e::select_right_side_of_change(*surface)) {
		return fail(*application, "right-side-selection");
	}

	auto* const chat
		= app::detail::github_application_fixture_access::side_chat_panel(
			*application);
	if (chat == nullptr) {
		return fail(*application, "side-chat-panel");
	}
	auto presented = wait_terms{ };
	if (!wait_until_reporting(presented, [chat](wait_terms& aTerms) {
			return aTerms.require(
					   "chat-presented", chat->statistics().Presentations != 0U)
				&& aTerms.require(
					"send-enabled", chat->send_action()->isEnabled());
		})) {
		return fail(*application, "chat-presented", presented.render());
	}
	if (headMoveSend) {
		return head_move_send_course(*application, window, *chat, chooseJsonl, jsonlKept);
	}
	// [[BPR-1817]]. The custom agent: added in Settings as a reviewer adds
	// one, under a neutral name, running the fixture program, and chosen in
	// the composer's agent menu.
	const auto customSlot = core::entry_profile_id(core::agent_protocol::codex_jsonl_exec, 1U);
	if (custom) {
		const auto program = std::string{ argv[2] };
		window.agent_programs()->set_editor([&program](const core::agent_entry& aStart, QWidget*) -> std::optional<core::agent_entry> {
			auto entry     = aStart;
			entry.Name     = "Fixture agent";
			entry.Protocol = core::agent_protocol::codex_jsonl_exec;
			entry.Program  = program;
			entry.Preset.reset();
			return entry;
		});
		auto* const selector = panel->profile_selector();
		auto        added    = wait_terms{ };
		if (!wait_until_reporting(added, [&](wait_terms& aTerms) {
				QApplication::processEvents();
				if (selector->findData(QVariant::fromValue<qulonglong>(customSlot.value())) < 0) {
					window.agent_programs()->add_agent(std::nullopt);
				}
				return aTerms.require("custom-agent-offered", selector->findData(QVariant::fromValue<qulonglong>(customSlot.value())) >= 0); }, extended_agent_budget)) {
			return fail(*application, "custom-agent-added", added.render());
		}
		if (setupList) {
			return setup_list_course(*application, window);
		}
		selector->setCurrentIndex(selector->findData(QVariant::fromValue<qulonglong>(customSlot.value())));
		QApplication::processEvents();
		if (panel->selected_profile() != std::optional{ customSlot } || selector->count() != 1) {
			return fail(*application, "custom-agent-chosen");
		}
		// A send with nothing typed is refused before anything is sent, and
		// the composer says so instead of doing nothing.
		auto* const tab = window.agent_tab();
		// [[BPR-2042]]. Choosing a native entry restores its two histories.
		// The accepted readiness gate withholds Ask until both have settled;
		// a disabled click cannot exercise the empty-message refusal.
		auto historyReady = wait_terms{ };
		if (!wait_until_reporting(historyReady, [&](wait_terms& aTerms) {
				const auto loaded = app::detail::github_application_fixture_access::agent_conversation_loaded(*application);
				return aTerms.require("custom-profile-selected", panel->selected_profile() == std::optional{ customSlot })
					&& aTerms.require("legacy-history-composed", loaded.has_value())
					&& aTerms.require("legacy-history-loaded", *loaded)
					&& aTerms.require("histories-settled", !tab->ask_button()->property("conversationLoading").toBool())
					&& aTerms.require("ask-enabled", tab->ask_button()->isEnabled());
			})) {
			return fail(*application, "custom-agent-history-ready", historyReady.render());
		}
		window.agent_tab()->question_editor()->clear();
		tab->ask_button()->click();
		QApplication::processEvents();
		if (tab->send_refusal() != core::agent_send_refusal::empty_message || tab->send_refusal_strip()->isHidden()
			|| !tab->send_refusal_text().startsWith(QStringLiteral("Not sent."))
			|| app::detail::github_application_fixture_access::agent_invocation_evidence(*application).Statistics.ProcessStarts != 0U) {
			return fail(*application, "custom-agent-empty-refusal-said", tab->send_refusal_text().toStdString());
		}
	}
	const auto beforeSend
		= app::detail::github_application_fixture_access::agent_chat_evidence(
			*application);

	// [[BPR-1773]]. Ask agent on a review thread's open card attaches
	// that thread to the question, and the turn is about it.
	auto askedPath = std::string{ };
	if (course == "conversation") {
		auto* const cards  = window.conversation_panel()->cards();
		auto        thread = std::string{ };
		for (const auto& card : cards->cards()) {
			// A thread on a current line that takes a reply on that line, so
			// Draft comment below writes into its reply.
			if (card.Kind == QStringLiteral("Inline thread") && !card.Path.isEmpty() && !card.Posts.empty() && !card.Draft && !card.ReplyOnThread && !card.AnchorUnavailable
				&& card.ReplyRefusal == core::thread_reply_refusal::none) {
				thread    = card.Id;
				askedPath = card.Path.toStdString();
				break;
			}
		}
		if (thread.empty()) {
			return fail(*application, "conversation-thread");
		}
		// The thread's own menu: RFC-BPR-0128's Ask item, whose Custom
		// question… attaches the thread as Ask agent did.
		auto* const menu    = cards->thread_menu(thread);
		auto* const askMenu = menu != nullptr ? menu->findChild<QMenu*>(QStringLiteral("threadAskMenu")) : nullptr;
		auto* const ask     = askMenu != nullptr ? askMenu->findChild<QAction*>(QStringLiteral("quickAskCustomQuestion")) : nullptr;
		if (ask == nullptr || !ask->isEnabled()) {
			return fail(*application, "conversation-ask-agent");
		}
		ask->trigger();
		delete menu;
		QApplication::processEvents();
		// [[BPR-1781]]. The chip is the question's: on Overview the Agent tab
		// really shows, and its first showing may put the agent setup in
		// front of the conversation, so the chip is checked in its question.
		auto* const question = window.agent_tab()->findChild<QWidget*>(QStringLiteral("agentQuestion"));
		if (question == nullptr || !window.agent_tab()->conversation_chip()->isVisibleTo(question) || !window.agent_tab()->conversation_chip_text().startsWith(QString::fromStdString(askedPath))) {
			return fail(*application, "conversation-chip");
		}
		// [[BPR-1823]]. Ask agent, and the Agent tab's first showing it
		// brings, leave the reviewer's agent chosen.
		if (!jsonlKept()) {
			return fail(*application, "conversation-ask-kept-agent", window.agent_panel()->profile_selector()->currentText().toStdString());
		}
	}

	// The gesture. Typed into the shipped composer and sent with the shipped
	// action, on the panel the window itself placed.
	window.agent_tab()->question_editor()->setPlainText(QString::fromUtf8(
		chat_message.data(), static_cast<qsizetype>(chat_message.size())));
	QApplication::processEvents();
	if (custom) {
		// The Agent tab's own Send, as the reviewer presses it.
		window.agent_tab()->ask_button()->click();
	} else {
		if (!jsonlKept()) {
			return fail(*application, "agent-choice-kept", panel->profile_selector()->currentText().toStdString());
		}
		window.agent_tab()->ask_button()->click();
	}
	QApplication::processEvents();

	const auto sendIntents = chat->statistics().SendIntents;

	if (course == "construction-cut") {
		const auto evidence
			= app::detail::github_application_fixture_access::agent_chat_evidence(
				*application);
		const auto invocation = app::detail::
			github_application_fixture_access::agent_invocation_evidence(
				*application);
		const auto mutation = app::detail::
			github_application_fixture_access::review_mutation_evidence(
				*application);
		// The gesture is still made and still observed; its effect is gone.
		const auto gestureObserved = sendIntents == 1U
			&& evidence.Intents == 1U && evidence.SideChatPanelComposed
			&& evidence.Presentations != 0U;
		const auto effectsZero = !evidence.ChatHostComposed
			&& evidence.Turns == 0U
			&& evidence.Statistics == application::agent_chat_session_statistics{ }
			&& !evidence.Session.has_value() && !evidence.Observed.has_value()
			&& invocation.Statistics.ProcessStarts == 0U
			&& invocation.AgentProcessLauncherInvocations == 0U;
		// The reviewer is told, rather than watching a chat do nothing.
		const auto refused = evidence.AgentPanelStatusText.find(
								 "side chat refused: no composed chat session host")
			!= std::string::npos;
		const auto positiveMarker = evidence.ChatHostComposed
			&& evidence.Turns == 1U && evidence.Statistics.Turns == 1U
			&& evidence.Statistics.Replies == 1U;
		const auto noGithubMutation = mutation.Submissions == 0U
			&& mutation.TargetObservations == 0U && mutation.StoredComments == 0U;
		const auto passed = gestureObserved && effectsZero && refused
			&& !positiveMarker && noGithubMutation;
		if (!passed) {
			std::cerr << "agent-chat-cut-evidence:" << gestureObserved << ':'
					  << effectsZero << ':' << refused << ':' << positiveMarker
					  << ':' << noGithubMutation << ':' << evidence.Intents << ':'
					  << evidence.Turns << ':'
					  << invocation.Statistics.ProcessStarts
					  << "\npanel-status:" << evidence.AgentPanelStatusText << '\n';
		}
		if (!shutdown(*application) || !passed) {
			return EXIT_FAILURE;
		}
		std::cout << "agent-chat-construction-cut:pass\n";
		return EXIT_SUCCESS;
	}

	// One turn, on the launch path that already existed, answered once.
	auto answered = wait_terms{ };
	if (!wait_until_reporting(
			answered,
			[&application](wait_terms& aTerms) {
				const auto invocation = app::detail::
					github_application_fixture_access::agent_invocation_evidence(
						*application);
				const auto chatEvidence = app::detail::
					github_application_fixture_access::agent_chat_evidence(
						*application);
				aTerms.note(
					"process",
					static_cast<std::uint64_t>(
						invocation.Statistics.ProcessStarts));
				aTerms.note(
					"replies",
					static_cast<std::uint64_t>(chatEvidence.Statistics.Replies));
				aTerms.note_identifier(
					"panel", chatEvidence.AgentPanelStatusText);
				return aTerms.require(
						   "run-quiescent",
						   invocation.Quiescent
							   && invocation.Statistics.ProcessStarts == 1U)
					&& aTerms.require(
						"reply-delivered",
						chatEvidence.Statistics.Replies == 1U);
			},
			extended_agent_budget)) {
		return fail(*application, "chat-turn", answered.render());
	}
	QApplication::processEvents();
	detail_queued_finding(*application);

	const auto afterSend
		= app::detail::github_application_fixture_access::agent_chat_evidence(
			*application);
	const auto invocation
		= app::detail::github_application_fixture_access::agent_invocation_evidence(
			*application);
	const auto finding
		= app::detail::github_application_fixture_access::agent_finding_evidence(
			*application);
	const auto mutation
		= app::detail::github_application_fixture_access::review_mutation_evidence(
			*application);
	const auto noGithubMutation = mutation.Submissions == 0U
		&& mutation.TargetObservations == 0U && mutation.StoredComments == 0U;

	// The composition source itself: exactly one launch call site, reached from
	// both the launch panel and the chat, so a chat turn cannot have grown its
	// own workspace or its own frozen snapshot.
	const auto source        = bpr::tests::read_composition_source(std::filesystem::path{ BPR_COMPOSITION_SOURCE });
	const auto oneLaunchPath = !source.empty()
		// [[BPR-2181]]. The one launch is the session runtime's: a window's
		// own agent host runs no turn.
		&& occurrences(source, "AgentHost->dispatch(") == 0U
		&& occurrences(source, "runtime->dispatch(") == 1U
		&& occurrences(source, "application::agent_chat_session_host>(") == 1U
		// One declaration and exactly six call sites: the launch panel's
		// start gesture, the chat host's turn dispatcher, BPR-0533's
		// comment-workshop press, RFC-BPR-0023's private run from selected
		// sources (f55e39e72), and the tour writing hook and its saved-hook
		// test (9b71342a0, 1d84e59c2; writing-only, no private context).
		// [[BPR-1245]] reviewed the last three. Six gestures, one launch path —
		// which is what `runtime->dispatch(` being pinned at one above
		// already says, and what this count guards from the other side: a
		// gesture that grew its own launch would not appear here at all.
		// [[BPR-2051]] (821307015) added the seventh call site: Enhance on a
		// comment, a reply or a note runs the same writing-only path as the
		// tour writing hook, through this one launch.
		// [[BPR-2370]] added the item side chat's round: read-only in the
		// workspace, as a tour part's chat turn, through this one launch.
		&& occurrences(source, "dispatch_agent_invocation(") == 9U
		&& source.find("ChatHost->deliver(") != std::string::npos;

	const auto positive = afterSend.ChatHostComposed
		&& sendIntents == 1U && afterSend.Intents == 1U && afterSend.Turns == 1U
		&& afterSend.Statistics.Intents == 1U && afterSend.Statistics.Turns == 1U
		&& afterSend.Statistics.Replies == 1U
		&& afterSend.Statistics.Refusals == 0U
		&& afterSend.Statistics.PresentedOutcomes
			== afterSend.Statistics.Intents
		&& invocation.Statistics.ProcessStarts == 1U
		&& invocation.Statistics.WorkspaceCleanups == 1U
		// The reply arrived through the finding-delivery bounds and nowhere
		// else: the chat's reply count and the finding host's delivery count
		// are the same single validated value.
		&& finding.FindingStatistics.Deliveries == 1U
		&& finding.FindingStatistics.DeliveredFindings == 1U
		&& finding.QueuedFindings == 1U
		// The chat adopted the session the launch path admitted, so the reply
		// is keyed to the session the chat is holding.
		&& afterSend.Session.has_value()
		&& beforeSend.Statistics.SessionsStarted == 1U
		&& afterSend.Statistics.SessionsStarted == 1U
		// The typed message reached the agent, in the frame, exactly once. The
		// fixture counted its own input and said so; the host's `chat_message`
		// field is the only thing that could have put it there.
		&& finding.QueuedClaim.find(exactly_once_echo(chat_message))
			!= std::string::npos
		&& afterSend.LastTurn.has_value()
		&& afterSend.LastTurn->Message == chat_message
		&& noGithubMutation && oneLaunchPath;

	if (course == "conversation") {
		const auto& carried = afterSend.LastConversation;
		const auto  about   = afterSend.LastTurn.has_value() && afterSend.LastTurn->EntryPoint == core::agent_entry_point::ask_about_conversation;
		const auto  thread  = carried.has_value() && carried->Subject == core::conversation_subject::review_thread && carried->Path == askedPath
			&& !carried->Comments.empty() && core::valid_conversation(*carried);
		// Owner look 2026-10-27. The turn's asked line names the thread, and
		// its answer's Draft comment (no Use as reply) writes the answer into
		// that thread's reply through the shipped composition, becomes Go to
		// draft, and publishes nothing.
		auto* const tab   = window.agent_tab();
		const auto  last  = tab->turn_count() == 0U ? 0U : tab->turn_count() - 1U;
		const auto  asked = tab->turn_count() != 0U && tab->turn_about(last).startsWith(QString::fromStdString(askedPath))
			&& tab->turn_asked(last).startsWith(QStringLiteral("About ") + QString::fromStdString(askedPath));
		auto* const draftButton  = tab->turn_count() != 0U ? tab->turn_draft_button(last) : nullptr;
		const auto  noUseAsReply = tab->findChildren<QPushButton*>(QStringLiteral("agentTurnUseAsReply")).empty();
		const auto  answerText   = tab->turn_count() != 0U ? tab->turn_answer(last) : QString{ };
		auto        drafted      = false;
		// [[BPR-1861]]. The fixture answered with a bold, title-cased
		// Conventional Comments header. The reply opens with that label
		// chosen in the label control and the header in the editor's own
		// spelling, followed by the agent's words. [[BPR-2272]]: without the
		// weight its label implies ([[BPR-2264]]).
		const auto labelledAnswer = answerText.startsWith(QStringLiteral("**Suggestion (Non-Blocking):** "));
		if (labelledAnswer && draftButton != nullptr && !draftButton->isHidden() && draftButton->isEnabled() && draftButton->text() == QStringLiteral("Draft")) {
			draftButton->click();
			auto terms = wait_terms{ };
			drafted    = wait_until_reporting(terms, [&](wait_terms& aTerms) {
				QApplication::processEvents();
				const auto& shown  = window.review_editor()->shown_draft();
				const auto* labels = window.review_editor()->label_controls();
				return aTerms.require("reply-open", shown.has_value() && shown->ReplyToThread.has_value())
					&& aTerms.require("reply-written",
									  window.review_editor()->body_editor()->toPlainText() == QStringLiteral("suggestion: finding-canary-complete name the exhausted retry"))
					&& aTerms.require("label-chosen", labels != nullptr && labels->state().Label == core::feedback_label::suggestion && !labels->state().Blocking)
					&& aTerms.require("go-to-draft", draftButton->text() == QStringLiteral("Go to draft"));
			});
			if (!drafted) {
				std::cerr << "agent-chat-conversation-draft:" << terms.render() << " button=" << draftButton->text().toStdString()
						  << " body=" << window.review_editor()->body_editor()->toPlainText().toStdString() << '\n';
			}
		}
		const auto afterDraft            = app::detail::github_application_fixture_access::review_mutation_evidence(*application);
		const auto draftPublishedNothing = afterDraft.Submissions == 0U && afterDraft.TargetObservations == 0U;
		const auto passed                = about && thread && positive && noGithubMutation && oneLaunchPath && asked && noUseAsReply && drafted && draftPublishedNothing;
		if (!passed) {
			std::cerr << "agent-chat-conversation-evidence:" << about << ':' << thread << ':' << positive << ':' << noGithubMutation << ':' << oneLaunchPath << ':' << asked << ':'
					  << noUseAsReply << ':' << drafted << ':' << draftPublishedNothing << '\n';
		}
		if (!shutdown(*application) || !passed) {
			return EXIT_FAILURE;
		}
		std::cout << "agent-chat-conversation:pass\n";
		return EXIT_SUCCESS;
	}
	if (custom) {
		// The added agent was the one asked: the turn ran under its slot, its
		// program answered with the typed message, and no refusal is shown.
		auto* const tab = window.agent_tab();
		// Re-review N2: the refusal read from the configuration reached the
		// launch through the turn's grant: no permissions profile among the
		// arguments and no scratch folder in the frame.
		// A grant names POSIX paths (valid_agent_grant_path), so on Windows no
		// scratch folder or build workspace can be granted and the turn runs
		// without one, as a refused grant does.
#if defined(_WIN32)
		constexpr auto grantable = false;
#else
		constexpr auto grantable = true;
#endif
		const auto grantWords = std::string{ grantRefused || !grantable ? "BPR_GRANT_2007 permissions=no scratch=no end" : "BPR_GRANT_2007 permissions=yes scratch=yes end" };
		const auto grantSeen  = finding.QueuedClaim.find(grantWords) != std::string::npos;
		const auto passed     = grantSeen && afterSend.ChatHostComposed && afterSend.Statistics.Turns == 1U && afterSend.Statistics.Replies == 1U
			&& afterSend.Statistics.Refusals == 0U && afterSend.LastTurn.has_value() && afterSend.LastTurn->Session.Profile == customSlot
			&& afterSend.Session.has_value() && afterSend.Session->Profile == customSlot && invocation.Statistics.ProcessStarts == 1U
			&& finding.QueuedClaim.find(exactly_once_echo(chat_message)) != std::string::npos && tab->send_refusal() == core::agent_send_refusal::none
			&& tab->send_refusal_strip()->isHidden() && noGithubMutation;
		if (!passed) {
			std::cerr << "agent-chat-custom-agent-evidence:" << afterSend.Statistics.Turns << ':' << afterSend.Statistics.Replies << ':'
					  << afterSend.Statistics.Refusals << ':' << (afterSend.LastTurn ? afterSend.LastTurn->Session.Profile.value() : 0U) << ':'
					  << invocation.Statistics.ProcessStarts << "\nrefusal:" << tab->send_refusal_text().toStdString()
					  << "\npanel-status:" << afterSend.AgentPanelStatusText << "\ngrant-seen:" << grantSeen << " claim:" << finding.QueuedClaim << '\n';
		}
		if (!shutdown(*application) || !passed) {
			return EXIT_FAILURE;
		}
		std::cout << "agent-chat-" << course << ":pass\n";
		return EXIT_SUCCESS;
	}
	if (course == "positive") {
		if (chat->replies_list()->count() != 1) {
			return fail(*application, "chat-reply-visible");
		}
		chat->replies_list()->setCurrentRow(0);
		const auto replyId = chat->replies_list()->item(0)->data(Qt::UserRole);
		if (!chat->promote_action()->isEnabled()) {
			return fail(*application, "chat-reply-promotion-target");
		}
		chat->promote_action()->trigger();
		const auto* editor = window.review_editor();
		// [[BPR-1245]]. The promoted draft is accepted on the private review's
		// answer, so the course waits for it to be shown.
		auto promoted = wait_terms{ };
		if (!wait_until_reporting(promoted, [editor, &window, &finding](wait_terms& aTerms) {
				return aTerms.require("draft-is-reply", editor->shown_draft().has_value() && editor->shown_draft()->Body == finding.QueuedClaim)
					&& aTerms.require("comments-shown", editor->body_editor()->isVisible() && window.tray_tabs()->currentIndex() == 0);
			})) {
			return fail(*application, "chat-reply-promotion", promoted.render());
		}
		const auto afterPromotion = app::detail::github_application_fixture_access::review_mutation_evidence(*application);
		if (chat->replies_list()->count() != 1 || chat->replies_list()->item(0)->data(Qt::UserRole) != replyId
			|| afterPromotion.Submissions != 0U || afterPromotion.StoredComments != 0U || afterPromotion.Replies != 0U) {
			return fail(*application, "chat-reply-promotion-preserves-source-and-privacy");
		}
		if (!positive) {
			std::cerr << "agent-chat-positive-evidence:" << afterSend.Turns << ':'
					  << afterSend.Statistics.Turns << ':'
					  << afterSend.Statistics.Replies << ':'
					  << afterSend.Statistics.Refusals << ':'
					  << afterSend.Statistics.SessionsAdopted << ':'
					  << afterSend.Statistics.SessionsStarted << ':'
					  << invocation.Statistics.ProcessStarts << ':'
					  << finding.FindingStatistics.Deliveries << ':'
					  << oneLaunchPath << ':' << noGithubMutation
					  << "\nqueued-claim:" << finding.QueuedClaim
					  << "\npanel-status:" << afterSend.AgentPanelStatusText
					  << '\n';
		}
		if (!shutdown(*application) || !positive) {
			return EXIT_FAILURE;
		}
		std::cout << "agent-chat-composition:pass\n";
		return EXIT_SUCCESS;
	}

	// The stale half. The head moves under a session that was asked about the
	// old one, and the session is never retargeted to follow it. The `stale`
	// course moves it by replaying an accepted handoff, which is the cheapest
	// way to move a head and leaves the new revision unprepared; `continued`
	// moves it with the shipped refresh gesture against the seeded recording,
	// so the revision the reviewer is now looking at is a real one.
	// The old pair's own identities, as the shipped alignment path produced
	// them for the turn that just ran against it. Read off disk before the
	// head moves, because after the move nothing on screen belongs to this
	// revision any more. The anchored course compares what a re-alignment
	// recomputes against exactly these bytes.
	const auto keptFrozen = snapshot_alignment_record(std::filesystem::path{
		finding.McpLaunch.has_value() ? finding.McpLaunch->WorkingDirectory
									  : std::string{ } });
	// The anchored course asks its continued question in the Agent tab
	// about lines in Review, as a reviewer does, so it enters Review now:
	// before the head moves, so the comparison Review reads is settled
	// before the reviewer chooses to continue.
	if (anchored) {
		window.choose_modality(qt::review_modality::review);
		auto reviewing = wait_terms{ };
		if (!wait_until_reporting(reviewing, [&](wait_terms& aTerms) {
				QApplication::processEvents();
				return aTerms.require("comparison", surface->current_result() != nullptr && !window.showing_overview())
					&& aTerms.require("quiescent", app::detail::github_application_fixture_access::agent_invocation_evidence(*application).Quiescent); }, extended_agent_budget)) {
			return fail(*application, "anchored-review", reviewing.render());
		}
	}
	if (continuing) {
		// [[BPR-2533]]. The file the reviewer chose holds its document tab
		// before the head moves. A head move clears the workbench's selection,
		// and only that tab brings the file back when Review is chosen; the
		// comparison is shown before the tab is recorded, so a push inside
		// that gap left the late Review with no file (Ubuntu Release, every
		// run in which the tab was not yet recorded).
		auto chosenTab = wait_terms{ };
		if (!wait_until_reporting(chosenTab, [&](wait_terms& aTerms) {
				QApplication::processEvents();
				const auto identity = app::detail::github_application_fixture_access::epoch_refresh_identity(*application);
				aTerms.note("file-selected", identity.SelectedFile.has_value());
				aTerms.note("tab-pending", identity.TabPending);
				// Which open chose the file: a listed file's click, or a
				// reported one's open once listed ([[BPR-2191]]).
				aTerms.note("file-selections", window.statistics().FileSelections);
				aTerms.note("pending-opens-opened", window.statistics().PendingOpensOpened);
				return aTerms.require("tab-recorded", identity.ActiveTab.has_value() && identity.SelectedFile.has_value() && identity.ActiveTab->View.File == identity.SelectedFile)
					&& aTerms.require("tab-settled", !identity.TabPending); }, extended_agent_budget)) {
			return fail(*application, "continued-tab", chosenTab.render());
		}
		window.github_refresh_action()->trigger();
	} else if (!app::detail::github_application_fixture_access::
				   reaccept_fixture_revision(*application, true)) {
		return fail(*application, "stale-revision");
	}
	auto staleShown = wait_terms{ };
	if (!wait_until_reporting(
			staleShown,
			[&application, chat](wait_terms& aTerms) {
				QApplication::processEvents();
				const auto evidence = app::detail::
					github_application_fixture_access::agent_chat_evidence(
						*application);
				aTerms.note_identifier("state", evidence.SessionStateText);
				return aTerms.require(
						   "session-stale",
						   evidence.Projection.has_value()
							   && evidence.Projection->Continuations.Required
							   && evidence.Projection->Continuations.Status
									   .Staleness
								   == core::agent_session_staleness::head_moved)
					// The panel's own guard: a session that stopped matching is
					// answered before it is talked to again.
					&& aTerms.require(
						"send-disabled", !chat->send_action()->isEnabled())
					&& aTerms.require(
						"continuations-offered",
						chat->offered_continuations().size() == 2U);
			},
			extended_agent_budget)) {
		return fail(*application, "stale-projection", staleShown.render());
	}
	const auto beforeStaleSend
		= app::detail::github_application_fixture_access::agent_chat_evidence(
			*application);
	// The send the panel will not let a reviewer make, put to the host that
	// must refuse it anyway. Delivered on the panel's own composed dispatch
	// edge, carrying exactly the value the panel would have emitted.
	if (!jsonlKept()) {
		return fail(*application, "stale-agent-choice-kept", panel->profile_selector()->currentText().toStdString());
	}
	if (!app::detail::github_application_fixture_access::dispatch_side_chat_send(
			*application, std::string{ chat_message })) {
		return fail(*application, "stale-send");
	}
	QApplication::processEvents();
	const auto afterStaleSend
		= app::detail::github_application_fixture_access::agent_chat_evidence(
			*application);
	const auto staleRefused
		= afterStaleSend.Statistics.Turns == beforeStaleSend.Statistics.Turns
		&& afterStaleSend.Statistics.Refusals
			== beforeStaleSend.Statistics.Refusals + 1U
		&& afterStaleSend.RefusalsPresented
			== beforeStaleSend.RefusalsPresented + 1U
		&& afterStaleSend.AgentPanelStatusText.find(
			   "side chat refused: session_stale (head_moved)")
			!= std::string::npos;

	// The other continuation, driven to a turn. Choosing to keep talking to a
	// session about the revision it was asked about is the half BPR-0514
	// implemented and never drove, so this is what it does when it is used.
	if (continuing) {
		const auto beforeContinue = app::detail::
			github_application_fixture_access::agent_chat_evidence(*application);
		const auto beforeContinueInvocation = app::detail::
			github_application_fixture_access::agent_invocation_evidence(
				*application);
		if (anchored) {
			// Review is open in this course, and Review reads the clone link
			// the agent setup waits on: the setup, which cannot see the
			// fixture agent this course composes ("No agent found on this
			// computer"), then stands in the Agent tab in place of the
			// conversation and its card. The choice is the side chat's.
			if (chat->continue_old_revision_action() == nullptr || !chat->continue_old_revision_action()->isEnabled()) {
				return fail(*application, "continue-old-revision-action");
			}
			chat->continue_old_revision_action()->trigger();
			QApplication::processEvents();
		} else if (const auto why = press_tab_card(window, core::agent_continuation::continue_against_old_revision); !why.empty()) {
			return fail(*application, "continue-old-revision-card", why);
		}
		const auto afterContinue = app::detail::
			github_application_fixture_access::agent_chat_evidence(*application);
		const auto afterContinueInvocation = app::detail::
			github_application_fixture_access::agent_invocation_evidence(
				*application);
		const auto keptSession = afterContinue.Statistics.Continuations
				== beforeContinue.Statistics.Continuations + 1U
			// Nothing was started and nothing was adopted: this continuation is
			// the absence of a new session, which is what distinguishes it from
			// the other one.
			&& afterContinue.Statistics.SessionsStarted
				== beforeContinue.Statistics.SessionsStarted
			&& afterContinue.Statistics.SessionsAdopted
				== beforeContinue.Statistics.SessionsAdopted
			&& afterContinue.Session.has_value()
			&& beforeContinue.Session.has_value()
			&& afterContinue.Session->Id == beforeContinue.Session->Id
			&& afterContinue.Session->Binding == beforeContinue.Session->Binding
			// Still bound to the revision it was asked about, which is not the
			// one under review.
			&& afterContinue.Observed.has_value()
			&& afterContinue.Session->Binding != *afterContinue.Observed
			// Only "you have to answer" was answered. The staleness verdict is
			// the core's and is untouched.
			&& afterContinue.Projection.has_value()
			&& !afterContinue.Projection->Continuations.Required
			&& afterContinue.Projection->Continuations.Status.Staleness
				== core::agent_session_staleness::head_moved
			&& afterContinueInvocation.Statistics.ProcessStarts
				== beforeContinueInvocation.Statistics.ProcessStarts
			&& chat->send_action()->isEnabled();
		const auto keptSessionId = afterContinue.Session->Id;
		const auto keptBinding   = afterContinue.Session->Binding;
		// The continued course enters Review only now, after the head moved
		// and the reviewer chose to continue, and once the comparison has
		// moved too, which asks again. Entering Review reads the comparison
		// again; the chat, still waiting for that answer, is kept and asks,
		// and the reviewer gives the same answer. Before, the re-read
		// cleared the chat, and a fresh session at the head under review
		// took the place of the one the reviewer kept, asking nothing.
		if (!anchored) {
			// The window's comparison has moved and is settled, with nothing
			// of its epoch work or tab restoration pending, as a reviewer sees
			// it before choosing Review (the head-move-send course waits the
			// same way).
			auto lateReview = wait_terms{ };
			if (!wait_until_reporting(lateReview, [&](wait_terms& aTerms) {
					QApplication::processEvents();
					const auto now      = app::detail::github_application_fixture_access::agent_chat_evidence(*application);
					const auto identity = app::detail::github_application_fixture_access::epoch_refresh_identity(*application);
					return aTerms.require("comparison-moved", now.Observed && (now.Observed->LeftEpoch != keptBinding.LeftEpoch || now.Observed->RightEpoch != keptBinding.RightEpoch))
						&& aTerms.require("comparison-accepted", identity.AcceptedComparison.has_value()
													 && now.Observed->LeftEpoch == identity.AcceptedComparison->Left.Identity.Epoch
													 && now.Observed->RightEpoch == identity.AcceptedComparison->Right.Identity.Epoch)
						&& aTerms.require("comparison-settled", !identity.ComparisonPending && !identity.TabPending); }, extended_agent_budget)) {
				return fail(*application, "late-review-comparison", lateReview.render());
			}
			window.choose_modality(qt::review_modality::review);
			if (!wait_until_reporting(lateReview, [&](wait_terms& aTerms) {
					QApplication::processEvents();
					// What stands in Review's place when its comparison does not show.
					const auto identity = app::detail::github_application_fixture_access::epoch_refresh_identity(*application);
					aTerms.note("modality", static_cast<std::uint64_t>(window.current_modality()));
					aTerms.note("overview", window.showing_overview());
					aTerms.note("result", surface->current_result() != nullptr);
					aTerms.note("comparison-pending", identity.ComparisonPending);
					aTerms.note("tab-pending", identity.TabPending);
					aTerms.note("tab-load", identity.TabLoad);
					aTerms.note("file-selected", identity.SelectedFile.has_value());
					return aTerms.require("comparison", surface->current_result() != nullptr && !window.showing_overview())
						&& aTerms.require("quiescent", app::detail::github_application_fixture_access::agent_invocation_evidence(*application).Quiescent); }, extended_agent_budget)) {
				return fail(*application, "late-review", lateReview.render());
			}
			const auto reviewed = app::detail::github_application_fixture_access::agent_chat_evidence(*application);
			if (!reviewed.Session || reviewed.Session->Id != keptSessionId || reviewed.Session->Binding != keptBinding || !reviewed.Projection || !reviewed.Projection->Continuations.Required) {
				return fail(*application, "late-review-kept",
							"kept=" + std::to_string(reviewed.Session && reviewed.Session->Id == keptSessionId && reviewed.Session->Binding == keptBinding)
								+ " asked=" + std::to_string(reviewed.Projection && reviewed.Projection->Continuations.Required));
			}
			// Review reads the clone link the agent setup waits on, and the
			// setup, which cannot see the fixture agent this course composes
			// ("No agent found on this computer"), then stands in the Agent
			// tab in place of its card: the answer is the side chat's.
			if (chat->continue_old_revision_action() == nullptr || !chat->continue_old_revision_action()->isEnabled()) {
				return fail(*application, "late-review-continue");
			}
			chat->continue_old_revision_action()->trigger();
			QApplication::processEvents();
			if (!chat->send_action()->isEnabled()) {
				return fail(*application, "late-review-answered");
			}
		}

		// The anchored course sends only once the accepted comparison is the
		// new pair. Until then the pair the kept session names is the pair on
		// screen — only the head has moved — so a re-alignment would ask for
		// what is already resolved, and a course that sent here would prove
		// nothing about re-alignment. The acceptance arrives on its own,
		// behind the refresh's own epoch work.
		if (anchored) {
			auto movedComparison = wait_terms{ };
			if (!wait_until_reporting(
					movedComparison,
					[&application, &keptBinding](wait_terms& aTerms) {
						QApplication::processEvents();
						const auto now = app::detail::
							github_application_fixture_access::agent_chat_evidence(
								*application);
						return aTerms.require(
							"comparison-moved",
							now.Observed.has_value()
								&& (now.Observed->LeftEpoch != keptBinding.LeftEpoch
									|| now.Observed->RightEpoch
										!= keptBinding.RightEpoch));
					},
					extended_agent_budget)) {
				return fail(
					*application, "anchored-comparison", movedComparison.render());
			}
			// A comparison the reviewer has not answered for disables Send
			// again, and the answer is the same one they already gave: keep
			// talking to the session about the revision it was asked about.
			auto anchoredReady = wait_terms{ };
			if (!wait_until_reporting(
					anchoredReady,
					[&application, chat](wait_terms& aTerms) {
						QApplication::processEvents();
						const auto now = app::detail::
							github_application_fixture_access::agent_chat_evidence(
								*application);
						if (now.Projection.has_value()
							&& now.Projection->Continuations.Required
							&& chat->continue_old_revision_action() != nullptr
							&& chat->continue_old_revision_action()->isEnabled()) {
							chat->continue_old_revision_action()->trigger();
						}
						return aTerms.require(
							"send-enabled", chat->send_action()->isEnabled());
					},
					extended_agent_budget)) {
				return fail(
					*application, "anchored-ready", anchoredReady.render());
			}
		}

		// The head moving cleared the workbench selection with the comparison
		// it belonged to, so the reviewer points at something again before
		// asking about it: `ask_about_selection` is one of the three entry
		// points the core refuses without a selection. Navigating is how one
		// is made, and navigating adds no context by itself - the chat's own
		// scope and session are untouched by it.
		auto continuedFiles = wait_terms{ };
		if (!wait_until_reporting(
				continuedFiles,
				[files](wait_terms& aTerms) {
					QApplication::processEvents();
					return aTerms.require(
						"files-listed", files->model()->rowCount() != 0);
				},
				extended_agent_budget)) {
			return fail(*application, "continued-files", continuedFiles.render());
		}
		files->selectionModel()->clearCurrentIndex();
		QApplication::processEvents();
		files->selectionModel()->setCurrentIndex(
			files->model()->index(0, 0),
			QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
		auto continuedSelection = wait_terms{ };
		if (!wait_until_reporting(
				continuedSelection,
				[surface](wait_terms& aTerms) {
					QApplication::processEvents();
					if (
						!surface->selection().has_value()
						&& surface->current_result() != nullptr) {
						static_cast<void>(surface->navigate_change(
							core::change_navigation_direction::next,
							core::change_navigation_policy::stop));
					}
					return aTerms.require(
							   "comparison-shown",
							   surface->current_result() != nullptr)
						&& aTerms.require(
							"selection-present",
							surface->selection().has_value());
				},
				extended_agent_budget)) {
			return fail(
				*application, "continued-selection", continuedSelection.render());
		}

		// The continued question. The anchored course asks it as a reviewer
		// does, in the Agent tab, about the selected lines. The continued
		// course asks through the session's own panel with the question it
		// was asked as: that contract is the host's.
		const auto message = QString::fromUtf8(continued_message.data(), static_cast<qsizetype>(continued_message.size()));
		if (anchored) {
			// Opening a file in Review reads a native agent's session history
			// again. The fixture agent keeps none, so the window's own
			// presentation of that finished load is replayed here.
			if (!app::detail::github_application_fixture_access::replay_agent_history_load(*application)) {
				return fail(*application, "anchored-history-reload");
			}
			QApplication::processEvents();
			// The tab's lines chip carries the selection.
			auto* const tab = window.agent_tab();
			window.tray_tabs()->setCurrentIndex(2);
			auto reviewing = wait_terms{ };
			if (!wait_until_reporting(reviewing, [&](wait_terms& aTerms) {
					QApplication::processEvents();
					return aTerms.require("comparison", surface->current_result() != nullptr && !window.showing_overview()); }, extended_agent_budget) || !e2e::select_right_side_of_change(*surface)) {
				return fail(*application, "anchored-lines-selection", reviewing.render());
			}
			tab->refresh_suggestions();
			QApplication::processEvents();
			if (!tab->lines_attached()) {
				tab->attach_lines();
				QApplication::processEvents();
			}
			if (!tab->lines_attached() || tab->lines_chip()->isHidden()) {
				return fail(*application, "anchored-lines-chip", tab->lines_chip_text().toStdString());
			}
			auto offered = wait_terms{ };
			if (!wait_until_reporting(offered, [&](wait_terms& aTerms) {
					QApplication::processEvents();
					aTerms.note_identifier("agent", panel->profile_selector()->currentText().toStdString());
					return aTerms.require("jsonl-kept", jsonlKept()); }, extended_agent_budget)) {
				return fail(*application, "anchored-agent-offered", offered.render());
			}
			tab->question_editor()->setPlainText(message);
		} else {
			chat->composer()->setPlainText(message);
		}
		QApplication::processEvents();
		const auto beforeContinuedSend = app::detail::
			github_application_fixture_access::agent_finding_evidence(
				*application);
		// Counted on the runtime the turn runs on: a comparison read again
		// (entering Review) replaces it, and its count starts again.
		const auto startsBeforeContinued = app::detail::github_application_fixture_access::agent_invocation_evidence(*application).Statistics.ProcessStarts;
		if (!jsonlKept()) {
			return fail(*application, "continued-agent-choice-kept", panel->profile_selector()->currentText().toStdString());
		}
		if (anchored) {
			// Opening the file in Review read the session's history again.
			// The Continue choice survived it: the chat still holds the
			// session the reviewer kept, asks nothing, and the tab's Send is
			// offered. Before the fix that reload moved the session to the
			// head on screen and the turn ran there.
			auto* const tab  = window.agent_tab();
			const auto  held = app::detail::github_application_fixture_access::agent_chat_evidence(*application);
			if (!held.Projection || held.Projection->Continuations.Required || !held.Session || held.Session->Id != keptSessionId || held.Session->Binding != keptBinding
				|| !tab->ask_button()->isEnabled()) {
				return fail(*application, "anchored-continue-kept",
							"required=" + std::to_string(held.Projection && held.Projection->Continuations.Required) + " kept="
								+ std::to_string(held.Session && held.Session->Binding == keptBinding) + " send=" + std::to_string(tab->ask_button()->isEnabled())
								+ " banner=" + tab->banner_text().toStdString());
			}
			tab->ask_button()->click();
		} else {
			chat->send_action()->trigger();
		}
		QApplication::processEvents();

		// The composition half, checked before the answer rather than after
		// it. One revision said three times - the binding the MCP helper is
		// pinned to, the binding record the frozen snapshot carries on disk,
		// and the session the reviewer kept - and it is not the head on
		// screen. BPR-0532 moved the freeze off the gesture: a continued turn
		// asks for its own revision's alignment first and is dispatched when
		// that answers or is refused, so this waits for the freeze the
		// dispatch writes instead of reading it out of the send.
		auto continuedFreeze = wait_terms{ };
		if (!wait_until_reporting(
				continuedFreeze,
				[&application, &beforeContinuedSend](wait_terms& aTerms) {
					QApplication::processEvents();
					const auto now = app::detail::
						github_application_fixture_access::agent_finding_evidence(
							*application);
					aTerms.note_identifier(
						"realignment", now.LastContinuationRealignment);
					return aTerms.require(
						"frozen-written",
						now.FrozenSnapshotWrites
							== beforeContinuedSend.FrozenSnapshotWrites + 1U);
				},
				extended_agent_budget)) {
			return fail(*application, "continued-freeze", continuedFreeze.render());
		}
		const auto composed = app::detail::
			github_application_fixture_access::agent_finding_evidence(
				*application);
		const auto pinnedBinding = composed.McpLaunch.has_value()
				&& composed.McpLaunch->Environment.size() == 2U
			? composed.McpLaunch->Environment[1].second
			: std::string{ };
		const auto recordedBinding
			= snapshot_binding_record(std::filesystem::path{
				composed.McpLaunch.has_value()
					? composed.McpLaunch->WorkingDirectory
					: std::string{ } });
		const auto keptEncoded
			= adapters::mcp::encode_revision_binding(keptBinding);
		const auto observedEncoded
			= adapters::mcp::encode_revision_binding(*afterContinue.Observed);
		const auto oldRevisionComposed = !keptEncoded.empty()
			&& keptEncoded != observedEncoded && pinnedBinding == keptEncoded
			&& recordedBinding == keptEncoded
			&& composed.FrozenSnapshotWrites
				== beforeContinuedSend.FrozenSnapshotWrites + 1U;
		// What the turn was actually dispatched with, and why. The two are one
		// claim: a re-alignment that answered froze this revision's own
		// identities, and any other reason froze nothing at all. The fixture
		// retains both revisions, so which of the two this course takes is the
		// composition's answer and not the fixture's.
		const auto continuedFrozen = snapshot_alignment_record(
			std::filesystem::path{ composed.McpLaunch.has_value()
									   ? composed.McpLaunch->WorkingDirectory
									   : std::string{ } });
		// What a re-alignment that answered must have produced: the old
		// revision's own identities, byte for byte, as the shipped diff path
		// independently computed them for that same revision before the review
		// left it. `keptFrozen` was read off disk then, from the turn that ran
		// against it, so this compares a recompute against an independent
		// compute rather than against itself.
		const auto realignedIdentities = continuedFrozen.Files == 1U
			&& keptFrozen.Files == 1U && !keptFrozen.Comparison.empty()
			&& continuedFrozen.Path == keptFrozen.Path
			&& continuedFrozen.Comparison == keptFrozen.Comparison
			&& continuedFrozen.LeftLineCount == keptFrozen.LeftLineCount
			&& continuedFrozen.RightLineCount == keptFrozen.RightLineCount
			&& continuedFrozen.Segments == keptFrozen.Segments
			&& continuedFrozen.Groups == keptFrozen.Groups
			&& continuedFrozen.Moves == keptFrozen.Moves;
		// The reason and the record are one claim. `none` means the old
		// revision was aligned again and its identities are what this turn
		// froze; any other reason means the documented fallback - nothing
		// frozen, every finding unanchored - and a turn that recorded one and
		// did the other would be lying about which revision it was answered
		// against.
		const auto realignmentStated
			= composed.LastContinuationRealignment == "none"
			? realignedIdentities
			: continuedFrozen.Files == 0U;
		// The anchored course requires all three, because the invariant above
		// is satisfied by a turn that froze nothing for a stated reason and
		// that is the behaviour this card exists to replace. The retarget must
		// be real - it sent only after the accepted comparison became the new
		// pair, so the pair the kept session names is not the pair on screen
		// and the request asks for something the current selection cannot
		// supply; the re-alignment must have answered rather than refused; and
		// what it produced must be the old revision's own identities.
		const auto anchoredFreeze = !anchored
			|| (composed.LastContinuationRealignmentRetargeted
				&& composed.LastContinuationRealignment == "none"
				&& realignedIdentities);
		if (!oldRevisionComposed || !realignmentStated || !anchoredFreeze) {
			std::cerr << "agent-chat-continued-composition:"
					  << "\npinned:" << pinnedBinding
					  << "\nrecorded:" << recordedBinding
					  << "\nkept:" << keptEncoded
					  << "\nobserved:" << observedEncoded
					  << "\nrealignment:" << composed.LastContinuationRealignment
					  << "\nretargeted:"
					  << composed.LastContinuationRealignmentRetargeted
					  << "\nfrozen-files:" << continuedFrozen.Files
					  << "\nfrozen-comparison:" << continuedFrozen.Comparison
					  << "\nkept-comparison:" << keptFrozen.Comparison
					  << "\nfrozen-segments:" << continuedFrozen.Segments.size()
					  << "\nkept-segments:" << keptFrozen.Segments.size()
					  << "\nfreezes:" << beforeContinuedSend.FrozenSnapshotWrites
					  << "->" << composed.FrozenSnapshotWrites << '\n';
			return fail(*application, "continued-old-revision-composition");
		}
		auto continuedAnswer = wait_terms{ };
		if (!wait_until_reporting(
				continuedAnswer,
				[&application, startsBeforeContinued](wait_terms& aTerms) {
					const auto invocationNow = app::detail::
						github_application_fixture_access::agent_invocation_evidence(
							*application);
					const auto chatNow = app::detail::
						github_application_fixture_access::agent_chat_evidence(
							*application);
					aTerms.note(
						"process",
						static_cast<std::uint64_t>(
							invocationNow.Statistics.ProcessStarts));
					aTerms.note(
						"replies",
						static_cast<std::uint64_t>(chatNow.Statistics.Replies));
					aTerms.note_identifier(
						"panel", chatNow.AgentPanelStatusText);
					return aTerms.require(
							   "second-run-quiescent",
							   invocationNow.Quiescent
								   && invocationNow.Statistics.ProcessStarts == startsBeforeContinued + 1U)
						&& aTerms.require(
							"second-reply-delivered",
							chatNow.Statistics.Replies == 2U);
				},
				extended_agent_budget)) {
			return fail(
				*application, "continued-turn", continuedAnswer.render());
		}
		QApplication::processEvents();
		detail_queued_finding(*application);
		const auto afterTurn = app::detail::
			github_application_fixture_access::agent_chat_evidence(*application);
		const auto continuedFinding = app::detail::
			github_application_fixture_access::agent_finding_evidence(
				*application);
		const auto continuedMutation = app::detail::
			github_application_fixture_access::review_mutation_evidence(
				*application);
		const auto continuedTurn = afterTurn.Statistics.Turns == 2U
			&& afterTurn.Statistics.SessionsStarted
				== beforeContinue.Statistics.SessionsStarted
			// The turn continued the session rather than starting a second
			// one, so nothing was adopted and the chat still holds the binding
			// it kept: an admission bound to the head on screen would have
			// retargeted it here, after the reviewer said not to.
			&& afterTurn.Statistics.SessionsAdopted
				== beforeContinue.Statistics.SessionsAdopted
			&& afterTurn.Session.has_value()
			&& afterTurn.Session->Id == keptSessionId
			&& afterTurn.Session->Binding == keptBinding
			&& afterTurn.LastTurn.has_value()
			// The turn ran under the session the reviewer kept, bound to the
			// revision that session was asked about and not to the one on
			// screen.
			&& afterTurn.LastTurn->Session.Id == keptSessionId
			&& afterTurn.LastTurn->Session.Binding == keptBinding
			&& afterTurn.Observed.has_value()
			&& afterTurn.LastTurn->Session.Binding != *afterTurn.Observed
			// Carrying the second question, and the agent received it once.
			&& afterTurn.LastTurn->Message == continued_message
			&& continuedFinding.QueuedClaim.find(
				   exactly_once_echo(continued_message))
				!= std::string::npos
			&& continuedFinding.FindingStatistics.Deliveries == 2U;
		// The turn completed. A binding change during a continued turn used to
		// supersede it, which arrived as `stale_result` and an answer the
		// reviewer asked for and never got; the panel names the outcome, so
		// the panel is where this is read.
		const auto continuedCompleted
			= afterTurn.AgentPanelStatusText.find("Finished: success")
			!= std::string::npos;
		// The finding the continued turn returned, validated against what that
		// turn froze. Frozen identities that no finding is checked against
		// would be a file on disk and nothing more; this is the queue's own
		// verdict on the answer the reviewer will read, and it can only say
		// `anchored` because the old revision's identities were there to
		// validate against.
		const auto anchoredFinding
			= !anchored || continuedFinding.QueuedAnchorState == "anchored (none)";
		const auto continuedNoMutation = continuedMutation.Submissions == 0U
			&& continuedMutation.TargetObservations == 0U
			&& continuedMutation.StoredComments == 0U;
		const auto continuedPassed = positive && staleRefused && keptSession
			&& oldRevisionComposed && anchoredFreeze && realignmentStated
			&& anchoredFinding && continuedTurn && continuedCompleted
			&& continuedNoMutation;
		if (!continuedPassed) {
			std::cerr << "agent-chat-continued-evidence:" << positive << ':'
					  << staleRefused << ':' << keptSession << ':'
					  << oldRevisionComposed << ':' << continuedTurn << ':'
					  << continuedCompleted << ':' << anchoredFinding << ':'
					  << continuedNoMutation << ':'
					  << afterTurn.Statistics.Turns << ':'
					  << afterTurn.Statistics.SessionsStarted << ':'
					  << afterTurn.Statistics.Continuations
					  << "\nqueued-claim:" << continuedFinding.QueuedClaim
					  << "\nanchor-state:" << continuedFinding.QueuedAnchorState
					  << "\nsession-state:" << afterTurn.SessionStateText
					  << "\npanel-status:" << afterTurn.AgentPanelStatusText
					  << '\n';
		}
		if (!shutdown(*application) || !continuedPassed) {
			return EXIT_FAILURE;
		}
		std::cout << (anchored ? "agent-chat-anchored-continuation:pass\n"
							   : "agent-chat-continued:pass\n");
		return EXIT_SUCCESS;
	}

	// The continuation that starts one. Exactly one session, and no process.
	const auto beforeChoice
		= app::detail::github_application_fixture_access::agent_chat_evidence(
			*application);
	const auto beforeChoiceInvocation
		= app::detail::github_application_fixture_access::agent_invocation_evidence(
			*application);
	// Chosen on the Agent tab's pinned-revision card.
	if (const auto why = press_tab_card(window, core::agent_continuation::start_new_session); !why.empty()) {
		return fail(*application, "continuation-card", why);
	}
	const auto afterChoice
		= app::detail::github_application_fixture_access::agent_chat_evidence(
			*application);
	const auto afterChoiceInvocation
		= app::detail::github_application_fixture_access::agent_invocation_evidence(
			*application);
	const auto startedOne = afterChoice.Statistics.Continuations
			== beforeChoice.Statistics.Continuations + 1U
		&& afterChoice.Statistics.SessionsStarted
			== beforeChoice.Statistics.SessionsStarted + 1U
		&& afterChoice.Statistics.SessionsAdopted
			== beforeChoice.Statistics.SessionsAdopted
		&& afterChoice.Session.has_value() && beforeChoice.Session.has_value()
		&& afterChoice.Session->Id != beforeChoice.Session->Id
		// The new session is bound to what the reviewer is looking at now; the
		// old one kept the revision it was asked about.
		&& afterChoice.Observed.has_value()
		&& afterChoice.Session->Binding == *afterChoice.Observed
		&& beforeChoice.Session->Binding != *afterChoice.Observed
		// A continuation choice starts a session, and starts no process.
		&& afterChoiceInvocation.Statistics.ProcessStarts
			== beforeChoiceInvocation.Statistics.ProcessStarts
		&& afterChoiceInvocation.AgentProcessLauncherInvocations
			== beforeChoiceInvocation.AgentProcessLauncherInvocations
		&& chat->send_action()->isEnabled();

	const auto passed = positive && staleRefused && startedOne
		&& noGithubMutation;
	if (!passed) {
		std::cerr << "agent-chat-stale-evidence:" << positive << ':'
				  << staleRefused << ':' << startedOne << ':' << noGithubMutation
				  << ':' << afterStaleSend.Statistics.Refusals << ':'
				  << afterChoice.Statistics.SessionsStarted << ':'
				  << afterChoice.Statistics.Continuations
				  << "\npanel-status:" << afterStaleSend.AgentPanelStatusText
				  << "\nsession-state:" << afterChoice.SessionStateText << '\n';
	}
	if (!shutdown(*application) || !passed) {
		return EXIT_FAILURE;
	}
	std::cout << "agent-chat-stale:pass\n";
	return EXIT_SUCCESS;
}
