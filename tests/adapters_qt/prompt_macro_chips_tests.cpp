/// \file
/// \brief RFC-BPR-0125 milestone 2 ([[BPR-2145]]): the Agent tab's chips are
/// the core's offers.
///
/// \details Through the window's own Agent tab and the side chat panel it
/// sends with: the shipped chips and the requests they send equal today's
/// (AC05); a macro whose name is not its template sends its expansion,
/// Shift drafts it, typed words survive and `{cursor}` finishes in the field
/// (AC06); tooltip, accessible description and the sent turn's name and fold,
/// read back as a restart reads it, through the store (AC07); five chips and
/// More (AC08); values never bring a skill or a command (AC09); a drafted
/// macro keeps its subject and kind behind a removable chip (AC10).
///
/// With `BPR_PROMPT_RENDER_ROOT` set, the chips, a tooltip, More, the sent
/// turn and the drafted chip are saved there as PNGs.

#include "bpr/adapters/sqlite/agent_setup_store.hpp"
#include "bpr/application/manual_executor.hpp"
#include "bpr/application/prompt_turn_name_host.hpp"
#include "bpr/core/agent_question.hpp"
#include "bpr/core/prompt_macro.hpp"
#include "bpr/core/prompt_surfaces.hpp"
#include "bpr/core/quick_ask.hpp"
#include "bpr/qt/agent_launch_panel.hpp"
#include "bpr/qt/agent_suggestion_list.hpp"
#include "bpr/qt/agent_tab_view.hpp"
#include "bpr/qt/settings_window.hpp"
#include "bpr/qt/side_chat_panel.hpp"
#include "bpr/qt/skill_completer.hpp"
#include "bpr/qt/workbench_window.hpp"

#include "../support/qt_prompt_sources.hpp"
#include "../support/scratch_directory.hpp"

#include <QAction>
#include <QApplication>
#include <QContextMenuEvent>
#include <QFileInfo>
#include <QFrame>
#include <QKeyEvent>
#include <QLabel>
#include <QListWidget>
#include <QMenu>
#include <QMouseEvent>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QStatusBar>
#include <QTabWidget>
#include <QToolButton>
#include <QToolTip>
#include <QVBoxLayout>

#include <algorithm>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <optional>
#include <string>
#include <vector>

namespace {
	using namespace bpr;

	void expect(const bool aCondition, const std::string& aMessage)
	{
		if (!aCondition) {
			std::cerr << "FAILED: " << aMessage << '\n';
			std::exit(EXIT_FAILURE);
		}
	}

	void settle()
	{
		for (int pass = 0; pass < 4; ++pass) {
			QApplication::processEvents();
		}
	}

	auto render_root() -> QString { return qEnvironmentVariable("BPR_PROMPT_RENDER_ROOT"); }

	void render(QWidget& aWidget, const QString& aName)
	{
		if (const auto root = render_root(); !root.isEmpty()) {
			const auto scheme = qEnvironmentVariable("BPR_NATIVE_LOOK_SCHEME", QStringLiteral("offscreen"));
			expect(aWidget.grab().save(root + QLatin1Char{ '/' } + aName + QLatin1Char{ '-' } + scheme + QStringLiteral(".png"), "PNG"), "render saved: " + aName.toStdString());
		}
	}

	/// A tooltip as Qt draws one: its palette, frame and words.
	void render_tooltip(const QString& aText, const QString& aName)
	{
		if (render_root().isEmpty()) {
			return;
		}
		auto tip = QLabel{ aText };
		tip.setPalette(QToolTip::palette());
		tip.setFont(QToolTip::font());
		tip.setFrameShape(QFrame::Box);
		tip.setMargin(6);
		tip.setAutoFillBackground(true);
		tip.adjustSize();
		render(tip, aName);
	}

	void click(QPushButton& aButton, const Qt::KeyboardModifiers aModifiers)
	{
		const auto at      = QPointF{ aButton.rect().center() };
		auto       press   = QMouseEvent{ QEvent::MouseButtonPress, at, at, at, Qt::LeftButton, Qt::LeftButton, aModifiers };
		auto       release = QMouseEvent{ QEvent::MouseButtonRelease, at, at, at, Qt::LeftButton, Qt::NoButton, aModifiers };
		QCoreApplication::sendEvent(&aButton, &press);
		QCoreApplication::sendEvent(&aButton, &release);
		settle();
	}

	struct harness
	{
		harness()
		{
			Window.resize(1'280, 860);
			Window.show();
			auto opened   = application::workbench_projection{ };
			auto commands = core::workbench_command_delta{ };
			for (std::size_t index = 0U; index < core::workbench_command_count; ++index) {
				commands.Commands[index] = { .Id = static_cast<core::workbench_command_id>(index), .Enabled = true, .DisabledReason = core::workbench_reason_code::none };
			}
			opened.Commands = commands;
			opened.Drawers  = core::workbench_drawer_delta{ .Files = core::workbench_drawer_state::expanded, .Conversations = core::workbench_drawer_state::expanded };
			opened.Layout   = application::workbench_layout_delta{ .FilesWidth = 260U, .ConversationsWidth = 520U };
			Window.publish(opened);
			settle();
			Window.choose_modality(qt::review_modality::review);
			settle();
			Window.open_agent_action()->trigger();
			settle();
			auto profile        = core::agent_profile{ };
			profile.Id          = core::entry_profile_id(core::agent_protocol::codex_jsonl_exec, 1U);
			profile.Protocol    = core::agent_protocol::codex_jsonl_exec;
			profile.DisplayName = "Fixture agent";
			profile.Executable  = "/usr/bin/true";
			Window.agent_panel()->offer_profiles(std::vector{ profile });
			settle();
			const auto binding = core::agent_revision_binding{ .Host = core::git_host_id{ 1 }, .Repository = core::repository_id{ 2 }, .PullRequest = core::pull_request_id{ 3 }, .BaseOid = *core::parse_git_commit_oid("1111111111111111111111111111111111111111"), .HeadOid = *core::parse_git_commit_oid("2222222222222222222222222222222222222222"), .LeftEpoch = core::epoch_ordinal{ 1 }, .RightEpoch = core::epoch_ordinal{ 2 } };
			const auto session = core::agent_session{ .Id = core::agent_session_id{ 1U }, .Profile = profile.Id, .Binding = binding };
			Window.side_chat()->set_dispatch([this](qt::side_chat_intent aIntent) {
				if (const auto* const send = std::get_if<qt::send_chat_message_intent>(&aIntent)) {
					Sends.push_back(*send);
				}
			});
			Window.side_chat()->present(qt::side_chat_projection{
				.Session        = session,
				.Continuations  = core::offer_agent_continuations(session, binding),
				.Chat           = { .Scope = { .Kind = core::agent_chat_scope_kind::pull_request } },
				.PrivateContext = { .Session = session.Id },
			});
			settle();
			tab().set_suggestion_context([this] { return Context; });
			// [[BPR-2181]] (AC13). The shipped set, decided as a window's
			// composition decides it before the profile's own arrives.
			tests::install_prompt_source(tab(), tests::shipped_placed_prompts());
			tab().refresh();
			settle();
		}

		auto tab() -> qt::agent_tab_view& { return *Window.agent_tab(); }
		auto field() -> QPlainTextEdit& { return *Window.agent_tab()->question_editor(); }

		void set_context(qt::agent_suggestion_context aContext)
		{
			Context = std::move(aContext);
			tab().refresh_suggestions();
			settle();
		}

		auto chip(const QString& aLabel) -> QPushButton*
		{
			for (auto* const button : tab().suggestion_buttons()) {
				if (button->property("agentPrompt").toString() == aLabel) {
					return button;
				}
			}
			return nullptr;
		}

		/// Admits the last send as a turn and ends it, as the host would.
		void answer(const QString& aReply)
		{
			auto identity                 = application::agent_invocation_projection_identity{ };
			identity.ApplicationSession   = core::application_session_id{ 1U };
			identity.Session.Id           = core::agent_session_id{ 9U };
			identity.InvocationGeneration = ++Generation;
			Window.agent_panel()->admit(identity);
			Window.agent_panel()->start(identity, application::prepared_workspace{ .Path = "/tmp/workspace" });
			settle();
			Window.agent_panel()->finish(identity, application::agent_run_result{ .Session = identity.Session.Id, .Outcome = application::agent_run_outcome::success });
			static_cast<void>(aReply);
			settle();
		}

		qt::workbench_window                      Window;
		qt::agent_suggestion_context              Context;
		std::vector<qt::send_chat_message_intent> Sends;
		unsigned                                  Generation = 0U;
	};

	auto pull_request() -> core::prompt_pull_request
	{
		auto names   = core::prompt_pull_request{ };
		names.Number = 482U;
		names.Title  = "Faster renderer";
		names.Url    = "https://github.com/octo/app/pull/482";
		names.Author = "octo";
		names.Base   = "main";
		names.Head   = "fast-render";
		return names;
	}

	auto shipped() -> std::vector<core::prompt_macro> { return core::merge_prompt_macros(core::shipped_prompt_macros(), { }).macros(); }

	/// The reviewer's own macro in the Agent tab, after the built-ins.
	auto own(std::string aId, std::string aName, std::string aTemplate, const core::prompt_subject aSubject = core::prompt_subject::pull_request, const core::prompt_ask aAsk = core::prompt_ask::question) -> core::prompt_macro
	{
		auto macro          = core::prompt_macro{ };
		macro.Id            = std::move(aId);
		macro.Place         = core::prompt_place::agent_tab;
		macro.Body.Name     = std::move(aName);
		macro.Body.Template = std::move(aTemplate);
		macro.Body.Subject  = aSubject;
		macro.Body.Result   = core::result_of_kind(aAsk, macro.Place);
		return macro;
	}

	/// What today's widget sent for one chip: its words, and the subject the
	/// core decided from the subject and review flag the widget carried.
	auto today(const QString& aText, const std::optional<core::agent_suggested_subject> aSubject, const bool aReview, const qt::agent_suggestion_context& aContext, const bool aLinesAttached) -> std::pair<std::string, std::optional<core::agent_question>>
	{
		return { aText.toStdString(), core::decide_agent_question({ .LinesAttached = aLinesAttached, .LinesSelected = aContext.Lines.has_value(), .Suggested = aSubject, .Review = aReview, .OpenFile = aContext.OpenFile.toStdString() }) };
	}

	// [[BPR-2224]]. Quiet updates may arrive in a send, before the composer
	// has finished storing the pending typed words.
	void test_composed_features_survive_an_interleaved_send()
	{
		auto       view  = harness{ };
		auto&      tab   = view.tab();
		const auto typed = QStringLiteral("What should the author check?");
		view.field().setPlainText(typed);
		tab.ask_button()->click();
		view.Window.side_chat()->set_dispatch([&tab](qt::side_chat_intent aIntent) {
			if (std::holds_alternative<qt::send_chat_message_intent>(aIntent)) {
				tab.present_launch_features({ "suggested-comment" });
				tab.present_composed_run(tab.run(), qt::agent_tab_run_change::quiet);
			}
		});
		view.field().setPlainText(typed);
		tab.ask_button()->click();
		view.answer(QStringLiteral("A first answer."));
		expect(tab.turn_count() == 1U && tab.turn_declared_features(0U) == std::vector<std::string>{ "suggested-comment" }, "only admission consumes the declaration frozen at launch");
		view.Window.side_chat()->set_dispatch([](qt::side_chat_intent) { });
		view.field().setPlainText(QStringLiteral("A different question"));
		tab.ask_button()->click();
		view.answer(QStringLiteral("A second answer."));
		expect(tab.turn_count() == 2U && tab.turn_declared_features(1U).empty(), "the next turn cannot inherit a consumed declaration");
	}

	void test_ac05_shipped_chips_send_todays_requests(harness& aHarness)
	{
		auto& tab = aHarness.tab();
		expect(tab.suggestions() == QStringList{ QStringLiteral("Review this pull request"), QStringLiteral("What could this change break?") }, "AC05 with nothing open: today's two chips");
		auto context        = qt::agent_suggestion_context{ };
		context.OpenFile    = QStringLiteral("src/render/renderer.cpp");
		context.PullRequest = pull_request();
		context.Repository  = "octo/app";
		aHarness.set_context(context);
		// [[BPR-2179]]: the pull request's chips, then the file's, each in
		// its surface's order.
		expect(tab.suggestions() == QStringList{ QStringLiteral("Review this pull request"), QStringLiteral("What could this change break?"), QStringLiteral("Review src/render/renderer.cpp") }, "AC05 a file open adds Review <file>");
		render(*tab.suggestions_widget(), QStringLiteral("rfc0125-m2-chips-shipped"));
		context.Lines = std::pair{ 34U, 34U };
		aHarness.set_context(context);
		expect(tab.suggestions().back() == QStringLiteral("Explain src/render/renderer.cpp line 34"), "AC05 one line: Explain <file> line <n>");
		context.Lines = std::pair{ 34U, 36U };
		aHarness.set_context(context);
		expect(tab.suggestions().back() == QStringLiteral("Explain the selected block (src/render/renderer.cpp lines 34–36)"), "AC05 several: Explain the selected block (<file> lines a–b)");

		// Each built-in sends what today's widget sent: its words, its subject
		// and its entry point, with no skill text to read but its own.
		const auto expected = std::vector<std::tuple<QString, std::optional<core::agent_suggested_subject>, bool>>{
			{ QStringLiteral("Review this pull request"), core::agent_suggested_subject::pull_request, true },
			{ QStringLiteral("Review src/render/renderer.cpp"), core::agent_suggested_subject::open_file, true },
			{ QStringLiteral("What could this change break?"), core::agent_suggested_subject::pull_request, false },
			{ QStringLiteral("Explain the selected block (src/render/renderer.cpp lines 34–36)"), core::agent_suggested_subject::selected_lines, false },
		};
		for (const auto& [label, subject, review] : expected) {
			aHarness.field().clear();
			const auto sent = aHarness.Sends.size();
			auto*      chip = aHarness.chip(label);
			expect(chip != nullptr, "AC05 the chip is offered: " + label.toStdString());
			click(*chip, Qt::NoModifier);
			expect(aHarness.Sends.size() == sent + 1U, "AC05 a click sends: " + label.toStdString());
			const auto& send = aHarness.Sends.back();
			const auto  was  = today(label, subject, review, context, tab.lines_attached());
			// [[BPR-2219]]. A review chip is shown by its name and sends its
			// body: its instructions, which open with the name.
			// [[BPR-2227]]. What could this change break? names the Suggested
			// change it may write, and every prompt's Result rides its question.
			const auto breaks   = label == QStringLiteral("What could this change break?");
			const auto builtins = shipped();
			const auto breaking = std::ranges::find(builtins, "agent-tab.what-could-break", &core::prompt_macro::Id);
			expect(breaking != builtins.end() && breaking->Body.Template.starts_with("What could this change break? Show a small exact fix as /bpr:suggested-change.") && breaking->Body.Template.contains("<template>"), "the shipped risk report includes its editable template");
			const auto words = breaks ? breaking->Body.Template : was.first;
			const auto text  = review ? send.Text.starts_with(label.toStdString() + " as a careful colleague would") && send.Text.find("Sections, in this order") != std::string::npos : send.Text == words;
			auto       asked = send.Question;
			if (asked) {
				asked->Result.reset();
			}
			expect(text && asked == was.second && send.Action.entry_point() == was.second->EntryPoint, "AC05 the chip sends its complete prompt and context: " + label.toStdString());
			const auto result = review ? core::prompt_result::findings_report : breaks ? core::prompt_result::report
																					   : core::prompt_result::answer;
			expect(send.Question && send.Question->Result == std::optional{ result }, "the prompt's Result rides its question: " + label.toStdString());
			// [[BPR-2227]]: no skill, as today; the Features its row names ride
			// with its own text's references.
			const auto references = review ? std::string{ "/bpr:suggested-comment /bpr:suggested-change" } : breaks ? std::string{ "/bpr:suggested-change" }
																													: std::string{ };
			expect(send.SkillText == std::optional{ references }, "AC05 a built-in's own text names no skill, only its Features: " + label.toStdString() + " skill text=" + send.SkillText.value_or("<none>"));
		}

		// A conversation: today's four, the reply only where one can be written.
		auto chip    = qt::agent_conversation_chip{ };
		chip.Key     = "thread:1";
		chip.Text    = QStringLiteral("src/cache.cpp line 42");
		chip.Replies = true;
		tab.set_conversation_chip(chip);
		tab.refresh_suggestions();
		settle();
		expect(tab.suggestions() == QStringList{ QStringLiteral("Summarize this conversation"), QStringLiteral("Is the concern raised here right?"), QStringLiteral("Draft a reply to this conversation") }, "AC05 a thread's chips");
		aHarness.field().clear();
		click(*aHarness.chip(QStringLiteral("Draft a reply to this conversation")), Qt::NoModifier);
		expect(aHarness.Sends.back().Text == "Draft a reply to this conversation as /bpr:suggested-comment." && aHarness.Sends.back().Question && aHarness.Sends.back().Question->Subject == core::agent_question_subject::conversation
				   && aHarness.Sends.back().Question->EntryPoint == core::agent_entry_point::ask_about_conversation,
			   "AC05 a conversation chip asks about the conversation, as today");
		chip.Replies = false;
		tab.set_conversation_chip(chip);
		tab.refresh_suggestions();
		settle();
		expect(tab.suggestions().back() == QStringLiteral("Explain the code this comment is on"), "AC05 my own comment offers no reply");
		tab.set_conversation_chip(std::nullopt);
		context.Lines.reset();
		aHarness.set_context(context);
	}

	void test_ac06_expansion_draft_and_finish(harness& aHarness)
	{
		auto& tab    = aHarness.tab();
		auto  macros = shipped();
		macros.push_back(own("own.security", "Security pass on {file.name}", "Check {file} for injection and unsafe deserialisation. Say which lines.", core::prompt_subject::open_file));
		macros.push_back(own("own.focus", "Ask about a part of {file.name}…", "In {file}, look only at {cursor} and say what could break.", core::prompt_subject::open_file));
		tests::install_prompt_source(tab, macros);
		settle();
		const auto name      = QStringLiteral("Security pass on renderer.cpp");
		const auto expansion = QStringLiteral("Check src/render/renderer.cpp for injection and unsafe deserialisation. Say which lines.");
		expect(tab.suggestions().contains(name), "AC06 the reviewer's macro is a chip under its name");
		aHarness.field().clear();
		click(*aHarness.chip(name), Qt::NoModifier);
		expect(aHarness.Sends.back().Text == expansion.toStdString() && aHarness.Sends.back().Question && aHarness.Sends.back().Question->Subject == core::agent_question_subject::file,
			   "AC06 a click sends the expansion, not the name, about the open file");
		const auto sent = aHarness.Sends.size();
		aHarness.field().clear();
		click(*aHarness.chip(name), Qt::ShiftModifier);
		expect(aHarness.Sends.size() == sent && aHarness.field().toPlainText() == expansion && aHarness.field().textCursor().position() == expansion.size(), "AC06 Shift-click puts the expansion in the field, caret at its end, and sends nothing");
		aHarness.field().clear();
		aHarness.field().setPlainText(QStringLiteral("my own words"));
		click(*aHarness.chip(name), Qt::NoModifier);
		expect(aHarness.Sends.size() == sent + 1U && aHarness.Sends.back().Text == expansion.toStdString() && aHarness.field().toPlainText() == QStringLiteral("my own words"), "AC06 typed words survive a click, as before");
		aHarness.field().clear();
		const auto focus = QStringLiteral("Ask about a part of renderer.cpp…");
		click(*aHarness.chip(focus), Qt::NoModifier);
		expect(aHarness.Sends.size() == sent + 1U && aHarness.field().toPlainText() == QStringLiteral("In src/render/renderer.cpp, look only at  and say what could break.")
				   && aHarness.field().textCursor().position() == QStringLiteral("In src/render/renderer.cpp, look only at ").size(),
			   "AC06 a {cursor} macro is put in the field by a plain click, the caret at the mark");
		aHarness.field().clear();
		tests::install_prompt_source(tab, shipped());
		settle();
	}

	void test_ac07_tooltip_turn_and_restart(harness& aHarness)
	{
		auto& tab          = aHarness.tab();
		auto  macros       = shipped();
		auto  longTemplate = std::string{ "Check {file} line by line:" };
		for (auto line = 1; line <= 14; ++line) {
			longTemplate += "\n" + std::to_string(line) + ". look for one more kind of mistake";
		}
		macros.push_back(own("own.long", "Long pass on {file.name}", longTemplate, core::prompt_subject::open_file));
		tests::install_prompt_source(tab, macros);
		settle();
		auto* const chip = aHarness.chip(QStringLiteral("Long pass on renderer.cpp"));
		expect(chip != nullptr, "AC07 the long macro is a chip");
		const auto expansion = chip->property("agentPromptExpansion").toString();
		expect(chip->toolTip().contains(expansion.section(QLatin1Char{ '\n' }, 0, 11)) && chip->toolTip().contains(QStringLiteral("and 3 more lines")) && chip->toolTip().endsWith(QStringLiteral("Click to send. Shift-click to edit before sending.")),
			   "AC07 the tooltip holds the expansion's first 12 lines and how to send or edit it");
		expect(chip->accessibleName() == QStringLiteral("Long pass on renderer.cpp") && chip->accessibleDescription().startsWith(expansion.section(QLatin1Char{ '\n' }, 0, 0))
				   && chip->accessibleDescription().contains(QStringLiteral("Click to send. Shift-click or ")),
			   "AC07 the accessible name is the chip's text; its description holds the expansion and how to send or edit it");
		render_tooltip(chip->toolTip(), QStringLiteral("rfc0125-m2-tooltip"));

		aHarness.field().clear();
		click(*chip, Qt::NoModifier);
		aHarness.answer(QStringLiteral("Lines 12 and 40 read user input unchecked."));
		const auto turn = tab.turn_count() - 1U;
		expect(tab.turn_name(turn) == QStringLiteral("Long pass on renderer.cpp") && tab.turn_question(turn) == expansion, "AC07 the turn shows the sent text under the macro's name");
		auto* const showAll = tab.turn_show_all(turn);
		auto* const shown   = tab.findChildren<QLabel*>(QStringLiteral("agentTurnQuestionText")).back();
		// [[BPR-2219]] (look review-report-v001, owner: "All of this extra
		// context from a prompt we select should be hidden"): a turn sent
		// under a prompt's name shows the name alone; what was sent is behind
		// Show prompt, whole.
		expect(showAll != nullptr && showAll->text() == QStringLiteral("Show prompt") && !shown->isVisibleTo(&tab), "AC07 the sent text is behind Show prompt, the name alone showing");
		// Look review-report-v003 (owner: "the little indigo ai symbol next
		// to anything coming from an app prompt in the transcript"): the
		// agent glyph stands before the prompt's name, on the name's row
		// with Show prompt; a turn that was typed has none.
		{
			auto* const name   = tab.findChildren<QLabel*>(QStringLiteral("agentTurnName")).back();
			const auto  glyphs = tab.findChildren<QLabel*>(QStringLiteral("agentTurnPromptGlyph"));
			expect(!glyphs.isEmpty() && !glyphs.back()->pixmap().isNull() && glyphs.back()->parentWidget() == name->parentWidget() && glyphs.back()->isVisibleTo(&tab)
					   && glyphs.back()->mapTo(&tab, QPoint{ }).x() < name->mapTo(&tab, QPoint{ }).x() && showAll->mapTo(&tab, QPoint{ }).x() > name->mapTo(&tab, QPoint{ }).x()
					   && std::abs(showAll->mapTo(&tab, QPoint{ }).y() - name->mapTo(&tab, QPoint{ }).y()) < name->height() + 8,
				   "AC07 the agent glyph stands before the prompt's name, and Show prompt on the same row");
			expect(glyphs.size() == tab.findChildren<QLabel*>(QStringLiteral("agentTurnName")).size(), "AC07 only a turn sent under a prompt's name wears the glyph");
		}
		if (auto* const box = showAll->parentWidget() != nullptr ? showAll->parentWidget()->parentWidget() : nullptr; box != nullptr) {
			render(*box, QStringLiteral("rfc0125-m2-sent-turn-folded"));
		}
		showAll->click();
		settle();
		expect(showAll->text() == QStringLiteral("Hide prompt") && shown->isVisibleTo(&tab) && shown->text().count(QLatin1Char{ '\n' }) + shown->text().count(QStringLiteral("<br>")) == 14,
			   "AC07 Show prompt shows every line of what was sent");
		showAll->click();
		settle();

		// The kept thread, as the window keeps it, through the profile's store,
		// then read back by a new store and host as a restart reads it.
		const auto kept = tab.thread_turns();
		expect(!kept.empty() && kept.back().Name == QStringLiteral("Long pass on renderer.cpp"), "AC07 the kept turn keeps its name");
		// [[BPR-2205]]. An owner-private root, resolved (the store follows no
		// link: /var is one on macOS). On Windows a QTemporaryDir inherits the
		// temporary directory's shared access, and the store rightly refused it.
		const auto                      rootPath = bpr::tests::make_scratch_directory("bpr-prompt-turn-names");
		const bpr::tests::scratch_guard ownedRoot{ rootPath };
		{
			auto store        = adapters::sqlite::make_prompt_turn_name_store(rootPath);
			auto lane         = application::manual_executor{ };
			auto dependencies = application::prompt_turn_name_dependencies{ .Store = store.get(), .Effects = &lane, .Decision = &lane };
			auto host         = application::prompt_turn_name_host{ std::move(dependencies) };
			host.load();
			lane.drain();
			host.remember({ .Asked = kept.back().Question.toStdString(), .Name = kept.back().Name.toStdString() });
			lane.drain();
			host.shutdown();
		}
		auto store        = adapters::sqlite::make_prompt_turn_name_store(rootPath);
		auto lane         = application::manual_executor{ };
		auto dependencies = application::prompt_turn_name_dependencies{ .Store = store.get(), .Effects = &lane, .Decision = &lane };
		auto host         = application::prompt_turn_name_host{ std::move(dependencies) };
		host.load();
		lane.drain();
		const auto recalled = host.names().recall(kept.back().Question.toStdString());
		if (recalled != std::optional<std::string>{ "Long pass on renderer.cpp" }) {
			// Straight to the store, past the host: which of open, write and
			// read refuses.
			auto       probe  = adapters::sqlite::make_prompt_turn_name_store(rootPath);
			const auto wrote  = probe->store({ .Asked = "probe question", .Name = "Probe name" });
			const auto loaded = probe->load();
			std::cerr << "prompt-turn-names: root=" << rootPath.string() << " probe_wrote=" << wrote << " probe_loaded=" << loaded.has_value() << " rows=" << (loaded ? loaded->size() : 0U) << '\n';
		}
		expect(recalled == std::optional<std::string>{ "Long pass on renderer.cpp" }, "AC07 the store gives the name back after a restart");
		auto restarted = kept;
		for (auto& each : restarted) {
			each.Name.clear();
		}
		restarted.back().Name = QString::fromStdString(*recalled);
		tab.present_thread(restarted);
		settle();
		expect(tab.turn_name(tab.turn_count() - 1U) == QStringLiteral("Long pass on renderer.cpp") && tab.turn_show_all(tab.turn_count() - 1U) != nullptr, "AC07 the thread read back shows the same name and fold");
		host.shutdown();
		tab.present_thread({ });
		tests::install_prompt_source(tab, shipped());
		settle();
	}

	void test_ac08_more_and_focus(harness& aHarness)
	{
		auto& tab    = aHarness.tab();
		auto  macros = shipped();
		for (const auto* const word : { "Naming", "Tests", "Errors", "Docs" }) {
			macros.push_back(own(std::string{ "own." } + word, std::string{ "Check " } + word, std::string{ "Check the " } + word + " in {repo} #{pr.number}."));
		}
		tests::install_prompt_source(tab, macros);
		settle();
		auto* const list = tab.suggestion_list();
		expect(tab.suggestions().size() == 5U && list->more().size() == 2U && list->more_button() != nullptr && list->more_button()->text() == QStringLiteral("More prompts (2)…"),
			   "AC08 with seven matching: five chips, then More prompts (2)…");
		expect(list->more_menu() != nullptr && list->more_menu()->actions().size() == 2 && list->more_menu()->actions().front()->text() == QStringLiteral("Check Errors"), "AC08 More's menu holds the rest, in order");
		render(*tab.suggestions_widget(), QStringLiteral("rfc0125-m2-chips-more"));
		list->more_button()->click();
		settle();
		render(*list->more_menu(), QStringLiteral("rfc0125-m2-more-menu"));
		const auto sent = aHarness.Sends.size();
		list->more_menu()->actions().front()->trigger();
		settle();
		expect(aHarness.Sends.size() == sent + 1U && aHarness.Sends.back().Text == "Check the Errors in octo/app #482.", "AC08 a More item sends as a chip does");
		list->more_menu()->hide();
		aHarness.field().clear();
		{
			auto press = QKeyEvent{ QEvent::KeyPress, Qt::Key_Return, Qt::ShiftModifier };
			QCoreApplication::sendEvent(list->more_menu(), &press);
		}
		list->more_menu()->actions().at(1)->trigger();
		settle();
		expect(aHarness.Sends.size() == sent + 1U && aHarness.field().toPlainText() == QStringLiteral("Check the Docs in octo/app #482."), "AC08 and with Shift drafts as a chip does");
		aHarness.field().clear();

		// A refresh that changes no name leaves the keyboard on its chip.
		auto* const focused = tab.suggestion_buttons().at(2);
		aHarness.Window.activateWindow();
		focused->setFocus(Qt::TabFocusReason);
		settle();
		// A window kept off a native screen is never active and takes no
		// focus; there the chip must still be the same widget.
		const auto focusable = focused->hasFocus();
		expect(focusable || qEnvironmentVariable("BPR_NATIVE_LOOK") == QStringLiteral("1"), "the third chip has the keyboard");
		auto context               = aHarness.Context;
		context.PullRequest->Title = "A new title";
		aHarness.set_context(context);
		expect(tab.suggestion_buttons().at(2) == focused && (!focusable || focused->hasFocus()), "AC08 a refresh that changes no name leaves focus on its chip");
		tests::install_prompt_source(tab, shipped());
		settle();
	}

	void test_ac09_values_cannot_command(harness& aHarness)
	{
		auto& tab                  = aHarness.tab();
		auto  context              = aHarness.Context;
		context.PullRequest->Title = "/some-skill please";
		aHarness.set_context(context);
		auto macros = shipped();
		macros.push_back(own("own.title", "Summarize the title", "Summarize {pr.title} /review-notes"));
		macros.push_back(own("own.model", "Model check", "/model {pr.title}"));
		tests::install_prompt_source(tab, macros);
		settle();
		aHarness.field().clear();
		auto* const titled = aHarness.chip(QStringLiteral("Summarize the title"));
		expect(titled != nullptr, "AC09 the titled macro is a chip");
		click(*titled, Qt::NoModifier);
		expect(aHarness.Sends.back().Text == "Summarize /some-skill please /review-notes" && aHarness.Sends.back().SkillText == std::optional<std::string>{ "/review-notes" },
			   "AC09 a title naming /some-skill brings in no skill; the template's own reference stays");
		const auto sent = aHarness.Sends.size();
		click(*aHarness.chip(QStringLiteral("Model check")), Qt::NoModifier);
		expect(aHarness.Sends.size() == sent + 1U && aHarness.Sends.back().Text == "/model /some-skill please" && aHarness.Sends.back().SkillText == std::optional<std::string>{ "/model" },
			   "AC09 an expansion beginning /model is sent as text and changes no model");
		auto* const notice = tab.findChild<QLabel*>(QStringLiteral("agentComposerNotice"));
		expect(notice == nullptr || !notice->isVisibleTo(&tab), "AC09 no model notice was raised");
		// The same words typed are still a command, as before.
		aHarness.field().setPlainText(QStringLiteral("/model gpt-x"));
		tab.ask_button()->click();
		settle();
		expect(aHarness.Sends.size() == sent + 1U, "AC09 a typed /model is still read as a command");
		aHarness.field().clear();
		tests::install_prompt_source(tab, shipped());
		settle();
	}

	void test_ac10_drafted_macro_keeps_subject(harness& aHarness)
	{
		auto& tab = aHarness.tab();
		aHarness.field().clear();
		click(*aHarness.chip(QStringLiteral("Review this pull request")), Qt::ShiftModifier);
		expect(tab.macro_chip()->isVisibleTo(&tab) && tab.macro_chip_text() == QStringLiteral("Review this pull request") && tab.macro_chip_close()->accessibleName() == QStringLiteral("Remove the suggested prompt"),
			   "AC10 a drafted macro shows its chip in the field");
		render(*tab.question_field(), QStringLiteral("rfc0125-m2-drafted-chip"));
		aHarness.field().moveCursor(QTextCursor::End);
		aHarness.field().insertPlainText(QStringLiteral(", focusing on the cache"));
		const auto sent = aHarness.Sends.size();
		tab.ask_button()->click();
		settle();
		expect(aHarness.Sends.size() == sent + 1U && aHarness.Sends.back().Text.starts_with("Review this pull request as a careful colleague would") && aHarness.Sends.back().Text.ends_with(", focusing on the cache") && aHarness.Sends.back().Question
				   && aHarness.Sends.back().Question->EntryPoint == core::agent_entry_point::run_ai_review && !aHarness.Sends.back().SkillText,
			   "AC10 edited and sent, it keeps its subject and kind: a review");
		aHarness.answer(QStringLiteral("Reviewed."));
		expect(!tab.macro_chip()->isVisibleTo(&tab), "the chip goes with the sent question");
		expect(tab.turn_name(tab.turn_count() - 1U) == QStringLiteral("Review this pull request"), "the edited turn shows the prompt it was sent as");
		// [[BPR-2237]]. The reviewer's words are not behind Show prompt: an
		// edited prompt's turn shows its text as written, under the name.
		{
			const auto  edited = tab.turn_count() - 1U;
			auto* const text   = tab.turn_question_label(edited);
			auto* const fold   = tab.turn_show_all(edited);
			expect(text != nullptr && text->isVisibleTo(&tab) && text->text().contains(QStringLiteral("Review this pull request as a careful colleague")) && fold != nullptr && fold->text() == QStringLiteral("Show all"),
				   "an edited prompt's turn shows what was sent, as written, folded past six lines as a typed question is, with no Show prompt");
			fold->click();
			settle();
			expect(text->text().contains(QStringLiteral("focusing on the cache")) && fold->text() == QStringLiteral("Show less"), "Show all shows the reviewer's own words");
			expect(!tab.thread_turns().empty() && tab.thread_turns().back().Edited && tab.thread_turns().back().Name == QStringLiteral("Review this pull request"), "the kept turn says it was edited");
			auto* const box = text->parentWidget();
			if (box != nullptr) {
				render(*box, QStringLiteral("bpr-2237-edited-turn"));
			}
		}
		// Put in the field and sent unchanged, it is the prompt's own: the
		// name alone, with Show prompt.
		click(*aHarness.chip(QStringLiteral("Review this pull request")), Qt::ShiftModifier);
		tab.ask_button()->click();
		settle();
		aHarness.answer(QStringLiteral("Reviewed again."));
		{
			const auto  unedited = tab.turn_count() - 1U;
			auto* const fold     = tab.turn_show_all(unedited);
			expect(tab.turn_name(unedited) == QStringLiteral("Review this pull request") && fold != nullptr && fold->text() == QStringLiteral("Show prompt") && !tab.turn_question_label(unedited)->isVisibleTo(&tab)
					   && !tab.thread_turns().back().Edited,
				   "a prompt put in the field and sent unchanged shows its name alone, with Show prompt");
		}

		click(*aHarness.chip(QStringLiteral("Review this pull request")), Qt::ShiftModifier);
		aHarness.field().moveCursor(QTextCursor::End);
		aHarness.field().insertPlainText(QStringLiteral(", focusing on the cache"));
		tab.macro_chip_close()->click();
		settle();
		expect(!tab.macro_chip()->isVisibleTo(&tab), "AC10 the chip's close removes it");
		tab.ask_button()->click();
		settle();
		expect(aHarness.Sends.back().Text.starts_with("Review this pull request as a careful colleague would") && aHarness.Sends.back().Text.ends_with(", focusing on the cache") && aHarness.Sends.back().Question
				   && aHarness.Sends.back().Question->EntryPoint == core::agent_entry_point::open_full_agent_session && aHarness.Sends.back().Question->Subject == core::agent_question_subject::pull_request,
			   "AC10 with the chip removed the same text is sent as a typed question");
		aHarness.answer(QStringLiteral("Answered."));
		click(*aHarness.chip(QStringLiteral("Review this pull request")), Qt::ShiftModifier);
		aHarness.field().clear();
		settle();
		expect(!tab.macro_chip()->isVisibleTo(&tab), "AC10 emptying the field removes the chip");
	}

	/// [[BPR-2148]]. A store of the test's own, kept as a composition's host
	/// keeps one: Settings › Prompts saves into it, the window is shown the
	/// stored set again and the Agent tab's chips are decided from it.
	struct prompt_store
	{
		explicit prompt_store(harness& aHarness)
			: Harness{ aHarness }
		{
			auto* const page = Harness.Window.prompts();
			page->set_save_dispatch([this, page](core::prompt_save_request aRequest) {
				Stored = std::move(aRequest.Differences);
				++Revision;
				page->settle_save(core::prompt_save_outcome::stored);
				Harness.Window.present_prompt_macros(projection());
			});
			Harness.tab().set_prompt_source([this](const core::prompt_chat_view& aView) {
				auto       facts       = core::quick_ask_facts{ };
				const auto context     = Harness.tab().suggestion_context_now();
				facts.Base.PullRequest = context.PullRequest;
				facts.Base.Repository  = context.Repository;
				const auto placed      = core::placed_prompt_macros(core::merge_prompt_macros(core::shipped_prompt_macros(), Stored));
				return core::decide_chat_prompts(placed, core::chat_prompt_facts(facts, aView));
			});
			Harness.Window.present_prompt_macros(projection());
			settle();
		}

		~prompt_store()
		{
			Harness.Window.prompts()->set_save_dispatch({ });
			tests::install_prompt_source(Harness.tab(), tests::shipped_placed_prompts());
			settle();
		}

		prompt_store(const prompt_store&)                    = delete;
		auto operator=(const prompt_store&) -> prompt_store& = delete;

		[[nodiscard]] auto projection() const -> application::prompt_macro_projection
		{
			return { .Set = core::merge_prompt_macros(core::shipped_prompt_macros(), Stored), .Revision = Revision, .Readable = true, .Loaded = true, .Newer = { }, .LastWrite = { } };
		}

		harness&                       Harness;
		core::prompt_macro_differences Stored;
		std::uint64_t                  Revision = 0U;
	};

	/// RFC-BPR-0125 AC22. A chip's menu opens by mouse and by the Menu key;
	/// Edit this prompt… opens Settings on it; Turn off removes the chip and
	/// Undo returns it.
	void test_ac22_chip_menu(harness& aHarness)
	{
		auto&       tab    = aHarness.tab();
		auto* const list   = tab.suggestion_list();
		const auto  store  = prompt_store{ aHarness };
		const auto  name   = QStringLiteral("Review this pull request");
		const auto  id     = std::string{ "agent-tab.review-pull-request" };
		auto*       review = aHarness.chip(name);
		expect(review != nullptr, "AC22 the shipped review chip shows");
		{
			const auto at    = review->rect().center();
			auto       right = QContextMenuEvent{ QContextMenuEvent::Mouse, at, review->mapToGlobal(at) };
			QCoreApplication::sendEvent(review, &right);
			settle();
		}
		auto* menu = list->chip_menu();
		expect(menu != nullptr && menu->isVisible(), "AC22 a right-click opens the chip's menu");
		auto texts = QStringList{ };
		for (auto* const action : menu->actions()) {
			if (!action->isSeparator()) {
				texts << action->text();
			}
		}
		expect(texts == QStringList{ QStringLiteral("Edit this prompt…"), QStringLiteral("Turn off"), QStringLiteral("Suggested prompts settings…") }, "AC22 the menu holds Edit this prompt…, Turn off and Suggested prompts settings…");
		render(*menu, QStringLiteral("bpr-2148-chip-menu"));
		menu->findChild<QAction*>(QStringLiteral("agentSuggestionTurnOff"))->trigger();
		menu->close();
		settle();
		expect(aHarness.chip(name) == nullptr, "AC22 Turn off removes the chip");
		const auto off = core::merge_prompt_macros(core::shipped_prompt_macros(), store.Stored).macros();
		expect(std::ranges::any_of(off, [&id](const core::prompt_macro& aMacro) { return aMacro.Id == id && !aMacro.On; }), "AC22 and the stored prompt is off, as Settings › Prompts' On box leaves it");
		auto* const undo = aHarness.Window.prompt_turn_off_undo();
		expect(undo != nullptr && undo->isVisibleTo(&aHarness.Window) && aHarness.Window.statusBar()->currentMessage().contains(name), "AC22 the status bar says so and offers Undo");
		render(*aHarness.Window.statusBar(), QStringLiteral("bpr-2148-turned-off-status"));
		undo->click();
		settle();
		expect(aHarness.chip(name) != nullptr && !undo->isVisibleTo(&aHarness.Window), "AC22 Undo returns the chip");

		// The Menu key on the focused chip, then Edit this prompt….
		review = aHarness.chip(name);
		aHarness.Window.activateWindow();
		review->setFocus(Qt::TabFocusReason);
		{
			auto key = QKeyEvent{ QEvent::KeyPress, Qt::Key_Menu, Qt::NoModifier };
			QCoreApplication::sendEvent(review, &key);
			settle();
		}
		menu = list->chip_menu();
		expect(menu != nullptr && menu->isVisible(), "AC22 the Menu key opens the chip's menu");
		menu->findChild<QAction*>(QStringLiteral("agentSuggestionEdit"))->trigger();
		menu->close();
		settle();
		auto* const page = aHarness.Window.prompts();
		expect(aHarness.Window.settings()->isVisible() && aHarness.Window.settings()->current_page() == qt::settings_page::prompts && page->selected() == std::optional{ id } && page->name_field()->text() == name,
			   "AC22 Edit this prompt… opens Settings › Prompts on that prompt");
		aHarness.Window.settings()->hide();
		settle();
		{
			auto key = QKeyEvent{ QEvent::KeyPress, Qt::Key_F10, Qt::ShiftModifier };
			QCoreApplication::sendEvent(aHarness.chip(name), &key);
			settle();
		}
		menu = list->chip_menu();
		expect(menu != nullptr && menu->isVisible(), "Shift+F10 opens it too");
		menu->findChild<QAction*>(QStringLiteral("agentSuggestionSettings"))->trigger();
		menu->close();
		settle();
		expect(aHarness.Window.settings()->isVisible() && aHarness.Window.settings()->current_page() == qt::settings_page::prompts, "Suggested prompts settings… opens Settings › Prompts");
		aHarness.Window.settings()->hide();
		settle();
	}

	/// RFC-BPR-0125 AC23, with RFC-BPR-0129's amendment (`/` lists skills
	/// and Features). `/p ` and letters list this place's prompts; choosing
	/// one replaces the typed `/p …` with its expansion and sends nothing.
	void test_ac23_slash_p(harness& aHarness)
	{
		auto&       tab        = aHarness.tab();
		auto&       field      = aHarness.field();
		auto* const completion = tab.skill_completion();
		completion->present({ core::skill_entry{ .Name = "pr-notes", .Description = "Notes", .Source = core::skill_source::personal, .Origin = "~/.claude/skills" } });
		const auto type = [&field](const QString& aText) {
			field.setFocus(Qt::OtherFocusReason);
			field.clear();
			field.insertPlainText(aText);
			field.moveCursor(QTextCursor::End);
			settle();
		};
		const auto prompts = [completion] { return std::ranges::count_if(completion->rows(), [](const QString& aRow) { return aRow.endsWith(QStringLiteral(" (Prompt)")); }); };
		type(QStringLiteral("/"));
		expect(!completion->rows().isEmpty() && prompts() == 0 && completion->rows().front().startsWith(QStringLiteral("/pr-notes")), "AC23 / and letters list skills (and Features), no prompt");
		type(QStringLiteral("/p"));
		expect(prompts() == 0 && completion->rows().contains(QStringLiteral("/pr-notes (Personal, ~/.claude/skills)")), "AC23 /p without its space is still a skill's prefix");
		type(QStringLiteral("/p "));
		const auto offered = tab.suggestions();
		expect(prompts() == completion->rows().size() && completion->rows().size() >= offered.size() && completion->rows().contains(QStringLiteral("Review this pull request (Prompt)")), "AC23 /p and a space lists this place's prompts");
		expect(completion->popup()->accessibleName() == QStringLiteral("Suggested prompts"), "the list says what it lists");
		type(QStringLiteral("Before that, /p could brea"));
		expect(completion->rows() == QStringList{ QStringLiteral("What could this change break? (Prompt)") }, "AC23 the letters keep the prompts whose name has a word starting with them");
		render(*completion->popup(), QStringLiteral("bpr-2148-slash-p-popup"));
		const auto sent = aHarness.Sends.size();
		{
			auto press = QKeyEvent{ QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier };
			QCoreApplication::sendEvent(&field, &press);
			settle();
		}
		expect(aHarness.Sends.size() == sent, "AC23 choosing one sends nothing");
		expect(field.toPlainText().startsWith(QStringLiteral("Before that, ")) && !field.toPlainText().contains(QStringLiteral("/p ")) && field.toPlainText().size() > QStringLiteral("Before that, ").size() + 10,
			   "AC23 the typed /p … is replaced by the expansion");
		expect(tab.macro_chip()->isVisibleTo(&tab) && tab.macro_chip_text() == QStringLiteral("What could this change break?"), "AC23 drafted, it keeps its prompt as a removable chip (Q2)");
		expect(completion->popup()->isHidden(), "the list closes");
		// An unchosen `/p …`, `/model` and a typed `/skill-name` behave as before.
		type(QStringLiteral("/p could brea"));
		{
			auto escape = QKeyEvent{ QEvent::KeyPress, Qt::Key_Escape, Qt::NoModifier };
			QCoreApplication::sendEvent(&field, &escape);
			settle();
		}
		tab.ask_button()->click();
		settle();
		expect(aHarness.Sends.size() == sent + 1U && aHarness.Sends.back().Text == "/p could brea", "AC23 an unchosen /p … is sent as typed");
		aHarness.answer(QStringLiteral("Answered."));
		type(QStringLiteral("/model gpt-x"));
		expect(prompts() == 0, "AC23 /model lists no prompt");
		tab.ask_button()->click();
		settle();
		expect(aHarness.Sends.size() == sent + 1U, "AC23 a typed /model is still a command");
		type(QStringLiteral("Use /pr-notes here"));
		expect(prompts() == 0, "AC23 a typed /skill-name lists no prompt");
		field.clear();
		completion->present({ });
		settle();
	}
} // namespace

auto main(int aArgc, char** aArgv) -> int
{
	auto application = QApplication{ aArgc, aArgv };
	test_composed_features_survive_an_interleaved_send();
	auto harnessed = harness{ };
	test_ac05_shipped_chips_send_todays_requests(harnessed);
	test_ac06_expansion_draft_and_finish(harnessed);
	test_ac08_more_and_focus(harnessed);
	test_ac10_drafted_macro_keeps_subject(harnessed);
	test_ac09_values_cannot_command(harnessed);
	test_ac07_tooltip_turn_and_restart(harnessed);
	test_ac22_chip_menu(harnessed);
	test_ac23_slash_p(harnessed);
	std::cout << "prompt-macro-chips:pass\n";
	return EXIT_SUCCESS;
}
