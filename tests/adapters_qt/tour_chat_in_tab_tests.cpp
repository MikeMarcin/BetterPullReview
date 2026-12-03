// [[BPR-1925]], owner 2026-11-07: "it's kind of weird that the sidechat is so
// decoupled from the tour when it's really about the tour." RFC-BPR-0133
// ([[BPR-2447]]): the tour is written in its own tab, and beside that tab the
// drawer's Tour tab holds the tour's chats, in the pages a report's chats
// have. In a real window: a row for each part with a chat, the whole tour
// first; a part's toggle opens its chat as the drawer's page, and the drawer
// keeps its width; switching parts switches the chat; switching to a file
// hides the chat and returning restores it and the Tour count; Close
// comes back to the list. With BPR_TOUR_CHAT_RENDER set to a folder, each
// state is drawn there, light and dark.
#include "../support/review_tour_fixture.hpp"
#include "bpr/adapters/syntax/packaged_syntax_classifier.hpp"
#include "bpr/application/document_tabs_projection.hpp"
#include "bpr/application/markdown_code_syntax.hpp"
#include "bpr/application/review_tour_projection.hpp"
#include "bpr/application/workbench_runtime_ports.hpp"
#include "bpr/core/appearance_model.hpp"
#include "bpr/core/tour_agent_session.hpp"
#include "bpr/qt/appearance_profile.hpp"
#include "bpr/qt/code_sample_painter.hpp"
#include "bpr/qt/drawer_parts.hpp"
#include "bpr/qt/markdown_body_view.hpp"
#include "bpr/qt/report_chats_drawer.hpp"
#include "bpr/qt/review_tour_editor.hpp"
#include "bpr/qt/tour_agent_panel.hpp"
#include "bpr/qt/tour_side_chat.hpp"
#include "bpr/qt/workbench_window.hpp"

#include <QApplication>
#include <QKeyEvent>
#include <QListWidget>
#include <QMouseEvent>
#include <QPlainTextEdit>
#include <QSplitter>
#include <QStackedWidget>
#include <QTabBar>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextEdit>
#include <QTextLayout>
#include <QToolButton>

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <deque>
#include <iostream>
#include <memory>
#include <set>
#include <string>
#include <tuple>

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
		for (int pass = 0; pass < 6; ++pass) {
			QApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
			QApplication::sendPostedEvents(nullptr, QEvent::LayoutRequest);
			QApplication::processEvents();
		}
	}

	/// One left click: press and release, as a person's.
	void click(QWidget* aWidget)
	{
		const auto at      = aWidget->rect().center();
		auto       press   = QMouseEvent{ QEvent::MouseButtonPress, QPointF{ at }, aWidget->mapToGlobal(QPointF{ at }), Qt::LeftButton, Qt::LeftButton, Qt::NoModifier };
		auto       release = QMouseEvent{ QEvent::MouseButtonRelease, QPointF{ at }, aWidget->mapToGlobal(QPointF{ at }), Qt::LeftButton, Qt::NoButton, Qt::NoModifier };
		QApplication::sendEvent(aWidget, &press);
		QApplication::sendEvent(aWidget, &release);
		settle();
	}

	/// [[BPR-1925]] v002. The window's own code colouring, composed as the
	/// application composes it: the packaged definitions, a host of its own,
	/// and every answer handed back through the window's relay.
	class held_texts final : public adapters::syntax::blob_source
	{
	public:
		explicit held_texts(application::markdown_code_texts& aTexts)
			: Texts{ aTexts }
		{
		}
		auto blob_bytes(const core::git_blob_oid& aBlob) -> std::optional<std::string> override { return Texts.bytes(aBlob); }

	private:
		application::markdown_code_texts& Texts;
	};
	/// Queues work for `deliver`, or, once `Immediate`, runs it at once: a
	/// cached text then answers inside the request, as the application's
	/// does.
	class manual_executor final : public application::decision_executor, public application::effect_executor
	{
	public:
		void post(std::function<void()> aTask) override
		{
			if (Immediate) {
				aTask();
				return;
			}
			Tasks.push_back(std::move(aTask));
		}
		std::deque<std::function<void()>> Tasks;
		bool                              Immediate = false;
	};
	struct composed_syntax
	{
		application::markdown_code_texts                           Texts;
		held_texts                                                 Source{ Texts };
		adapters::syntax::packaged_definition_catalog              Catalog;
		adapters::syntax::packaged_syntax_classifier               Classifier{ Catalog, Source };
		manual_executor                                            Effects;
		manual_executor                                            Decisions;
		std::vector<application::markdown_code_syntax_publication> Published;
		/// Once set, each answer goes to the window the moment it is made.
		qt::workbench_window*                  Live = nullptr;
		application::markdown_code_syntax_host Host{ Classifier, Texts, Effects, Decisions,
													 [this](const std::string_view aSelector) -> std::optional<application::syntax_definition_version> {
														 auto definition = Catalog.definition_for_path(aSelector);
														 if (definition.Name == adapters::syntax::plain_text_definition_name) {
															 return std::nullopt;
														 }
														 return definition;
													 },
													 [this](const application::markdown_code_syntax_publication& aPublication) {
														 if (Live != nullptr) {
															 Live->apply_markdown_code_syntax(aPublication);
															 return;
														 }
														 Published.push_back(aPublication);
													 } };
		void deliver(qt::workbench_window& aWindow)
		{
			for (int round = 0; round < 4; ++round) {
				settle();
				while (!Effects.Tasks.empty() || !Decisions.Tasks.empty()) {
					for (auto* lane : { &Effects, &Decisions }) {
						while (!lane->Tasks.empty()) {
							auto task = std::move(lane->Tasks.front());
							lane->Tasks.pop_front();
							task();
						}
					}
				}
				for (const auto& publication : std::exchange(Published, { })) {
					aWindow.apply_markdown_code_syntax(publication);
				}
			}
			settle();
		}
	};
	/// The colours a reader draws `aText` in, by the formats of its block.
	[[nodiscard]] auto colours_of(QTextEdit& aReader, const QString& aText) -> std::set<QRgb>
	{
		auto seen = std::set<QRgb>{ };
		for (auto block = aReader.document()->begin(); block.isValid(); block = block.next()) {
			const auto at = block.text().indexOf(aText);
			if (at < 0 || block.layout() == nullptr) {
				continue;
			}
			for (const auto& range : block.layout()->formats()) {
				if (range.start < at + aText.size() && range.start + range.length > at) {
					seen.insert(range.format.foreground().color().rgb());
				}
			}
		}
		return seen;
	}

	[[nodiscard]] auto colours_of(qt::markdown_body_view& aReader, const QString& aText) -> std::set<QRgb>
	{
		return colours_of(*aReader.rendered_view(), aText);
	}

	[[nodiscard]] auto drawer_width(qt::workbench_window& aWindow) -> int
	{
		// The conversations drawer is the central splitter's last widget.
		return aWindow.central_splitter()->sizes().value(3);
	}

	void draw(QWidget& aWindow, const QString& aName, const QString& aTheme)
	{
		const auto root = qEnvironmentVariable("BPR_TOUR_CHAT_RENDER");
		if (!root.isEmpty()) {
			settle();
			static_cast<void>(aWindow.grab().save(root + QStringLiteral("/") + aName + QStringLiteral("-") + aTheme + QStringLiteral(".png"), "PNG"));
		}
	}

	/// The owner, rejecting the local tour's look on 2026-11-13: "I see 3
	/// buttons that say accept and they all look totally different and I'm
	/// not sure why." Every Accept the Tour panel and its chat show is one
	/// button: the platform's default push button at one size, the reference
	/// stop Accept's; and no button that accepts no stop says Accept.
	void expect_one_accept(QWidget& aRoot, const QPushButton& aReference, const std::string& aWhen)
	{
		auto seen = 0;
		for (auto* const button : aRoot.findChildren<QPushButton*>()) {
			if (!button->isVisibleTo(&aRoot)) {
				continue;
			}
			expect(!button->text().startsWith(QStringLiteral("Accept")) || button->text() == QStringLiteral("Accept"), "only a stop's Accept says Accept, " + aWhen + ": " + button->text().toStdString());
			if (button->text() != QStringLiteral("Accept")) {
				continue;
			}
			++seen;
			expect(button->isDefault() && !button->isFlat() && button->style() == aReference.style() && button->font() == aReference.font() && button->sizeHint() == aReference.sizeHint(),
				   "every Accept is the stop's Accept, default and at one size, " + aWhen + ": " + button->objectName().toStdString() + " " + std::to_string(button->sizeHint().width()) + "x"
					   + std::to_string(button->sizeHint().height()) + " against " + std::to_string(aReference.sizeHint().width()) + "x" + std::to_string(aReference.sizeHint().height()));
		}
		expect(seen > 0, "an Accept shows " + aWhen);
	}

	/// The owner, rejecting tour-one-accept on 2026-11-13: "My complaint was
	/// that the button STYLE was inconsistent and it still is. The accept
	/// style looks better than the "Add to tour" or "Apply all" button
	/// styles." Every action button the Tour panel and its proposal and
	/// revision cards show is the stop Accept's button: the same class, not
	/// flat, the same style, font and height; only the default is filled.
	void expect_one_button_style(QWidget& aRoot, const QPushButton& aReference, const std::string& aWhen, const QStringList& aMustShow)
	{
		auto shown = QStringList{ };
		for (auto* const button : aRoot.findChildren<QPushButton*>()) {
			if (!button->isVisibleTo(&aRoot) || !button->property("bprTourAction").toBool()) {
				continue;
			}
			shown << button->text();
			const auto same = std::string_view{ button->metaObject()->className() } == aReference.metaObject()->className() && !button->isFlat() && button->style() == aReference.style()
				&& button->font() == aReference.font() && button->sizeHint().height() == aReference.sizeHint().height();
			expect(same, "every Tour action is the stop Accept's button, " + aWhen + ": " + button->objectName().toStdString() + " (" + button->text().toStdString() + ") " + button->metaObject()->className() + (button->isFlat() ? " flat" : "") + " h" + std::to_string(button->sizeHint().height()) + " against " + aReference.metaObject()->className() + " h" + std::to_string(aReference.sizeHint().height()));
		}
		for (const auto& words : aMustShow) {
			expect(shown.contains(words), "the Tour action " + words.toStdString() + " shows and is one of them, " + aWhen + ": " + shown.join(QStringLiteral(", ")).toStdString());
		}
		// No other quiet chip stands among the panel's card actions.
		for (const auto* const name : { "tourProposalAccept", "tourProposalAcceptAll", "tourSideChatAccept", "tourSideChatDiscard", "tourSideChatRevisionAcceptAll", "tourSideChatRevisionReview", "tourSideChatRevisionDiscard" }) {
			for (auto* const button : aRoot.findChildren<QPushButton*>(QString::fromLatin1(name))) {
				expect(button->property("bprTourAction").toBool(), std::string{ "a card action is a Tour action, " } + aWhen + ": " + name);
			}
		}
	}

	void run(const core::appearance_mode aMode, const QString& aTheme)
	{
		qt::workbench_window window;
		auto                 settings = qt::default_appearance_settings();
		settings.Mode                 = aMode;
		auto profile                  = qt::appearance_profile{ settings };
		window.resize(1'600, 940);
		profile.apply_to(window);
		window.show();
		auto opened   = application::workbench_projection{ };
		auto commands = core::workbench_command_delta{ };
		for (std::size_t index = 0U; index < core::workbench_command_count; ++index) {
			commands.Commands[index] = { .Id = static_cast<core::workbench_command_id>(index), .Enabled = true, .DisabledReason = core::workbench_reason_code::none };
		}
		opened.Commands = commands;
		opened.Drawers  = core::workbench_drawer_delta{ .Files = core::workbench_drawer_state::expanded, .Conversations = core::workbench_drawer_state::expanded };
		opened.Layout   = application::workbench_layout_delta{ .FilesWidth = 260U, .ConversationsWidth = 400U };
		window.publish(opened);
		settle();
		window.choose_modality(qt::review_modality::review);
		settle();

		// A tour of two stops, with a chat about the whole tour and one about
		// the first stop already in its session.
		auto syntax = composed_syntax{ };
		window.set_markdown_code_dispatch([&syntax](std::vector<application::markdown_code_syntax_request> aRequests) { syntax.Host.request(aRequests); });
		auto* const editor = window.tour_editor();
		editor->set_code_theme({ .Colors = qt::code_role_colors_of(profile.palette()), .Variant = profile.variant() });
		editor->set_dispatch([](core::tour_command) { }, [](qt::tour_editor_action) { });
		editor->set_tour_ask_dispatch([](const qt::tour_ask&) { });
		auto tour       = tests::review_tour_fixture();
		auto second     = tour.Stops.front();
		second.Id       = core::tour_stop_id{ 2 };
		second.Title    = "Where it presents";
		tour.LastStopId = 2;
		tour.Stops.push_back(second);
		// [[BPR-2014]]. Neither stop is accepted yet.
		tour.Stops[0].Acceptance.reset();
		tour.Stops[1].Acceptance.reset();
		auto presentation     = application::tour_presentation{ };
		presentation.Draft    = std::make_shared<const core::review_tour>(tour);
		presentation.Selected = core::tour_stop_id{ 1 };
		editor->present(presentation);
		editor->set_agent_readiness(qt::agent_setup_readiness::ready);
		const auto stopOne   = core::tour_thread{ .Kind = core::tour_thread_kind::stop, .Stop = core::tour_stop_id{ 1 } };
		const auto wholeTour = core::tour_thread{ .Kind = core::tour_thread_kind::tour };
		auto       session   = core::tour_agent_session{ };
		for (const auto& [thread, question, reply] : { std::tuple{ stopOne, "Why does clear() come first?", "Because `begin_frame()` hands back the kept frame (src/item.cpp:4)." },
													   std::tuple{ stopOne, "Say that in the stop, shorter.", "Clear before `begin_frame()`: it returns the kept frame.\n\n```cpp\nauto lock = std::scoped_lock{ Mutex };\nreturn *Table;\n```\n" },
													   std::tuple{ wholeTour, "Is \"kept frame\" the right term?", "The code says retained; either reads." } }) {
			const auto run = core::begin_tour_ask(session, thread, std::nullopt, question);
			static_cast<void>(core::answer_tour_ask(session, *run, reply, { }));
			static_cast<void>(core::time_tour_run(session, *run, 2U));
		}
		editor->present_tour_session(session, std::nullopt);
		// RFC-BPR-0133. The pull request's author's window, with a stand-in
		// for the tab host: the tour's tab opens in Author, and beside it
		// the drawer's Tour tab holds the tour's chats.
		window.set_pull_request_author_case(core::author_case::open_pull_request);
		const auto fileTab      = core::document_tab_id{ 1 };
		const auto tourTab      = core::document_tab_id{ 2 };
		const auto showDocument = [&window, fileTab, tourTab](const core::document_tab_id aFront) {
			window.publish(application::document_tabs_projection{ .Tabs = {
																	  { .Id = fileTab, .State = core::document_tab_view_state::ready, .Active = aFront == fileTab },
																	  { .Id = tourTab, .State = core::document_tab_view_state::ready, .Active = aFront == tourTab, .Tour = true },
																  } });
		};
		window.set_document_tab_dispatch([showDocument, tourTab](const core::document_tab_intent& aIntent) {
			if (std::holds_alternative<core::open_tour_tab_intent>(aIntent)) {
				showDocument(tourTab);
			}
		});
		window.open_tour_tab();
		editor->show_stops();
		editor->go_to_stop(core::tour_stop_id{ 1 });
		settle();
		auto* const chat   = editor->side_chat();
		auto* const tabs   = window.tray_tabs();
		auto* const chats  = window.tour_chats();
		auto* const drawer = window.conversations_drawer();
		auto* const badge  = static_cast<qt::drawer_count_pill*>(window.findChild<QWidget*>(QStringLiteral("workbenchTrayTourCount")));
		expect(window.tour_tab_shown() && window.current_modality() == qt::review_modality::author && window.tour_document()->isAncestorOf(editor), "the tour is written in its own tab, in Author");
		expect(window.findChild<QSplitter*>(QStringLiteral("workbenchTourChatSplit")) == nullptr && chats != nullptr && badge != nullptr, "the Tour tab has no chat column: its chats are the drawer's pages");
		const auto narrow = drawer_width(window);
		expect(!chat->isVisible() && chats->isVisibleTo(drawer) && chats->page() == core::report_chats_page::list && chats->rows().size() == 2U, "no chat until one is asked for; the drawer lists the two parts with chats");
		expect(chats->rows()[0].Title == "The whole tour" && chats->rows()[0].Rounds == 1U && chats->rows()[1].Title.starts_with("Stop 1: ") && chats->rows()[1].Rounds == 2U,
			   "the whole tour first, then the stops in the tour's order: " + chats->rows()[0].Title + "; " + chats->rows()[1].Title);
		expect(chats->rows()[0].Activity == core::item_chat_activity::read && chats->rows()[1].Activity == core::item_chat_activity::read, "what the chats had said before the window met them is not new");
		expect(chats->heading()->text() == QStringLiteral("Chats about this tour"), "in the tour's words");
		expect(badge->text() == QStringLiteral("2"), "the Tour tab counts the two parts with chats");
		draw(window, QStringLiteral("tour-chat-closed"), aTheme);

		// AC1. A part's chat opens as the drawer's Tour tab's page, beside
		// the tour's tab, and the drawer keeps its width.
		auto* const stopGlyph = editor->findChild<QToolButton*>(QStringLiteral("tourStopChat"));
		expect(stopGlyph != nullptr && stopGlyph->isVisible() && stopGlyph->text() == QStringLiteral("2"), "the open stop's glyph counts its two turns");
		click(stopGlyph);
		settle();
		expect(chat->isVisibleTo(drawer) && chats->chat_holder()->isAncestorOf(chat) && chats->page() == core::report_chats_page::chat && tabs->currentIndex() == 1 && chat->in_drawer(), "the stop's chat is the drawer's Tour tab's page");
		expect(window.findChildren<QWidget*>(QStringLiteral("tourSideChat")).size() == 1, "and there is no chat anywhere else");
		expect(chat->current() == stopOne && chat->turn_count() == 2U && stopGlyph->isChecked(), "it is the stop's chat, and the stop is marked");
		auto* const route = editor->findChild<QListWidget*>(QStringLiteral("tourOutline"));
		expect(route != nullptr && route->item(0)->data(Qt::UserRole + 10).toBool() && !route->item(1)->data(Qt::UserRole + 10).toBool(), "the tour marks the stop under discussion and no other");
		expect(drawer_width(window) == narrow && window.tour_tab_shown(), "the drawer keeps its width and the tour's tab stays in front: " + std::to_string(drawer_width(window)) + " of " + std::to_string(narrow));
		// [[BPR-1925]] v002, owner on v001: the chat's code was plain again.
		// In the Tour tab's column, a reply's `cpp` block is in the diff
		// view's colours and its inline code in the part's language.
		const auto coloured = [&](const std::string& aWhen) {
			syntax.deliver(window);
			auto* const reply = chat->reply(1);
			expect(reply != nullptr && reply->window() == &window, "the reply is in the window's drawer " + aWhen);
			expect(colours_of(*reply, QStringLiteral("return *Table")).size() >= 2U, "the reply's cpp block is coloured " + aWhen);
			expect(colours_of(*reply, QStringLiteral("begin_frame()")).size() >= 2U, "the reply's inline code is coloured " + aWhen);
		};
		coloured("when it first shows");
		editor->tour_agent()->open_transcript();
		syntax.deliver(window);
		const auto boxes = editor->tour_agent()->transcript_view()->findChildren<QWidget*>(QStringLiteral("markdownCodeBlock"));
		expect(!boxes.isEmpty(), "BPR-1944 the Conversation window frames its reply's code");
		auto* const codeText = boxes.front()->findChild<QTextEdit*>(QStringLiteral("markdownCodeBlockText"));
		expect(codeText != nullptr && colours_of(*codeText, QStringLiteral("return *Table")).size() >= 2U, "AC4 Conversation code takes the composed classifier's colours");
		draw(*editor->tour_agent()->transcript(), QStringLiteral("conversation-code-blocks"), aTheme);
		editor->tour_agent()->transcript()->hide();
		window.activateWindow();
		settle();
		// The application's own lanes: a text it has classified answers
		// inside the request. A reader the chat makes again (a new
		// presentation rebuilds the turns) is coloured at once.
		syntax.Effects.Immediate   = true;
		syntax.Decisions.Immediate = true;
		syntax.Live                = &window;
		editor->present_tour_session(session, std::nullopt);
		coloured("when a cached answer comes inside the request");
		// An appearance applied again keeps them.
		profile.apply_to(window);
		settle();
		coloured("after the appearance is applied again");

		// [[BPR-1925]] v003, owner on v002: "this whole section probably just
		// goes away and we move the accept into the stops directly ... put a
		// different color on the stop rails for stops that aren't accepted".
		// A proposal waits in the tour itself: a new stop on the route under a
		// grey ring, its text in the stop reader's colours, Accept where Ready,
		// next sits; Stop 1's new
		// explanation on its card, instead of Ready, next. No list.
		auto decided = std::vector<std::pair<std::size_t, core::tour_proposal_decision>>{ };
		editor->set_tour_session_dispatch([] { }, [] { }, [&decided](const std::size_t aIndex, const core::tour_proposal_decision aDecision, const QString&) { decided.emplace_back(aIndex, aDecision); });
		auto proposed              = core::tour_proposal{ .Run = core::tour_agent_run_id{ 99 } };
		auto newStop               = core::tour_proposal_item{ .Part = core::tour_proposal_part::stop, .Text = "Here `clear()` runs first:\n\n```cpp\nauto lock = std::scoped_lock{ Mutex };\nreturn *Table;\n```\n", .Run = proposed.Run };
		newStop.Stop               = core::proposed_tour_stop{ .Path = "src/item.cpp", .FirstLine = 4U, .LastLine = 6U, .Title = "How it ends", .Explanation = newStop.Text };
		auto rewrite               = core::tour_proposal_item{ .Part = core::tour_proposal_part::stop_text, .Text = "Clear first, then draw: `clear()` comes before `draw()`.", .StopId = core::tour_stop_id{ 1 }, .Run = proposed.Run };
		rewrite.Stop               = core::proposed_tour_stop{ .Title = "Why" };
		proposed.Items             = { newStop, rewrite };
		syntax.Effects.Immediate   = false;
		syntax.Decisions.Immediate = false;
		syntax.Live                = nullptr;
		editor->present_tour_session(session, proposed);
		editor->show_stops();
		editor->go_to_stop(core::tour_stop_id{ 1 });
		syntax.deliver(window);
		auto* const panelBox = editor->tour_agent()->proposal();
		expect(panelBox->isVisibleTo(editor) && editor->tour_agent()->proposal_title()->text().contains(QStringLiteral("2 parts wait in the tour")), "one line says two parts wait in the tour");
		expect(editor->tour_agent()->proposal_items()->findChildren<QWidget*>(QStringLiteral("tourProposalItem")).isEmpty(), "and the list is gone");
		auto* const proposedStops = editor->findChild<QWidget*>(QStringLiteral("tourProposedStops"));
		const auto  frames        = proposedStops != nullptr ? proposedStops->findChildren<QWidget*>(QStringLiteral("tourProposedStop")) : QList<QWidget*>{ };
		expect(proposedStops != nullptr && proposedStops->isVisible() && frames.size() == 1, "the proposed stop is on the route, under its own");
		auto* const stopAccept = editor->tour_agent()->accept_button(0);
		expect(stopAccept != nullptr && frames.front()->isAncestorOf(stopAccept) && stopAccept->isVisible(), "its Accept is on it");
		const auto* const stopDiscard = frames.front()->findChild<QToolButton*>(QStringLiteral("tourProposalDiscard"));
		expect(stopDiscard != nullptr && stopAccept->x() > stopDiscard->x(), "Accept at the right, where Ready, next sits; Discard before it");
		auto* const stopText = editor->tour_agent()->proposal_reader(0);
		expect(stopText != nullptr && frames.front()->isAncestorOf(stopText), "its text reads on it");
		expect(colours_of(*stopText, QStringLiteral("return *Table")).size() >= 2U, "the proposed stop's cpp block is coloured");
		expect(colours_of(*stopText, QStringLiteral("clear()")).size() >= 2U, "and its inline code, as its file's");
		auto* const complete      = editor->accept_button();
		auto* const rewriteAccept = editor->tour_agent()->accept_button(1);
		expect(rewriteAccept != nullptr && rewriteAccept->isVisible() && editor->findChild<QWidget*>(QStringLiteral("tourStopFields"))->isAncestorOf(rewriteAccept) && !complete->isVisible(), "Stop 1's new explanation is on its card, and its Accept stands where the stop's own Accept was");
		expect(colours_of(*editor->tour_agent()->proposal_reader(1), QStringLiteral("clear()")).size() >= 2U, "its inline code is coloured too");
		draw(window, QStringLiteral("tour-proposed-in-place"), aTheme);
		// RFC-BPR-0106 as amended on 2026-11-13: a part that accepts no stop
		// says what it does; Stop 1's own text says Accept, in the stop's look.
		expect(stopAccept->text() == QStringLiteral("Add to tour") && rewriteAccept->text() == QStringLiteral("Accept"),
			   "the proposed stop says Add to tour, Stop 1's own text Accept");
		expect(editor->tour_agent()->accept_all_button()->isVisibleTo(editor) && editor->tour_agent()->accept_all_button()->text() == QStringLiteral("Apply all"), "a draft's two parts have one Apply all, on the panel's line");
		expect_one_accept(window, *complete, "with a proposal on the stop");
		expect_one_button_style(window, *complete, "with a proposal on the stop", { QStringLiteral("Accept"), QStringLiteral("Add to tour"), QStringLiteral("Apply all") });
		click(stopAccept);
		expect(!decided.empty() && decided.back() == std::pair{ std::size_t{ 0U }, core::tour_proposal_decision::accepted }, "Accept on the proposed stop accepts it");
		// [[BPR-2014]] AC03. Accept on Stop 1's own proposal accepts Stop 1,
		// once the tour holds its text (as the window applies it, at once);
		// Apply all accepts no stop.
		{
			auto own = std::vector<core::tour_command>{ };
			editor->set_dispatch([&own](core::tour_command aCommand) { own.push_back(std::move(aCommand)); }, [](qt::tour_editor_action) { });
			editor->set_tour_session_dispatch([] { }, [] { }, [&](const std::size_t aIndex, const core::tour_proposal_decision aDecision, const QString& aText) {
				decided.emplace_back(aIndex, aDecision);
				if (aIndex == 1U && aDecision == core::tour_proposal_decision::accepted) {
					auto applied           = tour;
					applied.Stops[0].Body  = aText.toStdString();
					auto shown             = application::tour_presentation{ };
					shown.Draft            = std::make_shared<const core::review_tour>(applied);
					shown.Selected         = core::tour_stop_id{ 1 };
					editor->present(shown);
				} });
			click(rewriteAccept);
			expect(std::ranges::any_of(own, [](const auto& aCommand) { return aCommand.Kind == core::tour_command_kind::accept && aCommand.Stop == core::tour_stop_id{ 1 }; }), "Accept on the stop's own proposal accepts the stop");
			own.clear();
			if (auto* const all = editor->tour_agent()->accept_all_button(); all != nullptr) {
				all->click();
				settle();
			}
			expect(std::ranges::none_of(own, [](const auto& aCommand) { return aCommand.Kind == core::tour_command_kind::accept; }), "Apply all accepts no stop");
			editor->set_tour_session_dispatch([] { }, [] { }, [&decided](const std::size_t aIndex, const core::tour_proposal_decision aDecision, const QString&) { decided.emplace_back(aIndex, aDecision); });
			auto restored     = application::tour_presentation{ };
			restored.Draft    = std::make_shared<const core::review_tour>(tour);
			restored.Selected = core::tour_stop_id{ 1 };
			editor->present(restored);
			settle();
		}
		// Decided, the parts leave: Accept is back on Stop 1.
		for (auto& item : proposed.Items) {
			item.Decision = core::tour_proposal_decision::discarded;
		}
		editor->present_tour_session(session, proposed);
		settle();
		expect(complete->isVisible() && !panelBox->isVisibleTo(editor) && !proposedStops->isVisible(), "with nothing proposed: no line, no grey stops, Accept on the card");
		expect_one_accept(window, *complete, "on the stop at rest");

		// [[BPR-2014]], RFC-BPR-0106 (once Ready, next): Accept accepts the
		// current stop and moves nowhere.
		auto readyCommands = std::vector<core::tour_command_kind>{ };
		editor->set_dispatch([&readyCommands](core::tour_command aCommand) { readyCommands.push_back(aCommand.Kind); }, [](qt::tour_editor_action) { });
		editor->go_to_stop(core::tour_stop_id{ 1 });
		settle();
		expect(complete->isEnabled() && complete->isDefault(), "a stop not accepted yet offers Accept");
		click(complete);
		expect(!readyCommands.empty() && readyCommands.back() == core::tour_command_kind::accept && editor->selected_stop()->Id == core::tour_stop_id{ 1 }, "it asks the host to accept the stop, and stays on it");
		// A stop the agent proposed, its lines not chosen: Accept accepts the
		// lines it shows, and its file-and-lines line is the link to them.
		auto unconfirmed                 = tour;
		unconfirmed.Stops[1].Original    = std::nullopt;
		unconfirmed.Stops[1].Mapping     = core::tour_mapping::unavailable;
		unconfirmed.Stops[1].Destination = core::tour_code_destination{ .Commit = tour.Head, .Path = "src/item.cpp", .Side = core::diff_side::right, .FirstLine = 3U, .LastLine = 5U };
		auto unconfirmedPresentation     = application::tour_presentation{ };
		unconfirmedPresentation.Draft    = std::make_shared<const core::review_tour>(unconfirmed);
		unconfirmedPresentation.Selected = core::tour_stop_id{ 2 };
		editor->present(unconfirmedPresentation);
		settle();
		expect(complete->isVisible() && complete->isEnabled() && editor->findChild<QPushButton*>(QStringLiteral("tourReturn")) == nullptr && editor->findChild<QLabel*>(QStringLiteral("tourStopSource"))->text().contains(QStringLiteral("<a ")), "an agent's stop: Accept, and the lines as a link; no Show in code");
		draw(window, QStringLiteral("tour-chat-stop"), aTheme);

		// AC2. Switching parts switches the chat: the route's next stop.
		editor->go_to_stop(core::tour_stop_id{ 2 });
		settle();
		expect(chat->isVisible() && chat->current() == core::tour_thread{ .Kind = core::tour_thread_kind::stop, .Stop = core::tour_stop_id{ 2 } } && chat->turn_count() == 0U, "going to the next stop brings its chat");
		expect(route->item(1)->data(Qt::UserRole + 10).toBool() && route->item(0)->data(Qt::UserRole + 9).toInt() == 2, "the route marks it; the first stop keeps its count");
		editor->go_to_stop(core::tour_stop_id{ 1 });
		settle();
		expect(chat->current() == stopOne && chat->turn_count() == 2U, "and back again, the first stop's chat as it was");

		// [[BPR-2458]]. Workflow belongs to the file's drawer. Keep the tour
		// document open while switching away so its chat can be restored.
		showDocument(fileTab);
		window.author_tabs()->setCurrentIndex(0);
		settle();
		expect(!window.tour_tab_shown() && !chat->isVisibleTo(drawer) && drawer_width(window) == narrow, "beside the file: Workflow, no tour chat, and the same drawer width");
		draw(window, QStringLiteral("tour-chat-workflow"), aTheme);
		showDocument(tourTab);
		settle();
		expect(window.tour_tab_shown() && chat->isVisibleTo(drawer) && chat->current() == stopOne && drawer_width(window) == narrow && badge->text() == QStringLiteral("2"), "returning to the tour restores its chat and count at the same width");
		coloured("after leaving the Tour tab and coming back");
		editor->present_tour_session(session, std::nullopt);
		coloured("after the session is presented again");

		// Close comes back to the list; every chat is kept, and the drawer
		// never changed its width.
		click(chat->close_button());
		settle();
		expect(!chat->isVisibleTo(drawer) && !chat->column_open() && chats->page() == core::report_chats_page::list && chats->rows().size() == 2U && drawer_width(window) == narrow && badge->text() == QStringLiteral("2"),
			   "closed: the list of the tour's chats, the same drawer, and the chats still counted");
		draw(window, QStringLiteral("tour-chats-list"), aTheme);
		// A row opens its chat again, with its turns.
		click(chats->row_button(1U));
		settle();
		expect(chat->isVisibleTo(drawer) && chat->current() == stopOne && chat->turn_count() == 2U && chats->page() == core::report_chats_page::chat, "the stop's row opens its chat again, with its turns");
		click(chat->close_button());
		settle();
		// An answer that arrives while its chat is not the one shown is new.
		{
			auto       later = session;
			const auto run   = core::begin_tour_ask(later, wholeTour, std::nullopt, "And the order?");
			editor->present_tour_session(later, std::nullopt);
			settle();
			expect(chats->rows()[0].Activity == core::item_chat_activity::answering && chats->rows()[0].ExcerptAsked, "a running turn says Answering and what was asked");
			static_cast<void>(core::answer_tour_ask(later, *run, "The order reads top down.", { }));
			editor->present_tour_session(later, std::nullopt);
			settle();
			expect(chats->rows()[0].Activity == core::item_chat_activity::unread && chats->rows()[0].Rounds == 2U && chats->rows()[0].Excerpt == "The order reads top down.", "an answer not seen is marked new");
			draw(window, QStringLiteral("tour-chats-new-answer"), aTheme);
			click(chats->row_button(0U));
			settle();
			expect(chat->current() == wholeTour && chat->isVisibleTo(drawer), "its row opens the whole tour's chat");
			click(chat->close_button());
			settle();
			expect(chats->rows()[0].Activity == core::item_chat_activity::read, "and, read there, it is no longer new");
			editor->present_tour_session(session, std::nullopt);
			settle();
		}

		// A stop's toggle on its card: the next stop's opens its chat and
		// goes to it; the open stop's own toggle then closes it to the list.
		editor->show_stops();
		editor->go_to_stop(core::tour_stop_id{ 1 });
		settle();
		auto* const nextGlyph = editor->stop_card_at(1) != nullptr ? editor->stop_card_at(1)->findChild<QToolButton*>(QStringLiteral("tourStopCardChat")) : nullptr;
		expect(nextGlyph != nullptr && nextGlyph->isVisible(), "the next stop's card has its chat toggle");
		click(nextGlyph);
		settle();
		expect(chat->column_open() && chat->current() == core::tour_thread{ .Kind = core::tour_thread_kind::stop, .Stop = core::tour_stop_id{ 2 } } && route->item(1)->data(Qt::UserRole + 10).toBool(), "the next stop's toggle opens its chat");
		auto* const openStopGlyph = editor->findChild<QToolButton*>(QStringLiteral("tourStopChat"));
		expect(openStopGlyph != nullptr && openStopGlyph->isVisible() && openStopGlyph->isChecked() && editor->selected_stop()->Id == core::tour_stop_id{ 2 }, "and the stop it went to has its toggle pressed");
		click(openStopGlyph);
		settle();
		expect(!chat->column_open() && !openStopGlyph->isChecked() && chats->page() == core::report_chats_page::list, "which closes the chat to the list");
		editor->go_to_stop(core::tour_stop_id{ 1 });
		settle();

		// [[BPR-1925]] v002, owner: the blue box on a stop's text "feels
		// cramping". Edited in place, the text has room inside a quiet edge:
		// no native focus rectangle, no ring hugging the words, and the
		// first line starts where it was read.
		auto* const reader = static_cast<qt::markdown_body_view*>(editor->findChild<QWidget*>(QStringLiteral("tourStopReader")));
		auto* const body   = editor->findChild<QPlainTextEdit*>(QStringLiteral("tourStopBody"));
		auto* const card   = editor->findChild<QWidget*>(QStringLiteral("tourStopCard"));
		expect(reader != nullptr && reader->isVisible() && body != nullptr && card != nullptr, "the open stop reads its text");
		const auto readAt = reader->rendered_view()->viewport()->mapTo(card, reader->rendered_view()->cursorRect(QTextCursor{ reader->rendered_view()->document() }).topLeft());
		click(editor->findChild<QToolButton*>(QStringLiteral("tourStopEdit")));
		expect(body->isVisible() && body->hasFocus(), "the pencil opens the text with the keyboard in it");
		const auto editAt = body->viewport()->mapTo(card, body->cursorRect(QTextCursor{ body->document() }).topLeft());
		expect(!body->testAttribute(Qt::WA_MacShowFocusRect) && body->frameShape() == QFrame::NoFrame && body->findChildren<QWidget*>(QStringLiteral("tourKeyboardFocus")).isEmpty(), "no native focus rectangle, no ring hugging the words");
		expect(body->findChild<QObject*>(QStringLiteral("tourStopTextBox")) != nullptr && card->geometry().contains(QRect{ body->mapTo(card, QPoint{ -8, -6 }), body->size() + QSize{ 16, 12 } }), "a quiet box round the words, with room inside the card");
		expect(std::abs(editAt.x() - readAt.x()) <= 2 && std::abs(editAt.y() - readAt.y()) <= 3,
			   "the first line starts where it was read: read at " + std::to_string(readAt.x()) + "," + std::to_string(readAt.y()) + ", edited at " + std::to_string(editAt.x()) + "," + std::to_string(editAt.y()));
		draw(window, QStringLiteral("tour-stop-edit"), aTheme);
	}
}

int main(int argc, char** argv)
{
	QApplication application{ argc, argv };
	run(core::appearance_mode::dark, QStringLiteral("dark"));
	run(core::appearance_mode::light, QStringLiteral("light"));
	std::cout << "tour-chat-in-tab:pass\n";
	return EXIT_SUCCESS;
}
