/// \file
/// \brief [[BPR-2322]]. The side chat about one review item, which replaced
/// [[BPR-2286]]'s follow-up window, and the controls that open it: it is a
/// column, not a window; each press leaves as an intent; the reviewer's words
/// and the agent's answers are turns; a proposal waits in the chat beside
/// what it replaces and nothing is applied until Use; Send and the apply
/// action wear the Agent accent and Stop the ordinary roles; closing keeps
/// the chat. A report's finding offers Ask follow-up and shows its updated
/// suggested comment; a thread's Ask menu offers Ask about this. Nothing here
/// runs an agent or writes anywhere.
/// [[BPR-2465]]: an answer about a report's finding that proposes a change
/// shows it as a card, each changed part before and after, what the place it
/// moves to takes, the choice of the finding, its comment or both, and Apply
/// and Discard; the report draws an edited finding as it stands, says it was
/// moved or edited by the reviewer and offers Restore original.
#include "bpr/core/agent_report.hpp"
#include "bpr/core/chat_notice.hpp"
#include "bpr/core/epoch_model.hpp"
#include "bpr/core/finding_edit.hpp"
#include "bpr/qt/agent_feature.hpp"
#include "bpr/qt/agent_report_view.hpp"
#include "bpr/qt/agent_run_status.hpp"
#include "bpr/qt/ask_menu.hpp"
#include "bpr/qt/item_side_chat.hpp"
#include "bpr/qt/quiet_push_button.hpp"
#include "bpr/qt/report_chats_drawer.hpp"
#include "bpr/qt/report_page.hpp"
#include "bpr/qt/tour_side_chat.hpp"

#include <QAbstractButton>
#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QMenu>
#include <QMouseEvent>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QTextEdit>
#include <QToolButton>
#include <QVBoxLayout>

#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <optional>
#include <string>
#include <utility>
#include <vector>

namespace {
	using namespace bpr;

	void expect(const bool aCondition, const std::string& aMessage)
	{
		if (!aCondition) {
			std::cerr << "item-side-chat-tests: " << aMessage << '\n';
			std::exit(EXIT_FAILURE);
		}
	}

	/// The child named `aName` the chat shows now: a chat drawn again deletes
	/// what it drew before, later; that is done first.
	template <typename Widget>
	auto shown(const QWidget& aParent, const QString& aName) -> Widget*
	{
		QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
		return aParent.findChild<Widget*>(aName);
	}

	auto suggestion() -> core::follow_up_subject
	{
		auto subject  = core::follow_up_subject{ };
		subject.Kind  = core::follow_up_subject_kind::suggested_comment;
		subject.Key   = "finding:7:0";
		subject.Path  = "src/engine/renderer.cpp";
		subject.First = 12U;
		subject.Last  = 13U;
		subject.Title = "A zero height still reaches the swap chain.";
		subject.Text  = "issue (blocking): clamp both.";
		return subject;
	}

	struct pressed
	{
		std::vector<QString>                 Asked;
		std::vector<core::follow_up_apply>   Proposed;
		std::vector<std::uint64_t>           Used;
		std::vector<std::uint64_t>           Discarded;
		std::vector<core::follow_up_subject> Revealed;
		int                                  Stops  = 0;
		int                                  Closed = 0;
	};

	auto intents(pressed& aPressed) -> qt::item_side_chat_intents
	{
		return {
			.Ask = [&aPressed](const QString& aQuestion) { aPressed.Asked.push_back(aQuestion); },
			.Propose = [&aPressed](const core::follow_up_apply aApply) { aPressed.Proposed.push_back(aApply); },
			.Use = [&aPressed](const std::uint64_t aId) { aPressed.Used.push_back(aId); },
			.Discard = [&aPressed](const std::uint64_t aId) { aPressed.Discarded.push_back(aId); },
			.Stop = [&aPressed] { ++aPressed.Stops; },
			.Closed = [&aPressed] { ++aPressed.Closed; },
			.Reveal = [&aPressed](const core::follow_up_subject& aSubject) { aPressed.Revealed.push_back(aSubject); },
		};
	}

	/// Open, ask about the item, a running turn and its answer, Update
	/// suggested comment, Use and Discard, refusals, close and reopen.
	void test_the_chat_asks_about_an_item_and_revises_its_comment()
	{
		auto page = QWidget{ };
		auto chat = new qt::item_side_chat{ &page };
		auto done = pressed{ };
		chat->set_intents(intents(done));
		page.resize(420, 640);
		chat->resize(400, 620);
		page.show();
		QApplication::processEvents();
		expect(!chat->isWindow() && !chat->isVisible() && !chat->column_open(), "the chat is a column in its page, closed until an item is asked about");

		auto state = core::open_follow_up(suggestion());
		chat->present(state, QStringLiteral("Fixture agent"), { });
		chat->set_column_open(true);
		QApplication::processEvents();
		expect(chat->isVisible() && chat->column_open() && chat->composer()->hasFocus(), "opening shows the column with the keyboard in its composer");
		expect(chat->subject_text() == QStringLiteral("Suggested comment at renderer.cpp:12–13"), "the chat names the item and its place: " + chat->subject_text().toStdString());
		// RFC-BPR-0130, header A: the one row every chat with an agent wears.
		// Stage 7: an item's chat keeps sessions, so core gives it History
		// (with Copy conversation in it) as it gives a tour part's chat.
		{
			auto* const row     = chat->header();
			auto* const subject = row->subject();
			auto* const place   = row->place();
			expect(subject->objectName() == QStringLiteral("itemSideChatSubject") && subject->text() == QStringLiteral("Suggested comment") && place->objectName() == QStringLiteral("itemSideChatQuote")
					   && place->text() == QStringLiteral("renderer.cpp, lines 12 to 13") && place->isVisibleTo(chat),
				   "the row says the kind of item, and under it its place: " + subject->text().toStdString() + " / " + place->text().toStdString());
			expect(subject->toolTip() == QStringLiteral("A zero height still reaches the swap chain.") && subject->accessibleName() == QStringLiteral("Suggested comment"), "the finding's claim is the subject's tooltip: " + subject->toolTip().toStdString());
			expect(row->header().Tool == core::chat_header_tool::history && row->header().Show == core::chat_show::place && row->header().Close
					   && row->header().Offered
						   == std::vector{ core::chat_header_action::show, core::chat_header_action::history, core::chat_header_action::new_session, core::chat_header_action::delete_all_sessions,
										   core::chat_header_action::copy_conversation, core::chat_header_action::close },
				   "core's header for an item: Show, History with New session, Delete all and Copy conversation, Close");
			expect(chat->show_button()->isVisibleTo(chat) && chat->show_button()->text() == QStringLiteral("Show") && chat->history_button()->isVisibleTo(chat) && chat->close_button()->isVisibleTo(chat)
					   && !chat->copy_chat_button()->isVisibleTo(chat) && chat->history_button() == row->history_tool(),
				   "the row shows Show, History and close; Copy conversation is History's");
			expect(chat->findChild<QWidget*>(QStringLiteral("itemSideChatGlyph")) == nullptr && chat->findChild<QAbstractButton*>(QStringLiteral("itemSideChatNewSession")) == nullptr,
				   "no agent glyph before the subject, and no New session button");
			expect(subject->geometry().right() < chat->show_button()->geometry().left() && chat->show_button()->geometry().right() < chat->history_button()->geometry().left()
					   && chat->history_button()->geometry().right() < chat->close_button()->geometry().left() && row->geometry().bottom() < chat->findChild<QWidget*>(QStringLiteral("itemSideChatScroll"))->mapTo(chat, QPoint{ 0, 0 }).y(),
				   "one row: the subject, Show, History, close");
		}
		expect(chat->item_text() == QStringLiteral("issue (blocking): clamp both."), "the item is quoted at the chat's top");
		expect(chat->chip_text() == QStringLiteral("issue (blocking): clamp both."), "the composer carries the item as its chip");
		expect(chat->apply_button()->isVisibleTo(chat) && chat->apply_button()->text() == QStringLiteral("Update suggested comment"), "a suggestion offers Update suggested comment");
		expect(qt::agent_run_control(*chat->send_button()) && qt::agent_run_control(*chat->apply_button()), "Send and the apply action start runs: the Agent accent");
		expect(chat->proposal_card() == nullptr && chat->questions().isEmpty(), "no turns and no proposal yet");
		expect(shown<QLabel>(*chat, QStringLiteral("itemSideChatEmpty")) != nullptr && shown<QLabel>(*chat, QStringLiteral("itemSideChatEmpty"))->isVisibleTo(chat), "an empty chat invites a question");
		chat->show_button()->click();
		expect(done.Revealed.size() == 1U && done.Revealed.front().Key == "finding:7:0", "Show asks for the item's place");

		// Return sends; Shift+Return is a new line; a blank question is not sent.
		chat->composer()->setPlainText(QStringLiteral("Why is this blocking?"));
		auto enter = QKeyEvent{ QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier };
		QApplication::sendEvent(chat->composer(), &enter);
		expect(done.Asked == std::vector{ QStringLiteral("Why is this blocking?") } && chat->composer()->toPlainText().isEmpty(), "Return sends and clears the composer");
		auto shiftEnter = QKeyEvent{ QEvent::KeyPress, Qt::Key_Return, Qt::ShiftModifier };
		QApplication::sendEvent(chat->composer(), &shiftEnter);
		expect(done.Asked.size() == 1U, "Shift+Return sends nothing");
		chat->send_button()->click();
		expect(done.Asked.size() == 1U && chat->status_text() == qt::item_chat_refusal_words(core::follow_up_refusal::empty_question), "a blank question is not sent, and it says so");

		// A run going: the question is a turn, the Agent tab's live line under
		// it, Send is Stop in the ordinary roles, and the apply action waits.
		static_cast<void>(core::ask_follow_up(state, "Why is this blocking?"));
		chat->present(state, QStringLiteral("Fixture agent"), { });
		expect(chat->running() && chat->questions() == QStringList{ QStringLiteral("Why is this blocking?") }, "the question shows at once, as the reviewer's turn");
		expect(chat->send_button()->text() == QStringLiteral("Stop") && !qt::agent_run_control(*chat->send_button()) && !chat->apply_button()->isEnabled(), "while it answers, Send is Stop in the ordinary roles and Update waits");
		auto* const live = dynamic_cast<qt::agent_run_status_line*>(shown<QLabel>(*chat, QStringLiteral("itemSideChatEnding")));
		expect(live != nullptr && live->live() && live->text().contains(QStringLiteral("Fixture agent")), "the running turn's line names the agent, as the Agent tab's does");
		chat->send_button()->click();
		expect(done.Stops == 1 && done.Asked.size() == 1U, "Stop stops; it asks nothing");
		static_cast<void>(core::settle_follow_up(state, state.Pending, std::string{ "It asserts on **minimise**." }));
		chat->present(state, QStringLiteral("Fixture agent"), { });
		QApplication::processEvents();
		expect(!chat->running() && chat->answers() == QStringList{ QStringLiteral("It asserts on **minimise**.") }, "the answer is the agent's turn, as Markdown");
		expect(chat->status_line(0U) != nullptr && !chat->status_line(0U)->live() && chat->status_line(0U)->text().startsWith(QStringLiteral("Fixture agent answered")), "the answer ends with who answered: " + (chat->status_line(0U) != nullptr ? chat->status_line(0U)->text().toStdString() : std::string{ }));
		expect(!shown<QLabel>(*chat, QStringLiteral("itemSideChatEmpty"))->isVisibleTo(chat), "a chat with turns no longer invites");

		// Update: the proposal in the chat beside what it replaces; nothing
		// changes until Use.
		chat->apply_button()->click();
		expect(done.Proposed == std::vector{ core::follow_up_apply::update_suggestion }, "the apply action asks for the proposal");
		const auto step = core::propose_follow_up(state, core::follow_up_apply::update_suggestion, state.Subject.Text);
		chat->present(state, QStringLiteral("Fixture agent"), { });
		expect(chat->running() && chat->questions().size() == 2U && chat->questions().back() == QStringLiteral("Update suggested comment"), "the request for the update is a turn while it runs");
		static_cast<void>(core::settle_follow_up(state, step.Request->Id, std::string{ "issue (blocking): clamp the height too." }));
		chat->present(state, QStringLiteral("Fixture agent"), { });
		QApplication::processEvents();
		expect(chat->proposal_card() != nullptr && chat->proposal_card()->isVisibleTo(chat) && chat->proposal_text() == QStringLiteral("issue (blocking): clamp the height too."), "the proposal waits in the chat");
		expect(shown<QLabel>(*chat, QStringLiteral("itemSideChatProposalBefore"))->text().contains(QStringLiteral("issue (blocking): clamp both.")), "beside what it replaces");
		expect(chat->item_text() == QStringLiteral("issue (blocking): clamp both."), "the item is unchanged before Use");
		expect(chat->use_button() != nullptr && chat->use_button()->text() == QStringLiteral("Use this") && chat->use_button()->hasFocus(), "the keyboard is on Use");
		chat->discard_button()->click();
		chat->use_button()->click();
		expect(done.Discarded == std::vector{ state.Proposal->Id } && done.Used == std::vector{ state.Proposal->Id }, "Discard and Use name the proposal shown");

		// A refusal and a failure are said in words.
		static_cast<void>(core::apply_follow_up(state, state.Proposal->Id, "changed meanwhile"));
		chat->present(state, QStringLiteral("Fixture agent"), { });
		expect(chat->status_text() == qt::item_chat_refusal_words(core::follow_up_refusal::target_changed) && chat->status_text().contains(QStringLiteral("Nothing was replaced")), "a changed text is refused in words");
		chat->present(state, QStringLiteral("Fixture agent"), QStringLiteral("The agent did not answer (timeout)."));
		expect(chat->status_text() == QStringLiteral("The agent did not answer (timeout)."), "a run's failure is said as the host said it");

		// Copy conversation, History's: the item and the turns as text.
		expect(chat->history_menu()->copy_action() != nullptr && chat->history_menu()->copy_action()->isEnabled(), "History offers Copy conversation once there are turns");
		chat->history_menu()->copy_action()->trigger();
		const auto copied = QGuiApplication::clipboard()->text();
		expect(copied.contains(QStringLiteral("Suggested comment at renderer.cpp:12–13")) && copied.contains(QStringLiteral("**You:** Why is this blocking?")) && copied.contains(QStringLiteral("It asserts on **minimise**.")), "Copy chat copies the chat: " + copied.toStdString());

		// Close keeps the chat; opening the same item shows its turns again.
		chat->close_button()->click();
		expect(!chat->isVisible() && !chat->column_open() && done.Closed == 1, "Close closes the column and says so");
		chat->present(state, QStringLiteral("Fixture agent"), { });
		chat->set_column_open(true);
		expect(chat->isVisible() && chat->answers().size() == 1 && chat->questions().size() == 1, "reopened, the item's turns are there");
	}

	/// Ask about this on a draft and on a thread: Update draft, Draft reply.
	void test_a_draft_and_a_thread_offer_their_apply_action()
	{
		auto page = QWidget{ };
		auto chat = new qt::item_side_chat{ &page };
		auto done = pressed{ };
		chat->set_intents(intents(done));
		page.resize(420, 640);
		page.show();
		chat->set_column_open(true);

		auto draft  = suggestion();
		draft.Kind  = core::follow_up_subject_kind::draft;
		draft.Key   = "draft";
		draft.Title = { };
		draft.Text  = "this seems wrong?";
		auto state  = core::open_follow_up(draft);
		chat->present(state, { }, { });
		expect(chat->apply_button()->text() == QStringLiteral("Update draft") && chat->subject_text().startsWith(QStringLiteral("Your draft at")), "a draft offers Update draft");
		expect(chat->chip_text() == QStringLiteral("this seems wrong?"), "the draft is the composer's chip");
		const auto step = core::propose_follow_up(state, core::follow_up_apply::update_draft, "this seems wrong?");
		static_cast<void>(core::settle_follow_up(state, step.Request->Id, std::string{ "question: does a zero height reach the swap chain?" }));
		chat->present(state, { }, { });
		expect(chat->proposal_text() == QStringLiteral("question: does a zero height reach the swap chain?") && chat->use_button()->text() == QStringLiteral("Use this"), "Update draft proposes the draft");

		// A thread offers Draft reply; Use says where it goes.
		auto thread    = core::follow_up_subject{ };
		thread.Kind    = core::follow_up_subject_kind::thread;
		thread.Key     = "review-thread:1";
		thread.Path    = "src/engine/renderer.cpp";
		thread.First   = 12U;
		thread.Last    = 12U;
		thread.Replies = true;
		thread.Thread  = { { .Author = "octo-reviewer", .Body = "Should the height clamp too?" } };
		chat->composer()->setPlainText(QStringLiteral("left over"));
		auto talk = core::open_follow_up(thread);
		chat->present(talk, { }, { });
		expect(chat->subject_text() == QStringLiteral("Conversation at renderer.cpp:12") && chat->item_text() == QStringLiteral("octo-reviewer: Should the height clamp too?"), "a thread shows its posts");
		expect(chat->apply_button()->text() == QStringLiteral("Draft reply") && chat->answers().isEmpty() && chat->composer()->toPlainText().isEmpty() && chat->proposal_card() == nullptr, "another item: Draft reply, its own turns, a clear composer");
		const auto reply = core::propose_follow_up(talk, core::follow_up_apply::draft_reply, "");
		static_cast<void>(core::settle_follow_up(talk, reply.Request->Id, std::string{ "Thanks for checking. Yes, both." }));
		chat->present(talk, { }, { });
		expect(chat->use_button()->text() == QStringLiteral("Put in reply") && shown<QLabel>(*chat, QStringLiteral("itemSideChatProposalBefore")) == nullptr, "a reply into an empty composer: Put in reply, nothing it replaces");
		chat->use_button()->click();
		expect(done.Used == std::vector{ talk.Proposal->Id }, "Put in reply names the proposal");
		thread.Replies = false;
		chat->present(core::open_follow_up(thread), { }, { });
		expect(!chat->apply_button()->isVisibleTo(chat), "a thread that takes no reply offers no apply action");
	}

	/// The tour's chat is built from the same parts and still draws.
	void test_the_tour_chat_shares_the_parts()
	{
		// Each in a page, as the window places them: a column, not a window.
		auto        page = QWidget{ };
		auto* const tour = new qt::tour_side_chat{ &page };
		auto* const item = new qt::item_side_chat{ &page };
		tour->resize(380, 400);
		item->resize(380, 400);
		const auto tourImage = tour->grab().toImage();
		const auto itemImage = item->grab().toImage();
		expect(!tourImage.isNull() && !itemImage.isNull() && tourImage.pixelColor(0, 200) == itemImage.pixelColor(0, 200) && tourImage.pixelColor(0, 200) != page.palette().color(QPalette::Window),
			   "both chats draw the same seam, in the agent's accent, at their left edge");
		expect(dynamic_cast<qt::chat_composer*>(tour->composer()->parentWidget()) != nullptr && dynamic_cast<qt::chat_composer*>(item->composer()->parentWidget()) != nullptr, "both compose in the one composer (RFC-BPR-0130 stage 2)");
	}

	void test_a_report_finding_offers_ask_follow_up()
	{
		const auto report  = core::dress_report("# Review\n\n**Verdict:** Needs changes\n\nOne thing.\n\n## Must fix\n\n### issue (blocking): A zero height\n\n`src/engine/renderer.cpp:12-13`\n\nThe height is not clamped.\n");
		auto       actions = qt::report_page_actions{ .Findings = core::report_findings(report) };
		expect(!actions.Findings.empty(), "the report has a finding");
		const auto outline = actions.Findings.front().Outline;
		actions.Link       = [](const std::uint32_t aOutline, const qt::report_link aLink) { return QStringLiteral("action-%1-%2").arg(aOutline).arg(static_cast<int>(aLink)); };
		const auto askLink = QStringLiteral("action-%1-%2").arg(outline).arg(static_cast<int>(qt::report_link::ask));
		expect(!qt::report_page_html(report, { }, actions).contains(askLink), "without a side chat, no Ask follow-up");
		actions.FollowUp = true;
		const auto page  = qt::report_page_html(report, { }, actions);
		expect(page.contains(askLink) && page.contains(QStringLiteral("Ask follow-up")), "a finding offers Ask follow-up beside its keep action");
		const auto draftsTheUpdate = QStringLiteral("Draft comment drafts the comment as the follow-up updated it.");
		expect(!page.contains(draftsTheUpdate), "nothing updated yet");
		// The owner: "This updated comment section at the bottom is more
		// confusing than helpful. It's just restating the thing that's drawn
		// above it." An updated comment is not written out under its finding,
		// and nor is the one it replaced: one line says what Draft comment
		// drafts now.
		actions.Suggested[outline] = QStringLiteral("issue (blocking): clamp it.");
		expect(qt::report_page_html(report, { }, actions).contains(QStringLiteral("Suggested comment:")) && qt::report_page_html(report, { }, actions).contains(QStringLiteral("clamp it.")),
			   "the comment the agent suggested shows under its finding");
		actions.Revised[outline] = QStringLiteral("issue (blocking): clamp <both>.\n\n```suggestion\nresize(clamp(w), clamp(h));\n```");
		const auto revised       = qt::report_page_html(report, { }, actions);
		expect(revised.count(draftsTheUpdate) == 1, "an updated finding says that Draft comment drafts the update, once");
		expect(!revised.contains(QStringLiteral("Suggested comment")) && !revised.contains(QStringLiteral("clamp &lt;both&gt;")) && !revised.contains(QStringLiteral("clamp it.")), "neither the update nor the comment it replaced is written out under the finding");
		// Drafted and in step with the update, there is nothing to say.
		actions.States[outline] = qt::report_keep_state{ .Phase = qt::report_keep_phase::kept };
		const auto drafted      = qt::report_page_html(report, { }, actions);
		expect(!drafted.contains(draftsTheUpdate) && !drafted.contains(QStringLiteral("The draft differs")) && !drafted.contains(QStringLiteral("Suggested comment")), "a drafted finding in step with its update says nothing more");
		// A finding kept local says so in its own action's name.
		auto local = actions;
		local.States.clear();
		local.Findings.front().Keep = core::report_keep::keep_local;
		expect(qt::report_page_html(report, { }, local).contains(QStringLiteral("Keep local keeps the comment as the follow-up updated it.")), "an updated finding kept local names Keep local");
	}

	/// [[BPR-2376]]. The finding's Suggested change is its updated comment's;
	/// a draft the reviewer changed says it differs and offers Update draft.
	void test_an_updated_comment_moves_the_suggested_change()
	{
		const auto report  = core::dress_report("# Review\n\n**Verdict:** Needs changes\n\nOne thing.\n\n## Must fix\n\n### issue (blocking): A zero height\n\n`src/r.cpp:12-13`\n\nThe height is not clamped.\n\n"
												"```cpp\nconst auto width = clamp(w);\nresize(width, h);\n```\n\n```suggestion\nconst auto width = clamp(w);\nresize(width, keep_h);\n```\n");
		auto       actions = qt::report_page_actions{ .Findings = core::report_findings(report) };
		expect(!actions.Findings.empty(), "the report has a finding");
		const auto outline = actions.Findings.front().Outline;
		actions.Link       = [](const std::uint32_t aOutline, const qt::report_link aLink) { return QStringLiteral("action-%1-%2").arg(aOutline).arg(static_cast<int>(aLink)); };
		expect(qt::report_page_html(report, { }, actions).contains(QStringLiteral("resize(width, keep_h);")), "the Suggested change as written");
		actions.Revised[outline] = QStringLiteral("issue (blocking): clamp both.\n\n```suggestion\nresize(clamp(w), clamp_h);\n```");
		const auto moved         = qt::report_page_html(report, { }, actions);
		expect(moved.count(QStringLiteral("resize(clamp(w), clamp_h);")) == 1 && !moved.contains(QStringLiteral("resize(width, keep_h);")), "the Suggested change is the updated comment's, shown once, and the old lines are gone");
		actions.Revised[outline] = QStringLiteral("issue (blocking): clamp both, somewhere.");
		expect(!qt::report_page_html(report, { }, actions).contains(QStringLiteral("resize(width, keep_h);")), "an updated comment with no suggestion shows no Suggested change");

		const auto update       = QStringLiteral("action-%1-%2").arg(outline).arg(static_cast<int>(qt::report_link::update_draft));
		actions.States[outline] = qt::report_keep_state{ .Phase = qt::report_keep_phase::kept };
		expect(!qt::report_page_html(report, { }, actions).contains(update), "a drafted finding offers no Update draft by itself");
		actions.Outdated   = { outline };
		const auto offered = qt::report_page_html(report, { }, actions);
		expect(offered.contains(update) && offered.contains(QStringLiteral("Update draft")) && offered.count(QStringLiteral("The draft differs from the updated suggested comment.")) == 1, "a changed draft says so, once, and offers Update draft");
		expect(!offered.contains(QStringLiteral("Suggested comment, updated")) && !offered.contains(QStringLiteral("somewhere")), "and the update is not written out again under it");
		// What it is and why stand under its controls, whole at any width,
		// not in a cell beside them.
		const auto under = offered.indexOf(QStringLiteral("</table>"), offered.indexOf(update));
		expect(under > 0 && offered.indexOf(QStringLiteral("Drafted.")) > under && offered.indexOf(QStringLiteral("The draft differs")) > under && offered.count(QStringLiteral("Drafted")) == 1,
			   "a changed draft's state and its reason are one line under the row");
	}

	/// A finding no follow-up updated: its suggested comment's suggestion is
	/// the Suggested change drawn above it, so the page shows the comment's
	/// words and not the suggestion's lines a second time in a box (the
	/// owner, of an updated comment written out under its finding: "It's
	/// just restating the thing that's drawn above it"). A fix in the file's
	/// language, which nothing above says the comment carries, keeps its box
	/// ([[BPR-2352]]), and so does a suggestion that is not the one drawn.
	void test_a_suggested_comment_does_not_restate_its_suggested_change()
	{
		const auto report  = core::dress_report("# Review\n\n**Verdict:** Needs changes\n\nOne thing.\n\n## Must fix\n\n### issue (blocking): A zero height\n\n`src/r.cpp:12-13`\n\nThe height is not clamped.\n\n"
												"```cpp\nconst auto width = clamp(w);\nresize(width, h);\n```\n\n```suggestion\nconst auto width = clamp(w);\nresize(width, clamp(h));\n```\n");
		auto       actions = qt::report_page_actions{ .Findings = core::report_findings(report) };
		expect(!actions.Findings.empty(), "the report has a finding");
		const auto outline   = actions.Findings.front().Outline;
		actions.Link         = [](const std::uint32_t aOutline, const qt::report_link aLink) { return QStringLiteral("action-%1-%2").arg(aOutline).arg(static_cast<int>(aLink)); };
		const auto plain     = QStringLiteral("Suggested comment:");
		const auto withAbove = QStringLiteral("Suggested comment, with the suggested change above:");
		const auto changed   = QStringLiteral("resize(width, clamp(h));");

		// The comment's suggestion is the one drawn: its words, and no box.
		actions.Suggested[outline] = QStringLiteral("issue (blocking): clamp both.\n\n```suggestion\nconst auto width = clamp(w);\nresize(width, clamp(h));\n```\n\nSee the note above.");
		auto page                  = qt::report_page_html(report, { }, actions);
		expect(page.count(changed) == 1, "the suggestion's lines show once, in the Suggested change: " + std::to_string(page.count(changed)));
		expect(page.count(withAbove) == 1 && !page.contains(plain) && page.contains(QStringLiteral("clamp both.")) && page.contains(QStringLiteral("See the note above.")),
			   "the comment's words stay, before and after its suggestion, and its label says the change above goes with them");
		expect(page.indexOf(changed) < page.indexOf(withAbove), "the Suggested change is above the comment");
		// Drafted, the same.
		actions.States[outline] = qt::report_keep_state{ .Phase = qt::report_keep_phase::kept };
		page                    = qt::report_page_html(report, { }, actions);
		expect(page.count(changed) == 1 && page.count(withAbove) == 1, "a drafted finding shows it once as well");
		actions.States.clear();

		// A comment that is its suggestion and no words says so in a line.
		actions.Suggested[outline] = QStringLiteral("```suggestion\nconst auto width = clamp(w);\nresize(width, clamp(h));\n```");
		page                       = qt::report_page_html(report, { }, actions);
		expect(page.count(changed) == 1 && page.count(QStringLiteral("The suggested comment is the suggested change above.")) == 1 && !page.contains(withAbove) && !page.contains(plain),
			   "a comment of only its suggestion is one line, not a label over nothing");

		// A suggestion that is not the one drawn keeps its box.
		actions.Suggested[outline] = QStringLiteral("issue (blocking): clamp both.\n\n```suggestion\nresize(clamp(w), clamp(h));\n```");
		page                       = qt::report_page_html(report, { }, actions);
		expect(page.count(plain) == 1 && !page.contains(withAbove) && page.count(QStringLiteral("resize(clamp(w), clamp(h));")) == 1 && page.count(changed) == 1, "another suggestion than the one drawn is shown in its box");

		// A fix in the file's language keeps its box, under a finding with a
		// Suggested change or without one.
		actions.Suggested[outline] = QStringLiteral("issue (blocking): clamp both.\n\n```cpp\nconst auto width = clamp(w);\nresize(width, clamp(h));\n```");
		page                       = qt::report_page_html(report, { }, actions);
		expect(page.count(plain) == 1 && !page.contains(withAbove) && page.count(changed) == 2, "a fix written as code is the comment's own and keeps its box: " + std::to_string(page.count(changed)));

		// A comment with the drawn suggestion and a second block: the first
		// is the one above, the second its own.
		actions.Suggested[outline] = QStringLiteral("issue (blocking): clamp both.\n\n```suggestion\nconst auto width = clamp(w);\nresize(width, clamp(h));\n```\n\nAnd in the caller:\n\n```cpp\ncaller(clamp(h));\n```");
		page                       = qt::report_page_html(report, { }, actions);
		expect(page.count(withAbove) == 1 && page.count(changed) == 1 && page.count(QStringLiteral("caller(clamp(h));")) == 1 && page.contains(QStringLiteral("And in the caller:")), "only the drawn suggestion is left out; another block keeps its box");
	}

	void test_a_threads_ask_menu_offers_ask_about_this()
	{
		auto       followed = std::vector<QString>{ };
		auto       dispatch = qt::ask_menu_dispatch{ };
		const auto request  = qt::ask_menu_request{ .Anchor = core::quick_ask_anchor::thread, .File = { }, .Thread = QStringLiteral("review-thread:1"), .ThreadTitle = QStringLiteral("Thread on line 12") };
		{
			QMenu menu;
			qt::fill_ask_menu(menu, { }, request, dispatch);
			expect(menu.findChild<QAction*>(QStringLiteral("quickAskFollowUp")) == nullptr, "without a dispatch, no Ask about this");
		}
		dispatch.FollowUp = [&followed](const qt::ask_menu_request& aRequest) { followed.push_back(aRequest.Thread); };
		QMenu menu;
		qt::fill_ask_menu(menu, { }, request, dispatch);
		auto* const row = menu.findChild<QAction*>(QStringLiteral("quickAskFollowUp"));
		expect(row != nullptr && row->text() == QStringLiteral("Ask about this…"), "a thread's menu offers Ask about this");
		row->trigger();
		expect(followed == std::vector{ QStringLiteral("review-thread:1") }, "it names the thread");
		QMenu fileMenu;
		qt::fill_ask_menu(fileMenu, { }, qt::ask_menu_request{ .Anchor = core::quick_ask_anchor::file, .File = QStringLiteral("a.cpp"), .Thread = { }, .ThreadTitle = { } }, dispatch);
		expect(fileMenu.findChild<QAction*>(QStringLiteral("quickAskFollowUp")) == nullptr, "a file's menu has none");
	}

	/// A drag of `aHandle` by `aDx` pixels with the left button, as a hand
	/// makes one: press, one move, release.
	void drag(QWidget& aHandle, const int aDx)
	{
		const auto  at     = QPointF{ 2.0, 20.0 };
		const auto  global = QPointF{ aHandle.mapToGlobal(at.toPoint()) };
		const auto  moved  = QPointF{ static_cast<qreal>(aDx), 0.0 };
		QMouseEvent press{ QEvent::MouseButtonPress, at, global, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier };
		QMouseEvent move{ QEvent::MouseMove, at + moved, global + moved, Qt::NoButton, Qt::LeftButton, Qt::NoModifier };
		QMouseEvent release{ QEvent::MouseButtonRelease, at + moved, global + moved, Qt::LeftButton, Qt::NoButton, Qt::NoModifier };
		QApplication::sendEvent(&aHandle, &press);
		QApplication::sendEvent(&aHandle, &move);
		QApplication::processEvents();
		QApplication::sendEvent(&aHandle, &release);
		QApplication::processEvents();
	}

	// [[BPR-2333]], owner at attended review bbbd62f8: "By default its taking
	// up too much space and I need to be able to resize it." The column opens
	// at 320 pixels beside a wide page (three tenths of a narrower one, never
	// under 260), drags between 260 and six tenths of the page by the seam at
	// its left edge, returns to its default on a double-click, reports what a
	// drag or Reset chose, and adopts the window's stored width without
	// reporting it back.
	void test_the_column_opens_narrow_and_resizes_and_remembers()
	{
		QWidget     page;
		auto* const row = new QHBoxLayout{ &page };
		row->setContentsMargins(0, 0, 0, 0);
		row->setSpacing(0);
		auto* const report = new QWidget{ &page };
		row->addWidget(report, 1);
		auto* const chat = new qt::item_side_chat{ &page };
		row->addWidget(chat, 0);
		auto reported = std::vector<std::optional<std::uint32_t>>{ };
		chat->set_width_sink([&reported](const std::optional<std::uint32_t> aWidth) { reported.push_back(aWidth); });
		page.resize(1200, 700);
		page.show();
		chat->set_column_open(true);
		QApplication::processEvents();
		expect(chat->default_width() == qt::item_side_chat::default_column_width && chat->width() == 320,
			   "beside a wide page the column opens at 320 pixels");
		expect(report->width() >= 2 * chat->width(), "the report keeps at least twice the column's width");
		auto* const handle = chat->resize_handle();
		expect(handle != nullptr && handle->isVisible() && handle->cursor().shape() == Qt::SizeHorCursor && handle->geometry().left() == 0
				   && handle->height() == chat->height() && !handle->accessibleName().isEmpty() && !handle->toolTip().isEmpty(),
			   "the seam at the column's left edge is a named horizontal resize handle its full height");

		drag(*handle, -100);
		expect(chat->width() == 420 && reported == std::vector<std::optional<std::uint32_t>>{ 420U }, "dragging the seam left by 100 widens the column to 420 and reports it once");
		drag(*handle, -2000);
		expect(chat->maximum_width() == 720 && chat->width() == 720 && reported.back() == std::optional<std::uint32_t>{ 720U },
			   "the column drags no wider than six tenths of the page");
		drag(*handle, 2000);
		expect(chat->width() == qt::item_side_chat::minimum_column_width && reported.back() == std::optional<std::uint32_t>{ 260U },
			   "the column drags no narrower than 260");
		QMouseEvent twice{ QEvent::MouseButtonDblClick, QPointF{ 2.0, 20.0 }, QPointF{ handle->mapToGlobal(QPoint{ 2, 20 }) }, Qt::LeftButton, Qt::LeftButton, Qt::NoModifier };
		QApplication::sendEvent(handle, &twice);
		QApplication::processEvents();
		expect(chat->width() == 320 && reported.back() == std::nullopt && !chat->preferred_width().has_value(),
			   "a double-click on the seam returns the column to its default and reports Reset");

		const auto reports = reported.size();
		chat->set_preferred_width(400U);
		QApplication::processEvents();
		expect(chat->width() == 400 && reported.size() == reports, "the window's stored width is adopted and not reported back");
		chat->set_column_open(false);
		chat->set_column_open(true);
		QApplication::processEvents();
		expect(chat->width() == 400, "closing and opening the column keeps its width");

		chat->set_preferred_width(std::nullopt);
		page.resize(800, 700);
		QApplication::processEvents();
		expect(chat->default_width() == 260 && chat->width() == 260 && chat->maximum_width() == 480,
			   "beside a narrower page it opens at three tenths of it, never under 260, and drags to six tenths");
		chat->set_preferred_width(1000U);
		QApplication::processEvents();
		expect(chat->width() == 480 && chat->preferred_width() == std::optional<std::uint32_t>{ 1000U },
			   "a stored width wider than this page allows is shown at the bound and kept for a wider one");
		page.resize(1800, 700);
		QApplication::processEvents();
		expect(chat->width() == 1000, "a wider page shows the stored width again");
		page.hide();
	}

	auto chat_row(const std::string& aKey, const std::string& aTitle, const core::item_chat_activity aActivity, const std::size_t aRounds, const std::string& aExcerpt, const bool aAsked) -> core::report_chat_row
	{
		auto row         = core::report_chat_row{ };
		row.Key          = aKey;
		row.Title        = aTitle;
		row.Path         = "src/engine/renderer.cpp";
		row.First        = 12U;
		row.Last         = 13U;
		row.Rounds       = aRounds;
		row.Activity     = aActivity;
		row.Excerpt      = aExcerpt;
		row.ExcerptAsked = aAsked;
		return row;
	}

	/// The owner, 2026-11-30: "Actually I'm thinking now that when a report
	/// is open maybe the drawer should just contain the side chat sessions."
	/// Beside a report the drawer says how to start a chat, lists the
	/// report's chats with what is new in each, and holds the one chat; a row
	/// opens its chat by pointer or keyboard, and the drawer never pans.
	void test_the_drawer_beside_a_report_lists_its_chats()
	{
		QWidget     drawer;
		auto* const column = new QVBoxLayout{ &drawer };
		column->setContentsMargins(0, 0, 0, 0);
		auto* const chats = new qt::report_chats_drawer{ &drawer };
		column->addWidget(chats);
		auto opened = std::vector<std::string>{ };
		chats->set_intents({ .Open = [&opened](const std::string& aKey) { opened.push_back(aKey); } });
		drawer.resize(280, 600);
		drawer.show();
		QApplication::processEvents();
		expect(chats->page() == core::report_chats_page::empty && chats->heading()->isVisible() && chats->heading()->text() == QStringLiteral("Chats about this report"), "with no chat the page has its heading");
		expect(chats->empty_label()->isVisible() && chats->empty_label()->text().contains(QStringLiteral("Ask follow-up")), "and says how to start one: " + chats->empty_label()->text().toStdString());

		const auto longTitle = std::string{ "A zero height still reaches the swap chain when the window is minimised and src/engine/shaders/post/a-rather-long-directory-name/bloom.frag is read" };
		auto       rows      = std::vector<core::report_chat_row>{ };
		rows.push_back(chat_row("finding:7:0", longTitle, core::item_chat_activity::unread, 2U, std::string(200U, 'w'), false));
		rows.push_back(chat_row("report:4:3", "The clamp is untested", core::item_chat_activity::answering, 1U, "Is the clamp tested?", true));
		rows.push_back(chat_row("report:4:5", "", core::item_chat_activity::read, 1U, "Yes.", false));
		chats->present(rows);
		chats->show_page(core::decide_report_chats_page(false, rows.size()));
		QApplication::processEvents();
		expect(chats->page() == core::report_chats_page::list && !chats->empty_label()->isVisible(), "with chats the page is their list");
		auto* const first  = chats->row_button(0U);
		auto* const second = chats->row_button(1U);
		auto* const third  = chats->row_button(2U);
		expect(first != nullptr && second != nullptr && third != nullptr && chats->row_button(3U) == nullptr && first->isVisible(), "a row each");
		const auto label = [](const QAbstractButton* aRow, const QString& aName) { return aRow->findChild<QLabel*>(aName); };
		expect(label(first, QStringLiteral("reportChatState"))->isVisible() && label(first, QStringLiteral("reportChatState"))->text() == QStringLiteral("New answer"), "an unread chat says New answer");
		{
			// The colour it is drawn in, not the one it was given: inside a
			// button a label draws in ButtonText unless it is told otherwise.
			const auto* const state = label(first, QStringLiteral("reportChatState"));
			expect(state->palette().color(state->foregroundRole()) == qt::agent_accent(chats->palette()), "New answer is drawn in the agent's accent");
		}
		expect(label(first, QStringLiteral("reportChatTitle"))->font().bold(), "and its title stands out by weight, not only colour");
		expect(label(first, QStringLiteral("reportChatPlace"))->text() == QStringLiteral("renderer.cpp:12–13, 2 questions"), "a row gives the finding's place and its questions: " + label(first, QStringLiteral("reportChatPlace"))->text().toStdString());
		expect(label(second, QStringLiteral("reportChatState"))->text() == QStringLiteral("Answering…") && label(second, QStringLiteral("reportChatExcerpt"))->text() == QStringLiteral("You asked: Is the clamp tested?"),
			   "an answering chat says so, and the question going");
		expect(!label(third, QStringLiteral("reportChatState"))->isVisible() && label(third, QStringLiteral("reportChatTitle"))->text() == QStringLiteral("Finding at renderer.cpp:12–13") && !label(third, QStringLiteral("reportChatTitle"))->font().bold(),
			   "a read chat says nothing new, and a finding without a title is named by its place");
		expect(first->accessibleName() == QStringLiteral("Chat about ") + QString::fromStdString(longTitle) && first->accessibleDescription().contains(QStringLiteral("New answer")), "a row's name and description say what a screen reader needs");
		for (auto* const row : { first, second, third }) {
			expect(row->geometry().right() < chats->width() && row->width() <= drawer.width(), "a row is no wider than a 280 pixel drawer");
			for (auto* const part : row->findChildren<QLabel*>()) {
				expect(!part->isVisible() || part->mapTo(&drawer, QPoint{ part->width(), 0 }).x() <= drawer.width(), "a row's words stay inside the drawer: " + part->objectName().toStdString());
			}
		}
		expect(label(first, QStringLiteral("reportChatTitle"))->height() > label(first, QStringLiteral("reportChatTitle"))->fontMetrics().height(), "a long title wraps");

		first->click();
		expect(opened == std::vector<std::string>{ "finding:7:0" }, "a row opens its chat");
		second->setFocus(Qt::TabFocusReason);
		QKeyEvent enter{ QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier };
		QApplication::sendEvent(second, &enter);
		expect(opened.back() == "report:4:3", "Return on a row opens its chat");

		// Told again with the same chats, the rows stay (and the keyboard
		// with them); what is new changes in place.
		rows[1].Activity = core::item_chat_activity::unread;
		chats->present(rows);
		expect(chats->row_button(1U) == second && label(second, QStringLiteral("reportChatState"))->text() == QStringLiteral("New answer"), "the same chats keep their rows");

		// The chat page: the item's chat stands in the drawer, without the
		// seam it is dragged by beside the code.
		auto* const chat = new qt::item_side_chat{ &drawer };
		chat->set_in_drawer(true);
		chats->hold_chat(*chat);
		chat->present(core::open_follow_up(suggestion()), QStringLiteral("Fixture agent"), { });
		chats->show_page(core::decide_report_chats_page(true, rows.size()));
		chat->set_column_open(true);
		QApplication::processEvents();
		expect(chats->page() == core::report_chats_page::chat && chat->isVisible() && chat->parentWidget() == chats->chat_holder() && !rows.empty() && !first->isVisible(), "an open chat is the drawer's page");
		expect(!chat->resize_handle()->isVisible() && chat->width() <= drawer.width() && chat->width() >= drawer.width() - 2, "in the drawer the chat takes its width and has no seam to drag");
		chat->set_in_drawer(false);
		expect(chat->minimumWidth() == qt::item_side_chat::minimum_column_width, "beside the code it is a column again");
		drawer.hide();
	}

	/// RFC-BPR-0130 stage 7 (owner, 2026-11-25: "sure seems like they should
	/// right"). The item's chat keeps sessions: History is the one menu, New
	/// session first and a row each, its gestures leave as intents, and a
	/// session read at an earlier head asks on the pinned-revision card.
	/// A header of sixteen lines whose changes begin at line 7: GitHub
	/// attaches a comment on lines 4 to 16 and not on lines 1 to 3.
	auto header_facts() -> core::finding_target_facts
	{
		return { .FileInPullRequest = true,
				 .Reading           = false,
				 .BaseToHead        = core::line_correspondence{ .LeftLines = 11U, .RightLines = 16U, .Unchanged = { { .Left = 0U, .Right = 0U, .Length = 6U }, { .Left = 6U, .Right = 7U, .Length = 3U }, { .Left = 9U, .Right = 11U, .Length = 1U }, { .Left = 10U, .Right = 15U, .Length = 1U } } } };
	}

	auto header_finding() -> core::follow_up_subject
	{
		auto finding         = core::finding_content{ };
		finding.Label        = "issue (non-blocking)";
		finding.Title        = "Nothing says which thread may call the renderer";
		finding.Body         = "The class has no word on its thread. `resize` on line 7 has the same gap.";
		finding.Place        = { .Path = "src/engine/renderer.h", .First = 3U, .Last = 3U };
		finding.Comment      = "issue (non-blocking): say which thread may call this.";
		finding.CommentPlace = finding.Place;
		auto subject         = core::follow_up_subject{ };
		subject.Kind         = core::follow_up_subject_kind::suggested_comment;
		subject.Key          = "finding:9:0";
		subject.Path         = finding.Place.Path;
		subject.First        = 3U;
		subject.Last         = 3U;
		subject.Title        = finding.Title;
		subject.Text         = finding.Comment;
		subject.Finding      = std::move(finding);
		return subject;
	}

	/// One round of `aState` answered with `aAnswer`.
	void answer(core::follow_up_state& aState, const std::string& aQuestion, const std::string& aAnswer)
	{
		const auto step = core::ask_follow_up(aState, aQuestion);
		expect(step.Request.has_value(), "the question is asked");
		expect(core::settle_follow_up(aState, step.Request->Id, aAnswer) == core::follow_up_refusal::none, "the answer settles");
	}

	/// [[BPR-2465]]. A proposed change to the finding waits in the chat: its
	/// parts before and after, what the new place takes, what Apply changes,
	/// Apply and Discard. Nothing leaves but the intent.
	void test_a_finding_chat_proposes_a_change_the_person_applies()
	{
		auto page         = QWidget{ };
		auto chat         = new qt::item_side_chat{ &page };
		auto done         = pressed{ };
		auto applied      = std::vector<std::pair<std::uint64_t, core::finding_edit_scope>>{ };
		auto discarded    = std::vector<std::uint64_t>{ };
		auto wired        = intents(done);
		wired.ApplyEdit   = [&applied](const std::uint64_t aId, const core::finding_edit_scope aScope) { applied.emplace_back(aId, aScope); };
		wired.DiscardEdit = [&discarded](const std::uint64_t aId) { discarded.push_back(aId); };
		chat->set_intents(std::move(wired));
		// The narrowest the column drags to.
		page.resize(qt::item_side_chat::minimum_column_width + 40, 760);
		chat->resize(qt::item_side_chat::minimum_column_width, 740);
		page.show();
		auto state = core::open_follow_up(header_finding());
		chat->present(state, QStringLiteral("Fixture agent"), { });
		chat->set_column_open(true);
		QApplication::processEvents();
		expect(chat->edit_card() == nullptr && chat->edit_apply_button() == nullptr && chat->edit_text().isEmpty(), "no change is proposed yet");
		auto* const invite = shown<QLabel>(*chat, QStringLiteral("itemSideChatEmpty"));
		expect(invite != nullptr && invite->text() == QStringLiteral("Ask about this finding, or ask the agent to move it, change it or rewrite its comment."), "a report's finding says it can be moved and changed");

		// A move, its place still being read.
		answer(state, "retarget this to line 7", "Line 7 declares `resize`.\n\n```bpr-finding-edit\n{\"schema\":\"bpr.finding-edit.v1\",\"first_line\":7}\n```");
		chat->present(state, QStringLiteral("Fixture agent"), { });
		QApplication::processEvents();
		expect(chat->answers() == QStringList{ QStringLiteral("Line 7 declares `resize`.") }, "the answer shows without its block");
		expect(chat->edit_card() != nullptr && chat->edit_card()->isVisibleTo(chat) && chat->edit_card()->accessibleName() == QStringLiteral("Proposed change to the finding"), "the proposed change is a card in the chat");
		expect(chat->edit_text().contains(QStringLiteral("Proposed change\nPlace\nBefore: renderer.h:3\nAfter: renderer.h:7")), "it shows the place before and after:\n" + chat->edit_text().toStdString());
		expect(chat->edit_target_text() == QStringLiteral("Checking the file's lines\u2026") && !chat->edit_apply_button()->isEnabled() && chat->edit_discard_button()->isEnabled() && chat->edit_discard_button()->hasFocus(),
			   "while the file's lines are read Apply waits, and the keyboard is on Discard: " + chat->edit_target_text().toStdString());
		expect(chat->edit_finding_choice()->isVisibleTo(chat) && chat->edit_finding_choice()->isChecked() && chat->edit_comment_choice()->isVisibleTo(chat) && chat->edit_comment_choice()->isChecked()
				   && chat->edit_finding_choice()->text() == QStringLiteral("Finding in the report") && chat->edit_comment_choice()->text() == QStringLiteral("Its comment"),
			   "a move is for the finding and its comment by default, each a choice");

		// The lines are read: GitHub attaches a comment there.
		expect(core::judge_follow_up_edit(state, header_facts()), "the place is judged");
		chat->present(state, QStringLiteral("Fixture agent"), { });
		QApplication::processEvents();
		expect(chat->edit_target_text() == QStringLiteral("GitHub can attach a comment to line 7.") && chat->edit_apply_button()->isEnabled() && chat->edit_apply_button()->text() == QStringLiteral("Apply")
				   && chat->edit_discard_button()->text() == QStringLiteral("Discard"),
			   "an attachable line says so, and Apply is offered: " + chat->edit_target_text().toStdString());
		expect(chat->edit_apply_button()->toolTip() == QStringLiteral("Changes the finding in the report and its comment together. Nothing is posted.") && chat->edit_apply_button()->accessibleDescription() == chat->edit_apply_button()->toolTip(),
			   "Apply says what it changes");
		// Everything fits the narrowest column: no part wider than the card.
		for (const auto* const part : chat->edit_card()->findChildren<QWidget*>()) {
			expect(!part->isVisibleTo(chat) || part->mapTo(chat->edit_card(), QPoint{ part->width(), 0 }).x() <= chat->edit_card()->width(), "a part of the card is cut at the column's narrowest: " + part->objectName().toStdString());
		}
		expect(chat->edit_card()->mapTo(chat, QPoint{ chat->edit_card()->width(), 0 }).x() <= chat->width(), "the card is inside the column");
		// The choice: the finding alone, the comment alone, neither, both.
		const auto id = state.Edit->Id;
		chat->edit_comment_choice()->setChecked(false);
		expect(chat->edit_apply_button()->isEnabled() && chat->edit_apply_button()->toolTip().startsWith(QStringLiteral("Changes the finding in the report and leaves its comment as it is.")), "the finding alone");
		chat->edit_apply_button()->click();
		chat->edit_finding_choice()->setChecked(false);
		expect(!chat->edit_apply_button()->isEnabled() && chat->edit_apply_button()->toolTip() == QStringLiteral("Choose the finding, its comment or both."), "with neither chosen Apply waits and says why");
		chat->edit_apply_button()->click();
		chat->edit_comment_choice()->setChecked(true);
		expect(chat->edit_apply_button()->toolTip().startsWith(QStringLiteral("Changes the comment and leaves the finding in the report as it is.")), "the comment alone");
		chat->edit_apply_button()->click();
		chat->edit_finding_choice()->setChecked(true);
		chat->edit_apply_button()->click();
		chat->edit_discard_button()->click();
		expect(applied == std::vector{ std::pair{ id, core::finding_edit_scope::finding }, std::pair{ id, core::finding_edit_scope::comment }, std::pair{ id, core::finding_edit_scope::finding_and_comment } }
				   && discarded == std::vector{ id } && done.Used.empty() && state.Edit.has_value(),
			   "each press leaves as an intent with what was chosen, and the chat changes nothing itself");

		// A run going: the card waits.
		static_cast<void>(core::ask_follow_up(state, "and the title?"));
		chat->present(state, QStringLiteral("Fixture agent"), { });
		QApplication::processEvents();
		expect(chat->edit_card() != nullptr && !chat->edit_apply_button()->isEnabled() && !chat->edit_discard_button()->isEnabled(), "while a round runs the proposal's buttons wait");
		expect(core::settle_follow_up(state, state.Pending, std::string{ "The title is fine." }) == core::follow_up_refusal::none, "answered");

		// Applied: the card goes, and the chat is about the finding at line 7.
		expect(core::apply_follow_up_edit(state, id, core::finding_edit_scope::finding_and_comment, header_facts()).Refusal == core::finding_edit_refusal::none, "the core applies it");
		chat->present(state, QStringLiteral("Fixture agent"), { });
		QApplication::processEvents();
		expect(chat->edit_card() == nullptr && chat->edit_apply_button() == nullptr && chat->subject_text() == QStringLiteral("Suggested comment at renderer.h:7") && chat->status_text().isEmpty(),
			   "applied, the card is gone and the chat names the new place: " + chat->subject_text().toStdString());

		// A line GitHub cannot attach to: a warning, and Apply still offered.
		answer(state, "move it to line 2", "```bpr-finding-edit\n{\"schema\":\"bpr.finding-edit.v1\",\"first_line\":2}\n```");
		static_cast<void>(core::judge_follow_up_edit(state, header_facts()));
		chat->present(state, QStringLiteral("Fixture agent"), { });
		QApplication::processEvents();
		auto* const warned = shown<QLabel>(*chat, QStringLiteral("itemSideChatEditTarget"));
		expect(warned != nullptr && warned->property("warning").toBool()
				   && warned->text()
					   == QStringLiteral("GitHub can't attach a comment to line 2: no change in this pull request is near it. The nearest line it takes is 4. You can still move the finding here; its draft will offer Move, Place nearby and Post on file."),
			   "an unattachable line is a warning that names the draft's fixes: " + (warned != nullptr ? warned->text().toStdString() : std::string{ "none" }));
		expect(chat->edit_apply_button()->isEnabled() && chat->edit_apply_button()->hasFocus(), "and can still be applied");
		expect(chat->answers().back() == QStringLiteral("I propose the change below."), "a block alone still reads as an answer");

		// A line the file does not have: Apply waits and says why.
		answer(state, "move it to line 40", "```bpr-finding-edit\n{\"schema\":\"bpr.finding-edit.v1\",\"first_line\":40}\n```");
		static_cast<void>(core::judge_follow_up_edit(state, header_facts()));
		chat->present(state, QStringLiteral("Fixture agent"), { });
		QApplication::processEvents();
		expect(chat->edit_target_text() == QStringLiteral("renderer.h has 16 lines at the revision under review, so it has no line 40.") && !chat->edit_apply_button()->isEnabled()
				   && chat->edit_apply_button()->toolTip() == chat->edit_target_text() && chat->edit_discard_button()->hasFocus(),
			   "a line the file does not have cannot be applied: " + chat->edit_target_text().toStdString());

		// Words: label, title, explanation and comment, before and after.
		answer(state, "reword it",
			   "```bpr-finding-edit\n{\"schema\":\"bpr.finding-edit.v1\",\"label\":\"nitpick\",\"title\":\"resize names no thread\",\"explanation\":\"Nothing names the thread.\",\"comment\":\"nitpick: name the thread.\",\"applies_to\":\"finding\"}\n```");
		chat->present(state, QStringLiteral("Fixture agent"), { });
		QApplication::processEvents();
		const auto words = chat->edit_text();
		expect(words.contains(QStringLiteral("Label\nBefore: issue (non-blocking)\nAfter: nitpick")) && words.contains(QStringLiteral("Title\nBefore: Nothing says which thread may call the renderer\nAfter: resize names no thread"))
				   && words.contains(QStringLiteral("Explanation\nBefore: The class has no word on its thread.")) && words.contains(QStringLiteral("After: Nothing names the thread."))
				   && words.contains(QStringLiteral("Comment\nBefore: issue (non-blocking): say which thread may call this.\nAfter: nitpick: name the thread.")) && !words.contains(QStringLiteral("Place")),
			   "each part that changes shows before and after, and no place:\n" + words.toStdString());
		expect(chat->edit_target_text().isEmpty() && chat->edit_finding_choice()->isChecked() && !chat->edit_comment_choice()->isChecked() && chat->edit_apply_button()->isEnabled(),
			   "the agent's scope is the one first chosen, and words need no place judged");

		// A comment alone: nothing to choose.
		answer(state, "soften the comment", "```bpr-finding-edit\n{\"schema\":\"bpr.finding-edit.v1\",\"comment\":\"question: which thread may call this?\"}\n```");
		chat->present(state, QStringLiteral("Fixture agent"), { });
		QApplication::processEvents();
		expect(!chat->edit_finding_choice()->isVisibleTo(chat) && !chat->edit_comment_choice()->isVisibleTo(chat) && chat->edit_apply_button()->isEnabled(), "a change to the comment alone offers no choice");
		chat->edit_apply_button()->click();
		expect(applied.back() == std::pair{ state.Edit->Id, core::finding_edit_scope::comment }, "and applies to the comment");

		// A block that makes no proposal says why, in plain words.
		answer(state, "move it", "Trying.\n\n```bpr-finding-edit\nnot json\n```");
		chat->present(state, QStringLiteral("Fixture agent"), { });
		QApplication::processEvents();
		expect(chat->status_text() == QStringLiteral("The agent tried to propose a change, but it could not be read. Nothing changed; ask again."), "an unreadable block says so: " + chat->status_text().toStdString());
		for (auto refusal = std::size_t{ 1U }; refusal < core::finding_edit_refusal_count; ++refusal) {
			expect(!qt::item_chat_edit_refusal_words(static_cast<core::finding_edit_refusal>(refusal)).isEmpty(), "every refusal has words");
		}
		expect(qt::item_chat_edit_refusal_words(core::finding_edit_refusal::none).isEmpty(), "and none has none");
	}

	/// [[BPR-2465]]. The report draws a finding the reviewer moved or edited
	/// as it stands, says so, and offers the agent's own back.
	void test_the_report_says_a_finding_was_moved_or_edited()
	{
		const auto text = std::string{ "# Review of src/engine/renderer.h\n\n**Verdict:** Ready with comments\n\nTwo things.\n\n## Worth a look\n\n"
									   "### issue (non-blocking): Nothing says which thread may call the renderer\n\n`src/engine/renderer.h:3`\n\nThe class has no word on its thread.\n\n"
									   "### question: Should the size start at zero?\n\n`src/engine/renderer.h:14-15`\n\nIt asserts until the first resize.\n" };
		// The page: an edited finding as it stands, its history and Restore.
		{
			const auto report   = core::dress_report(text);
			auto       actions  = qt::report_page_actions{ .Findings = core::report_findings(report) };
			actions.Link        = [](const std::uint32_t aOutline, const qt::report_link aLink) { return QStringLiteral("action-%1-%2").arg(aOutline).arg(static_cast<int>(aLink)); };
			const auto& item    = report.Sections.at(0).Items.at(0);
			const auto  written = core::finding_content_of(item, actions.Findings.at(0));
			auto        now     = written;
			now.Place           = { .Path = "src/engine/renderer.h", .First = 7U, .Last = 7U };
			now.CommentPlace    = now.Place;
			now.Label           = "nitpick";
			const auto record   = core::finding_edit_record_of({ }, item.Outline, written, now);
			const auto restore  = QStringLiteral("action-%1-%2").arg(item.Outline).arg(static_cast<int>(qt::report_link::restore_original));
			const auto unedited = qt::report_page_html(report, { }, actions);
			expect(!unedited.contains(restore) && !unedited.contains(QStringLiteral("by you")) && unedited.contains(QStringLiteral("src/engine/renderer.h:3")), "a finding as its agent wrote it says nothing of edits");
			actions.Edits.push_back({ .Outline = item.Outline, .Now = now, .History = core::finding_history_of(written, record) });
			const auto edited = qt::report_page_html(report, { }, actions);
			expect(edited.contains(QStringLiteral("src/engine/renderer.h:7")) && !edited.contains(QStringLiteral("src/engine/renderer.h:3")) && edited.contains(QStringLiteral(">nitpick<")) && !edited.contains(QStringLiteral("issue (non-blocking)")),
				   "the page draws the finding at its place and under its label as they now are");
			expect(edited.count(QStringLiteral("Moved from line 3 and edited by you.")) == 1 && edited.count(restore) == 1 && edited.contains(QStringLiteral("Restore original")), "and says once that the reviewer moved and edited it, with Restore original");
			expect(edited.contains(QStringLiteral("src/engine/renderer.h:14-15")), "the other finding is as written");
		}
		// The view: the keep action goes where the comment now goes, the
		// finding is offered as it stands and as written, and Restore leaves
		// as an intent.
		auto view = qt::agent_report_view{ };
		view.resize(900, 700);
		auto document     = qt::agent_report_document{ };
		document.Turn     = 4U;
		document.Title    = QStringLiteral("Review of src/engine/renderer.h");
		document.Markdown = QString::fromStdString(text);
		view.present(document);
		view.show();
		QApplication::processEvents();
		expect(view.findings().size() == 2U && view.findings().at(0).First == 3U, "the report's first finding is on line 3");
		const auto outline = view.findings().at(0).Outline;
		const auto asked   = view.finding_request(outline);
		expect(asked && asked->Finding && asked->Written && *asked->Finding == *asked->Written && asked->Written->Title == "Nothing says which thread may call the renderer" && asked->Written->Label == "issue (non-blocking)"
				   && asked->Written->Body == "The class has no word on its thread." && asked->Written->Place == core::finding_place{ .Path = "src/engine/renderer.h", .First = 3U, .Last = 3U },
			   "a finding's request carries it as written, which its chat proposes changes to");
		auto kept     = core::finding_edit_memory{ };
		auto restored = std::vector<qt::report_draft>{ };
		view.set_edit_source([&kept](const core::report_finding_key& aKey) { return kept.recall(aKey.Findings, aKey.Ordinal); });
		view.set_restore_dispatch([&restored](const qt::report_draft& aFinding) { restored.push_back(aFinding); });
		expect(view.finding_history(outline).isEmpty() && !view.press(outline, qt::report_link::restore_original), "with no edit there is nothing to restore");
		auto now         = *asked->Written;
		now.Place        = { .Path = "src/engine/renderer.h", .First = 7U, .Last = 7U };
		now.CommentPlace = now.Place;
		now.Comment      = "issue (non-blocking): say which thread may call resize.";
		expect(kept.remember(core::finding_edit_record_of(asked->Key.Findings, asked->Key.Ordinal, *asked->Written, now)), "the reviewer's edit is kept");
		view.refresh_edits();
		QApplication::processEvents();
		const auto moved = view.finding_request(outline);
		expect(view.findings().at(0).First == 7U && view.findings().at(0).Last == 7U && moved && moved->First == 7U && moved->Comment == QStringLiteral("issue (non-blocking): say which thread may call resize.")
				   && moved->Finding == std::optional{ now } && moved->Written == asked->Written && moved->Key == asked->Key,
			   "its keep action drafts its comment where and as it now is, under the same key");
		expect(view.finding_history(outline) == QStringLiteral("Moved from line 3 by you. Its comment was changed by you."), "the view says what the reviewer did: " + view.finding_history(outline).toStdString());
		const auto page = view.dressed_view()->toPlainText();
		expect(page.contains(QStringLiteral("src/engine/renderer.h:7")) && !page.contains(QStringLiteral("src/engine/renderer.h:3")) && page.contains(QStringLiteral("Moved from line 3 by you. Its comment was changed by you. Restore original"))
				   && page.contains(QStringLiteral("at renderer.h:7")),
			   "the page shows it moved, and where Draft comment drafts:\n" + page.toStdString());
		expect(view.finding_history(view.findings().at(1).Outline).isEmpty(), "the other finding has no history");
		// A finding moved alone: the comment drafts where it was.
		auto apart  = *asked->Written;
		apart.Place = now.Place;
		expect(kept.remember(core::finding_edit_record_of(asked->Key.Findings, asked->Key.Ordinal, *asked->Written, apart)), "the finding alone is moved");
		view.refresh_edits();
		expect(view.findings().at(0).First == 3U && view.finding_request(outline)->Finding->Place.First == 7U && view.finding_history(outline) == QStringLiteral("Moved from line 3 by you. Its comment goes on line 3.")
				   && view.dressed_view()->toPlainText().contains(QStringLiteral("at renderer.h:3")),
			   "a finding moved alone shows at its place while its comment drafts where it was: " + view.finding_history(outline).toStdString());
		// A finding moved to its file keeps a Local comment, not a draft.
		auto onFile         = *asked->Written;
		onFile.Place        = { .Path = "src/engine/renderer.h", .First = 0U, .Last = 0U };
		onFile.CommentPlace = onFile.Place;
		expect(kept.remember(core::finding_edit_record_of(asked->Key.Findings, asked->Key.Ordinal, *asked->Written, onFile)), "moved to the file");
		view.refresh_edits();
		expect(view.findings().at(0).Keep == core::report_keep::keep_local && view.dressed_view()->toPlainText().contains(QStringLiteral("Keep local")), "a finding on the file is kept locally");
		// Restore original leaves as an intent; the host drops the edit.
		expect(view.press(outline, qt::report_link::restore_original) && restored.size() == 1U && restored.front().Outline == outline && restored.front().Key == asked->Key, "Restore original goes to the host with the finding");
		expect(view.last_announcement() == QStringLiteral("The finding is as its agent wrote it again."), "and is announced");
		auto none     = core::finding_edit_record{ };
		none.Findings = asked->Key.Findings;
		none.Ordinal  = asked->Key.Ordinal;
		expect(kept.remember(none), "the host forgets the edit");
		view.refresh_edits();
		expect(view.findings().at(0).First == 3U && view.findings().at(0).Keep == core::report_keep::draft_comment && view.finding_history(outline).isEmpty() && view.finding_request(outline)->Finding == asked->Written
				   && !view.dressed_view()->toPlainText().contains(QStringLiteral("Restore original")),
			   "restored, the finding reads as its agent wrote it");
	}

	void test_the_item_chat_keeps_sessions()
	{
		auto page        = QWidget{ };
		auto chat        = new qt::item_side_chat{ &page };
		auto done        = pressed{ };
		auto read        = std::vector<std::optional<std::string>>{ };
		auto edit        = std::vector<std::pair<std::string, std::optional<std::string>>>{ };
		auto kept        = 0;
		auto send        = intents(done);
		send.History     = [&read](std::optional<std::string> aChoice) { read.push_back(std::move(aChoice)); };
		send.EditSession = [&edit](const std::string& aId, std::optional<std::string> aName) { edit.emplace_back(aId, std::move(aName)); };
		send.Continue    = [&kept] { ++kept; };
		chat->set_intents(std::move(send));
		page.resize(420, 640);
		chat->resize(400, 620);
		page.show();
		auto state = core::open_follow_up(suggestion());
		static_cast<void>(core::restore_follow_up(state, { { .Question = "Is it blocking?", .Answer = "Yes." } }));
		chat->present(state, QStringLiteral("Fixture agent"), { });
		chat->set_column_open(true);
		QApplication::processEvents();

		const auto head = core::parse_git_commit_oid("3f9c2ab111111111111111111111111111111111").value_or(core::git_commit_oid{ });
		auto       view = application::native_agent_history_projection{ };
		view.Scope      = "item:finding:7:0";
		view.Selected   = "s2";
		view.Entries    = {
			{ .Id = "s2", .Binding = { .HeadOid = head }, .Title = "Is it blocking?", .Name = "Blocking", .Scope = view.Scope, .Turns = 1U, .Cost = core::agent_cost{ 140'000'000U } },
			{ .Id = "s1", .Binding = { .HeadOid = head }, .Title = "Why clamp?", .Scope = view.Scope, .Turns = 3U },
		};
		chat->present_native_history(view);
		QApplication::processEvents();
		auto* const menu = chat->history_menu();
		expect(menu != nullptr && chat->history_button()->menu() == menu->menu(), "History opens the one History menu");
		using item = core::chat_history_item;
		expect(menu->plan().Items
				   == std::vector{ item::new_session, item::separator, item::sessions, item::separator, item::carry_over, item::delete_all, item::separator, item::copy_conversation, item::separator, item::revision_read },
			   "New session first, the sessions, Delete all, Copy conversation, the revision read last");
		expect(menu->rows()->ids() == std::vector<std::string>{ "s2", "s1" } && menu->rows()->selected() == "s2" && menu->rows()->turns("s1") == 3U, "a row each, the open one marked");
		expect(chat->new_session_action()->isEnabled(), "New session can be chosen: the open session has a round");
		expect(menu->revision_action()->text() == QStringLiteral("Reads the pull request at 3f9c2ab"), "the last line names the revision read: " + menu->revision_action()->text().toStdString());
		expect(chat->header()->header().SessionName == "Blocking" && chat->header()->header().Title == "Suggested comment", "the row keeps naming the item; the session's name is History's");
		expect(chat->session_notice_text().isEmpty(), "an ordinary session says nothing of how it goes on");

		chat->new_session_action()->trigger();
		menu->rows()->open("s1");
		menu->carry_over_action()->trigger();
		expect(read.size() == 3U && read[0U] == std::optional{ std::string{ } } && read[1U] == std::optional{ std::string{ "s1" } } && read[2U] == std::optional{ std::string{ "replay:s2" } },
			   "New session, a row and carry over leave as History's intents");
		menu->rows()->rename("s1", QStringLiteral("Clamp"));
		expect(edit.size() == 1U && edit.front().first == "s1" && edit.front().second == std::optional{ std::string{ "Clamp" } }, "rename leaves as an intent");

		view.Replay = true;
		chat->present_native_history(view);
		expect(chat->session_notice_text().startsWith(QStringLiteral("Carried over from a saved transcript. Fixture agent has")), "a carried-over session says so, naming the agent: " + chat->session_notice_text().toStdString());
		view.Replay = false;
		chat->present_native_history(view);

		// The pull request moved on: the card asks, and nothing is sent first.
		auto offer                    = core::agent_continuation_offer{ };
		offer.Required                = true;
		offer.ContinueAgainst.HeadOid = head;
		chat->present_revision_continuation(offer, false);
		QApplication::processEvents();
		auto* const card = chat->head_moved_card();
		expect(card != nullptr && card->isVisibleTo(chat) && card->notice() == core::plan_moved_head_notice({ .Read = std::string{ core::canonical_hex(head).view() } }),
			   "the pinned-revision card, in the words every chat says it with");
		chat->composer()->setPlainText(QStringLiteral("And the width?"));
		chat->send_button()->click();
		expect(done.Asked.empty() && !chat->send_button()->isEnabled() && !chat->apply_button()->isEnabled(), "while it asks, nothing is sent");
		card->button_for(core::chat_notice_action::continue_at)->click();
		expect(kept == 1, "Continue leaves as an intent");
		chat->present_revision_continuation(offer, true);
		expect(!card->isVisibleTo(chat) && chat->send_button()->isEnabled(), "once Continue is chosen the card has been answered");
		chat->send_button()->click();
		expect(done.Asked == std::vector{ QStringLiteral("And the width?") }, "and the question goes");
		page.hide();
	}
} // namespace

auto main(int argc, char** argv) -> int
{
	qputenv("QT_QPA_PLATFORM", qEnvironmentVariableIsSet("QT_QPA_PLATFORM") ? qgetenv("QT_QPA_PLATFORM") : QByteArray{ "offscreen" });
	QApplication application{ argc, argv };
	test_the_chat_asks_about_an_item_and_revises_its_comment();
	test_a_draft_and_a_thread_offer_their_apply_action();
	test_the_tour_chat_shares_the_parts();
	test_a_report_finding_offers_ask_follow_up();
	test_an_updated_comment_moves_the_suggested_change();
	test_a_suggested_comment_does_not_restate_its_suggested_change();
	test_a_threads_ask_menu_offers_ask_about_this();
	test_the_column_opens_narrow_and_resizes_and_remembers();
	test_the_item_chat_keeps_sessions();
	test_the_drawer_beside_a_report_lists_its_chats();
	test_a_finding_chat_proposes_a_change_the_person_applies();
	test_the_report_says_a_finding_was_moved_or_edited();
	std::cout << "item-side-chat-tests:pass\n";
	return EXIT_SUCCESS;
}
