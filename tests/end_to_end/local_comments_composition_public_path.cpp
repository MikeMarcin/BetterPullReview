// RFC-BPR-0127 ([[BPR-2157]] AC03, AC13; [[BPR-2158]] AC04, AC05, AC06).
// Local comments through the composed application and the Comments drawer: N
// and Save on a thread's line, a Local reply from the thread's reply field, a
// Local comment on the whole file and one on the pull request; the counters
// they must not move; Keep local on a draft in the review and Make draft back;
// the refusals; and every send afterwards, none of which carries a Local
// comment's words.
#include "../../src/app/src/github_application_fixture_access.hpp"
#include "../../src/app/src/review_submission_fixture.hpp"
#include "../support/test_expectation.hpp"
#include "../support/wait_for_state.hpp"
#include "bpr/core/draft_roster.hpp"
#include "bpr/core/private_thread_lineage.hpp"
#include "bpr/qt/conversation_cards_view.hpp"
#include "bpr/qt/conversation_finder.hpp"
#include "bpr/qt/destructive_question.hpp"
#include "bpr/qt/diff_workbench.hpp"
#include "bpr/qt/github_conversation_panel.hpp"
#include "bpr/qt/markdown_body_view.hpp"
#include "bpr/qt/pull_request_overview_page.hpp"
#include "bpr/qt/review_landing_model.hpp"
#include "bpr/qt/review_submission_editor.hpp"
#include "bpr/qt/scoped_prose_editor.hpp"
#include "bpr/qt/workbench_window.hpp"
#include "private_data_root.hpp"

#include <QAbstractButton>
#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QDialog>
#include <QDir>
#include <QElapsedTimer>
#include <QKeyEvent>
#include <QKeySequence>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QStatusBar>
#include <QTabBar>
#include <QTemporaryDir>
#include <QThread>
#include <QToolButton>

#include <algorithm>
#include <cstdlib>
#include <functional>
#include <iostream>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <tuple>
#include <vector>

namespace {
	using namespace bpr;
	using tests::expect;
	using access = app::detail::github_application_fixture_access;

	using bpr::tests::wait_for_state;

	/// AC13's counters, as the reviewer reads them: Status's new count, the
	/// Comments tab's name and count, Next new's words, Threads' rows and
	/// label counts, Overview's thread counts per file, and Home's row.
	struct counters
	{
		QString                                                                                    Status;
		QString                                                                                    CommentsTab;
		QString                                                                                    NextNew;
		std::vector<std::pair<std::string, std::size_t>>                                           Threads;
		std::map<core::feedback_label, std::size_t>                                                Labels;
		std::vector<std::tuple<std::string, std::size_t, std::size_t, std::optional<std::size_t>>> Files;
		std::optional<core::queue_item>                                                            Home;

		auto operator==(const counters&) const -> bool = default;
	};

	auto read_counters(qt::workbench_window& aWindow) -> counters
	{
		auto shown = counters{ };
		if (auto* const label = aWindow.overview_page()->findChild<QLabel*>(QStringLiteral("overviewNewConversationText")); label != nullptr) {
			shown.Status = label->text();
		}
		shown.CommentsTab = aWindow.tray_tabs()->tabText(0) + QLatin1Char{ '|' } + aWindow.tray_tabs()->accessibleTabName(0);
		shown.NextNew     = aWindow.next_new_comment_action()->toolTip();
		aWindow.finder()->refresh();
		// RFC-BPR-0127 ([[BPR-2159]]): Threads lists my Local comments as rows
		// of their own; they are not threads, and no thread's count moves.
		for (const auto& row : aWindow.finder()->conversations()) {
			if (!row.Local) {
				shown.Threads.emplace_back(row.Id, row.Unread);
			}
		}
		shown.Labels = aWindow.finder()->label_counts();
		if (const auto& projection = aWindow.overview_page()->projection(); projection.has_value()) {
			for (const auto& file : projection->Files) {
				shown.Files.emplace_back(file.Path, file.ThreadCount, file.UnresolvedThreadCount, file.UnreadCount);
			}
		}
		if (const auto& ref = aWindow.queue_landing()->reviewing(); ref.has_value()) {
			shown.Home = aWindow.queue_landing()->item_for(*ref);
		}
		return shown;
	}

	auto card_of(qt::conversation_cards_view& aCards, const std::function<bool(const qt::thread_card&)>& aWhich) -> std::optional<qt::thread_card>
	{
		const auto& cards = aCards.cards();
		const auto  found = std::ranges::find_if(cards, aWhich);
		return found == cards.end() ? std::nullopt : std::optional{ *found };
	}

	auto open_button(qt::conversation_cards_view& aCards, const char* aName) -> QAbstractButton*
	{
		return aCards.open_card() == nullptr ? nullptr : aCards.open_card()->findChild<QAbstractButton*>(QString::fromLatin1(aName));
	}
}

int main(int aArgc, char** aArgv)
{
	QApplication  qtApplication{ aArgc, aArgv };
	QTemporaryDir temporary{ QDir::tempPath() + QStringLiteral("/bpr-local-comments-XXXXXX") };
	const auto    dataRoot = e2e::private_data_root(temporary);
	expect(dataRoot.has_value(), "private composed course root");
	auto server                    = std::make_shared<app::detail::review_submission_fixture_state>();
	auto options                   = app::detail::github_public_path_fixture_options{ };
	options.ApplicationDataRoot    = dataRoot;
	options.ReviewSubmissionServer = server;
	options.RepeatReadSessions     = true;
	std::unique_ptr<app::github_application> application;
	{
		bool terminal = false;
		auto startup  = access::start(app::detail::github_public_path_fixture::conversations_v1, options, [&](auto aResult) {
			terminal = true;
			if (aResult) {
				application = std::move(*aResult);
			}
		});
		wait_for_state([&] { return terminal && startup->is_quiescent(); }, "composition starts");
		expect(application != nullptr, "startup succeeds");
	}
	application->show();
	auto& window = application->window();
	window.resize(1400, 900);
	window.github_connect_action()->trigger();
	wait_for_state([&] { return window.github_open_action()->isEnabled(); }, "fixture account connects");
	window.home_open_bar()->setText(QStringLiteral("bpr-fixtures/conversations#418"));
	window.home_open_action()->trigger();
	wait_for_state([&] { return window.overview_page()->projection().has_value(); }, "ordinary pull request opens");
	auto* const cards = window.conversation_panel()->cards();

	// A published thread on a file, as Discuss lists it, opened in Review.
	window.overview_page()->new_conversation_button()->click();
	wait_for_state([&] { return cards->feed() && !cards->unread_threads_in_file_order().empty(); }, "Discuss lists the file threads");
	const auto threadId = cards->unread_threads_in_file_order().front();
	const auto listed   = card_of(*cards, [&](const qt::thread_card& aCard) { return aCard.Id == threadId; });
	expect(listed.has_value() && !listed->Path.isEmpty() && listed->Line.has_value() && listed->Side.has_value(), "the thread has a file, a side and a line");
	const auto path = listed->Path.toStdString();
	const auto side = *listed->Side;
	const auto line = *listed->Line;
	window.choose_modality(qt::review_modality::review);
	wait_for_state([&] { return access::reveal_fixture_file(*application, path) == app::detail::fixture_file_reveal_result::shown; }, "the thread's file is shown in Review");
	if (window.conversations_drawer()->state() != core::workbench_drawer_state::expanded) {
		window.conversations_drawer_toggle_action()->trigger();
	}
	window.tray_tabs()->setCurrentIndex(0);
	wait_for_state([&] { return card_of(*cards, [&](const qt::thread_card& aCard) { return aCard.Id == threadId && aCard.Line == std::optional{ line }; }).has_value(); }, "the thread hangs at its line in Comments");
	const auto before    = read_counters(window);
	const auto evidence  = [&] { return access::review_mutation_evidence(*application); };
	const auto mutations = evidence();

	// N and Save: a Local comment on the thread's line.
	wait_for_state([&] { return window.comparison_surface()->select_conversation_line(side, line - 1U); }, "the thread's line is selected");
	window.local_comment_action()->trigger();
	wait_for_state([&] {
		const auto& draft = window.review_editor()->shown_draft();
		return cards->writing_draft() && window.composing_local() && cards->draft_editor() != nullptr && draft && draft->Id.value() > core::maximum_private_identity;
	},
				   "N opens the composer on Local with an unstored draft");
	// The ordinary Save can land while the first automatic Draft write is
	// still queued. Hold that effect, leaving the Local ledger free to answer.
	const auto releaseDraftSave = access::hold_private_review_effects(*application);
	cards->draft_editor()->setPlainText(QStringLiteral("LOCAL-ONLY: on the line, never sent."));
	wait_for_state([&] { auto* const save = open_button(*cards, "threadSaveLocal"); return save != nullptr && save->isVisible() && save->isEnabled(); }, "Save is offered for Local");
	expect(window.review_editor()->rejected_candidate().has_value(), "the first draft edit is still waiting on storage");
	open_button(*cards, "threadSaveLocal")->click();
	open_button(*cards, "threadSaveLocal")->click();
	wait_for_state([&] { return access::review_ledger_settled(*application); }, "the Local ledger settles while draft storage is held");
	releaseDraftSave();
	wait_for_state([&] { return !window.review_editor()->rejected_candidate(); }, "the held draft edit settles");
	wait_for_state([&] { return card_of(*cards, [&](const qt::thread_card& aCard) { return aCard.Local && aCard.Line == std::optional{ line } && !aCard.Posts.empty() && aCard.Posts.front().Body.startsWith(QStringLiteral("LOCAL-ONLY: on the line")); }).has_value(); },
				   "the Local comment is a card at the thread's line");

	wait_for_state([&] { return !cards->writing_draft(); }, "the composer has closed");
	const auto& closedDraft = window.review_editor()->shown_draft();
	expect(!closedDraft || closedDraft->Body.empty(), "Save Local leaves no accepted draft body");
	expect(std::ranges::count_if(cards->local_comments(), [](const qt::local_comment_card& aCard) { return aCard.Body == QStringLiteral("LOCAL-ONLY: on the line, never sent."); }) == 1,
		   "repeated Save while storage is held keeps one Local comment");

	const auto pendingLine = line + 2U;
	// Changing lines before an admitted Save settles retains that Save's
	// own anchor without selecting its old draft again.
	wait_for_state([&] { return window.comparison_surface()->select_conversation_line(side, line - 1U); }, "the first Local comment's line is selected again");
	window.local_comment_action()->trigger();
	wait_for_state([&] {
		const auto& draft = window.review_editor()->shown_draft();
		return cards->writing_draft() && window.composing_local() && cards->draft_editor() != nullptr && draft && draft->Id.value() > core::maximum_private_identity;
	},
				   "another Local composer has an unstored draft");
	const auto releaseEarlierSave = access::hold_private_review_effects(*application);
	const auto earlierWords       = QStringLiteral("LOCAL-ONLY: saved at the earlier line.");
	cards->draft_editor()->setPlainText(earlierWords);
	wait_for_state([&] { auto* const save = open_button(*cards, "threadSaveLocal"); return save != nullptr && save->isVisible() && save->isEnabled(); }, "Save is offered on the earlier line");
	expect(window.review_editor()->rejected_candidate().has_value(), "the earlier edit is waiting on storage");
	open_button(*cards, "threadSaveLocal")->click();
	wait_for_state([&] { return window.comparison_surface()->select_conversation_line(side, pendingLine - 1U); }, "another line is selected before Save settles");
	releaseEarlierSave();
	wait_for_state([&] {
		return std::ranges::any_of(cards->local_comments(), [&](const qt::local_comment_card& aCard) { return aCard.Body == earlierWords && aCard.Line == line && aCard.Side == side; });
	},
				   "the late Save keeps the Local comment at its original line");
	const auto& laterSelection = window.comparison_surface()->selection();
	expect(laterSelection && laterSelection->PreferredLine.Line == pendingLine - 1U, "the late Save cannot reselect its original line");
	expect(std::ranges::none_of(window.draft_roster().Entries, [&](const core::draft_roster_entry& aEntry) { return aEntry.Body == earlierWords.toStdString(); }),
		   "the late Save leaves no publishable draft on the earlier line");
	wait_for_state([&] { return window.comparison_surface()->select_conversation_line(side, line - 1U); }, "the thread line is selected for the Local reply");

	// A Local reply from the thread's reply field: Local, then Save.
	wait_for_state([&] {
		if (cards->open_thread_id() != threadId) {
			cards->open_thread(threadId);
		}
		return open_button(*cards, "threadReplyField") != nullptr && open_button(*cards, "threadReplyField")->isVisible();
	},
				   "the thread offers Reply");
	open_button(*cards, "threadReplyField")->click();
	wait_for_state([&] { return cards->reply_editor() != nullptr && open_button(*cards, "threadReplyStateLocal") != nullptr; }, "the reply field opens with its state control");
	wait_for_state([&] { const auto& draft = window.review_editor()->shown_draft(); return draft && draft->ReplyToThread && cards->reply_editor() != nullptr && !cards->reply_editor()->isReadOnly(); }, "the reply's draft is ready");
	open_button(*cards, "threadReplyStateLocal")->click();
	cards->reply_editor()->setPlainText(QStringLiteral("LOCAL-ONLY: a reply kept here."));
	wait_for_state([&] { const auto& draft = window.review_editor()->shown_draft(); return draft && draft->ReplyToThread && draft->Body == "LOCAL-ONLY: a reply kept here."; }, "the reply's words reach its draft");
	wait_for_state([&] { auto* const save = open_button(*cards, "threadReplySaveLocal"); return save != nullptr && save->isVisible() && save->isEnabled(); }, "Save stands in Send's place");
	open_button(*cards, "threadReplySaveLocal")->click();
	wait_for_state([&] { const auto thread = card_of(*cards, [&](const qt::thread_card& aCard) { return aCard.Id == threadId; }); return thread && thread->LocalReplies == 1U && !thread->UnsentReply.has_value(); },
				   "the Local reply is inside the thread's card, and no draft reply stands");

	// Owner look v003 ("I didnt see any other comments on there [that]
	// were drafts ... and it still couldnt post"): the look's own sequence.
	// A second Local reply made a draft reply stands in the thread; the
	// first Local reply's Draft is the struck pencil, its reason a short
	// tooltip, and the draft reply that is the reason is shown as a draft.
	{
		const auto local = [&](const QString& aBody) {
			const auto& comments = cards->local_comments();
			const auto  found    = std::ranges::find_if(comments, [&](const qt::local_comment_card& aCard) { return aCard.ReplyToThread && aCard.Body == aBody; });
			return found == comments.end() ? std::optional<std::uint64_t>{ } : std::optional{ found->Id };
		};
		const auto first = local(QStringLiteral("LOCAL-ONLY: a reply kept here."));
		expect(first.has_value(), "the first Local reply is listed");
		// A second Local reply through the thread's Reply field, as the first.
		wait_for_state([&] {
			if (cards->open_thread_id() != threadId) {
				cards->open_thread(threadId);
			}
			return open_button(*cards, "threadReplyField") != nullptr && open_button(*cards, "threadReplyField")->isVisible();
		},
					   "the thread offers Reply again");
		open_button(*cards, "threadReplyField")->click();
		wait_for_state([&] { const auto& draft = window.review_editor()->shown_draft(); return draft && draft->ReplyToThread && cards->reply_editor() != nullptr && !cards->reply_editor()->isReadOnly() && open_button(*cards, "threadReplyStateLocal") != nullptr; },
					   "the reply field opens");
		open_button(*cards, "threadReplyStateLocal")->click();
		cards->reply_editor()->setPlainText(QStringLiteral("LOCAL-ONLY: a second reply, to be a draft."));
		wait_for_state([&] { auto* const save = open_button(*cards, "threadReplySaveLocal"); return save != nullptr && save->isVisible() && save->isEnabled(); }, "Save is offered");
		open_button(*cards, "threadReplySaveLocal")->click();
		wait_for_state([&] { return local(QStringLiteral("LOCAL-ONLY: a second reply, to be a draft.")).has_value(); }, "the second Local reply is listed");
		const auto second  = *local(QStringLiteral("LOCAL-ONLY: a second reply, to be a draft."));
		const auto stateOf = [&](const std::uint64_t aId) -> QAbstractButton* {
			auto* const card = cards->open_card();
			if (card == nullptr) {
				return nullptr;
			}
			for (auto* const post : card->findChildren<QWidget*>(QStringLiteral("threadLocalReplyState"))) {
				if (post->property("postIdentity").toString() == QString::fromStdString(qt::conversation_cards_view::local_comment_identity(aId))) {
					return post->findChild<QAbstractButton*>(QStringLiteral("threadLocalReplyMakeDraft"));
				}
			}
			return nullptr;
		};
		wait_for_state([&] {
			if (cards->open_thread_id() != threadId) {
				cards->open_thread(threadId);
			}
			auto* const make = stateOf(second);
			return make != nullptr && make->isEnabled();
		},
					   "the second Local reply offers Draft");
		stateOf(second)->click();
		wait_for_state([&] { const auto thread = card_of(*cards, [&](const qt::thread_card& aCard) { return aCard.Id == threadId; }); return thread && thread->UnsentReply.has_value() && thread->LocalReplies == 1U; },
					   "it is my draft reply in the thread");
		// Folded, the thread shows it as a post of mine.
		if (auto* const cancel = open_button(*cards, "threadReplyCancel"); cancel != nullptr && cancel->isVisible()) {
			cancel->click();
		}
		wait_for_state([&] { return cards->reply_editor() == nullptr; }, "the reply field folds");
		wait_for_state([&] {
			if (cards->open_thread_id() != threadId) {
				cards->open_thread(threadId);
			}
			auto* const make  = stateOf(*first);
			auto* const post  = cards->open_card() != nullptr ? cards->open_card()->findChild<QWidget*>(QStringLiteral("threadDraftReplyPost")) : nullptr;
			auto* const words = post != nullptr ? dynamic_cast<qt::markdown_body_view*>(post->findChild<QWidget*>(QStringLiteral("threadPostReader"))) : nullptr;
			auto* const keep  = open_button(*cards, "threadDraftReplyKeepLocal");
			return make != nullptr && !make->isEnabled() && post != nullptr && post->isVisibleTo(cards->open_card()) && post->accessibleDescription() == QStringLiteral("Draft reply, not sent")
				&& words != nullptr && words->original_body() == "LOCAL-ONLY: a second reply, to be a draft." && keep != nullptr && keep->isVisibleTo(cards->open_card());
		},
					   "the first Local reply's Draft is refused while the draft reply shows as a draft in the thread");
		auto* const refused = stateOf(*first);
		std::cout << "LOCAL_COMMENTS_REPLY_REFUSAL " << refused->toolTip().toStdString() << '\n';
		expect(refused->toolTip() == QStringLiteral("Your draft reply in this thread already stands") && refused->toolTip().size() <= 60
				   && refused->property("draftRefused").toBool(),
			   "the refusal is the struck pencil with a short tooltip, and no words under it");
		expect(cards->open_card()->findChild<QLabel*>(QStringLiteral("threadLocalReplyMakeDraftWhy")) == nullptr, "no reason is written in the card");
		// BPR-2174: Edit must load the promoted draft, even if the window
		// previously held a reply to the same thread while saving it as Local.
		const auto original = QStringLiteral("LOCAL-ONLY: a second reply, to be a draft.");
		wait_for_state([&] { auto* const edit = open_button(*cards, "threadDraftReplyEdit"); return edit != nullptr && edit->isVisible() && edit->isEnabled(); }, "Edit is offered on the draft reply");
		open_button(*cards, "threadDraftReplyEdit")->click();
		wait_for_state([&] {
			auto* const editor = cards->reply_editor();
			const auto& draft  = window.review_editor()->shown_draft();
			return editor != nullptr && !editor->isReadOnly() && editor->toPlainText() == original && draft && draft->ReplyToThread && draft->Body == original.toStdString();
		},
					   "Edit opens the draft reply's words in the Reply field");
		const auto editId = window.review_editor()->shown_draft()->Id;
		expect(!cards->reply_editor()->document()->isUndoAvailable(), "loading the draft does not add an undo step");
		const auto key = [&](const QKeyCombination aKey, const QString& aText = { }) {
			auto* const editor = cards->reply_editor();
			expect(editor != nullptr, "the reply editor remains open for typing and shortcuts");
			auto press = QKeyEvent{ QEvent::KeyPress, aKey.key(), aKey.keyboardModifiers(), aText };
			QApplication::sendEvent(editor, &press);
			auto release = QKeyEvent{ QEvent::KeyRelease, aKey.key(), aKey.keyboardModifiers(), aText };
			QApplication::sendEvent(editor, &release);
		};
		const auto accepted = [&](const QString& aWords) {
			auto* const editor = cards->reply_editor();
			const auto& draft  = window.review_editor()->shown_draft();
			const auto& roster = window.draft_roster().Entries;
			return editor != nullptr && editor->toPlainText() == aWords && draft && draft->Id == editId && draft->Body == aWords.toStdString()
				&& std::ranges::any_of(roster, [&](const auto& aEntry) { return aEntry.Id == editId && aEntry.Body == aWords.toStdString(); });
		};
		cards->reply_editor()->moveCursor(QTextCursor::End);
		key(Qt::Key_X, QStringLiteral("x"));
		const auto edited = original + QStringLiteral("x");
		wait_for_state([&] { return accepted(edited); }, "typing is saved on the same draft");
		key(QKeySequence{ QKeySequence::Undo }[0]);
		wait_for_state([&] { return accepted(original); }, "Undo restores and saves the original text");
		expect(!cards->reply_editor()->document()->isUndoAvailable(), "Undo reaches the loaded text without undoing the load");
		key(QKeySequence{ QKeySequence::Redo }[0]);
		wait_for_state([&] { return accepted(edited); }, "Redo restores and saves the typing");
		key(QKeySequence{ QKeySequence::Undo }[0]);
		wait_for_state([&] { return accepted(original); }, "Undo still works after the save echo");
		auto* const close = open_button(*cards, "threadClose");
		expect(close != nullptr && close->isVisible(), "the open thread offers Close");
		close->click();
		wait_for_state([&] { return cards->open_thread_id() != threadId && cards->reply_editor() == nullptr; }, "Close folds the thread");
		cards->open_thread(threadId);
		wait_for_state([&] {
			auto* const keep = open_button(*cards, "threadDraftReplyKeepLocal");
			return cards->reply_editor() == nullptr && keep != nullptr && keep->isVisible(); },
					   "reopening the thread shows the draft post");
		// What frees it: the draft reply kept local again. Then the first
		// Local reply's Draft is offered.
		open_button(*cards, "threadDraftReplyKeepLocal")->click();
		wait_for_state([&] {
			if (cards->open_thread_id() != threadId) {
				cards->open_thread(threadId);
			}
			const auto  thread = card_of(*cards, [&](const qt::thread_card& aCard) { return aCard.Id == threadId; });
			auto* const make   = stateOf(*first);
			return thread && !thread->UnsentReply.has_value() && thread->LocalReplies == 2U && make != nullptr && make->isEnabled();
		},
					   "once the draft reply is local again, the first Local reply's Draft is offered");
		// Back to one Local reply for what follows.
		const auto again = local(QStringLiteral("LOCAL-ONLY: a second reply, to be a draft."));
		expect(again.has_value(), "the draft reply is a Local reply again, with its words");
		wait_for_state([&] {
			if (cards->open_thread_id() != threadId) {
				cards->open_thread(threadId);
			}
			return cards->open_card() != nullptr;
		},
					   "the thread is open");
		for (auto* const remove : cards->open_card()->findChildren<QAbstractButton*>(QStringLiteral("threadLocalReplyDelete"))) {
			if (remove->property("postIdentity").toString() == QString::fromStdString(qt::conversation_cards_view::local_comment_identity(*again))) {
				remove->click();
				break;
			}
		}
		wait_for_state([&] { return dynamic_cast<qt::destructive_question*>(window.findChild<QDialog*>(QStringLiteral("deleteLocalConfirmation"))) != nullptr; }, "Delete asks first");
		dynamic_cast<qt::destructive_question*>(window.findChild<QDialog*>(QStringLiteral("deleteLocalConfirmation")))->accept();
		wait_for_state([&] { const auto thread = card_of(*cards, [&](const qt::thread_card& aCard) { return aCard.Id == threadId; }); return thread && thread->LocalReplies == 1U && !thread->UnsentReply.has_value(); },
					   "one Local reply again");
	}

	// A Local comment on the whole file and one on the pull request, as a
	// migrated note leaves them.
	expect(access::seed_local_comment(*application, "LOCAL-ONLY: on the whole file.", true), "the whole file's comment is stored");
	wait_for_state([&] { return cards->local_file_chip()->isVisible(); }, "AC06: the file's chip counts it");
	expect(access::seed_local_comment(*application, "LOCAL-ONLY: on the pull request.", false), "the pull request's comment is stored");
	wait_for_state([&] { return cards->local_file_chip()->isVisible() && cards->pull_request_comments_chip()->accessibleName().endsWith(QStringLiteral(", 1 local comment")); },
				   "AC06: the file's chip and the pull request link count them");
	expect(!card_of(*cards, [](const qt::thread_card& aCard) { return aCard.Local && aCard.Posts.front().Body.contains(QStringLiteral("pull request")); }).has_value(),
		   "AC06: the pull request's Local comment is not drawn beside the code");
	std::cout << "LOCAL_COMMENTS_CHIPS " << cards->local_file_chip()->accessibleName().toStdString() << " | " << cards->pull_request_comments_chip()->accessibleName().toStdString() << '\n';

	// AC13: creating them moved no counter.
	QApplication::processEvents();
	const auto created = read_counters(window);
	if (!(created == before)) {
		std::cerr << "local-comments-composition: before status=" << before.Status.toStdString() << " tab=" << before.CommentsTab.toStdString() << " | after status=" << created.Status.toStdString() << " tab=" << created.CommentsTab.toStdString() << '\n';
	}
	expect(created == before, "AC13: Status, the Comments tab, Next new, Threads, label counts, Overview's thread counts and Home are unchanged by Local comments");

	// Edited in place, then the line's Local comment deleted once asked.
	const auto lineLocal = card_of(*cards, [&](const qt::thread_card& aCard) { return aCard.Local && aCard.Line == std::optional{ line }; });
	expect(lineLocal.has_value() && cards->begin_comment_edit(lineLocal->Id), "the Local comment opens for editing in place");
	wait_for_state([&] { return cards->comment_editor() != nullptr; }, "its editor is shown");
	cards->comment_editor()->setPlainText(QStringLiteral("LOCAL-ONLY: on the line, edited."));
	QApplication::processEvents();
	cards->comment_edit_save_button()->click();
	wait_for_state([&] { return !cards->comment_editing().has_value() && card_of(*cards, [&](const qt::thread_card& aCard) { return aCard.Id == lineLocal->Id && aCard.Posts.front().Body == QStringLiteral("LOCAL-ONLY: on the line, edited."); }).has_value(); },
				   "Save stores the edit only on this computer and ends it");
	cards->open_thread(lineLocal->Id);
	wait_for_state([&] { return open_button(*cards, "threadDeleteLocal") != nullptr; }, "the Local card offers Delete");
	open_button(*cards, "threadDeleteLocal")->click();
	wait_for_state([&] { return dynamic_cast<qt::destructive_question*>(window.findChild<QDialog*>(QStringLiteral("deleteLocalConfirmation"))) != nullptr; }, "Delete asks first");
	auto* const question = dynamic_cast<qt::destructive_question*>(window.findChild<QDialog*>(QStringLiteral("deleteLocalConfirmation")));
	expect(question->question() == QStringLiteral("Delete this local comment?"), "the question names a local comment");
	question->accept();
	wait_for_state([&] { return !card_of(*cards, [&](const qt::thread_card& aCard) { return aCard.Id == lineLocal->Id; }).has_value(); }, "once confirmed it is gone");
	expect(read_counters(window) == before, "AC13: deleting a Local comment moved no counter");

	// AC05: a published comment offers no state change.
	cards->open_thread(threadId);
	QApplication::processEvents();
	expect(open_button(*cards, "threadKeepLocal") == nullptr && open_button(*cards, "threadMakeDraft") == nullptr && open_button(*cards, "threadLocalReplyMakeDraft") != nullptr,
		   "AC05: the published thread offers Keep local and Make draft on nothing but my Local reply");

	// AC03: a Send in the thread holding my Local reply sends none of it.
	wait_for_state([&] {
		if (cards->open_thread_id() != threadId) {
			cards->open_thread(threadId);
		}
		return open_button(*cards, "threadReplyField") != nullptr && open_button(*cards, "threadReplyField")->isVisible();
	},
				   "the thread offers Reply");
	open_button(*cards, "threadReplyField")->click();
	wait_for_state([&] { const auto& draft = window.review_editor()->shown_draft(); return draft && draft->ReplyToThread && cards->reply_editor() != nullptr && !cards->reply_editor()->isReadOnly(); }, "the reply field opens on Reply");
	const auto replies = evidence().Replies;
	cards->reply_editor()->setPlainText(QStringLiteral("Sent: thanks, will do."));
	wait_for_state([&] { auto* const send = open_button(*cards, "threadReplyPublish"); return send != nullptr && send->isVisible() && send->isEnabled(); }, "Send is offered");
	open_button(*cards, "threadReplyPublish")->click();
	for (auto spin = 0; spin < 2000 && evidence().Replies == replies; ++spin) {
		QApplication::processEvents();
		QThread::msleep(1);
	}
	{
		// What Send hands to publication is the reply draft written here,
		// its words alone; the Local reply is another record that no send
		// path admits. This fixture does not complete an inline thread
		// reply's publication, so what the provider received is checked
		// at the end, over every send this course made.
		const auto& draft = window.review_editor()->shown_draft();
		const auto  now   = evidence();
		std::cout << "LOCAL_COMMENTS_SEND replies=" << now.Replies - replies << " draft_state=" << (draft ? std::string{ core::name(draft->State) } : std::string{ "none" }) << " body=" << (draft ? draft->Body : std::string{ }) << '\n';
		expect(draft && draft->ReplyToThread && "review-thread:" + *draft->ReplyToThread == threadId && draft->Body == "Sent: thanks, will do." && (now.Replies == replies || now.LastBody.find("LOCAL-ONLY") == std::string::npos),
			   "AC03: Send in the thread holding my Local reply hands only the reply written to publication");
	}
	// The unfinished publication's draft is discarded, so the review
	// section below starts with no draft of mine.
	if (window.review_editor()->discard_action()->isEnabled()) {
		window.review_editor()->discard_action()->trigger();
	}
	wait_for_state([&] { return window.draft_roster().Entries.empty(); }, "no draft of mine stands");
	wait_for_state([&] { const auto thread = card_of(*cards, [&](const qt::thread_card& aCard) { return aCard.Id == threadId; }); return thread && thread->LocalReplies == 1U; }, "AC03: the Local reply is still in its thread after the Send");
	window.close_drawer_composer(false);

	// AC04: a draft in the review, kept local, then made a draft again.
	wait_for_state([&] { return window.comparison_surface()->select_conversation_line(side, pendingLine - 1U); }, "another line is selected");
	wait_for_state([&] { return window.comment_action()->isEnabled(); }, "Comment is offered there");
	window.comment_action()->trigger();
	wait_for_state([&] { return cards->writing_draft() && !window.composing_local() && cards->draft_editor() != nullptr && !cards->draft_editor()->isReadOnly(); }, "Comment opens the composer on Draft");
	cards->draft_editor()->setPlainText(QStringLiteral("DRAFT: kept local, then a draft again."));
	wait_for_state([&] { const auto& draft = window.review_editor()->shown_draft(); return draft && draft->Body == "DRAFT: kept local, then a draft again."; }, "the draft has its words");
	wait_for_state([&] { auto* const start = open_button(*cards, "threadReviewDraft"); return start != nullptr && start->isEnabled(); }, "Start a review is offered");
	open_button(*cards, "threadReviewDraft")->click();
	wait_for_state([&] { return window.draft_roster().InReview == 1U; }, "the draft is pending in the review");
	const auto inReview = window.draft_roster();
	window.close_drawer_composer(false);
	const auto pendingCard = [&] { return card_of(*cards, [&](const qt::thread_card& aCard) { return aCard.Draft && !aCard.Local && aCard.Line == std::optional{ pendingLine }; }); };
	wait_for_state([&] { return pendingCard().has_value(); }, "the pending draft is a card at its line");
	cards->open_thread(pendingCard()->Id);
	wait_for_state([&] { return open_button(*cards, "threadKeepLocal") != nullptr || (cards->writing_draft() && open_button(*cards, "threadStateLocal") != nullptr); }, "the pending draft offers Keep local");
	std::cout << "LOCAL_COMMENTS_KEEP_FROM " << (open_button(*cards, "threadKeepLocal") != nullptr ? "card" : "composer") << '\n';
	if (auto* const keep = open_button(*cards, "threadKeepLocal"); keep != nullptr) {
		keep->click();
	} else {
		// In the composer, choosing Local on a saved comment and Save is Keep local.
		open_button(*cards, "threadStateLocal")->click();
		wait_for_state([&] { auto* const save = open_button(*cards, "threadSaveLocal"); return save != nullptr && save->isVisible() && save->isEnabled(); }, "Save is offered for Local");
		open_button(*cards, "threadSaveLocal")->click();
	}
	wait_for_state([&] { return window.draft_roster().InReview == inReview.InReview - 1U; }, "AC04: Keep local lowers the review's pending count by one");
	expect(std::ranges::none_of(window.draft_roster().Entries, [](const core::draft_roster_entry& aEntry) { return aEntry.Body == "DRAFT: kept local, then a draft again."; })
			   && core::drafts_outside_review(window.draft_roster()).empty(),
		   "AC04: it is in no draft list, and no \"not in this review\" list holds it");
	wait_for_state([&] { return card_of(*cards, [&](const qt::thread_card& aCard) { return aCard.Local && aCard.Line == std::optional{ pendingLine } && aCard.Posts.front().Body == QStringLiteral("DRAFT: kept local, then a draft again."); }).has_value(); },
				   "AC04: it is a Local comment with its words, at its line");
	const auto kept = card_of(*cards, [&](const qt::thread_card& aCard) { return aCard.Local && aCard.Line == std::optional{ pendingLine }; });
	// A second Local comment on the same line, while no draft stands there.
	window.close_drawer_composer(false);
	wait_for_state([&] { return window.comparison_surface()->select_conversation_line(side, pendingLine - 1U); }, "the line is selected again");
	window.local_comment_action()->trigger();
	wait_for_state([&] { return cards->writing_draft() && window.composing_local() && cards->draft_editor() != nullptr; }, "N opens the composer on Local");
	cards->draft_editor()->setPlainText(QStringLiteral("LOCAL-ONLY: a second thought."));
	wait_for_state([&] { auto* const save = open_button(*cards, "threadSaveLocal"); return save != nullptr && save->isVisible() && save->isEnabled(); }, "Save is offered");
	open_button(*cards, "threadSaveLocal")->click();
	wait_for_state([&] { return std::ranges::count_if(cards->cards(), [&](const qt::thread_card& aCard) { return aCard.Local && aCard.Line == std::optional{ pendingLine }; }) == 2; }, "two Local comments share the line");
	cards->open_thread(kept->Id);
	for (const auto& entry : window.draft_roster().Entries) {
		std::cout << "  roster " << entry.Id.value() << " line=" << entry.Line << " standing=" << static_cast<int>(entry.Standing) << " body=" << entry.Body << '\n';
	}
	wait_for_state([&] { auto* const make = open_button(*cards, "threadMakeDraft"); return make != nullptr && make->isEnabled() && make->text() == QStringLiteral("Make draft"); }, "Make draft is offered at its own line");
	open_button(*cards, "threadMakeDraft")->click();
	wait_for_state([&] {
		const auto& roster = window.draft_roster();
		return roster.InReview == 0U && roster.NotInReview == 1U && roster.Entries.size() == 1U && roster.Entries.front().Line == pendingLine - 1U && roster.Entries.front().Side == side
			&& roster.Entries.front().Body == "DRAFT: kept local, then a draft again." && roster.Entries.front().Standing == core::draft_standing::not_in_review;
	},
				   "AC04: Make draft returns a draft of the same kind at the same place, not in the review");
	wait_for_state([&] { return !card_of(*cards, [&](const qt::thread_card& aCard) { return aCard.Id == kept->Id; }).has_value(); }, "the Local comment became the draft");

	// AC05: Make draft where my draft already stands is refused, with why.
	const auto second = card_of(*cards, [&](const qt::thread_card& aCard) { return aCard.Local && aCard.Posts.front().Body == QStringLiteral("LOCAL-ONLY: a second thought."); });
	cards->open_thread(second->Id);
	const auto rosterBefore = window.draft_roster();
	wait_for_state([&] { return open_button(*cards, "threadMakeDraft") != nullptr; }, "its card is open");
	auto* const refused = open_button(*cards, "threadMakeDraft");
	std::cout << "LOCAL_COMMENTS_MAKE_DRAFT " << refused->isEnabled() << ' ' << refused->toolTip().toStdString() << '\n';
	if (refused->isEnabled()) {
		refused->click();
		wait_for_state([&] { return window.statusBar()->currentMessage().contains(QStringLiteral("already stands")); }, "AC05: Make draft where my draft stands is refused, and says why");
	} else {
		expect(refused->toolTip() == QStringLiteral("Your draft on this line already stands") && refused->property("draftRefused").toBool()
				   && cards->open_card()->findChild<QLabel*>(QStringLiteral("threadMakeDraftWhy")) == nullptr,
			   "AC05: Make draft where my draft stands is refused: the struck pencil, its reason in the tooltip alone");
	}
	QApplication::processEvents();
	expect(window.draft_roster() == rosterBefore && card_of(*cards, [&](const qt::thread_card& aCard) { return aCard.Id == second->Id; }).has_value(), "AC05: nothing changed");

	// AC05: Keep local on a draft a submitted review holds is refused.
	window.close_drawer_composer(false);
	wait_for_state([&] { return window.comparison_surface()->select_conversation_line(side, pendingLine - 1U); }, "the draft's line is selected");
	wait_for_state([&] { return window.comment_action()->isEnabled(); }, "Comment is offered on the draft's line");
	window.comment_action()->trigger();
	wait_for_state([&] { auto* const start = open_button(*cards, "threadReviewDraft"); const auto& draft = window.review_editor()->shown_draft(); return cards->writing_draft() && !window.composing_local() && start != nullptr && start->isEnabled() && draft && draft->Body == "DRAFT: kept local, then a draft again."; }, "Comment opens my draft in the composer, on Draft");
	open_button(*cards, "threadReviewDraft")->click();
	wait_for_state([&] { return window.draft_roster().InReview == 1U; }, "the draft is in the review again");
	window.close_drawer_composer(false);
	// Settings › Review › Finishing a review: every verdict stays on the
	// pull request, so the course goes on where it is.
	for (const auto verdict : { core::review_disposition::comment, core::review_disposition::approve, core::review_disposition::request_changes }) {
		auto* const box = window.finish_review_switch(verdict);
		expect(box != nullptr, "Settings has a finish box for each verdict");
		if (box->isChecked()) {
			box->click();
		}
	}
	wait_for_state([&] { const auto& finish = window.behaviour().FinishReview; return finish.Comment == core::review_finish_return::pull_request && finish.Approve == core::review_finish_return::pull_request && finish.RequestChanges == core::review_finish_return::pull_request; },
				   "finishing a review stays on the pull request");
	access::hold_review_submission_terminals(*application, true);
	window.open_review_composition();
	auto* const editor = window.review_submission_editor_view();
	wait_for_state([&] { return !editor->shown_projection().Controls.CommentsUnknown && editor->submit_action()->isEnabled(); }, "the review can be submitted");
	editor->submit_action()->trigger();
	wait_for_state([&] { return window.draft_roster().Held == 1U; }, "the submitted review holds the draft");
	window.close_review_sheet();
	const auto held = card_of(*cards, [&](const qt::thread_card& aCard) { return aCard.Draft && !aCard.Local && aCard.Line == std::optional{ pendingLine }; });
	expect(held.has_value(), "the held draft is a card at its line");
	cards->open_thread(held->Id);
	QApplication::processEvents();
	// The held draft opens in the composer, where Local is not offered: the
	// segment is disabled and says why, and pressing it changes nothing.
	wait_for_state([&] { return cards->writing_draft() && open_button(*cards, "threadStateLocal") != nullptr; }, "the held draft is open in the composer");
	wait_for_state([&] { auto* const local = open_button(*cards, "threadStateLocal"); return local != nullptr && !local->isEnabled() && local->toolTip().contains(QStringLiteral("holds this draft")); },
				   "AC05: Local is disabled on a draft the submitted review holds, and says why");
	std::cout << "LOCAL_COMMENTS_HELD_REFUSAL " << open_button(*cards, "threadStateLocal")->toolTip().toStdString() << '\n';
	open_button(*cards, "threadStateLocal")->click();
	QApplication::processEvents();
	expect(!window.composing_local() && (open_button(*cards, "threadSaveLocal") == nullptr || !open_button(*cards, "threadSaveLocal")->isVisible()), "AC05: pressing the disabled Local chooses nothing");
	QApplication::processEvents();
	expect(window.draft_roster().Held == 1U, "AC05: the held draft is unchanged");
	access::hold_review_submission_terminals(*application, false);
	wait_for_state([&] { return window.draft_roster().Held == 0U && window.draft_roster().InReview == 0U; }, "the review's answer releases it");

	// AC03: after the Send in the thread and the submitted review, nothing
	// the server received carries a Local comment's words.
	window.close_drawer_composer(false);
	{
		const std::scoped_lock lock{ server->Mutex };
		const auto             local  = [](const std::string& aBody) { return aBody.find("LOCAL-ONLY") != std::string::npos; };
		auto                   sent   = std::size_t{ 0U };
		auto                   bodies = std::size_t{ 0U };
		for (const auto* const list : { &server->StagedComments, &server->CompatibilityComments, &server->FileComments, &server->PreviousComments }) {
			for (const auto& comment : *list) {
				++bodies;
				sent += local(comment.Body) ? 1U : 0U;
			}
		}
		for (const auto& post : server->ReviewPosts) {
			++bodies;
			sent += local(post) ? 1U : 0U;
		}
		for (const auto& review : server->Reviews) {
			++bodies;
			sent += local(review.Proposal.Body) ? 1U : 0U;
		}
		sent += server->StagedDescription && local(*server->StagedDescription) ? 1U : 0U;
		std::cout << "LOCAL_COMMENTS_SENT_BODIES " << bodies << " carrying_local=" << sent << '\n';
		expect(bodies > 0U && sent == 0U, "AC03: no review, comment, reply or post the server received carries a Local comment's words");
	}
	{
		const std::scoped_lock lock{ server->Mutex };
		const auto             carried = std::ranges::any_of(server->ReviewPosts, [](const std::string& aPost) { return aPost.find("DRAFT: kept local, then a draft again.") != std::string::npos; })
			|| std::ranges::any_of(server->StagedComments, [](const application::staged_review_comment& aComment) { return aComment.Body == "DRAFT: kept local, then a draft again."; });
		std::cout << "LOCAL_COMMENTS_REVIEW_CARRIED_DRAFT " << carried << '\n';
	}
	static_cast<void>(mutations);
	// The cards present the local comments again after the last send's
	// projection; the course reads them once they are back, whatever the
	// event loop's order. The wait is on the clock: an idle event loop
	// returns at once, and on Windows the projection that brings them back
	// can land after a few hundred turns of an idle loop.
	const auto still    = [&cards](const char* aBody) { return std::ranges::any_of(cards->local_comments(), [aBody](const qt::local_comment_card& aCard) { return aCard.Body == QString::fromUtf8(aBody); }); };
	const auto allStill = [&] { return still("LOCAL-ONLY: a reply kept here.") && still("LOCAL-ONLY: on the whole file.") && still("LOCAL-ONLY: on the pull request.") && still("LOCAL-ONLY: a second thought."); };
	const auto settled  = [&] {
		auto elapsed = QElapsedTimer{ };
		elapsed.start();
		while (!allStill() && elapsed.elapsed() < 30000) {
			QApplication::processEvents();
			QThread::msleep(1);
		}
		return allStill();
	}();
	for (const auto& card : cards->local_comments()) {
		std::cout << "LOCAL_COMMENTS_STILL " << card.Body.toStdString() << '\n';
	}
	expect(settled, "AC03: the Local reply, the file's, the pull request's and the line's Local comments are all still Local after every send");

	application->begin_shutdown();
	wait_for_state([&] { return application->status().ShutdownComplete; }, "shutdown completes");
	application.reset();
	std::cout << "LOCAL_COMMENTS_COMPOSITION_OK\n";
	return EXIT_SUCCESS;
}
