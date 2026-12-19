/// \file
/// \brief RFC-BPR-0122 ([[BPR-2105]]). Address feedback and Author's
/// Feedback tab.
///
/// \details Address feedback is offered on a Returned row of Home and on
/// the Overview's title line of the viewer's own pull request when the same
/// facts make it Returned (the core decides both). Amendment A8 also allows
/// evaluation when the current stage and selected agent support it. The associated
/// local draft opens in Author on Feedback; with none, Choose Existing… asks
/// for the folder where the branch is checked out and the core judges it
/// (repository, branch, head) before a draft is associated. The Feedback tab
/// says how that worktree stands to the pull request: at its head or ahead
/// is labelled, behind or diverged is a recovery task naming both commits.
/// Below it, the items ([[BPR-2106]]): each unresolved conversation ending
/// with someone else's comment, each review asking with text and each
/// required check failed on the head, with its place on the candidate (only
/// where its lines are unchanged) and the author's private disposition; then
/// the conversations waiting on the reviewer, and how many are resolved.
///
/// [[BPR-2607]]. The tab is drawn in the drawer's own vocabulary
/// (RFC-BPR-0085) from `feedback_parts`: a head that says where things stand,
/// the items as the Comments drawer's cards in a list that scrolls, and a
/// foot that holds what can be decided now. A card reads downward as the item
/// happened: who raised it and where, their words, what the agent proposes
/// (dashed until taken), what a fix run says it did, and the reply waiting
/// to be sent.
///
/// [[BPR-2634]]. The owner, 2026-12-15: "for address feedback I'm finding the
/// drawer super constraining, I have to scroll forever to get to the bottom,
/// I think it needs to move to a document tab report style. I also feel like
/// there needs to be a way to ask agent for a suggestion on each item if we
/// should resolve it as fix, reply only, wont fix etc, and the option to chat
/// about them like we can in the pr review report." And: "Should also be one
/// ask for all". The page is now a report: it stands where the comparison
/// stands while its tab (a report's tab, `core::feedback_report_key`) is in
/// front, at the reports' reading measure, with the drawer holding its chats
/// as it does beside an agent's report. Author's Feedback tab keeps a summary
/// and Open Feedback Report. Each item offers a suggestion and Chat; the
/// report's head offers one ask for every item. What an ask covers, its
/// request and how its answer joins the evaluation are the core's
/// (`feedback_report.hpp`); the host runs it; nothing here does.
///
/// [[BPR-2639]]. The owner rejected the first look at the asks: "These feel
/// like the wrong questions in the wrong place. I would put it as a smaller
/// AI glyph almost like enhance but different next to the answer dropdown in
/// the top right corner where it's asking. Ask for all doesn't sound good
/// either. Like "Address all" in blue maybe. I also don't much see the point
/// of ask again for all. And why does this feedback document table follow me
/// out of author into discuss and review? I can't even figure out how to
/// close it." So an item's ask is the glyph beside its disposition
/// (`feedback_parts::suggest_button`), the head's is Address all, there is no
/// asking every item again, the head has Close report, and the report's tab
/// stands in Author alone: `settle_feedback_report_tab` performs what
/// `core::decide_feedback_report_tab` decides whenever the mode is applied.
///
/// [[BPR-2643]]. The owner's second look (2026-12-15) rejected a report that
/// closed for its code ("It should not close the report it should stay open
/// in author") and asked for two ways round the page: "I wish cmd+f find
/// worked on this page", and "I wish I could jump to next not decided. Right
/// now it seems I have no way to even know that there is one that wants my
/// answer still unless I'm looking at it." So code asked for from the report
/// opens in the file's own tab beside it, in Author; the head says how many
/// items have no disposition and offers Next undecided
/// (`core::next_undecided_feedback_item`); and View > Find finds in the page
/// (`report_page_find`, the pane's Find bar over the page's words).

#include "agent_card_frame.hpp"
#include "bpr/core/address_feedback.hpp"
#include "bpr/core/feedback_evaluation.hpp"
#include "bpr/core/feedback_fix.hpp"
#include "bpr/core/feedback_implement.hpp"
#include "bpr/core/feedback_replies.hpp"
#include "bpr/core/feedback_report.hpp"
#include "bpr/core/feedback_result.hpp"
#include "bpr/core/feedback_workflow.hpp"
#include "bpr/core/local_draft_publication.hpp"
#include "bpr/core/review_role.hpp"
#include "bpr/qt/agent_feature.hpp"
#include "bpr/qt/agent_launch_panel.hpp"
#include "bpr/qt/author_worktree_dialog.hpp"
#include "bpr/qt/bundled_code_font.hpp"
#include "bpr/qt/change_session_chat.hpp"
#include "bpr/qt/drawer_parts.hpp"
#include "bpr/qt/github_conversation_panel.hpp"
#include "bpr/qt/home_babysitting_section.hpp"
#include "bpr/qt/home_list.hpp"
#include "bpr/qt/item_side_chat.hpp"
#include "bpr/qt/local_draft_parts.hpp"
#include "bpr/qt/local_draft_workflow_area.hpp"
#include "bpr/qt/markdown_body_view.hpp"
#include "bpr/qt/pull_request_overview_page.hpp"
#include "bpr/qt/quiet_push_button.hpp"
#include "bpr/qt/review_landing_model.hpp"
#include "bpr/qt/review_tour_editor.hpp"
#include "bpr/qt/text_zoom.hpp"
#include "bpr/qt/tour_side_chat.hpp"
#include "bpr/qt/workbench_window.hpp"
#include "feedback_parts.hpp"
#include "held_editor.hpp"
#include "kept_scroll_place.hpp"
#include "report_page_find.hpp"
#include "workbench_window_support.hpp"
#include "wrapping_row.hpp"

#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QEvent>
#include <QFontDatabase>
#include <QFrame>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMouseEvent>
#include <QPlainTextEdit>
#include <QPointer>
#include <QPushButton>
#include <QResizeEvent>
#include <QScrollArea>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QStackedWidget>
#include <QStatusBar>
#include <QTabBar>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>

#include <algorithm>
#include <cstdint>
#include <functional>
#include <string_view>
#include <variant>

namespace bpr::qt {
	namespace {
		[[nodiscard]] auto mark_names(const application::local_draft_mark& aMark, const core::pull_request_checkout& aPull) -> bool
		{
			return aMark.Number == aPull.Number && core::same_login(aMark.Host, aPull.Repository.Host) && core::same_login(aMark.Owner, aPull.Repository.Owner)
				&& core::same_login(aMark.Name, aPull.Repository.Name);
		}

		/// \p aFont a step smaller, for what stands beside the words a card
		/// is read for. Relative, so it follows the interface's size.
		[[nodiscard]] auto smaller_font(QFont aFont) -> QFont
		{
			aFont.setPointSizeF(aFont.pointSizeF() * 0.92);
			return aFont;
		}
	} // namespace

	void workbench_window::build_author_feedback_page()
	{
		if (AuthorTabs == nullptr || TrayPages == nullptr) {
			return;
		}
		// [[BPR-2634]]. The report stands where the comparison stands.
		// [[BPR-2653]]. It has no tab in Author's drawer (owner, 2026-12-16:
		// "Both could just be opened from a button in workflow"): Workflow's
		// Feedback row says where it stands and opens it (`feedback_row_view`).
		AuthorFeedbackPage = new QWidget{ ComparisonPage != nullptr ? ComparisonPage : static_cast<QWidget*>(this) };
		AuthorFeedbackPage->setObjectName(QStringLiteral("workbenchAuthorFeedback"));
		AuthorFeedbackPage->setAccessibleName(tr("Feedback report"));
		// A report's page is a reading surface: Text zoom scales it.
		make_text_zoom_root(*AuthorFeedbackPage);
		// A native button's bezel keeps the platform's own height.
		keep_native_buttons_at_interface_size(*AuthorFeedbackPage);
		AuthorFeedbackPage->hide();
		// Each part of the page keeps the reports' reading measure, centred:
		// the head and the foot as the items between them.
		const auto measured = [this](QWidget* const aBand, QWidget* const aInner) {
			auto* const centre = new QHBoxLayout{ aBand };
			centre->setContentsMargins(0, 0, 0, 0);
			centre->setSpacing(0);
			centre->addStretch(1);
			centre->addWidget(aInner, 100);
			centre->addStretch(1);
			FeedbackMeasured.push_back(aInner);
		};
		// [[BPR-2607]]. The page is drawn in the drawer's own vocabulary
		// (RFC-BPR-0085), in the frame Finish your review has: a head that
		// says where things stand, the items in a list that scrolls, and a
		// foot that holds what can be decided now. Nothing is a column of
		// buttons, and no line is drawn to say there is none of something.
		auto* const column = new QVBoxLayout{ AuthorFeedbackPage };
		column->setContentsMargins(0, 0, 0, 0);
		column->setSpacing(0);
		auto* const headBand = new QWidget{ AuthorFeedbackPage };
		headBand->setObjectName(QStringLiteral("workbenchFeedbackHeadBand"));
		auto* const head = new QWidget{ headBand };
		head->setObjectName(QStringLiteral("workbenchFeedbackHead"));
		measured(headBand, head);
		auto* const standing = new QVBoxLayout{ head };
		standing->setContentsMargins(20, 14, 20, 10);
		standing->setSpacing(4);
		// The report's title, as a report's page opens with its own.
		FeedbackTitle = new QLabel{ head };
		FeedbackTitle->setObjectName(QStringLiteral("workbenchFeedbackTitle"));
		FeedbackTitle->setTextFormat(Qt::PlainText);
		FeedbackTitle->setWordWrap(true);
		{
			auto titleFont = FeedbackTitle->font();
			titleFont.setPointSizeF(titleFont.pointSizeF() * 1.35);
			titleFont.setWeight(QFont::DemiBold);
			FeedbackTitle->setFont(titleFont);
		}
		// [[BPR-2639]]. The owner: "I can't even figure out how to close it."
		// The report's own way out ends its title's row, where the tour's
		// document has Close tour; the tab's own cross closes it too.
		{
			auto* const row = new QHBoxLayout{ };
			row->setContentsMargins(0, 0, 0, 0);
			row->setSpacing(10);
			row->addWidget(FeedbackTitle, 1);
			FeedbackCloseButton = new quiet_push_button{ tr("Close report"), head };
			FeedbackCloseButton->setAttribute(Qt::WA_LayoutUsesWidgetRect);
			FeedbackCloseButton->setObjectName(QStringLiteral("workbenchFeedbackClose"));
			FeedbackCloseButton->setToolTip(tr("Close the report's tab and go back to the code. Everything in it is kept; Open Feedback Report opens it again."));
			FeedbackCloseButton->setAccessibleDescription(tr("Closes the report's tab. Everything in it is kept."));
			connect(FeedbackCloseButton, &QPushButton::clicked, this, [this] { close_feedback_report(); });
			row->addWidget(FeedbackCloseButton, 0, Qt::AlignTop);
			standing->addLayout(row);
		}
		// RFC-BPR-0145 ([[BPR-2571]]). The stage: a rail of the four, and the
		// name of the one Feedback stands at. The pull request's number is
		// quiet at the row's end.
		{
			auto* const row = new QHBoxLayout{ };
			row->setSpacing(8);
			auto* const rail = new feedback_parts::stage_rail{ head };
			rail->setObjectName(QStringLiteral("workbenchFeedbackStageRail"));
			FeedbackStageRail = rail;
			row->addWidget(rail, 0, Qt::AlignVCenter);
			FeedbackStages = new QLabel{ head };
			FeedbackStages->setObjectName(QStringLiteral("workbenchFeedbackStages"));
			FeedbackStages->setTextFormat(Qt::PlainText);
			auto stageFont = FeedbackStages->font();
			stageFont.setWeight(QFont::DemiBold);
			FeedbackStages->setFont(stageFont);
			row->addWidget(FeedbackStages, 0, Qt::AlignVCenter);
			row->addStretch(1);
			FeedbackHeading = new QLabel{ head };
			FeedbackHeading->setObjectName(QStringLiteral("workbenchFeedbackHeading"));
			FeedbackHeading->setTextFormat(Qt::PlainText);
			FeedbackHeading->setForegroundRole(QPalette::PlaceholderText);
			row->addWidget(FeedbackHeading, 0, Qt::AlignVCenter);
			// [[BPR-2634]]. The report's title names the pull request.
			FeedbackHeading->hide();
			standing->addLayout(row);
		}
		// [[BPR-2106]]. How many there are; a count of none is not said.
		// [[BPR-2634]]. Beside the counts, the report's one ask for every item:
		// "Should also be one ask for all" (owner, 2026-12-15).
		// [[BPR-2639]]. It is Address all, in the agent's accent on a wash of
		// it ("Like "Address all" in blue maybe"), at the head's right end as
		// each item's own ask is at its card's. Asking every item again is
		// gone: "I also don't much see the point of ask again for all".
		{
			auto* const row = new QHBoxLayout{ };
			row->setContentsMargins(0, 0, 0, 0);
			row->setSpacing(10);
			FeedbackCounts = new QLabel{ head };
			FeedbackCounts->setObjectName(QStringLiteral("workbenchFeedbackCounts"));
			FeedbackCounts->setTextFormat(Qt::PlainText);
			FeedbackCounts->setWordWrap(true);
			row->addWidget(FeedbackCounts, 1);
			// [[BPR-2643]]. What still wants an answer, said where the
			// counts are said, and the way to the next of them. Both are
			// quiet: the row's one coloured thing stays Address all.
			FeedbackUndecidedLabel = new QLabel{ head };
			FeedbackUndecidedLabel->setObjectName(QStringLiteral("workbenchFeedbackUndecided"));
			FeedbackUndecidedLabel->setTextFormat(Qt::PlainText);
			FeedbackUndecidedLabel->hide();
			FeedbackNextUndecidedButton = new quiet_push_button{ QString::fromUtf8(core::next_undecided_words.data()), head };
			FeedbackNextUndecidedButton->setAttribute(Qt::WA_LayoutUsesWidgetRect);
			FeedbackNextUndecidedButton->setObjectName(QStringLiteral("workbenchFeedbackNextUndecided"));
			connect(FeedbackNextUndecidedButton, &QPushButton::clicked, this, [this] { go_to_next_undecided(); });
			FeedbackNextUndecidedButton->hide();
			// The count reads on the button's line: the pair is one group at
			// the row's top, the count centred on the button beside it.
			auto* const undecided = new QHBoxLayout{ };
			undecided->setContentsMargins(0, 0, 0, 0);
			undecided->setSpacing(10);
			undecided->addWidget(FeedbackUndecidedLabel);
			undecided->addWidget(FeedbackNextUndecidedButton);
			row->addLayout(undecided);
			row->setAlignment(undecided, Qt::AlignTop);
			// The accent on its own wash, not filled: the page's one filled
			// button is the stage's decision in the foot. It is about the
			// items with no decision and no suggestion.
			FeedbackAddressAllButton = new feedback_parts::address_all_button{ QString::fromUtf8(core::address_all_words.data()), head };
			FeedbackAddressAllButton->setObjectName(QStringLiteral("workbenchFeedbackAddressAll"));
			connect(FeedbackAddressAllButton, &QPushButton::clicked, this, [this] { suggest_all_feedback(); });
			row->addWidget(FeedbackAddressAllButton, 0, Qt::AlignTop);
			FeedbackAddressAllButton->hide();
			standing->addLayout(row);
		}
		// [[BPR-2563]]. One provenance and discard control for the
		// whole evaluation. The items name only the agent and verdict.
		FeedbackPrepared = new prepared_answer_mark{ head };
		standing->addWidget(FeedbackPrepared);
		FeedbackPrepared->hide();
		// What the evaluation did.
		FeedbackEvaluationLine = new QLabel{ head };
		FeedbackEvaluationLine->setObjectName(QStringLiteral("workbenchFeedbackEvaluation"));
		FeedbackEvaluationLine->setTextFormat(Qt::PlainText);
		FeedbackEvaluationLine->setWordWrap(true);
		FeedbackEvaluationLine->setForegroundRole(QPalette::PlaceholderText);
		standing->addWidget(FeedbackEvaluationLine);
		FeedbackEvaluationLine->hide();
		// Where the worktree stands: quiet while it is only a label, the
		// danger ink when it is a task (`present_author_feedback`).
		FeedbackHeadState = new QLabel{ head };
		FeedbackHeadState->setObjectName(QStringLiteral("workbenchFeedbackHeadState"));
		FeedbackHeadState->setTextFormat(Qt::PlainText);
		FeedbackHeadState->setWordWrap(true);
		standing->addWidget(FeedbackHeadState);
		FeedbackHeadDetail = new QLabel{ head };
		FeedbackHeadDetail->setObjectName(QStringLiteral("workbenchFeedbackHeadDetail"));
		FeedbackHeadDetail->setTextFormat(Qt::PlainText);
		FeedbackHeadDetail->setWordWrap(true);
		FeedbackHeadDetail->setTextInteractionFlags(Qt::TextSelectableByMouse);
		standing->addWidget(FeedbackHeadDetail);
		// [[BPR-2664]]. A branch that only lacks the pull request's commits
		// is brought up to it here, before any run: BPR-2633's fetch and
		// fast-forward, and under it what the last press came to.
		FeedbackUpdateButton = new quiet_push_button{ tr("Fetch and Update"), head };
		FeedbackUpdateButton->setObjectName(QStringLiteral("workbenchFeedbackUpdate"));
		FeedbackUpdateButton->setToolTip(tr("Fetch the pull request's head and fast-forward your branch to it. It needs a clean tree; nothing is merged, reset, stashed or forced."));
		FeedbackUpdateButton->setAccessibleDescription(FeedbackUpdateButton->toolTip());
		FeedbackUpdateButton->hide();
		connect(FeedbackUpdateButton, &QPushButton::clicked, this, [this] { update_feedback_worktree(); });
		standing->addWidget(FeedbackUpdateButton, 0, Qt::AlignLeft);
		FeedbackUpdateOutcome = new QLabel{ head };
		FeedbackUpdateOutcome->setObjectName(QStringLiteral("workbenchFeedbackUpdateOutcome"));
		FeedbackUpdateOutcome->setTextFormat(Qt::PlainText);
		FeedbackUpdateOutcome->setWordWrap(true);
		FeedbackUpdateOutcome->setTextInteractionFlags(Qt::TextSelectableByMouse);
		FeedbackUpdateOutcome->hide();
		standing->addWidget(FeedbackUpdateOutcome);
		column->addWidget(headBand);
		column->addWidget(new feedback_parts::hairline{ AuthorFeedbackPage });
		// [[BPR-2643]]. Find's row, between the head and the list, shown
		// while Find is open: the bar stands at its trailing end, as the
		// pane's stands at the pane's top right.
		auto* const findRow = new QWidget{ AuthorFeedbackPage };
		findRow->setObjectName(QStringLiteral("workbenchFeedbackFindRow"));
		column->addWidget(findRow);

		// The list: the fix run's changes, then the items.
		auto* const scroll = new QScrollArea{ AuthorFeedbackPage };
		scroll->setObjectName(QStringLiteral("workbenchFeedbackScroll"));
		FeedbackFind = new report_page_find{ *AuthorFeedbackPage, *scroll, *findRow, tr("Feedback report") };
		FeedbackFind->set_changed([this] { update_source_find_actions(); });
		scroll->setWidgetResizable(true);
		scroll->setFrameShape(QFrame::NoFrame);
		scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
		auto* const contentBand = new QWidget{ scroll };
		contentBand->setObjectName(QStringLiteral("workbenchFeedbackContentBand"));
		auto* const content = new QWidget{ contentBand };
		content->setObjectName(QStringLiteral("workbenchFeedbackContent"));
		measured(contentBand, content);
		auto* const list = new QVBoxLayout{ content };
		list->setContentsMargins(10, 10, 10, 16);
		list->setSpacing(8);
		// The fix run's changes, each file with the items the agent says it
		// is for (AC04); Keep and Revert as RFC-BPR-0115 defines. The page
		// scrolls, so the card holds no scroll of its own.
		FeedbackChangeCard = new local_change_card{ content };
		FeedbackChangeCard->setObjectName(QStringLiteral("workbenchFeedbackChanges"));
		FeedbackChangeCard->set_bounded(false);
		// RFC-BPR-0145 AC05 ([[BPR-2572]]). No file needs a press: one not
		// reverted goes with the response.
		FeedbackChangeCard->set_kept_unless_reverted(true);
		FeedbackChangeCard->set_dispatch({ .Keep =
											   [this](const std::string& aPath) {
												   if (FeedbackChangeDispatch.Keep) {
													   FeedbackChangeDispatch.Keep(aPath);
												   }
											   },
										   .Revert =
											   [this](const std::string& aPath) {
												   if (FeedbackChangeDispatch.Revert) {
													   FeedbackChangeDispatch.Revert(aPath);
												   }
											   },
										   .Show =
											   [this](const std::string& aPath) {
												   if (FeedbackChangeDispatch.Show) {
													   FeedbackChangeDispatch.Show(aPath);
												   }
											   } });
		FeedbackChangeCard->set_attribution([this](const std::string& aPath) -> QString {
			if (LocalDraft == nullptr || !LocalDraft->projection().Draft) {
				return { };
			}
			const auto claimed = core::attribute_feedback_fix(FeedbackFixShown.Changes, LocalDraft->projection().Draft->FeedbackFix);
			const auto found   = std::ranges::find(claimed, aPath, &core::feedback_file_attribution::Path);
			if (found == claimed.end()) {
				return { };
			}
			if (found->Items.empty()) {
				return tr("Attributed to no item.");
			}
			auto names = QStringList{ };
			for (const auto& item : found->Items) {
				names.append(feedback_item_words(item));
			}
			return tr("For %1, the agent says.").arg(names.join(QStringLiteral("; ")));
		});
		{
			// Beside the items' own words, not against the list's edge.
			auto* const inset = new QVBoxLayout{ };
			inset->setContentsMargins(6, 2, 6, 2);
			inset->setSpacing(6);
			// [[BPR-2664]]. What the run came to, before its files: said
			// plainly when it changed nothing, and each item it was asked.
			FeedbackProduct = new QLabel{ content };
			FeedbackProduct->setObjectName(QStringLiteral("workbenchFeedbackProduct"));
			FeedbackProduct->setTextFormat(Qt::PlainText);
			FeedbackProduct->setWordWrap(true);
			FeedbackProduct->setTextInteractionFlags(Qt::TextSelectableByMouse);
			FeedbackProduct->hide();
			inset->addWidget(FeedbackProduct);
			inset->addWidget(FeedbackChangeCard);
			list->addLayout(inset);
		}
		// RFC-BPR-0124 ([[BPR-2112]]). What one press of Push and post
		// replies sends, and each step once pressed.
		build_feedback_response(*list, *content);
		FeedbackChangeCard->hide();
		FeedbackItems = new QWidget{ content };
		FeedbackItems->setObjectName(QStringLiteral("workbenchFeedbackItems"));
		auto* const items = new QVBoxLayout{ FeedbackItems };
		items->setContentsMargins(0, 0, 0, 0);
		items->setSpacing(2);
		list->addWidget(FeedbackItems, 1);
		scroll->setWidget(contentBand);
		column->addWidget(scroll, 1);
		column->addWidget(new feedback_parts::hairline{ AuthorFeedbackPage });

		// The foot: Iterate…'s field when it is open, the promise, and one
		// row of what can be done now that ends in the stage's decision.
		auto* const footBand = new QWidget{ AuthorFeedbackPage };
		footBand->setObjectName(QStringLiteral("workbenchFeedbackFootBand"));
		auto* const foot = new QWidget{ footBand };
		foot->setObjectName(QStringLiteral("workbenchFeedbackFoot"));
		measured(footBand, foot);
		// The foot is the page's tools, not its reading: at any text zoom
		// its decisions keep the interface's size, each beside the others.
		keep_interface_size(*foot);
		auto* const deciding = new QVBoxLayout{ foot };
		deciding->setContentsMargins(20, 8, 20, 12);
		deciding->setSpacing(6);
		{
			// Iterate… opens a one-line field here, never a dialog.
			FeedbackIterateRow = new QWidget{ foot };
			FeedbackIterateRow->setObjectName(QStringLiteral("workbenchFeedbackIterateRow"));
			auto* const iterate = new QVBoxLayout{ FeedbackIterateRow };
			iterate->setContentsMargins(0, 0, 0, 0);
			iterate->setSpacing(2);
			FeedbackIterateField = new QLineEdit{ FeedbackIterateRow };
			FeedbackIterateField->setObjectName(QStringLiteral("workbenchFeedbackIterateField"));
			FeedbackIterateField->setAccessibleName(tr("What to change in the proposal"));
			FeedbackIterateField->setPlaceholderText(tr("Say what to change in the proposal"));
			FeedbackIterateField->setMaxLength(static_cast<int>(core::maximum_feedback_words_bytes / 4U));
			connect(FeedbackIterateField, &QLineEdit::returnPressed, this, [this] { send_feedback_iteration(); });
			iterate->addWidget(FeedbackIterateField);
			FeedbackIterateAbout = new QLabel{ FeedbackIterateRow };
			FeedbackIterateAbout->setObjectName(QStringLiteral("workbenchFeedbackIterateAbout"));
			FeedbackIterateAbout->setTextFormat(Qt::PlainText);
			FeedbackIterateAbout->setWordWrap(true);
			FeedbackIterateAbout->setForegroundRole(QPalette::PlaceholderText);
			iterate->addWidget(FeedbackIterateAbout);
			deciding->addWidget(FeedbackIterateRow);
			FeedbackIterateRow->hide();
		}
		FeedbackItemsNote = new QLabel{ tr("Nothing here is sent to GitHub until you publish it."), foot };
		FeedbackItemsNote->setObjectName(QStringLiteral("workbenchFeedbackNote"));
		FeedbackItemsNote->setTextFormat(Qt::PlainText);
		FeedbackItemsNote->setWordWrap(true);
		FeedbackItemsNote->setForegroundRole(QPalette::PlaceholderText);
		FeedbackItemsNote->setFont(smaller_font(FeedbackItemsNote->font()));
		deciding->addWidget(FeedbackItemsNote);
		// [[BPR-2683]]. Why Implement may not be pressed, said over the row it
		// ends, with what to do and the one action that mends it. The owner,
		// 2026-12-18: "the implement button is disabled, not clickable. So I'm
		// stuck." It wears the attention amber an item wears while it waits
		// for the author: on this page that colour is what waits for me.
		{
			auto* const why = new feedback_parts::note{ feedback_parts::note_look::attention, foot };
			why->setObjectName(QStringLiteral("workbenchFeedbackImplementWhyRow"));
			auto* const line = new QHBoxLayout{ why };
			line->setContentsMargins(0, 0, 0, 0);
			line->setSpacing(10);
			FeedbackImplementWhy = new QLabel{ why };
			FeedbackImplementWhy->setObjectName(QStringLiteral("workbenchFeedbackImplementWhy"));
			FeedbackImplementWhy->setTextFormat(Qt::PlainText);
			FeedbackImplementWhy->setWordWrap(true);
			FeedbackImplementWhy->setTextInteractionFlags(Qt::TextSelectableByMouse);
			FeedbackImplementWhy->setAccessibleName(tr("Why Implement is not available"));
			line->addWidget(FeedbackImplementWhy, 1);
			FeedbackImplementGo = new quiet_push_button{ why };
			FeedbackImplementGo->setAttribute(Qt::WA_LayoutUsesWidgetRect);
			FeedbackImplementGo->setObjectName(QStringLiteral("workbenchFeedbackImplementGo"));
			connect(FeedbackImplementGo, &QPushButton::clicked, this, [this] {
				switch (FeedbackImplementShown.Action) {
				case core::feedback_implement_action::none: break;
				case core::feedback_implement_action::show_items:
					// Next undecided goes on from the item gone to here.
					if (!FeedbackImplementShown.Blocking.empty() && go_to_feedback_item(FeedbackImplementShown.Blocking.front())) {
						FeedbackUndecidedAt = FeedbackImplementShown.Blocking.front();
					}
					break;
				case core::feedback_implement_action::fetch_and_update: update_feedback_worktree(); break;
				}
			});
			line->addWidget(FeedbackImplementGo, 0, Qt::AlignTop);
			deciding->addWidget(why);
			why->hide();
			FeedbackImplementWhyRow = why;
		}
		auto* const tools = new QWidget{ foot };
		tools->setObjectName(QStringLiteral("workbenchFeedbackTools"));
		auto* const row = new detail::wrapping_row{ tools, 6, 6 };
		row->setContentsMargins(0, 0, 0, 0);
		row->set_last_trails(true);
		deciding->addWidget(tools);
		// Accept all takes every proposal; it starts nothing.
		FeedbackAcceptAllButton = new quiet_push_button{ tools };
		FeedbackAcceptAllButton->setAttribute(Qt::WA_LayoutUsesWidgetRect);
		FeedbackAcceptAllButton->setObjectName(QStringLiteral("workbenchFeedbackAcceptAll"));
		FeedbackAcceptAllButton->setToolTip(tr("Take the agent's proposal as the disposition of every item you have not decided. Items you decided keep yours."));
		connect(FeedbackAcceptAllButton, &QPushButton::clicked, this, [this] {
			if (LocalDraft != nullptr && LocalDraft->projection().Draft) {
				static_cast<void>(LocalDraft->accept_feedback(FeedbackShown, core::accept_all_candidates(LocalDraft->projection().Draft->Evaluation, FeedbackShown)));
			}
		});
		row->addWidget(FeedbackAcceptAllButton);
		// RFC-BPR-0123 ([[BPR-2109]], [[BPR-2110]]). Fix accepted items, Check
		// the fix for every fixed item and Draft replies: each starts the
		// agent, so each wears its accent. They share the foot's row and wrap
		// with it; none stands under another in a column of its own.
		FeedbackFixButton = new quiet_push_button{ tools };
		FeedbackFixButton->setAttribute(Qt::WA_LayoutUsesWidgetRect);
		FeedbackFixButton->setObjectName(QStringLiteral("workbenchFeedbackFixAccepted"));
		connect(FeedbackFixButton, &QPushButton::clicked, this, [this] { fix_feedback({ }); });
		row->addWidget(FeedbackFixButton);
		FeedbackCheckAllButton = new quiet_push_button{ tools };
		FeedbackCheckAllButton->setAttribute(Qt::WA_LayoutUsesWidgetRect);
		FeedbackCheckAllButton->setObjectName(QStringLiteral("workbenchFeedbackCheckAll"));
		connect(FeedbackCheckAllButton, &QPushButton::clicked, this, [this] { check_feedback({ }); });
		row->addWidget(FeedbackCheckAllButton);
		FeedbackDraftRepliesButton = new quiet_push_button{ tools };
		FeedbackDraftRepliesButton->setAttribute(Qt::WA_LayoutUsesWidgetRect);
		FeedbackDraftRepliesButton->setObjectName(QStringLiteral("workbenchFeedbackDraftReplies"));
		connect(FeedbackDraftRepliesButton, &QPushButton::clicked, this, [this] { draft_feedback_replies({ }); });
		row->addWidget(FeedbackDraftRepliesButton);
		FeedbackIterateButton = new quiet_push_button{ tr("Iterate…"), tools };
		FeedbackIterateButton->setAttribute(Qt::WA_LayoutUsesWidgetRect);
		FeedbackIterateButton->setObjectName(QStringLiteral("workbenchFeedbackIterate"));
		connect(FeedbackIterateButton, &QPushButton::clicked, this, [this] {
			FeedbackIterateRow->setVisible(!FeedbackIterateRow->isVisible());
			if (FeedbackIterateRow->isVisible()) {
				FeedbackIterateField->setFocus(Qt::OtherFocusReason);
			}
		});
		row->addWidget(FeedbackIterateButton);
		// RFC-BPR-0145 AC07 ([[BPR-2573]]). Every unsent reply, read together;
		// shown once there is one.
		FeedbackRepliesButton = new quiet_push_button{ tr("Replies"), tools };
		FeedbackRepliesButton->setAttribute(Qt::WA_LayoutUsesWidgetRect);
		FeedbackRepliesButton->setObjectName(QStringLiteral("workbenchFeedbackReplies"));
		FeedbackRepliesButton->setToolTip(tr("Read and edit every unsent reply on this pull request together. Nothing is sent."));
		connect(FeedbackRepliesButton, &QPushButton::clicked, this, [this] { open_replies(); });
		row->addWidget(FeedbackRepliesButton);
		// The stage's decision ends the row: while the agent works, only Stop.
		FeedbackStopButton = new quiet_push_button{ tr("Stop"), tools };
		FeedbackStopButton->setAttribute(Qt::WA_LayoutUsesWidgetRect);
		FeedbackStopButton->setObjectName(QStringLiteral("workbenchFeedbackStop"));
		FeedbackStopButton->setToolTip(tr("Stop the agent. The last proposal stays as it was."));
		connect(FeedbackStopButton, &QPushButton::clicked, this, [this] { stop_feedback_agent(); });
		row->addWidget(FeedbackStopButton);
		FeedbackAddressButton = new feedback_parts::decision_menu_button{ tools };
		FeedbackAddressButton->setObjectName(QStringLiteral("workbenchFeedbackAddress"));
		auto* const menu           = new QMenu{ FeedbackAddressButton };
		FeedbackWithoutAgentAction = menu->addAction(tr("Without an Agent"));
		FeedbackWithoutAgentAction->setObjectName(QStringLiteral("workbenchFeedbackWithoutAgent"));
		FeedbackWithoutAgentAction->setStatusTip(tr("Decide each item yourself; no agent starts"));
		FeedbackAddressButton->setMenu(menu);
		connect(FeedbackAddressButton, &QToolButton::clicked, this, [this] { press_address_feedback(false); });
		connect(FeedbackWithoutAgentAction, &QAction::triggered, this, [this] { press_address_feedback(true); });
		row->addWidget(FeedbackAddressButton);
		FeedbackImplementButton = new feedback_parts::decision_button{ tr("Implement"), tools };
		FeedbackImplementButton->setObjectName(QStringLiteral("workbenchFeedbackImplement"));
		FeedbackImplementButton->setDefault(true);
		connect(FeedbackImplementButton, &QPushButton::clicked, this, [this] { implement_feedback(); });
		row->addWidget(FeedbackImplementButton);
		// RFC-BPR-0124 ([[BPR-2112]]). The third decision.
		FeedbackRespondButton = new feedback_parts::decision_button{ tr("Push and post replies"), tools };
		FeedbackRespondButton->setObjectName(QStringLiteral("workbenchFeedbackRespond"));
		connect(FeedbackRespondButton, &QPushButton::clicked, this, [this] { publish_feedback_response(); });
		row->addWidget(FeedbackRespondButton);
		FeedbackRespondButton->hide();
		FeedbackAcceptAllButton->hide();
		FeedbackFixButton->hide();
		FeedbackCheckAllButton->hide();
		FeedbackDraftRepliesButton->hide();
		FeedbackRepliesButton->hide();
		column->addWidget(footBand);
		// Where the comparison, an agent's report and the tour's document
		// stand: shown while the report's tab is in front.
		if (DocumentColumn != nullptr && DocumentColumn->layout() != nullptr) {
			static_cast<QVBoxLayout*>(DocumentColumn->layout())->addWidget(AuthorFeedbackPage, 1);
		}
		set_feedback_reading_limit(FeedbackReadingLimit);

		// [[BPR-2643]]. Next undecided's key, the window's while the report's
		// page stands: Option-D (Alt+D), which no menu's mnemonic takes.
		FeedbackNextUndecidedAction = new QAction{ QString::fromUtf8(core::next_undecided_words.data()), this };
		FeedbackNextUndecidedAction->setObjectName(QStringLiteral("feedbackNextUndecidedAction"));
		FeedbackNextUndecidedAction->setShortcuts(shortcut_keys(shortcut_command::feedback_next_undecided));
		FeedbackNextUndecidedAction->setShortcutContext(Qt::WindowShortcut);
		FeedbackNextUndecidedAction->setEnabled(false);
		addAction(FeedbackNextUndecidedAction);
		connect(FeedbackNextUndecidedAction, &QAction::triggered, this, [this] {
			// The key is left to a field being typed in, on every platform.
			if (const auto* const focused = QApplication::focusWidget(); focused != nullptr && isAncestorOf(focused) && takes_typed_text(focused)) {
				return;
			}
			go_to_next_undecided();
		});
		{
			const auto key = FeedbackNextUndecidedAction->shortcut().toString(QKeySequence::NativeText);
			FeedbackNextUndecidedButton->setToolTip(tr("Go to the next item with no disposition, starting again at the top after the last (%1).").arg(key));
			FeedbackNextUndecidedButton->setAccessibleDescription(tr("Scrolls to the next item with no disposition and puts the keyboard on its disposition. Shortcut: %1.").arg(key));
		}

		// Pull Request > Address Feedback, beside the author's other actions on it.
		AddressFeedbackAction = new QAction{ tr("Address &Feedback"), this };
		AddressFeedbackAction->setObjectName(QStringLiteral("addressFeedbackAction"));
		AddressFeedbackAction->setStatusTip(tr("Open the current Feedback stage. The selected agent can evaluate new feedback."));
		AddressFeedbackAction->setVisible(false);
		AddressFeedbackAction->setEnabled(false);
		connect(AddressFeedbackAction, &QAction::triggered, this, [this] { address_feedback(); });
		// RFC-BPR-0145 AC01: the same, starting no agent.
		AddressFeedbackPlainAction = new QAction{ tr("Address Feedback Without an Agent"), this };
		AddressFeedbackPlainAction->setObjectName(QStringLiteral("addressFeedbackPlainAction"));
		AddressFeedbackPlainAction->setStatusTip(tr("Open your worktree for this pull request on Feedback to decide each item yourself; no agent starts"));
		AddressFeedbackPlainAction->setVisible(false);
		AddressFeedbackPlainAction->setEnabled(false);
		connect(AddressFeedbackPlainAction, &QAction::triggered, this, [this] { address_feedback(true); });
		if (PullRequestMenu != nullptr) {
			PullRequestMenu->insertAction(DraftStateAction, AddressFeedbackAction);
			PullRequestMenu->insertAction(DraftStateAction, AddressFeedbackPlainAction);
		}
		if (OverviewPage != nullptr) {
			OverviewPage->set_address_feedback_dispatch([this](const bool aWithoutAgent) { address_feedback(aWithoutAgent); });
		}
		// Home: the Returned row's own button, and its menu.
		if (HomeList != nullptr) {
			HomeList->set_address_feedback_dispatch([this](const core::queue_item& aItem) { address_feedback_from_home(aItem); });
		}
		if (HomeRowMenu != nullptr && HomeOpenPreparationAction != nullptr) {
			auto* const homeAction = new QAction{ home_address_feedback_text(), HomeRowMenu };
			homeAction->setObjectName(QStringLiteral("homeAddressFeedbackAction"));
			homeAction->setStatusTip(AddressFeedbackAction->statusTip());
			homeAction->setVisible(false);
			HomeRowMenu->insertAction(HomeOpenPreparationAction, homeAction);
			auto* const plainAction = new QAction{ AddressFeedbackPlainAction->text(), HomeRowMenu };
			plainAction->setObjectName(QStringLiteral("homeAddressFeedbackPlainAction"));
			plainAction->setStatusTip(AddressFeedbackPlainAction->statusTip());
			plainAction->setVisible(false);
			HomeRowMenu->insertAction(HomeOpenPreparationAction, plainAction);
			const auto pressHome = [this](const bool aWithoutAgent) {
				if (const auto target = home_review_target(); target && std::holds_alternative<core::queue_item>(*target)) {
					address_feedback_from_home(std::get<core::queue_item>(*target), aWithoutAgent);
				}
			};
			connect(homeAction, &QAction::triggered, this, [pressHome] { pressHome(false); });
			connect(plainAction, &QAction::triggered, this, [pressHome] { pressHome(true); });
			connect(HomeRowMenu, &QMenu::aboutToShow, this, [this, homeAction, plainAction] {
				const auto target  = home_review_target();
				const auto offered = target && std::holds_alternative<core::queue_item>(*target) && core::address_feedback_offered(std::get<core::queue_item>(*target));
				homeAction->setVisible(offered);
				plainAction->setVisible(offered);
			});
		}
		if (AgentPanel != nullptr) {
			connect(AgentPanel->profile_selector(), &QComboBox::currentIndexChanged, this, [this] {
				present_address_feedback_offer();
				present_author_feedback();
			});
		}
		present_address_feedback_offer();
		build_replies();
		present_author_feedback();
	}

	void workbench_window::set_address_feedback_offer(const bool aOffered)
	{
		AddressFeedbackOffered = aOffered;
		present_address_feedback_offer();
	}

	void workbench_window::present_address_feedback_offer()
	{
		const auto agent = LocalDraft != nullptr && LocalDraft->feedback_agent_ready();
		if (HomeList != nullptr) {
			HomeList->set_address_feedback_agent_ready(agent);
		}
		// The accepted read has the checks' requiredness and head. A check-only
		// pull request can enter Feedback even when Home calls it Failing.
		const auto& pull       = WorktreeShown.PullRequest;
		const auto  fixFailure = !LocalDraftShown && pull && FeedbackSource && pull->Number == FeedbackSource->Number
			&& core::same_login(pull->Repository.Host, FeedbackSource->Host)
			&& pull->Head && core::parse_git_commit_oid(FeedbackSource->Head) == pull->Head
			&& core::same_login(pull->Repository.Owner + "/" + pull->Repository.Name, FeedbackSource->Repository)
			&& core::fix_the_failure(core::select_feedback_items(*FeedbackSource, { }));
		const auto offered = !LocalDraftShown && (AddressFeedbackOffered || fixFailure);
		if (OverviewPage != nullptr) {
			OverviewPage->set_address_feedback_offered(offered, agent, fixFailure);
		}
		if (AddressFeedbackAction != nullptr) {
			AddressFeedbackAction->setText(fixFailure ? tr("Fix the &Failure") : tr("Address &Feedback"));
			AddressFeedbackAction->setVisible(offered);
			AddressFeedbackAction->setEnabled(offered);
		}
		if (AddressFeedbackPlainAction != nullptr) {
			AddressFeedbackPlainAction->setVisible(offered);
			AddressFeedbackPlainAction->setEnabled(offered);
		}
	}

	void workbench_window::address_feedback(const bool aWithoutAgent)
	{
		const auto& pullRequest = WorktreeShown.PullRequest;
		// The draft associated with the shown pull request: the host's, once
		// it has checked it is still there; until then Home's mark.
		auto associated = WorktreeShown.Associated;
		if (!associated && pullRequest) {
			const auto mark = std::ranges::find_if(DraftHome.Marks, [&](const application::local_draft_mark& aMark) {
				return mark_names(aMark, *pullRequest);
			});
			if (mark != DraftHome.Marks.end()) {
				associated = mark->Id;
			}
		}
		// RFC-BPR-0145 AC01. Once the items are read the press is decided:
		// Evaluate feedback starts, or the workflow only opens.
		FeedbackEvaluationWanted.reset();
		FeedbackWorktreeAsked.reset();
		if (!aWithoutAgent && pullRequest && LocalDraft != nullptr && LocalDraft->feedback_agent_ready()) {
			FeedbackEvaluationWanted = core::local_draft_association{ .Host = pullRequest->Repository.Host, .Owner = pullRequest->Repository.Owner, .Name = pullRequest->Repository.Name, .Number = pullRequest->Number, .HeadRef = pullRequest->HeadRef };
		}
		switch (core::decide_address_feedback(pullRequest.has_value(), associated.has_value())) {
		case core::address_feedback_step::open_feedback:
			FeedbackTabWanted = true;
			if (WorktreeDispatch.Open) {
				WorktreeDispatch.Open(*associated);
			} else if (ResumeDraftDispatch) {
				ResumeDraftDispatch(*associated);
			} else {
				FeedbackEvaluationWanted.reset();
				FeedbackTabWanted = false;
			}
			return;
		case core::address_feedback_step::ask_for_worktree:
			// [[BPR-2632]]. Owner: "When I clicked address feedback it went to
			// the author tab and immediately opened up a file/folder dialog
			// which was confusing and wrong." Author opens on Workflow, whose
			// worktree row and This update ask; nothing opens by itself. A
			// folder given there for this pull request opens on Feedback.
			if (!WorktreeDispatch.ChooseExisting && !(WorktreeDispatch.Plan && WorktreeDispatch.SetUp)) {
				FeedbackEvaluationWanted.reset();
				return;
			}
			if (author_case().has_value() && current_modality() != review_modality::author) {
				choose_modality(review_modality::author);
			}
			if (AuthorTabs != nullptr && current_modality() == review_modality::author && AuthorTabs->currentIndex() != author_workflow_tab) {
				AuthorTabs->setCurrentIndex(author_workflow_tab);
			}
			FeedbackTabWanted     = true;
			FeedbackWorktreeAsked = pullRequest;
			return;
		case core::address_feedback_step::wait:
			FeedbackEvaluationWanted.reset();
			statusBar()->showMessage(tr("The pull request is still being read. Address feedback again in a moment."), 8000);
			return;
		}
	}

	void workbench_window::address_feedback_from_home(const core::queue_item& aItem, const bool aWithoutAgent)
	{
		if (!core::address_feedback_offered(aItem)) {
			return;
		}
		// The pull request opens, so its conversations are read behind the
		// draft ([[BPR-2106]]); once its head is read its associated draft
		// opens on Feedback, or Author asks for its worktree.
		AddressFeedbackWaiting = address_feedback_wait{ .Ref = aItem.Ref, .WithoutAgent = aWithoutAgent };
		open_pull_request_item(aItem);
		follow_address_feedback();
	}

	void workbench_window::open_author_destination(const core::queue_item& aItem, const author_destination aDestination)
	{
		// A check-only raise need not have a review conversation. The
		// status, like Home, opens the current read before choosing a draft.
		ConflictWanted.reset();
		AddressFeedbackWaiting = address_feedback_wait{ .Ref = aItem.Ref, .WithoutAgent = aDestination != author_destination::feedback, .Destination = aDestination };
		open_pull_request_item(aItem);
		follow_address_feedback();
	}

	void workbench_window::follow_address_feedback()
	{
		const auto matches = [this](const core::pull_request_ref& aRef) {
			return WorktreeShown.PullRequest && !LocalDraftShown && author_case().has_value()
				&& core::same_login(WorktreeShown.PullRequest->Repository.Host, aRef.Host)
				&& core::same_login(WorktreeShown.PullRequest->Repository.Owner + "/" + WorktreeShown.PullRequest->Repository.Name, aRef.Repository)
				&& static_cast<std::int64_t>(WorktreeShown.PullRequest->Number) == aRef.Number;
		};
		// A press waiting for its pull request: acted on once the worktree
		// host has that pull request's head.
		if (AddressFeedbackWaiting && matches(AddressFeedbackWaiting->Ref)) {
			const auto waiting = *AddressFeedbackWaiting;
			AddressFeedbackWaiting.reset();
			// After the host's publication returns: the window changes mode, and
			// the babysitting folder destination opens a modal chooser.
			QTimer::singleShot(0, this, [this, waiting, matches] {
				if (!matches(waiting.Ref)) {
					return;
				}
				if (waiting.Destination == author_destination::folder) {
					if (!WorktreeShown.Associated && core::babysat(Babysitting.State, waiting.Ref)) {
						choose_existing_worktree();
					}
					return;
				}
				ConflictWanted = waiting.Destination == author_destination::conflict ? std::optional{ waiting.Ref } : std::nullopt;
				address_feedback(waiting.WithoutAgent);
				if (!FeedbackTabWanted) {
					ConflictWanted.reset();
				}
			});
			return;
		}
		// [[BPR-2632]]. Author asking a worktree for one pull request: another
		// shown drops the press. A refused folder keeps it, with the reason in
		// Author, so the next folder given still opens on Feedback.
		if (FeedbackWorktreeAsked) {
			const auto& shown = WorktreeShown.PullRequest;
			if (!LocalDraftShown && shown
				&& (!core::same_hosted_repository(shown->Repository, FeedbackWorktreeAsked->Repository) || shown->Number != FeedbackWorktreeAsked->Number)) {
				FeedbackWorktreeAsked.reset();
				FeedbackTabWanted = false;
				FeedbackEvaluationWanted.reset();
			}
			return;
		}
		// A draft's folder refused: nothing opens on Feedback; the reason shows in Author.
		if (FeedbackTabWanted && !LocalDraftShown && WorktreeShown.Activity == core::worktree_activity::idle && WorktreeShown.Outcome
			&& WorktreeShown.Outcome->Refusal != core::worktree_refusal::none) {
			FeedbackTabWanted = false;
			FeedbackEvaluationWanted.reset();
		}
	}

	auto workbench_window::feedback_tab_offered() const -> bool
	{
		// A local draft associated with a pull request: one on GitHub.
		if (!LocalDraftShown || LocalDraft == nullptr || !LocalDraft->projection().Draft) {
			return false;
		}
		return core::draft_on_github(*LocalDraft->projection().Draft);
	}

	void workbench_window::open_feedback_tab()
	{
		if (!FeedbackTabWanted || !feedback_tab_offered() || AuthorTabs == nullptr || showing_home()) {
			return;
		}
		FeedbackTabWanted = false;
		FeedbackWorktreeAsked.reset();
		if (ConflictWanted) {
			const auto ref = *ConflictWanted;
			ConflictWanted.reset();
			// Present the history menu in the local Changes session. Selecting
			// an operation remains a separate gesture, even with a grant.
			QTimer::singleShot(0, this, [this, ref] {
				if (!feedback_tab_offered() || showing_home() || !LocalDraft->projection().Draft->Association || !tour_editor()) {
					return;
				}
				const auto& draft = *LocalDraft->projection().Draft->Association;
				if (!core::same_login(draft.Host, ref.Host) || !core::same_login(draft.Owner + "/" + draft.Name, ref.Repository) || draft.Number != static_cast<std::uint64_t>(ref.Number)) {
					return;
				}
				choose_modality(review_modality::review, core::workbench_modality_entry::choose);
				open_tour_tab();
				tour_editor()->open_side_chat(core::tour_thread{ });
				tour_editor()->side_chat()->offer_merge_target();
			});
			return;
		}
		apply_author_offer();
		if (current_modality() != review_modality::author) {
			choose_modality(review_modality::author);
		}
		// [[BPR-2653]]. Author's row has no Feedback tab to turn to: the
		// drawer is the report's chats once the report is in front, and
		// Workflow, whose Feedback row opens it again, beside the code.
		if (AuthorTabs->currentIndex() != author_workflow_tab) {
			AuthorTabs->setCurrentIndex(author_workflow_tab);
		}
		remember_author_mode();
		// [[BPR-2634]]. Address feedback leads to the report itself.
		open_feedback_report();
	}

	auto workbench_window::feedback_open_report_button() const -> QPushButton*
	{
		return LocalDraft == nullptr || LocalDraft->workflow() == nullptr ? nullptr : LocalDraft->workflow()->control(QStringLiteral("workbenchFeedbackOpenReport"));
	}

	auto workbench_window::feedback_row_view() const -> local_draft_feedback_view
	{
		// [[BPR-2653]]. What Author's Feedback tab said, for Workflow's row:
		// the core's row (the stage, what is left, a recovery task), the
		// read's counts in full and the branch's standing in the window's
		// words.
		auto view = local_draft_feedback_view{ };
		if (AuthorFeedbackPage == nullptr || !feedback_tab_offered()) {
			return view;
		}
		view.Row = core::decide_feedback_workflow_row(true, FeedbackOurs ? &FeedbackShown : nullptr, FeedbackStageShown, FeedbackHeadShown.recovery());
		if (FeedbackCounts != nullptr) {
			view.Counts = FeedbackCounts->text();
		}
		if (view.Row.Recovery) {
			const auto words    = feedback_head_words_of(FeedbackHeadShown, QString::fromStdString(LocalDraft->projection().Draft->Branch), FeedbackRecoveryShown.Step == core::feedback_recovery_step::fetch_and_update && static_cast<bool>(WorktreeDispatch.UpdateExisting));
			view.Standing       = words.State;
			view.StandingDetail = author_worktree_wrappable(words.Detail);
		}
		return view;
	}

	auto workbench_window::feedback_report_title() const -> QString
	{
		const auto* const draft  = LocalDraft != nullptr && LocalDraft->projection().Draft ? &*LocalDraft->projection().Draft : nullptr;
		const auto        number = draft != nullptr && draft->Association ? draft->Association->Number : std::uint64_t{ 0U };
		return number == 0U ? tr("Feedback") : tr("Feedback on #%1").arg(number);
	}

	void workbench_window::open_feedback_report()
	{
		// The report is a document tab: the tab host opens it or brings it
		// in front, and the page shows once its tab is the active one.
		if (!feedback_tab_offered() || !DocumentTabDispatch || showing_home()) {
			return;
		}
		close_review_composition(false);
		close_review_sheet();
		// [[BPR-2639]]. The report is Author's: whatever opens it puts the
		// window there, as whatever opens the tour's tab does.
		if (current_modality() != review_modality::author) {
			choose_modality(review_modality::author);
		}
		if (!feedback_report_in_author()) {
			return;
		}
		// Opened by the author: nothing kept from an earlier leave is owed.
		FeedbackReportKeeping.Kept = false;
		FeedbackReportKeeping.KeptFor.clear();
		FeedbackReportKeeping.KeptBehind = false;
		FeedbackReportKeeping.KeptPlace.reset();
		FeedbackReportKeeping.Closing.reset();
		DocumentTabDispatch(core::open_report_tab_intent{ .Report = std::string{ core::feedback_report_key } });
		apply_report_surface();
	}

	void workbench_window::close_feedback_report()
	{
		if (!DocumentTabDispatch || !TabsProjection) {
			return;
		}
		const auto found = std::ranges::find_if(TabsProjection->Tabs, [](const application::document_tab_entry& aTab) { return core::is_feedback_report(aTab.Report); });
		if (found != TabsProjection->Tabs.end()) {
			DocumentTabDispatch(core::close_tab_intent{ .Tab = found->Id });
		}
	}

	auto workbench_window::feedback_report_in_author() const -> bool
	{
		// The mode, not what covers it: Home over Author leaves the report
		// where it was for the return.
		return current_modality() == review_modality::author && author_case().has_value();
	}

	void workbench_window::settle_feedback_report_tab()
	{
		// [[BPR-2639]]. The owner: "why does this feedback document table
		// follow me out of author into discuss and review?" The report's tab
		// was one of the window's document tabs, which Review and Author
		// share, and nothing took it out of the strip when the mode changed.
		// The core decides what the mode means for it; this performs that
		// through the tab host, as every other tab gesture goes.
		if (AuthorFeedbackPage == nullptr) {
			return;
		}
		settle_author_tab(author_document::feedback_report);
	}

	void workbench_window::present_feedback_undecided()
	{
		if (FeedbackUndecidedLabel == nullptr || FeedbackNextUndecidedButton == nullptr || FeedbackNextUndecidedAction == nullptr) {
			return;
		}
		// The core's words: "3 undecided", "All decided", or nothing for a
		// report with no items.
		const auto undecided = core::undecided_feedback_items(FeedbackShown).size();
		const auto words     = QString::fromStdString(core::undecided_feedback_words(FeedbackShown));
		FeedbackUndecidedLabel->setText(words);
		FeedbackUndecidedLabel->setVisible(!words.isEmpty());
		// With none left the words are quiet and there is nowhere to go.
		FeedbackUndecidedLabel->setForegroundRole(undecided == 0U ? QPalette::PlaceholderText : QPalette::WindowText);
		FeedbackUndecidedLabel->setAccessibleName(undecided == 0U ? words : tr("%n item(s) with no disposition", nullptr, static_cast<int>(undecided)));
		FeedbackNextUndecidedButton->setVisible(undecided != 0U);
		FeedbackNextUndecidedAction->setEnabled(FeedbackReportShown && undecided != 0U);
		// An item no longer listed is no place to step from.
		if (!FeedbackUndecidedAt.empty() && std::ranges::find(FeedbackShown.Items, FeedbackUndecidedAt, &core::feedback_item::Id) == FeedbackShown.Items.end()) {
			FeedbackUndecidedAt.clear();
		}
	}

	void workbench_window::go_to_next_undecided()
	{
		if (!FeedbackReportShown || FeedbackItems == nullptr || AuthorFeedbackPage == nullptr) {
			return;
		}
		// The core says which; this scrolls to it and moves the keyboard.
		const auto step = core::next_undecided_feedback_item(FeedbackShown, FeedbackUndecidedAt);
		if (!step.Item) {
			return;
		}
		if (!go_to_feedback_item(*step.Item)) {
			return;
		}
		FeedbackUndecidedAt = *step.Item;
		if (step.Wrapped && statusBar() != nullptr) {
			statusBar()->showMessage(tr("Back at the first undecided item."), 4000);
		}
	}

	auto workbench_window::go_to_feedback_item(const std::string& aItem) -> bool
	{
		if (FeedbackItems == nullptr || AuthorFeedbackPage == nullptr) {
			return false;
		}
		QWidget* card = nullptr;
		for (auto* const candidate : FeedbackItems->findChildren<QFrame*>(QStringLiteral("workbenchFeedbackItem"), Qt::FindDirectChildrenOnly)) {
			if (candidate->property("bprFeedbackItem").toString().toStdString() == aItem) {
				card = candidate;
				break;
			}
		}
		if (card == nullptr) {
			return false;
		}
		// The card's top near the list's top, so the item reads from its
		// start; a card near the end goes as far up as the list scrolls.
		if (auto* const scroll = AuthorFeedbackPage->findChild<QScrollArea*>(QStringLiteral("workbenchFeedbackScroll")); scroll != nullptr && scroll->widget() != nullptr) {
			scroll->widget()->layout()->activate();
			auto* const bar = scroll->verticalScrollBar();
			bar->setValue(std::clamp(card->mapTo(scroll->widget(), QPoint{ 0, 0 }).y() - 12, bar->minimum(), bar->maximum()));
		}
		// The keyboard on the item's disposition: Space or Return opens its
		// choices, and the key pressed again goes on to the next.
		if (auto* const choice = card->findChild<QWidget*>(QStringLiteral("workbenchFeedbackDisposition")); choice != nullptr && choice->isEnabled() && choice->isVisibleTo(card)) {
			choice->setFocus(Qt::ShortcutFocusReason);
		} else {
			card->setFocus(Qt::ShortcutFocusReason);
		}
		return true;
	}

	auto workbench_window::feedback_find_bar() const -> source_find_bar* { return FeedbackFind == nullptr ? nullptr : FeedbackFind->bar(); }

	auto workbench_window::feedback_find_shown() const -> bool { return FeedbackFind != nullptr && FeedbackFind->shown(); }

	auto workbench_window::feedback_find_matches() const -> std::size_t { return FeedbackFind == nullptr ? std::size_t{ 0U } : FeedbackFind->match_count(); }

	auto workbench_window::feedback_find_current() const -> std::optional<std::size_t> { return FeedbackFind == nullptr ? std::nullopt : FeedbackFind->current_match(); }

	auto workbench_window::feedback_find_part() const -> QWidget* { return FeedbackFind == nullptr ? nullptr : FeedbackFind->current_part(); }

	auto workbench_window::feedback_find_text() const -> QString { return FeedbackFind == nullptr ? QString{ } : FeedbackFind->current_text(); }

	void workbench_window::set_feedback_reading_limit(const std::optional<std::uint32_t> aLimit)
	{
		// The reports' measure, the interface's pixels at every text zoom:
		// capped, the stretches either side centre each part; uncapped they
		// take nothing and it fills the room.
		FeedbackReadingLimit = aLimit;
		for (auto* const part : FeedbackMeasured) {
			part->setMaximumWidth(aLimit.has_value() ? static_cast<int>(*aLimit) : QWIDGETSIZE_MAX);
			if (auto* const centre = qobject_cast<QBoxLayout*>(part->parentWidget()->layout()); centre != nullptr && centre->count() == 3) {
				centre->setStretch(0, aLimit.has_value() ? 1 : 0);
				centre->setStretch(2, aLimit.has_value() ? 1 : 0);
			}
		}
	}

	void workbench_window::set_feedback_chat_dispatch(std::function<void(core::follow_up_subject)> aOpen)
	{
		FeedbackChatDispatch = std::move(aOpen);
		// Chat stands on each item's card: built again with or without it.
		FeedbackBuilt = false;
		present_author_feedback();
	}

	auto workbench_window::feedback_chat_subject(const std::string& aKey) const -> std::optional<core::follow_up_subject>
	{
		const auto named = core::feedback_chat_item(aKey);
		if (!named || !FeedbackSource || !FeedbackOurs) {
			return std::nullopt;
		}
		const auto item = std::ranges::find(FeedbackShown.Items, *named, &core::feedback_item::Id);
		return item == FeedbackShown.Items.end() ? std::nullopt : core::feedback_chat_subject(*FeedbackSource, *item);
	}

	void workbench_window::chat_feedback(const std::string& aItem)
	{
		if (!FeedbackChatDispatch) {
			return;
		}
		if (auto subject = feedback_chat_subject(core::feedback_chat_key(aItem))) {
			FeedbackChatDispatch(std::move(*subject));
		}
	}

	auto workbench_window::feedback_chat_reply_text(const std::string& aKey) const -> std::optional<std::string>
	{
		const auto named = core::feedback_chat_item(aKey);
		if (!named || !FeedbackSource || !FeedbackOurs) {
			return std::nullopt;
		}
		const auto item = std::ranges::find(FeedbackShown.Items, *named, &core::feedback_item::Id);
		if (item == FeedbackShown.Items.end() || item->Kind == core::feedback_item_kind::failed_check) {
			return std::nullopt;
		}
		// A conversation's unsent reply, as Replies holds it; none is empty.
		const auto found = std::ranges::find_if(RepliesShown.Entries, [&item](const core::reply_view_entry& aEntry) { return "thread:" + aEntry.Thread == item->Id; });
		return found == RepliesShown.Entries.end() ? std::string{ } : found->Body;
	}

	auto workbench_window::draft_feedback_chat_reply(const std::string& aKey, const QString& aText) -> bool
	{
		if (!FeedbackSource || !FeedbackOurs) {
			return false;
		}
		auto reply = core::feedback_chat_reply_of(*FeedbackSource, FeedbackShown, aKey, aText.toStdString());
		if (!reply) {
			return false;
		}
		if (reply->Thread.empty()) {
			// A review's summary is answered in the pull request's comment.
			auto* const composer = ConversationPanel != nullptr ? ConversationPanel->new_comment_editor() : nullptr;
			if (composer == nullptr || composer->isReadOnly()) {
				return false;
			}
			const auto existing = composer->toPlainText();
			composer->setPlainText(existing.trimmed().isEmpty() ? aText : existing + QStringLiteral("\n\n") + aText);
			FeedbackReviewsAnswered.push_back(reply->Item);
			present_feedback_fix_controls();
			return true;
		}
		if (!FeedbackReplyDispatch) {
			return false;
		}
		auto threads = std::vector<std::pair<std::string, std::string>>{ };
		threads.emplace_back(std::move(reply->Thread), std::move(reply->Body));
		// The chat's words take the place of the unsent reply they revise.
		FeedbackReplyDispatch(std::move(threads), true, [this](const std::optional<std::size_t> aMade) {
			statusBar()->showMessage(aMade ? tr("The reply waits unsent in Replies. Nothing is sent.") : tr("The reply could not be kept as a draft. Nothing was sent."), 8000);
			present_feedback_fix_controls();
		});
		return true;
	}

	void workbench_window::reveal_feedback_chat(const std::string& aKey)
	{
		const auto named = core::feedback_chat_item(aKey);
		if (!named || !FeedbackSource || LocalDraft == nullptr) {
			return;
		}
		const auto item  = std::ranges::find(FeedbackShown.Items, *named, &core::feedback_item::Id);
		const auto place = std::ranges::find(FeedbackPlacementsShown, std::string{ *named }, &core::feedback_placement::Item);
		if (item == FeedbackShown.Items.end() || item->Kind != core::feedback_item_kind::conversation || place == FeedbackPlacementsShown.end()
			|| place->State != core::feedback_place_state::placed) {
			return;
		}
		LocalDraft->reveal(FeedbackSource->Threads[item->Source].Path, place->First, place->Last);
	}

	void workbench_window::suggest_feedback(const std::string& aItem)
	{
		if (LocalDraft == nullptr || !FeedbackSource || !FeedbackOurs || !LocalDraft->projection().Draft || LocalDraft->projection().Asking || application::running(FeedbackFixShown)) {
			return;
		}
		// The core says what the ask covers; the host begins its request.
		auto plan = core::plan_feedback_suggestion(FeedbackShown, aItem);
		if (!plan) {
			return;
		}
		if (auto brief = core::brief_feedback_evaluation(*FeedbackSource, FeedbackShown, plan->Items)) {
			LocalDraft->suggest_feedback(std::move(*plan), std::move(*brief));
		}
	}

	void workbench_window::suggest_all_feedback()
	{
		if (LocalDraft == nullptr || !FeedbackSource || !FeedbackOurs || !LocalDraft->projection().Draft || LocalDraft->projection().Asking || application::running(FeedbackFixShown)) {
			return;
		}
		// One request for every open item not decided and not suggested for.
		auto plan = core::plan_feedback_suggestions(FeedbackShown, FeedbackEvaluationShown);
		if (!plan) {
			return;
		}
		if (auto brief = core::brief_feedback_evaluation(*FeedbackSource, FeedbackShown, plan->Items)) {
			LocalDraft->suggest_feedback(std::move(*plan), std::move(*brief));
		}
	}

	void workbench_window::present_feedback_suggestions()
	{
		if (FeedbackAddressAllButton == nullptr || FeedbackItems == nullptr || LocalDraft == nullptr) {
			return;
		}
		const auto& projection = LocalDraft->projection();
		const auto  offered    = FeedbackOurs && FeedbackSource.has_value() && projection.Draft.has_value() && LocalDraft->suggestions_offered();
		const auto  ready      = offered && LocalDraft->feedback_agent_ready();
		const auto  busy       = projection.Asking || application::running(FeedbackFixShown);
		const auto  why        = !ready ? tr("Choose an agent in the status bar to have it suggest an answer.") : QString{ };
		// [[BPR-2639]]. Address all: the items with no decision and no
		// suggestion, as the core plans them. While its own request runs it
		// stays, saying how many items the agent is asked about.
		const auto all  = projection.Suggesting && projection.Suggesting->Scope == core::feedback_suggestion_scope::all;
		const auto plan = offered ? core::plan_feedback_suggestions(FeedbackShown, FeedbackEvaluationShown)
								  : std::expected<core::feedback_suggestion_plan, core::feedback_suggestion_refusal>{ std::unexpected{ core::feedback_suggestion_refusal::nothing_to_ask } };
		FeedbackAddressAllButton->setVisible(offered && (plan.has_value() || all));
		if (offered && (plan.has_value() || all)) {
			const auto asked = all ? projection.Suggesting->Asked.size() : plan->Items.size();
			const auto named = QString::fromUtf8(core::address_all_words.data());
			FeedbackAddressAllButton->setText(!all ? named : asked == 1U ? tr("Addressing 1 item…")
																		 : tr("Addressing %1 items…").arg(asked));
			FeedbackAddressAllButton->setProperty("bprAsking", all);
			FeedbackAddressAllButton->setProperty("bprItems", static_cast<int>(asked));
			FeedbackAddressAllButton->setEnabled(ready && !busy);
			FeedbackAddressAllButton->setAccessibleName(named);
			const auto about = asked == 1U ? tr("One question to the agent about the 1 item you have not decided and it has not suggested an answer for.")
										   : tr("One question to the agent about the %1 items you have not decided and it has not suggested an answer for.").arg(asked);
			FeedbackAddressAllButton->setToolTip(!ready ? why : about + QLatin1Char(' ') + tr("Each item shows its own suggestion and reason; you accept or change each. It changes nothing and sends nothing."));
			FeedbackAddressAllButton->setAccessibleDescription(FeedbackAddressAllButton->toolTip());
			// It starts a run only with an agent to ask.
			if (ready) {
				wear_agent_accent(*FeedbackAddressAllButton, palette());
			} else {
				wear_ordinary_roles(*FeedbackAddressAllButton);
			}
			FeedbackAddressAllButton->updateGeometry();
			FeedbackAddressAllButton->update();
		}
		// Each item's own ask, as the core names it for where the item
		// stands. While the agent is asked about the item it is Stop.
		for (auto* const found : FeedbackItems->findChildren<QToolButton*>(QStringLiteral("workbenchFeedbackItemSuggest"))) {
			auto* const button = static_cast<feedback_parts::suggest_button*>(found);
			const auto  item   = std::ranges::find(FeedbackShown.Items, button->property("bprFeedbackItem").toString().toStdString(), &core::feedback_item::Id);
			if (item == FeedbackShown.Items.end()) {
				continue;
			}
			const auto phase  = core::suggestion_phase_of(FeedbackEvaluationShown, projection.Suggesting, *item);
			const auto asking = phase == core::feedback_suggestion_phase::asking;
			const auto title  = feedback_item_words(item->Id);
			button->set_asking(asking);
			button->setProperty("bprPhase", QString::fromUtf8(core::stable_name(phase).data()));
			button->setEnabled(asking || (ready && !busy));
			button->setAccessibleName(asking ? tr("Stop asking about %1").arg(title) : tr("%1 for %2").arg(QString::fromUtf8(core::suggestion_press_words(phase).data()), title));
			button->setToolTip(asking                                                   ? tr("Stop asking. The suggestions already made stay.")
								   : !ready                                             ? why
								   : phase == core::feedback_suggestion_phase::outdated ? tr("Suggest an answer again: the item changed since the agent's suggestion.")
								   : phase == core::feedback_suggestion_phase::none     ? tr("Suggest an answer with the agent.")
																						: tr("Suggest an answer again with the agent."));
			// The longer account stays for a screen reader; the tooltip is one sentence.
			button->setAccessibleDescription(asking ? button->toolTip()
													: button->toolTip() + QLatin1Char(' ')
													 + tr("The agent reads this item and the candidate and suggests how to resolve it, with its reason. You accept it or choose another; it changes nothing and sends nothing."));
		}
	}

	void workbench_window::present_author_feedback()
	{
		if (AuthorFeedbackPage == nullptr || AuthorTabs == nullptr) {
			return;
		}
		const auto offered = feedback_tab_offered();
		if (!offered) {
			FeedbackHeadShown = { };
			FeedbackBuilt     = false;
			// [[BPR-2634]]. With no associated draft there is no report: its
			// tab closes and the comparison stands again.
			settle_feedback_report_tab();
			// A draft shown again asks again where its conversations are.
			FeedbackAnchorsAsked.clear();
			FeedbackAskedFor = 0U;
			// [[BPR-2653]]. And Workflow has no Feedback row.
			present_author_mode();
			// [[BPR-2663]]. Nor the drawer a Changes session.
			present_change_session();
			present_feedback_product();
			return;
		}
		const auto& draft = *LocalDraft->projection().Draft;
		const auto& local = LocalDraft->local_projection();
		// The worktree as read now; until GitHub's branch is read, what the
		// worktree's verdict said when it was chosen.
		auto head = local.Active ? core::feedback_head_of(local.Status, local.Hosted) : core::feedback_head{ };
		if (head.State == core::feedback_head_state::unobserved && WorktreeShown.Outcome && WorktreeShown.Outcome->Draft == std::optional{ draft.Id } && WorktreeShown.PullRequest) {
			head = core::feedback_head_of(WorktreeShown.Outcome->Relation, WorktreeShown.Outcome->Head, WorktreeShown.PullRequest->Head);
		}
		FeedbackHeadShown = head;
		// [[BPR-2664]]. What that standing lets a fix run do, and its recovery.
		present_feedback_recovery();
		const auto number = draft.Association ? draft.Association->Number : std::uint64_t{ 0U };
		FeedbackHeading->setText(number == 0U ? QString{ } : tr("#%1").arg(number));
		FeedbackHeading->setAccessibleName(number == 0U ? tr("Feedback") : tr("Feedback on pull request #%1").arg(number));
		FeedbackHeading->setToolTip(FeedbackHeading->accessibleName());
		if (const auto title = feedback_report_title(); FeedbackTitle->text() != title) {
			FeedbackTitle->setText(title);
			FeedbackTitle->setAccessibleName(FeedbackHeading->accessibleName());
			// The tab wears the same name.
			present_document_tabs();
		}
		const auto words = feedback_head_words_of(head, QString::fromStdString(draft.Branch), FeedbackUpdateButton->isVisibleTo(AuthorFeedbackPage));
		FeedbackHeadState->setText(words.State);
		FeedbackHeadDetail->setText(author_worktree_wrappable(words.Detail));
		FeedbackHeadDetail->setVisible(!words.Detail.isEmpty());
		// A recovery task in the danger ink, its steps in the words' own;
		// a label is quiet, since nothing is asked.
		auto statePalette = palette();
		auto stateFont    = FeedbackCounts->font();
		if (head.recovery()) {
			statePalette.setColor(QPalette::WindowText, agent_card::danger_red(palette()));
			stateFont.setWeight(QFont::DemiBold);
		}
		FeedbackHeadState->setPalette(statePalette);
		FeedbackHeadState->setFont(stateFont);
		FeedbackHeadState->setForegroundRole(head.recovery() ? QPalette::WindowText : QPalette::PlaceholderText);
		FeedbackHeadDetail->setForegroundRole(head.recovery() ? QPalette::WindowText : QPalette::PlaceholderText);
		present_feedback_items();
		// Feedback's dispositions show on the replies.
		present_replies();
		// [[BPR-2653]]. Workflow's Feedback row says the same in one line,
		// and a recovery task under it.
		present_author_mode();
		// [[BPR-2663]]. The draft's Changes session as it is kept now.
		present_change_session();
		// [[BPR-2664]]. And what the last fix run came to, as the draft keeps it.
		present_feedback_product();
	}

	// --- RFC-BPR-0122 ([[BPR-2106]]): the items ---------------------------------

	namespace {
		[[nodiscard]] auto login_words(const std::string& aLogin) -> QString
		{
			return aLogin.empty() ? workbench_window::tr("Someone") : QStringLiteral("@") + QString::fromStdString(aLogin);
		}

		/// A quiet line of words, wrapped and selectable.
		[[nodiscard]] auto quiet_label(const QString& aText, QWidget* aParent, const QString& aName) -> QLabel*
		{
			auto* const label = new QLabel{ aText, aParent };
			label->setObjectName(aName);
			label->setTextFormat(Qt::PlainText);
			label->setWordWrap(true);
			label->setForegroundRole(QPalette::PlaceholderText);
			return label;
		}

		/// A post's body in a card's column, as tall as its text at whatever
		/// width the column gives it. The height is the layout's own answer
		/// for a width, never a height fixed after the body was resized: the
		/// list's scroll bar narrows every body once the items are laid out,
		/// and the list then has its true height in the same pass.
		class body_host final : public QWidget
		{
		public:
			body_host(markdown_body_view* aBody, QWidget* aParent)
				: QWidget{ aParent }
				, Body{ aBody }
			{
				Body->setParent(this);
				auto policy = QSizePolicy{ QSizePolicy::Ignored, QSizePolicy::Preferred };
				policy.setHeightForWidth(true);
				setSizePolicy(policy);
				Body->set_height_observer([this] { updateGeometry(); });
			}

			[[nodiscard]] auto hasHeightForWidth() const -> bool override { return true; }
			[[nodiscard]] auto heightForWidth(const int aWidth) const -> int override { return Body->heightForWidth(std::max(1, aWidth)); }
			[[nodiscard]] auto sizeHint() const -> QSize override { return { 0, heightForWidth(width() > 16 ? width() : 240) }; }
			[[nodiscard]] auto minimumSizeHint() const -> QSize override { return { 0, 0 }; }

		protected:
			void resizeEvent(QResizeEvent* /*aEvent*/) override { Body->setGeometry(rect()); }

		private:
			markdown_body_view* Body;
		};

		/// A word beside a card's words: a step smaller, in `aInk` when given.
		[[nodiscard]] auto mark_label(const QString& aText, QWidget* aParent, const QString& aName, const QColor& aInk = { }) -> QLabel*
		{
			auto* const mark = new QLabel{ aText, aParent };
			mark->setObjectName(aName);
			mark->setTextFormat(Qt::PlainText);
			auto font = smaller_font(mark->font());
			if (aInk.isValid()) {
				font.setWeight(QFont::DemiBold);
				auto ink = mark->palette();
				ink.setColor(QPalette::WindowText, aInk);
				mark->setPalette(ink);
			} else {
				mark->setForegroundRole(QPalette::PlaceholderText);
			}
			mark->setFont(font);
			return mark;
		}

		/// One comment or summary, as Comments renders it: its body through
		/// the safe Markdown reader, under its author when the card's head
		/// does not already name them.
		void add_post(QVBoxLayout& aColumn, QWidget* aParent, const std::string& aAuthor, const std::string& aBody, const std::string& aIdentity, const bool aNamed)
		{
			if (aNamed) {
				auto* const author = new QLabel{ login_words(aAuthor), aParent };
				author->setObjectName(QStringLiteral("workbenchFeedbackPostAuthor"));
				author->setTextFormat(Qt::PlainText);
				auto font = smaller_font(author->font());
				font.setWeight(QFont::DemiBold);
				author->setFont(font);
				author->setForegroundRole(QPalette::PlaceholderText);
				aColumn.addWidget(author);
			}
			auto* const body = new markdown_body_view{ aParent };
			body->setObjectName(QStringLiteral("workbenchFeedbackPostBody"));
			body->set_in_place(true);
			auto policy = body->sizePolicy();
			policy.setHorizontalPolicy(QSizePolicy::Ignored);
			body->setSizePolicy(policy);
			body->setMinimumWidth(0);
			// In place, as tall as its text at the card's width; the page scrolls.
			auto* const host = new body_host{ body, aParent };
			body->set_body(aBody, "feedback-" + aIdentity);
			aColumn.addWidget(host);
		}

		/// RFC-BPR-0145 ([[BPR-2571]]), [[BPR-2607]]. A selected card is the
		/// drawer's card open where you write: lifted onto the panel with the
		/// blue edge, its face turned to a tick. That is the selection's one
		/// sign.
		void show_feedback_selected(drawer_card& aCard, const bool aSelected)
		{
			aCard.setProperty("bprSelected", aSelected);
			aCard.set_colours({ .Writing = feedback_parts::new_ink(aCard.palette()) });
			aCard.set_state(aSelected ? drawer_card_state::writing : drawer_card_state::closed);
			aCard.setAccessibleDescription(aSelected ? workbench_window::tr("Selected: Iterate… is about it") : QString{ });
			for (auto* const face : aCard.findChildren<QAbstractButton*>(QStringLiteral("workbenchFeedbackSelect"))) {
				const QSignalBlocker quiet{ face };
				face->setChecked(aSelected);
			}
		}

		/// Every item's card on the page.
		[[nodiscard]] auto feedback_cards(const QWidget& aItems) -> std::vector<drawer_card*>
		{
			auto cards = std::vector<drawer_card*>{ };
			for (auto* const card : aItems.findChildren<QFrame*>(QStringLiteral("workbenchFeedbackItem"), Qt::FindDirectChildrenOnly)) {
				cards.push_back(static_cast<drawer_card*>(card));
			}
			return cards;
		}

		/// The rule between two items is not drawn beside a selected card,
		/// whose own edge already parts it from its neighbour.
		void show_feedback_rules(const QWidget& aItems)
		{
			const auto* const column = aItems.layout();
			const auto        lifted = [column](const int aIndex) {
				const auto* const item = aIndex >= 0 && aIndex < column->count() ? column->itemAt(aIndex) : nullptr;
				return item != nullptr && item->widget() != nullptr && item->widget()->property("bprSelected").toBool();
			};
			for (auto index = 0; index < column->count(); ++index) {
				if (auto* const widget = column->itemAt(index)->widget(); widget != nullptr && widget->objectName() == QStringLiteral("workbenchFeedbackRule")) {
					static_cast<feedback_parts::hairline*>(widget)->set_drawn(!lifted(index - 1) && !lifted(index + 1));
				}
			}
		}

		/// A click on a card's own ground selects it, as its face does.
		class feedback_card_selector final : public QObject
		{
		public:
			feedback_card_selector(QObject* aParent, std::function<void(std::string)> aToggle)
				: QObject{ aParent }
				, Toggle{ std::move(aToggle) }
			{ }

		protected:
			auto eventFilter(QObject* aWatched, QEvent* aEvent) -> bool override
			{
				if (aEvent->type() == QEvent::MouseButtonRelease && static_cast<QMouseEvent*>(aEvent)->button() == Qt::LeftButton) {
					Toggle(aWatched->property("bprFeedbackItem").toString().toStdString());
				}
				return false;
			}

		private:
			std::function<void(std::string)> Toggle;
		};

		/// RFC-BPR-0123 ([[BPR-2110]]), [[BPR-2607]]. Each item's own reply,
		/// where it waits: a conversation's unsent reply in words on its
		/// card, a review's in the pull request's comment box.
		/// RFC-BPR-0145 AC06 ([[BPR-2572]]): a reply is marked as the agent's
		/// while its words are the ones the agent drafted, and a redraft of
		/// the latest round is marked as what changed.
		void show_feedback_replies(const QWidget& aItems, const core::replies_view& aReplies, const std::vector<std::string>& aReviews, const core::local_draft* const aDraft)
		{
			for (auto* const block : aItems.findChildren<QWidget*>(QStringLiteral("workbenchFeedbackReply"))) {
				const auto item  = block->property("bprFeedbackItem").toString().toStdString();
				const auto found = std::ranges::find_if(aReplies.Entries, [&item](const core::reply_view_entry& aEntry) { return "thread:" + aEntry.Thread == item; });
				if (found == aReplies.Entries.end()) {
					block->hide();
					continue;
				}
				const auto agent = aDraft != nullptr && core::agent_drafted(*aDraft, item, found->Body);
				if (auto* const lead = block->findChild<QLabel*>(QStringLiteral("workbenchFeedbackReplyLead")); lead != nullptr) {
					lead->setText(agent ? (found->HeldBack ? workbench_window::tr("Drafted by the agent, held back") : workbench_window::tr("Drafted by the agent, unsent"))
										: (found->HeldBack ? workbench_window::tr("Your reply, held back") : workbench_window::tr("Your reply, unsent")));
					lead->setToolTip(agent ? workbench_window::tr("The agent's words until you edit them. Nothing is sent.") : QString{ });
				}
				block->setProperty("bprAgentDrafted", agent);
				if (auto* const changed = block->findChild<QLabel*>(QStringLiteral("workbenchFeedbackReplyChanged")); changed != nullptr) {
					const auto* const drafted = aDraft != nullptr ? core::drafted_reply_of(*aDraft, item) : nullptr;
					changed->setVisible(agent && drafted != nullptr && drafted->Redrafted && drafted->Round == aDraft->FeedbackReplies->Round);
				}
				if (auto* const body = block->findChild<QLabel*>(QStringLiteral("workbenchFeedbackReplyBody")); body != nullptr) {
					const auto words = QString::fromStdString(found->Body).trimmed();
					body->setText(words);
					body->setVisible(!words.isEmpty());
				}
				block->show();
			}
			for (auto* const line : aItems.findChildren<QLabel*>(QStringLiteral("workbenchFeedbackReplyElsewhere"))) {
				line->setVisible(std::ranges::find(aReviews, line->property("bprFeedbackItem").toString().toStdString()) != aReviews.end());
			}
		}

		[[nodiscard]] auto verdict_words(const core::feedback_verdict aVerdict) -> QString
		{
			switch (aVerdict) {
			case core::feedback_verdict::fix:                  return workbench_window::tr("Fix");
			case core::feedback_verdict::reply_only:           return workbench_window::tr("Reply only");
			case core::feedback_verdict::wont_change:          return workbench_window::tr("Won't change");
			case core::feedback_verdict::already_addressed:    return workbench_window::tr("Already addressed");
			case core::feedback_verdict::not_from_this_change: return workbench_window::tr("Not from this change");
			case core::feedback_verdict::needs_your_answer:    return workbench_window::tr("Needs your answer");
			}
			return { };
		}

		/// [[BPR-2607]]. Opens lines of the candidate.
		using open_lines = std::function<void(const core::feedback_code_reference&)>;

		/// The agent's words, able to wrap at the drawer's edge without being
		/// cut where they need not be. A word of up to `whole` characters
		/// stays whole, so `src/parser.cpp:3` goes to the next line as one
		/// piece. A longer one, a path or a long name, may break after a
		/// folder, after a separator once a run is long, and anywhere once a
		/// run is as long as a whole word may be.
		[[nodiscard]] auto wrappable_words(const QString& aWords) -> QString
		{
			constexpr auto whole   = qsizetype{ 20 };
			constexpr auto longRun = qsizetype{ 12 };
			auto           out     = QString{ };
			out.reserve(aWords.size() + aWords.size() / 8);
			auto at = qsizetype{ 0 };
			while (at < aWords.size()) {
				auto end = at;
				while (end < aWords.size() && !aWords[end].isSpace()) {
					++end;
				}
				if (end - at <= whole) {
					out.append(QStringView{ aWords }.mid(at, end - at));
				} else {
					auto run = qsizetype{ 0 };
					for (auto index = at; index < end; ++index) {
						const auto character = aWords[index];
						out.append(character);
						++run;
						const auto folder    = character == QLatin1Char{ '/' };
						const auto separator = character == QLatin1Char{ '_' } || character == QLatin1Char{ '-' } || character == QLatin1Char{ '.' } || character == QLatin1Char{ ':' };
						if ((folder || (separator && run >= longRun) || run >= whole) && index + 1 < end) {
							out.append(QChar{ 0x200B });
							run = 0;
						}
					}
				}
				while (end < aWords.size() && aWords[end].isSpace()) {
					out.append(aWords[end]);
					++end;
				}
				at = end;
			}
			return out;
		}

		/// Runs its action when the widget it watches takes another font.
		class font_follower final : public QObject
		{
		public:
			font_follower(QObject* aParent, std::function<void()> aAct)
				: QObject{ aParent }
				, Act{ std::move(aAct) }
			{ }

		protected:
			auto eventFilter(QObject* /*aWatched*/, QEvent* aEvent) -> bool override
			{
				if (aEvent->type() == QEvent::FontChange) {
					Act();
				}
				return false;
			}

		private:
			std::function<void()> Act;
		};

		/// [[BPR-2607]]. The agent's words as a label, each code reference the
		/// core finds in them (`core::references_in`) a link that opens those
		/// lines of the candidate. A link names its place in the label's own
		/// list, never an address, and nothing else in the words is markup. A
		/// reference is set as the code it names, in the link's ink without
		/// the underline that cut a sentence in two.
		[[nodiscard]] auto linked_words(const QString& aLead, const std::string& aText, const core::local_draft_candidate* aCandidate, QWidget* aParent, const QString& aName,
										const open_lines& aOpen) -> QLabel*
		{
			auto        references = aCandidate == nullptr ? std::vector<core::feedback_text_reference>{ } : core::references_in(aText, *aCandidate);
			auto* const label      = new QLabel{ aParent };
			label->setObjectName(aName);
			label->setWordWrap(true);
			// A label is laid out no narrower than its longest unbroken word,
			// so one long path would widen the drawer.
			const auto words = [](const std::string_view aWords) { return wrappable_words(QString::fromUtf8(aWords.data(), static_cast<qsizetype>(aWords.size()))); };
			if (references.empty()) {
				label->setTextFormat(Qt::PlainText);
				label->setText(aLead + words(aText));
				label->setTextInteractionFlags(Qt::TextSelectableByMouse);
				return label;
			}
			const auto family = bundled_code_font_available() ? bundled_code_font_family() : QFontDatabase::systemFont(QFontDatabase::FixedFont).family();
			// Written at the label's size in effect, and again when that
			// moves ([[BPR-2634]]: Text zoom scales the report). Rich text
			// has no size relative to its label's, so the code's is stated.
			const auto write = [label, aLead, words, family, text = aText, cited = references] {
				const auto whole = std::string_view{ text };
				// Code is set a little smaller than the words it stands in, as it is everywhere a face of even width sits in a sentence.
				const auto points = label->font().pointSizeF() * 0.9;
				const auto size   = points > 0.0 ? QStringLiteral(" font-size: %1pt;").arg(points, 0, 'f', 1) : QString{ };
				auto       html   = aLead.toHtmlEscaped();
				auto       at     = std::size_t{ 0U };
				for (std::size_t index = 0U; index < cited.size(); ++index) {
					const auto& reference = cited[index];
					html += words(whole.substr(at, reference.At - at)).toHtmlEscaped();
					html += QStringLiteral("<a href=\"%1\" style=\"text-decoration: none; font-family: '%3';%4\">%2</a>")
								.arg(index)
								.arg(words(whole.substr(reference.At, reference.Length)).toHtmlEscaped(), family.toHtmlEscaped(), size);
					at = reference.At + reference.Length;
				}
				html += words(whole.substr(at)).toHtmlEscaped();
				html.replace(QLatin1Char('\n'), QStringLiteral("<br>"));
				label->setText(html);
			};
			// A link reads on the window in every palette.
			auto colours = label->palette();
			colours.setColor(QPalette::Link, feedback_parts::link_ink(colours));
			label->setPalette(colours);
			label->setTextFormat(Qt::RichText);
			write();
			label->installEventFilter(new font_follower{ label, write });
			label->setOpenExternalLinks(false);
			label->setTextInteractionFlags(Qt::TextBrowserInteraction);
			label->setProperty("bprCodeReferences", static_cast<int>(references.size()));
			QObject::connect(label, &QLabel::linkActivated, label, [cited = std::move(references), aOpen](const QString& aLink) {
				auto       known = false;
				const auto index = aLink.toULongLong(&known);
				if (known && index < cited.size() && aOpen) {
					aOpen(cited[static_cast<std::size_t>(index)].Lines);
				}
			});
			return label;
		}

		/// The Agent tab's spark, in the agent's accent: whose words follow.
		[[nodiscard]] auto agent_spark(QWidget* aParent, const QColor& aInk) -> QLabel*
		{
			auto* const spark = new QLabel{ aParent };
			spark->setObjectName(QStringLiteral("workbenchFeedbackAgentSpark"));
			auto inked = aParent->palette();
			inked.setColor(QPalette::ButtonText, aInk);
			const auto side = spark->fontMetrics().ascent() + 2;
			spark->setPixmap(drawer_icon(drawer_glyph::agent, inked).pixmap(QSize{ side, side }, aParent->devicePixelRatioF()));
			spark->setFixedSize(side, spark->fontMetrics().height());
			spark->setAttribute(Qt::WA_TransparentForMouseEvents, true);
			return spark;
		}

		/// RFC-BPR-0123 ([[BPR-2108]]). The agent's proposal on an item: what
		/// it proposes, why, its plan for a Fix and the lines it cites; Accept
		/// takes it as the disposition. An item asked about and not answered
		/// says so.
		/// [[BPR-2607]]. Until it is taken it is the agent's, so it stands in
		/// a dashed box in the agent's accent, the one thing on the card
		/// waiting for the author. Taken, it loses its box and stands beside
		/// a rule; one only the author can answer is in the attention amber.
		/// A code reference in the reason or plan opens its lines.
		/// [[BPR-2683]]. Return in the answer's field keeps the answer, as
		/// Return sends Iterate…'s field on the same page: both are one line,
		/// so there is no line to break and Shift+Return keeps it too. The
		/// page stays where it was read and the keyboard stays in the field
		/// (`build_feedback_items` carries both across the rebuild a kept
		/// answer causes). Under a kept answer one quiet line says it is kept
		/// and, while the item has no disposition (`aDecided`), that Implement
		/// passes over the item until it has one.
		void add_proposal(QVBoxLayout& aColumn, QWidget& aCard, const core::feedback_item_evaluation& aState, const QString& aAgent, const bool aAcceptable, const bool aDecided,
						  std::function<void()> aAccept, std::function<void(std::string)> aAnswer, const core::local_draft_candidate* const aCandidate, const open_lines& aOpen)
		{
			if (aState.State == core::feedback_evaluation_state::not_asked) {
				return;
			}
			if (aState.State == core::feedback_evaluation_state::not_evaluated) {
				aColumn.addWidget(quiet_label(workbench_window::tr("Not evaluated: %1 proposed nothing for this item.").arg(aAgent), &aCard, QStringLiteral("workbenchFeedbackNotEvaluated")));
				return;
			}
			const auto& proposal = *aState.Proposal;
			const auto  asks     = proposal.Verdict == core::feedback_verdict::needs_your_answer;
			const auto  look     = aState.Accepted ? feedback_parts::note_look::taken : asks ? feedback_parts::note_look::attention
																							 : feedback_parts::note_look::agent;
			auto* const block    = new feedback_parts::note{ look, &aCard };
			block->setObjectName(QStringLiteral("workbenchFeedbackProposal"));
			block->setProperty("bprVerdict", QString::fromUtf8(core::stable_name(proposal.Verdict).data()));
			auto* const lines = new QVBoxLayout{ block };
			lines->setContentsMargins(0, 0, 0, 0);
			lines->setSpacing(3);
			auto* const head = new QHBoxLayout{ };
			head->setSpacing(6);
			const auto  ink  = asks ? agent_card::warning_ink(aCard.palette()) : agent_accent(aCard.palette());
			auto* const lead = new QLabel{ aState.Accepted ? workbench_window::tr("%1 proposed %2. Accepted.").arg(aAgent, verdict_words(proposal.Verdict))
														   : workbench_window::tr("%1 proposes %2").arg(aAgent, verdict_words(proposal.Verdict)),
										   block };
			lead->setObjectName(QStringLiteral("workbenchFeedbackProposalLead"));
			lead->setTextFormat(Qt::PlainText);
			lead->setWordWrap(true);
			if (aState.Accepted) {
				lead->setForegroundRole(QPalette::PlaceholderText);
			} else {
				auto leadFont = lead->font();
				leadFont.setWeight(QFont::DemiBold);
				lead->setFont(leadFont);
				auto inked = lead->palette();
				inked.setColor(QPalette::WindowText, ink);
				lead->setPalette(inked);
				head->addWidget(agent_spark(block, ink), 0, Qt::AlignTop);
			}
			head->addWidget(lead, 1);
			// RFC-BPR-0145 AC03. What this round changed.
			if (aState.Revised) {
				auto* const changed = mark_label(workbench_window::tr("Changed"), block, QStringLiteral("workbenchFeedbackProposalChanged"), feedback_parts::new_ink(aCard.palette()));
				changed->setToolTip(workbench_window::tr("The agent proposed something else for this item in the round before."));
				head->addWidget(changed, 0, Qt::AlignTop);
			}
			if (!aState.Accepted && aAcceptable) {
				auto* const accept = new quiet_push_button{ workbench_window::tr("Accept"), block };
				accept->setAttribute(Qt::WA_LayoutUsesWidgetRect);
				accept->setObjectName(QStringLiteral("workbenchFeedbackAccept"));
				accept->setToolTip(workbench_window::tr("Take this proposal as your disposition. Nothing is sent to GitHub."));
				QObject::connect(accept, &QPushButton::clicked, block, [taken = std::move(aAccept)] { taken(); });
				head->addWidget(accept, 0, Qt::AlignTop);
			}
			lines->addLayout(head);
			if (!proposal.Reason.empty()) {
				lines->addWidget(linked_words({ }, proposal.Reason, aCandidate, block, QStringLiteral("workbenchFeedbackProposalReason"), aOpen));
			}
			if (!proposal.Plan.empty()) {
				lines->addWidget(linked_words(workbench_window::tr("Plan: "), proposal.Plan, aCandidate, block, QStringLiteral("workbenchFeedbackProposalPlan"), aOpen));
			}
			// RFC-BPR-0145 AC02. Only the author can decide it: a place to answer.
			if (asks) {
				auto* const answer = new QLineEdit{ QString::fromStdString(aState.Answer), block };
				answer->setObjectName(QStringLiteral("workbenchFeedbackAnswer"));
				answer->setAccessibleName(workbench_window::tr("Your answer"));
				answer->setPlaceholderText(workbench_window::tr("Answer in a sentence and press Return, or leave it open"));
				answer->setToolTip(workbench_window::tr("Return keeps your answer with your draft. The agent reads it when it fixes this item or drafts its reply. Nothing is sent to GitHub."));
				answer->setAccessibleDescription(answer->toolTip());
				answer->setMaxLength(static_cast<int>(core::maximum_feedback_answer_bytes / 4U));
				QObject::connect(answer, &QLineEdit::editingFinished, block, [answer, was = aState.Answer, give = std::move(aAnswer)] {
					if (const auto text = answer->text().trimmed().toStdString(); text != was) {
						give(text);
					}
				});
				lines->addWidget(answer);
				if (!aState.Answer.empty()) {
					lines->addWidget(quiet_label(aDecided ? workbench_window::tr("Answer kept. The agent reads it when it fixes this item or drafts its reply.")
														  : workbench_window::tr("Answer kept. This item still has no disposition: choose one in its top right corner, and Implement acts on it."),
												 block, QStringLiteral("workbenchFeedbackAnswerKept")));
				}
			}
			if (!aState.Current) {
				lines->addWidget(quiet_label(workbench_window::tr("Someone commented since this was proposed."), block, QStringLiteral("workbenchFeedbackProposalStale")));
			}
			aColumn.addWidget(block);
		}

		/// RFC-BPR-0123 ([[BPR-2110]]), [[BPR-2607]]. Where an item's reply
		/// shows once one is drafted (`show_feedback_replies`): the author's
		/// own words, not yet sent, so in the dashed box a draft comment
		/// wears; Edit opens them among every unsent reply. A review's reply
		/// is not here to read: one line says it is in the comment box.
		void add_reply_place(QVBoxLayout& aColumn, QWidget& aCard, const core::feedback_item& aItem, std::function<void()> aOpen)
		{
			const auto id = QString::fromStdString(aItem.Id);
			if (aItem.Kind == core::feedback_item_kind::review) {
				auto* const line = quiet_label(workbench_window::tr("Your reply is in the pull request's comment box, unsent."), &aCard, QStringLiteral("workbenchFeedbackReplyElsewhere"));
				line->setProperty("bprFeedbackItem", id);
				aColumn.addWidget(line);
				line->hide();
				return;
			}
			if (aItem.Kind != core::feedback_item_kind::conversation) {
				return;
			}
			auto* const block = new feedback_parts::note{ feedback_parts::note_look::unsent, &aCard };
			block->setObjectName(QStringLiteral("workbenchFeedbackReply"));
			block->setProperty("bprFeedbackItem", id);
			auto* const lines = new QVBoxLayout{ block };
			lines->setContentsMargins(0, 0, 0, 0);
			lines->setSpacing(3);
			auto* const head = new QHBoxLayout{ };
			head->setSpacing(6);
			auto* const lead = mark_label(workbench_window::tr("Your reply, unsent"), block, QStringLiteral("workbenchFeedbackReplyLead"));
			auto        font = lead->font();
			font.setWeight(QFont::DemiBold);
			lead->setFont(font);
			lead->setWordWrap(true);
			head->addWidget(lead, 1);
			// RFC-BPR-0145 AC05 ([[BPR-2572]]). Redrafted in the latest round.
			auto* const changed = mark_label(workbench_window::tr("Changed"), block, QStringLiteral("workbenchFeedbackReplyChanged"), feedback_parts::new_ink(aCard.palette()));
			changed->setToolTip(workbench_window::tr("The agent drafted this reply again in the last round."));
			changed->hide();
			head->addWidget(changed, 0, Qt::AlignTop);
			auto* const edit = new quiet_push_button{ workbench_window::tr("Edit"), block };
			edit->setAttribute(Qt::WA_LayoutUsesWidgetRect);
			edit->setObjectName(QStringLiteral("workbenchFeedbackReplyOpen"));
			edit->setAccessibleName(workbench_window::tr("Edit this reply in Replies"));
			edit->setToolTip(workbench_window::tr("Read and edit it with every unsent reply on this pull request. Nothing is sent."));
			QObject::connect(edit, &QPushButton::clicked, block, [open = std::move(aOpen)] { open(); });
			head->addWidget(edit, 0, Qt::AlignTop);
			lines->addLayout(head);
			auto* const body = new QLabel{ block };
			body->setObjectName(QStringLiteral("workbenchFeedbackReplyBody"));
			body->setTextFormat(Qt::PlainText);
			body->setWordWrap(true);
			body->setTextInteractionFlags(Qt::TextSelectableByMouse);
			lines->addWidget(body);
			aColumn.addWidget(block);
			block->hide();
		}

		/// The reviewer's lines, set as code.
		[[nodiscard]] auto reviewer_lines(const std::string& aLines, QWidget* aParent) -> QLabel*
		{
			auto* const lines = new QLabel{ QString::fromStdString(aLines).trimmed(), aParent };
			lines->setObjectName(QStringLiteral("workbenchFeedbackReviewerLines"));
			lines->setTextFormat(Qt::PlainText);
			lines->setTextInteractionFlags(Qt::TextSelectableByMouse);
			lines->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
			lines->setAutoFillBackground(true);
			lines->setBackgroundRole(QPalette::AlternateBase);
			lines->setContentsMargins(8, 4, 8, 4);
			lines->setWordWrap(true);
			return lines;
		}
	} // namespace

	void workbench_window::set_feedback_source(std::optional<core::feedback_source> aSource)
	{
		if (FeedbackSource == aSource) {
			return;
		}
		FeedbackSource = std::move(aSource);
		present_address_feedback_offer();
		present_author_feedback();
	}

	void workbench_window::present_feedback_items()
	{
		const auto& draft  = *LocalDraft->projection().Draft;
		const auto* latest = core::latest_candidate(draft);
		// The read is this draft's pull request's, or Feedback claims nothing.
		const auto ours = FeedbackSource && draft.Association && core::feedback_belongs_to(*FeedbackSource, *draft.Association);
		auto       list = ours ? core::select_feedback_items(*FeedbackSource, draft.Feedback) : core::feedback_list{ };
		// RFC-BPR-0124 AC06 ([[BPR-2112]]). An item whose reply the response
		// posted is Done until the reviewer comments again.
		if (ours) {
			list = core::apply_feedback_response(std::move(list), draft);
		}
		// Where the conversations are on the latest candidate: asked once per
		// question and candidate; the answer comes back through the projection.
		auto anchors = std::vector<core::feedback_item_anchor>{ };
		if (ours) {
			for (const auto& item : list.Items) {
				if (item.Kind == core::feedback_item_kind::conversation) {
					if (auto anchor = core::feedback_item_anchor_of(FeedbackSource->Threads[item.Source], FeedbackSource->Head)) {
						anchors.push_back(std::move(*anchor));
					}
				}
			}
		}
		const auto ordinal = latest == nullptr ? std::uint64_t{ 0U } : latest->Ordinal;
		if (!anchors.empty() && (anchors != FeedbackAnchorsAsked || ordinal != FeedbackAskedFor)) {
			FeedbackAnchorsAsked = anchors;
			FeedbackAskedFor     = ordinal;
			LocalDraft->place_feedback(anchors);
		}
		auto placements = std::vector<core::feedback_placement>{ };
		for (const auto& placement : LocalDraft->projection().FeedbackPlacements) {
			if (placement.Candidate == ordinal) {
				placements.push_back(placement);
			}
		}
		if (!ours) {
			FeedbackCounts->setText(tr("The pull request's conversations show here once it has been read. Open it from Home or its link to read them."));
		} else if (!list.ThreadsRead) {
			FeedbackCounts->setText(tr("GitHub did not give this read the review conversations; reviews and checks are listed."));
		} else {
			// One line, and only what there is: a count of none is not said.
			auto counts = QStringList{ };
			if (!list.Items.empty()) {
				counts.append(tr("%1 to answer").arg(list.Items.size()));
			}
			if (!list.Awaiting.empty()) {
				counts.append(tr("%1 waiting on the reviewer").arg(list.Awaiting.size()));
			}
			if (!list.Done.empty()) {
				counts.append(tr("%1 done").arg(list.Done.size()));
			}
			if (list.Resolved != 0U) {
				counts.append(tr("%1 resolved").arg(list.Resolved));
			}
			FeedbackCounts->setText(counts.isEmpty() ? tr("Nothing to answer.") : counts.join(QStringLiteral(", ")) + QStringLiteral("."));
		}
		// [[BPR-2607]]. A card's face selects while an agent can be asked.
		const auto selectable = ours && LocalDraft->evaluation_offered();
		const auto changed    = !FeedbackBuilt || list != FeedbackShown || placements != FeedbackPlacementsShown || draft.Evaluation != FeedbackEvaluationShown
			|| selectable != FeedbackSelectable || draft.FeedbackFix != FeedbackFixRecordShown;
		FeedbackShown           = std::move(list);
		FeedbackPlacementsShown = std::move(placements);
		FeedbackEvaluationShown = draft.Evaluation;
		FeedbackSelectable      = selectable;
		FeedbackFixRecordShown  = draft.FeedbackFix;
		// Selections of items no longer listed are dropped.
		std::erase_if(FeedbackSelected, [this](const std::string& aItem) { return std::ranges::find(FeedbackShown.Items, aItem, &core::feedback_item::Id) == FeedbackShown.Items.end(); });
		present_feedback_evaluation(ours);
		if (changed) {
			FeedbackBuilt = true;
			build_feedback_items(FeedbackShown);
			// [[BPR-2643]]. Find looks again in the cards just built.
			if (FeedbackFind != nullptr) {
				FeedbackFind->page_changed();
			}
		}
		present_feedback_undecided();
		// RFC-BPR-0145 AC01. A press from Home, the header or the menu, now
		// that its items are read: Evaluate feedback starts, or nothing does.
		if (FeedbackEvaluationWanted && ours) {
			if (!core::feedback_belongs_to(*FeedbackSource, *FeedbackEvaluationWanted) || FeedbackEvaluationWanted->HeadRef != draft.Association->HeadRef) {
				FeedbackEvaluationWanted.reset();
			} else if (FeedbackHeadShown.State != core::feedback_head_state::unobserved) {
				FeedbackEvaluationWanted.reset();
				if (FeedbackHeadShown.accepted()) {
					press_address_feedback(false);
				}
			}
		}
	}

	void workbench_window::present_feedback_evaluation(const bool aOurs)
	{
		if (FeedbackStages == nullptr) {
			return;
		}
		const auto& projection = LocalDraft->projection();
		const auto  evaluating = projection.Asking && projection.AskingThread == core::local_feedback_thread;
		present_feedback_stage(aOurs);
		if (aOurs && !evaluating && FeedbackSource && projection.PreparedFeedback) {
			FeedbackPrepared->present(*projection.PreparedFeedback, FeedbackSource->Head);
		} else {
			FeedbackPrepared->hide();
		}
		// What the evaluation did: proposed, not evaluated, accepted.
		auto words = QString{ };
		if (evaluating) {
			words = tr("The agent is evaluating the feedback…");
		} else if (aOurs && FeedbackEvaluationShown) {
			auto proposed = 0;
			auto missing  = 0;
			auto stale    = 0;
			for (const auto& item : FeedbackShown.Items) {
				const auto state = core::evaluation_of(FeedbackEvaluationShown, item);
				proposed += state.State == core::feedback_evaluation_state::proposed ? 1 : 0;
				missing += state.State == core::feedback_evaluation_state::not_evaluated ? 1 : 0;
				stale += state.State != core::feedback_evaluation_state::not_asked && !state.Current ? 1 : 0;
			}
			const auto name = QString::fromStdString(FeedbackEvaluationShown->AgentName.empty() ? std::string{ "The agent" } : FeedbackEvaluationShown->AgentName);
			words           = proposed == 0 ? tr("%1 proposed no disposition.").arg(name)
				: proposed == 1             ? tr("%1 proposed a disposition for 1 item.").arg(name)
											: tr("%1 proposed a disposition for %2 items.").arg(name).arg(proposed);
			if (missing != 0) {
				words += QStringLiteral(" ") + tr("%n not evaluated.", nullptr, missing);
			}
			if (stale != 0) {
				words += QStringLiteral(" ") + tr("%n changed since.", nullptr, stale);
			}
		} else if (!projection.AskFailure.empty() && aOurs) {
			words = QString::fromStdString(projection.AskFailure);
		}
		FeedbackEvaluationLine->setText(words);
		FeedbackEvaluationLine->setVisible(!words.isEmpty());
		const auto all = aOurs && !evaluating ? core::accept_all_candidates(FeedbackEvaluationShown, FeedbackShown).size() : std::size_t{ 0U };
		FeedbackAcceptAllButton->setText(tr("Accept all (%1)").arg(all));
		FeedbackAcceptAllButton->setVisible(all != 0U);
		present_feedback_fix_controls();
	}

	void workbench_window::observe_babysat_feedback(const bool aRunning)
	{
		const auto& source = *FeedbackSource;
		const auto& pulls  = Babysitting.State.PullRequests;
		const auto  pull   = std::ranges::find_if(pulls, [&](const auto& aPull) {
			const auto& ref = aPull.Ref;
			return !aPull.EndedAt && aPull.Role == core::babysat_role::authored && core::same_login(ref.Host, source.Host)
				&& core::same_login(ref.Account, source.Viewer) && core::same_login(ref.Repository, source.Repository) && ref.Number == static_cast<std::int64_t>(source.Number);
		});
		if (pull == pulls.end()) {
			LastWorkflow.reset();
			return;
		}
		auto seen = core::babysat_workflow{ .Ref = pull->Ref, .Head = source.Head, .Running = aRunning };
		switch (FeedbackStageShown) {
		case core::feedback_stage::feedback: break;
		case core::feedback_stage::proposal:
			seen.Response.Stage = core::babysat_response_stage::proposal_ready;
			if (FeedbackEvaluationShown) {
				seen.Response.Questions = static_cast<std::uint32_t>(std::ranges::count(FeedbackEvaluationShown->Proposals, core::feedback_verdict::needs_your_answer, &core::feedback_proposal::Verdict));
			}
			break;
		case core::feedback_stage::changes_and_replies:
			seen.Response.Stage   = core::babysat_response_stage::result_ready;
			seen.Response.Files   = FeedbackFixRecordShown ? static_cast<std::uint32_t>(FeedbackFixRecordShown->Observed.Paths.size()) : 0U;
			seen.Response.Replies = static_cast<std::uint32_t>(RepliesShown.Entries.size());
			break;
		case core::feedback_stage::published: seen.Response.Stage = core::babysat_response_stage::published; break;
		}
		if (LastWorkflow == seen) {
			return;
		}
		LastWorkflow       = seen;
		const auto looking = isActiveWindow() && !isMinimized() && !showing_home() && LocalDraftShown;
		// Keep both sides of a short run in FIFO order, outside projection.
		QTimer::singleShot(0, this, [this, seen, looking, started = pull->StartedAt] {
			const auto& all   = Babysitting.State.PullRequests;
			const auto  found = std::ranges::find(all, seen.Ref, &core::babysat_pull_request::Ref);
			if (BabysittingDispatch && found != all.end() && !found->EndedAt && found->StartedAt == started) {
				static_cast<void>(BabysittingDispatch(application::babysitting_intent{
					.Gesture = application::babysitting_gesture::workflow, .Ref = seen.Ref, .Workflow = seen, .Looking = looking }));
			}
		});
	}

	void workbench_window::present_feedback_stage(const bool aOurs)
	{
		FeedbackOurs           = aOurs;
		const auto& projection = LocalDraft->projection();
		const auto  evaluating = (projection.Asking && projection.AskingThread == core::local_feedback_thread) || application::running(FeedbackFixShown);
		const auto  current    = aOurs && core::evaluation_current(FeedbackEvaluationShown, FeedbackShown);
		const auto& local      = LocalDraft->local_projection();
		const auto  unpushed   = local.Push.State == core::local_push_state::ahead || FeedbackHeadShown.State == core::feedback_head_state::ahead;
		// The stage, from what exists ([[BPR-2571]]); nothing here is a mode.
		// [[BPR-2607]]. A fix the run reports is a change before any reply is drafted.
		const auto fixed  = aOurs && projection.Draft && core::fix_reported(projection.Draft->FeedbackFix, FeedbackShown);
		const auto manual = aOurs && projection.Draft && feedback_manual_files() && !core::feedback_fix_candidates(FeedbackShown).empty() && (!local.Status.Staged.empty() || !local.Status.Unstaged.empty());
		// RFC-BPR-0124 ([[BPR-2112]]). A response published, with nothing come since.
		const auto published = aOurs && FeedbackResponse && core::response_standing_of(*FeedbackResponse) == core::response_standing::published;
		FeedbackStageShown   = core::decide_feedback_stage(
			{ .Evaluated = current, .Unpushed = unpushed, .Fixed = fixed, .ManualChanges = manual, .UnsentReplies = aOurs ? RepliesShown.Entries.size() : std::size_t{ 0U }, .Published = published });
		if (aOurs && FeedbackSource && BabysittingDispatch) {
			// The run has answered before the draft store has accepted
			// its replies. Keep that interval in the same operation.
			const auto delivering = projection.DraftedRepliesRun != 0U && projection.DraftedRepliesRun != DeliveredFeedbackRun;
			observe_babysat_feedback(delivering || evaluating || FeedbackImplementPending.has_value() || FeedbackRedraftPending.has_value());
		}
		// The rail shows where the stage is among the four; its name is said
		// once, beside it, and the others in its tooltip.
		const auto stages = { core::feedback_stage::feedback, core::feedback_stage::proposal, core::feedback_stage::changes_and_replies, core::feedback_stage::published };
		auto       named  = QStringList{ };
		for (const auto stage : stages) {
			const auto words = QString::fromUtf8(core::stage_words(stage).data());
			named.append(stage == FeedbackStageShown ? tr("%1 (here)").arg(words) : stage < FeedbackStageShown ? tr("%1 (done)").arg(words)
																											   : words);
		}
		static_cast<feedback_parts::stage_rail*>(FeedbackStageRail)->set_stage(static_cast<int>(FeedbackStageShown), static_cast<int>(stages.size()));
		FeedbackStages->setText(QString::fromUtf8(core::stage_words(FeedbackStageShown).data()));
		FeedbackStages->setAccessibleName(tr("Stage: %1").arg(QString::fromUtf8(core::stage_words(FeedbackStageShown).data())));
		FeedbackStages->setToolTip(named.join(QStringLiteral(", ")) + QStringLiteral("."));
		FeedbackStages->setVisible(aOurs);
		FeedbackStageRail->setVisible(aOurs);
		FeedbackStageRail->setToolTip(FeedbackStages->toolTip());

		// The stage's decision; while the agent works, only Stop.
		const auto agent    = LocalDraft->feedback_agent_ready();
		const auto items    = !FeedbackShown.Items.empty();
		const auto press    = core::decide_feedback_press(FeedbackStageShown, current, agent, items, false);
		const auto atFirst  = aOurs && !evaluating && FeedbackStageShown == core::feedback_stage::feedback;
		const auto proposal = aOurs && !evaluating && FeedbackStageShown == core::feedback_stage::proposal;
		FeedbackStopButton->setVisible(aOurs && evaluating);
		FeedbackAddressButton->setVisible(atFirst);
		FeedbackAddressButton->setText(QString::fromUtf8(core::feedback_workflow_words(FeedbackShown).data()));
		FeedbackAddressButton->setEnabled(items && !projection.Asking);
		if (press == core::feedback_press::evaluate) {
			wear_agent_accent(*FeedbackAddressButton, palette());
			// [[BPR-2607]]. With items selected, it evaluates those alone.
			if (!FeedbackSelected.empty()) {
				FeedbackAddressButton->setText(tr("Evaluate %n selected", nullptr, static_cast<int>(FeedbackSelected.size())));
			}
			FeedbackAddressButton->setToolTip(FeedbackSelected.empty()
												  ? tr("The agent reads each item and the candidate and proposes what to do about it. It changes nothing and sends nothing. Select items to "
													   "evaluate only those.")
												  : tr("The agent reads the items you selected and the candidate and proposes what to do about each. It changes nothing and sends nothing."));
		} else {
			wear_ordinary_roles(*FeedbackAddressButton);
			FeedbackAddressButton->setToolTip(!agent ? tr("No agent is set up: decide each item yourself. Choose an agent in the status bar to have one propose.")
													 : tr("Decide each item yourself."));
		}
		FeedbackWithoutAgentAction->setEnabled(items);
		// RFC-BPR-0145 AC05 ([[BPR-2572]]). On the result, Iterate… is a further
		// turn of the Changes session over the changes already there.
		const auto result = aOurs && !evaluating && FeedbackStageShown == core::feedback_stage::changes_and_replies && LocalDraft->feedback_fix_offered()
			&& projection.Draft && projection.Draft->FeedbackFix.has_value();
		const auto iterating = proposal || result;
		FeedbackIterateButton->setVisible(iterating);
		FeedbackIterateButton->setEnabled(result ? FeedbackFixAvailable && !projection.Asking : agent && !projection.Asking);
		FeedbackIterateButton->setToolTip(result      ? (FeedbackFixAvailable ? tr("Say what to change, about the whole result or the items you selected. The agent changes your worktree "
																				   "again on top of what is there and redrafts the replies it affected. Files and replies you edited "
																				   "stay as you left them unless you select their items.")
																			  : FeedbackFixWhy)
											  : agent ? tr("Say what to change, about the whole proposal or the items you selected. The agent revises it; nothing else changes.")
													  : tr("Choose an agent in the status bar to iterate on the proposal."));
		FeedbackIterateField->setAccessibleName(result ? tr("What to change in the result") : tr("What to change in the proposal"));
		FeedbackIterateField->setPlaceholderText(result ? tr("Say what to change in the result") : tr("Say what to change in the proposal"));
		FeedbackImplementButton->setVisible(proposal);
		// RFC-BPR-0145 AC04 ([[BPR-2109]]). The proposal as shown, accepted,
		// then one fix run over the items to fix. No question between.
		// [[BPR-2683]]. Whether it may be pressed is the core's, with its reason.
		present_feedback_implement();
		present_feedback_response();
		if (!iterating && FeedbackIterateRow->isVisible()) {
			FeedbackIterateRow->hide();
		}
		const auto selected = static_cast<int>(FeedbackSelected.size());
		FeedbackIterateAbout->setText(selected == 0       ? (result ? tr("About the whole result. Return sends it; select an item to make it about that item, its files and its reply.")
																	: tr("About the whole proposal. Return sends it; select an item to make it about that item."))
										  : selected == 1 ? tr("About the 1 selected item. Return sends it.")
														  : tr("About the %1 selected items. Return sends it.").arg(selected));
		// [[BPR-2653]]. Workflow's Feedback row follows the stage.
		present_author_mode();
	}

	void workbench_window::present_feedback_implement()
	{
		if (FeedbackImplementButton == nullptr || FeedbackImplementWhyRow == nullptr || LocalDraft == nullptr) {
			return;
		}
		// [[BPR-2683]]. The core decides Implement from the items, the
		// evaluation and what the host says of a run; this only shows it.
		FeedbackImplementShown = core::decide_feedback_implement(FeedbackShown, FeedbackEvaluationShown, feedback_answered(),
																 { .Asking       = LocalDraft->projection().Asking,
																   .RepliesReady = LocalDraft->feedback_replies_offered() && LocalDraft->feedback_agent_ready(),
																   .FixOffered   = LocalDraft->feedback_fix_offered(),
																   .RunAvailable = FeedbackFixHostAvailable,
																   .RunWhy       = FeedbackFixHostWhy.toStdString(),
																   .Recovery     = FeedbackRecoveryShown });
		const auto& decided    = FeedbackImplementShown;
		const auto  why        = QString::fromStdString(decided.Why);
		FeedbackImplementButton->setEnabled(decided.enabled());
		FeedbackImplementButton->setToolTip(decided.enabled() ? QString::fromStdString(core::feedback_implement_press_words(decided)) : why);
		FeedbackImplementButton->setAccessibleDescription(FeedbackImplementButton->toolTip());
		// A press that starts the agent wears its accent.
		if (!decided.Fixes.empty() || !decided.Replies.empty()) {
			wear_agent_accent(*FeedbackImplementButton, palette());
		} else {
			wear_ordinary_roles(*FeedbackImplementButton);
		}
		// Never a disabled Implement with no reason beside it: the line stands
		// whenever the button does and may not be pressed.
		const auto held = !FeedbackImplementButton->isHidden() && !decided.enabled();
		auto       said = why;
		if (held && !decided.Blocking.empty()) {
			// The items in the way, by name: the first three, then how many more.
			constexpr auto named = std::size_t{ 3U };
			auto           names = QStringList{ };
			for (std::size_t index = 0U; index < decided.Blocking.size() && index < named; ++index) {
				names.append(feedback_item_words(decided.Blocking[index]));
			}
			const auto more = decided.Blocking.size() > named ? static_cast<int>(decided.Blocking.size() - named) : 0;
			said += QStringLiteral(" ") + (more == 0 ? tr("Undecided: %1.").arg(names.join(QStringLiteral("; "))) : tr("Undecided: %1 and %2 more.").arg(names.join(QStringLiteral("; "))).arg(more));
		}
		// A long path may break; a login is not parted from its @.
		FeedbackImplementWhy->setText(author_worktree_wrappable(said).replace(QStringLiteral("@\u200B"), QStringLiteral("@")));
		auto ink = palette();
		ink.setColor(QPalette::WindowText, agent_card::warning_ink(palette()));
		FeedbackImplementWhy->setPalette(ink);
		// The line's one action: the way to the items, or the report's own
		// Fetch and Update where that is the recovery and can run here.
		const auto action  = decided.Action;
		const auto offered = action == core::feedback_implement_action::show_items || (action == core::feedback_implement_action::fetch_and_update && FeedbackUpdatePossible);
		FeedbackImplementGo->setText(QString::fromStdString(core::feedback_implement_action_words(decided)));
		FeedbackImplementGo->setVisible(held && offered);
		FeedbackImplementGo->setEnabled(action != core::feedback_implement_action::fetch_and_update || FeedbackRecoveryShown.Offered);
		FeedbackImplementGo->setToolTip(action == core::feedback_implement_action::show_items
											? tr("Scroll to the first item with no disposition and put the keyboard on its disposition.")
											: action == core::feedback_implement_action::fetch_and_update ? FeedbackUpdateButton->toolTip()
																										  : QString{ });
		FeedbackImplementGo->setAccessibleDescription(FeedbackImplementGo->toolTip());
		FeedbackImplementWhyRow->setVisible(held);
	}

	void workbench_window::press_address_feedback(const bool aWithoutAgent)
	{
		if (LocalDraft == nullptr || !FeedbackSource) {
			return;
		}
		const auto& projection = LocalDraft->projection();
		if (projection.Asking) {
			return;
		}
		const auto current = core::evaluation_current(FeedbackEvaluationShown, FeedbackShown);
		const auto agent   = LocalDraft->feedback_agent_ready();
		if (core::decide_feedback_press(FeedbackStageShown, current, agent, !FeedbackShown.Items.empty(), aWithoutAgent) != core::feedback_press::evaluate) {
			return;
		}
		// RFC-BPR-0123 AC01 ([[BPR-2607]]): the selected items, or every open one.
		if (auto brief = core::brief_feedback_evaluation(*FeedbackSource, FeedbackShown, FeedbackSelected)) {
			// As Iterate… does, the selection was for this press.
			FeedbackSelected.clear();
			for (auto* const card : feedback_cards(*FeedbackItems)) {
				show_feedback_selected(*card, false);
			}
			show_feedback_rules(*FeedbackItems);
			LocalDraft->evaluate_feedback(std::move(*brief));
		}
	}

	void workbench_window::send_feedback_iteration()
	{
		if (FeedbackStageShown == core::feedback_stage::changes_and_replies) {
			iterate_feedback_result();
			return;
		}
		if (LocalDraft == nullptr || !FeedbackSource || !FeedbackEvaluationShown || LocalDraft->projection().Asking) {
			return;
		}
		auto brief = core::brief_feedback_iteration(*FeedbackSource, FeedbackShown, *FeedbackEvaluationShown, FeedbackIterateField->text().toStdString(), FeedbackSelected);
		if (!brief) {
			return;
		}
		FeedbackIterateField->clear();
		FeedbackIterateRow->hide();
		FeedbackSelected.clear();
		LocalDraft->evaluate_feedback(std::move(*brief));
	}

	void workbench_window::toggle_feedback_selection(const std::string& aItem)
	{
		if (std::ranges::find(FeedbackShown.Items, aItem, &core::feedback_item::Id) == FeedbackShown.Items.end()) {
			return;
		}
		if (const auto found = std::ranges::find(FeedbackSelected, aItem); found != FeedbackSelected.end()) {
			FeedbackSelected.erase(found);
		} else {
			FeedbackSelected.push_back(aItem);
		}
		for (auto* const card : feedback_cards(*FeedbackItems)) {
			show_feedback_selected(*card, std::ranges::find(FeedbackSelected, card->property("bprFeedbackItem").toString().toStdString()) != FeedbackSelected.end());
		}
		show_feedback_rules(*FeedbackItems);
		present_feedback_stage(FeedbackOurs);
	}

	void workbench_window::build_feedback_items(const core::feedback_list& aList)
	{
		auto* const column = static_cast<QVBoxLayout*>(FeedbackItems->layout());
		// [[BPR-2683]], RFC-BPR-0136. What I hold on the page goes across the
		// rebuild: where the item I am in stands, which of its controls has
		// the keyboard, and an answer being typed (its words, cursor and
		// selection). The owner, 2026-12-18, of Return in an answer's field:
		// "it scrolled me back to the top which was annoying". The field that
		// had the keyboard was deleted with its card, the keyboard went on to
		// the next control in the window, and the list scrolled to show it.
		auto* const scroll   = AuthorFeedbackPage != nullptr ? AuthorFeedbackPage->findChild<QScrollArea*>(QStringLiteral("workbenchFeedbackScroll")) : nullptr;
		auto        heldItem = QString{ };
		auto        heldName = QString{ };
		auto        heldLine = std::optional<detail::held_line>{ };
		if (auto* const focused = QApplication::focusWidget(); focused != nullptr && FeedbackItems->isAncestorOf(focused)) {
			for (const auto* above = focused; above != nullptr && above != FeedbackItems; above = above->parentWidget()) {
				if (above->objectName() == QStringLiteral("workbenchFeedbackItem")) {
					heldItem = above->property("bprFeedbackItem").toString();
					break;
				}
			}
			heldName = focused->objectName();
			heldLine = detail::hold_line(qobject_cast<QLineEdit*>(focused));
			// An answer being typed is not committed by the rebuild: its field
			// goes quiet before it loses the keyboard. And the keyboard leaves
			// here, so hiding the card does not hand it to another control.
			const auto quiet = QSignalBlocker{ focused };
			focused->clearFocus();
		}
		for (auto* const editor : FeedbackItems->findChildren<QLineEdit*>(QStringLiteral("workbenchFeedbackAnswer"))) {
			editor->blockSignals(true);
		}
		// The place is an item's, not a number: the card I am in stays where
		// it stood on the page, though a card above it comes back taller or
		// shorter and the rebuilt cards take several turns to lay out. With
		// the keyboard in no item the bar is left alone, as before.
		if (scroll != nullptr && FeedbackPlace == nullptr) {
			FeedbackPlace = new detail::kept_scroll_place{ *scroll, *FeedbackItems, [this](const QString& aItem) -> QWidget* {
															  for (auto* const card : feedback_cards(*FeedbackItems)) {
																  if (card->property("bprFeedbackItem").toString() == aItem) {
																	  return card;
																  }
															  }
															  return nullptr;
														  } };
		}
		if (FeedbackPlace != nullptr) {
			if (heldItem.isEmpty()) {
				FeedbackPlace->drop();
			} else {
				FeedbackPlace->hold(heldItem);
			}
		}
		const auto restore = [this, heldItem, heldName, heldLine] {
			QWidget* target = nullptr;
			if (!heldItem.isEmpty() && !heldName.isEmpty()) {
				for (auto* const card : feedback_cards(*FeedbackItems)) {
					if (card->property("bprFeedbackItem").toString() == heldItem) {
						target = card->findChild<QWidget*>(heldName);
						break;
					}
				}
			}
			if (target == nullptr) {
				return;
			}
			auto* const line = qobject_cast<QLineEdit*>(target);
			if (line != nullptr && heldLine) {
				detail::restore_line(*line, *heldLine);
			} else {
				target->setFocus(Qt::OtherFocusReason);
			}
			// Once the rebuilt card is shown: the keyboard is given again if
			// it did not stay with a control that was not shown yet.
			QTimer::singleShot(0, target, [target, line, heldLine] {
				if (!target->isVisible() || target->hasFocus() || QApplication::focusWidget() != nullptr) {
					return;
				}
				target->setFocus(Qt::OtherFocusReason);
				if (line != nullptr && heldLine) {
					if (heldLine->Anchor != heldLine->Cursor) {
						line->setSelection(heldLine->Anchor, heldLine->Cursor - heldLine->Anchor);
					} else {
						line->setCursorPosition(heldLine->Cursor);
					}
				}
			});
		};
		while (auto* const item = column->takeAt(0)) {
			if (auto* const widget = item->widget(); widget != nullptr) {
				// Out of the page now (a gesture of its own may still be on
				// the stack), deleted once control returns.
				widget->hide();
				widget->setParent(nullptr);
				widget->deleteLater();
			}
			delete item;
		}
		if (!FeedbackSource) {
			column->addStretch(1);
			return;
		}
		const auto& source  = *FeedbackSource;
		const auto* latest  = LocalDraft != nullptr && LocalDraft->projection().Draft ? core::latest_candidate(*LocalDraft->projection().Draft) : nullptr;
		const auto  newInk  = feedback_parts::new_ink(palette());
		const auto  placeOf = [this](const std::string& aItem) -> const core::feedback_placement* {
			const auto found = std::ranges::find(FeedbackPlacementsShown, aItem, &core::feedback_placement::Item);
			return found == FeedbackPlacementsShown.end() ? nullptr : &*found;
		};
		auto first = true;
		// RFC-BPR-0145 AC04, AC05 ([[BPR-2572]]). Once Implement ran, what was
		// not done leads the list: what the run could not fix and why, what it
		// said nothing of, and what waits for my answer. None of it asks.
		if (LocalDraft != nullptr && LocalDraft->projection().Draft && LocalDraft->projection().Draft->FeedbackFix) {
			if (const auto missed = core::feedback_not_done_items(*LocalDraft->projection().Draft, aList); !missed.empty()) {
				auto* const part = new QWidget{ FeedbackItems };
				part->setObjectName(QStringLiteral("workbenchFeedbackNotDone"));
				auto* const told = new QVBoxLayout{ part };
				told->setContentsMargins(10, 9, 10, 9);
				told->setSpacing(3);
				auto* const heading = mark_label(tr("Not done"), part, QStringLiteral("workbenchFeedbackNotDoneHeading"));
				auto        font    = heading->font();
				font.setWeight(QFont::DemiBold);
				heading->setFont(font);
				heading->setToolTip(tr("What the response leaves undone. Nothing here asks for an answer."));
				told->addWidget(heading);
				for (const auto& entry : missed) {
					const auto who   = feedback_item_words(entry.Item);
					const auto why   = QString::fromStdString(entry.Why).trimmed();
					auto       words = QString{ };
					switch (entry.Kind) {
					case core::feedback_not_done_kind::could_not:
						words = why.isEmpty() ? tr("%1: the agent could not fix it.").arg(who) : tr("%1: the agent could not fix it. %2").arg(who, why);
						break;
					case core::feedback_not_done_kind::not_reported:       words = tr("%1: the agent said nothing of it.").arg(who); break;
					case core::feedback_not_done_kind::waiting_for_answer: words = tr("%1: waits for your answer.").arg(who); break;
					}
					auto* const line = quiet_label(words, part, QStringLiteral("workbenchFeedbackNotDoneItem"));
					line->setProperty("bprFeedbackItem", QString::fromStdString(entry.Item));
					line->setProperty("bprKind", QString::fromUtf8(core::stable_name(entry.Kind).data()));
					told->addWidget(line);
				}
				column->addWidget(part);
				first = false;
			}
		}
		for (const auto& item : aList.Items) {
			// A hairline between two items, as between the lines of a ledger.
			if (!first) {
				auto* const rule = new feedback_parts::hairline{ FeedbackItems, 10 };
				rule->setObjectName(QStringLiteral("workbenchFeedbackRule"));
				column->addWidget(rule);
			}
			first = false;
			// [[BPR-2607]]. An item is the Comments drawer's card: a flat note
			// led by the face of who raised it, read downward as it happened
			// (their words, what the agent proposes, what was done, the reply).
			auto* const card = new drawer_card{ FeedbackItems };
			card->setObjectName(QStringLiteral("workbenchFeedbackItem"));
			card->setProperty("bprFeedbackItem", QString::fromStdString(item.Id));
			auto* const lines = new QVBoxLayout{ card };
			lines->setContentsMargins(10, 9, 10, 11);
			lines->setSpacing(6);
			const auto        title     = feedback_item_words(item.Id);
			const auto        selected  = std::ranges::find(FeedbackSelected, item.Id) != FeedbackSelected.end();
			const auto* const thread    = item.Kind == core::feedback_item_kind::conversation ? &source.Threads[item.Source] : nullptr;
			const auto* const placement = thread != nullptr && !thread->FileLevel && !thread->LeftSide ? placeOf(item.Id) : nullptr;
			const auto        placed    = placement != nullptr && placement->State == core::feedback_place_state::placed;

			// The head: the face, which is the item's Select; who and where;
			// and at the row's end the disposition, as the replies sheet's pill.
			auto* const head    = new QWidget{ card };
			auto* const headRow = new detail::wrapping_row{ head, 8, 4 };
			headRow->setContentsMargins(0, 0, 0, 0);
			headRow->set_last_trails(true);
			headRow->set_expanders_yield(true);
			auto* const who = new QWidget{ head };
			who->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
			auto* const whoRow = new QHBoxLayout{ who };
			whoRow->setContentsMargins(0, 0, 0, 0);
			whoRow->setSpacing(8);
			auto* const face = new feedback_parts::select_face{ who };
			face->setObjectName(QStringLiteral("workbenchFeedbackSelect"));
			face->setProperty("bprFeedbackItem", QString::fromStdString(item.Id));
			if (item.Kind == core::feedback_item_kind::failed_check) {
				face->set_failed_check();
			} else {
				face->set_person(QString::fromStdString(item.RaisedBy));
			}
			// A press selects while an agent can be asked: selected, Iterate…
			// is about the item, and a first evaluation asks about it alone.
			face->set_selects(FeedbackSelectable);
			if (FeedbackSelectable) {
				face->setAccessibleName(tr("Select %1").arg(title));
				face->setToolTip(tr("Select items to have the agent evaluate, or iterate on, only those. With none selected it is about every item."));
				connect(face, &QAbstractButton::toggled, this, [this, id = item.Id](const bool aOn) {
					if (aOn != (std::ranges::find(FeedbackSelected, id) != FeedbackSelected.end())) {
						toggle_feedback_selection(id);
					}
				});
				card->installEventFilter(new feedback_card_selector{ card, [this](std::string aItem) { toggle_feedback_selection(aItem); } });
			}
			whoRow->addWidget(face, 0, Qt::AlignTop);
			auto* const naming = new QVBoxLayout{ };
			naming->setContentsMargins(0, 0, 0, 0);
			naming->setSpacing(1);
			auto name = QString{ };
			switch (item.Kind) {
			case core::feedback_item_kind::conversation:
			case core::feedback_item_kind::review:       name = item.RaisedBy.empty() ? tr("Someone") : QString::fromStdString(item.RaisedBy); break;
			case core::feedback_item_kind::failed_check: name = QString::fromStdString(source.Checks[item.Source].Name); break;
			}
			auto* const heading = new QLabel{ name, who };
			heading->setObjectName(QStringLiteral("workbenchFeedbackItemTitle"));
			heading->setTextFormat(Qt::PlainText);
			heading->setWordWrap(true);
			heading->setAccessibleName(title);
			auto headingFont = heading->font();
			headingFont.setWeight(QFont::DemiBold);
			heading->setFont(headingFont);
			naming->addWidget(heading);
			// Under the name, where it is. A conversation whose lines are found
			// in the candidate opens them from its place ([[BPR-2314]]: the
			// line is its own action, no button beside it).
			auto* const where    = new QWidget{ who };
			auto* const whereRow = new detail::wrapping_row{ where, 8, 1 };
			whereRow->setContentsMargins(0, 0, 0, 0);
			auto* const place = new feedback_parts::place_link{ where };
			place->setFont(smaller_font(place->font()));
			switch (item.Kind) {
			case core::feedback_item_kind::conversation: place->setText(QString::fromStdString(item.Path) + (item.Line ? QStringLiteral(":%1").arg(*item.Line) : QString{ })); break;
			case core::feedback_item_kind::review:
				place->setText(source.Reviews[item.Source].Kind == core::feedback_review_kind::changes_requested ? tr("Review, changes requested") : tr("Review, commented"));
				break;
			case core::feedback_item_kind::failed_check: place->setText(tr("Required check, failed on the head")); break;
			}
			if (placed) {
				const auto show = placement->First == placement->Last ? tr("Show line %1 in the candidate").arg(placement->First)
																	  : tr("Show lines %1–%2 in the candidate").arg(placement->First).arg(placement->Last);
				place->setObjectName(QStringLiteral("workbenchFeedbackShow"));
				place->set_opens(true);
				place->setAccessibleName(show);
				place->setToolTip(show);
				connect(place, &QAbstractButton::clicked, this, [this, path = thread->Path, start = placement->First, end = placement->Last] {
					if (LocalDraft != nullptr) {
						LocalDraft->reveal(path, start, end);
					}
				});
			} else {
				place->setObjectName(QStringLiteral("workbenchFeedbackWhere"));
				place->setToolTip(place->text());
			}
			whereRow->addWidget(place);
			if (item.NewReply) {
				// The one emphasis of a card: someone answered since.
				whereRow->addWidget(mark_label(item.Kind == core::feedback_item_kind::failed_check ? tr("Failed again") : tr("New reply"), where, QStringLiteral("workbenchFeedbackNewReply"), newInk));
			}
			if (item.Outdated) {
				whereRow->addWidget(mark_label(tr("Outdated"), where, QStringLiteral("workbenchFeedbackOutdated")));
			}
			naming->addWidget(where);
			whoRow->addLayout(naming, 1);
			headRow->addWidget(who);
			// [[BPR-2639]]. The card's top right corner is where it asks: the
			// disposition, and beside it the glyph that has the agent suggest
			// one (the owner: "a smaller AI glyph almost like enhance but
			// different next to the answer dropdown in the top right corner
			// where it's asking"). One holder, so the two wrap together.
			auto* const answer = new QWidget{ head };
			answer->setObjectName(QStringLiteral("workbenchFeedbackItemAnswer"));
			auto* const answerRow = new QHBoxLayout{ answer };
			answerRow->setContentsMargins(0, 0, 0, 0);
			answerRow->setSpacing(6);
			if (LocalDraft->suggestions_offered()) {
				auto* const suggest = new feedback_parts::suggest_button{ answer };
				suggest->setObjectName(QStringLiteral("workbenchFeedbackItemSuggest"));
				suggest->setProperty("bprFeedbackItem", QString::fromStdString(item.Id));
				// Its name, tooltip and state: `present_feedback_suggestions`.
				suggest->setAccessibleName(tr("%1 for %2").arg(QString::fromUtf8(core::suggest_answer_words.data()), title));
				connect(suggest, &QToolButton::clicked, this, [this, suggest, id = item.Id] {
					if (suggest->asking()) {
						if (LocalDraft != nullptr) {
							LocalDraft->stop_asking();
						}
						return;
					}
					suggest_feedback(id);
				});
				answerRow->addWidget(suggest, 0, Qt::AlignVCenter);
			}
			auto* const choice = new feedback_parts::disposition_pill{ answer };
			choice->setObjectName(QStringLiteral("workbenchFeedbackDisposition"));
			choice->set_disposition(item.Disposition);
			choice->setAccessibleName(tr("Disposition: %1").arg(choice->text()));
			choice->setToolTip(tr("Your plan for this item. It is kept with your draft; nothing is sent to GitHub."));
			{
				auto* const menu  = new QMenu{ choice };
				const auto  offer = [this, menu, &item](const QString& aWords, const std::optional<core::feedback_disposition> aDisposition) {
					auto* const action = menu->addAction(aWords);
					action->setCheckable(true);
					action->setChecked(item.Disposition == aDisposition);
					action->setData(aDisposition ? QString::fromUtf8(core::stable_name(*aDisposition).data()) : QString{ });
					connect(action, &QAction::triggered, this, [this, id = item.Id, seen = item.Latest, aDisposition] {
						if (LocalDraft != nullptr) {
							LocalDraft->set_feedback_disposition(id, aDisposition, seen);
						}
					});
				};
				offer(tr("Not decided"), std::nullopt);
				for (const auto disposition : core::dispositions_for(item.Kind)) {
					offer(feedback_parts::disposition_words(disposition), disposition);
				}
				choice->setMenu(menu);
			}
			answerRow->addWidget(choice, 0, Qt::AlignVCenter);
			headRow->addWidget(answer);
			// The corner, not the middle of the head: level with the name.
			headRow->setAlignment(answer, Qt::AlignTop);
			lines->addWidget(head);

			// What they said.
			if (thread != nullptr) {
				auto named = false;
				for (const auto& post : thread->Posts) {
					if (!post.Deleted) {
						// The head names who began it; anyone after is named.
						add_post(*lines, card, post.Author, post.Body, post.Id, named || post.Author != item.RaisedBy);
						named = true;
					}
				}
				// Its place on the candidate when the head cannot open it: why.
				if (thread->FileLevel) {
					lines->addWidget(quiet_label(tr("On the file as a whole."), card, QStringLiteral("workbenchFeedbackPlace")));
				} else if (thread->LeftSide) {
					lines->addWidget(quiet_label(tr("On lines the pull request removes; they have no place in the candidate."), card, QStringLiteral("workbenchFeedbackPlace")));
				} else if (placement == nullptr) {
					lines->addWidget(quiet_label(core::feedback_item_anchor_of(*thread, source.Head) ? tr("Finding these lines in the candidate…")
																									 : tr("GitHub no longer places these lines, and the read did not name the commit they were on."),
												 card, QStringLiteral("workbenchFeedbackPlace")));
				} else if (!placed) {
					auto words = QString{ };
					switch (placement->State) {
					case core::feedback_place_state::lines_changed: words = tr("These lines changed since the comment. The reviewer saw:"); break;
					case core::feedback_place_state::ambiguous:     words = tr("These lines are now in more than one place, so none is chosen. The reviewer saw:"); break;
					case core::feedback_place_state::file_removed:  words = tr("The candidate deletes this file. The reviewer saw:"); break;
					case core::feedback_place_state::unread:        words = tr("The lines the reviewer saw could not be read from your worktree."); break;
					case core::feedback_place_state::placed:        break;
					}
					lines->addWidget(quiet_label(words, card, QStringLiteral("workbenchFeedbackPlace")));
					if (!placement->ReviewerLines.empty()) {
						lines->addWidget(reviewer_lines(placement->ReviewerLines, card));
					}
				}
			} else if (item.Kind == core::feedback_item_kind::review) {
				const auto& review = source.Reviews[item.Source];
				add_post(*lines, card, review.Author, review.Body, review.Id, false);
			} else {
				lines->addWidget(quiet_label(tr("It has no reply: fix it, or mark it as not from this change."), card, QStringLiteral("workbenchFeedbackPlace")));
			}

			// What the agent proposes.
			{
				const auto state = core::evaluation_of(FeedbackEvaluationShown, item);
				const auto agent = QString::fromStdString(FeedbackEvaluationShown && !FeedbackEvaluationShown->AgentName.empty() ? FeedbackEvaluationShown->AgentName : std::string{ "The agent" });
				add_proposal(
					*lines, *card, state, agent, state.Proposal && core::disposition_of(state.Proposal->Verdict).has_value(), item.Disposition.has_value(),
					[this, id = item.Id] {
						if (LocalDraft != nullptr) {
							static_cast<void>(LocalDraft->accept_feedback(FeedbackShown, { id }));
						}
					},
					[this, id = item.Id](std::string aText) {
						if (LocalDraft != nullptr) {
							LocalDraft->answer_feedback(id, std::move(aText));
						}
					},
					latest, [this](const core::feedback_code_reference& aLines) {
						if (LocalDraft != nullptr) {
							LocalDraft->reveal(aLines.Path, aLines.First, aLines.Last);
						} });
			}

			// RFC-BPR-0123 ([[BPR-2109]]) AC04. An item's own Fix, and Check
			// the fix once a run reports on it.
			const auto* const fix       = core::fix_of(*LocalDraft->projection().Draft, item.Id);
			const auto        fixable   = LocalDraft->feedback_fix_offered() && item.Disposition == std::optional{ core::feedback_disposition::fix };
			const auto        checkable = LocalDraft->feedback_fix_offered() && fix != nullptr && fix->Outcome == core::feedback_fix_outcome::changed;
			const auto        fixButton = [this, &item, fix](QWidget* const aTools) {
				auto* const button = new quiet_push_button{ fix != nullptr ? tr("Fix again") : tr("Fix"), aTools };
				button->setAttribute(Qt::WA_LayoutUsesWidgetRect);
				button->setObjectName(QStringLiteral("workbenchFeedbackItemFix"));
				button->setProperty("bprFeedbackItem", QString::fromStdString(item.Id));
				wear_agent_accent(*button, palette());
				connect(button, &QPushButton::clicked, this, [this, id = item.Id] { fix_feedback({ id }); });
				return button;
			};

			// [[BPR-2634]]. The item's own tools in one quiet row, under what
			// the agent last said of it: its Fix until a run reports on it
			// (then Fix again stands with the report), and Chat about it
			// beside the report. [[BPR-2639]]: the ask for a suggestion is the
			// glyph beside the disposition, not a button here.
			const auto fixHere = fixable && fix == nullptr;
			if (fixHere || FeedbackChatDispatch) {
				auto* const tools = new QWidget{ card };
				tools->setObjectName(QStringLiteral("workbenchFeedbackItemTools"));
				auto* const row = new detail::wrapping_row{ tools, 6, 4 };
				row->setContentsMargins(0, 0, 0, 0);
				if (fixHere) {
					row->addWidget(fixButton(tools));
				}
				if (FeedbackChatDispatch) {
					auto* const button = new quiet_push_button{ tr("Chat"), tools };
					button->setAttribute(Qt::WA_LayoutUsesWidgetRect);
					button->setObjectName(QStringLiteral("workbenchFeedbackItemChat"));
					button->setProperty("bprFeedbackItem", QString::fromStdString(item.Id));
					button->setAccessibleName(tr("Chat about %1").arg(title));
					button->setToolTip(tr("Ask the agent about this item in a chat beside the report. It reads the code and changes nothing; a reply it drafts waits unsent."));
					connect(button, &QPushButton::clicked, this, [this, id = item.Id] { chat_feedback(id); });
					row->addWidget(button);
				}
				lines->addWidget(tools);
			}

			// RFC-BPR-0123 ([[BPR-2109]]) AC04. What the fix run says it did
			// for the item, as its claim, with Fix again and Check the fix.
			if (fix != nullptr) {
				const auto agent = QString::fromStdString(LocalDraft->projection().Draft->FeedbackFix && !LocalDraft->projection().Draft->FeedbackFix->AgentName.empty()
															  ? LocalDraft->projection().Draft->FeedbackFix->AgentName
															  : std::string{ "The agent" });
				// A report is past, with nothing to accept: beside a rule, no box.
				auto* const report = new feedback_parts::note{ feedback_parts::note_look::taken, card };
				auto* const told   = new QVBoxLayout{ report };
				{
					report->setObjectName(QStringLiteral("workbenchFeedbackFix"));
					told->setContentsMargins(0, 0, 0, 0);
					told->setSpacing(3);
					auto words = QString{ };
					switch (fix->Outcome) {
					case core::feedback_fix_outcome::changed: {
						auto files = QStringList{ };
						for (const auto& file : fix->Files) {
							files.append(QString::fromStdString(file));
						}
						words = files.isEmpty() ? tr("%1 says it fixed this.").arg(agent) : tr("%1 says it changed %2 for this.").arg(agent, files.join(QStringLiteral(", ")));
						break;
					}
					case core::feedback_fix_outcome::could_not:    words = tr("%1 could not fix this.").arg(agent); break;
					case core::feedback_fix_outcome::not_reported: words = tr("%1 said nothing of this item.").arg(agent); break;
					}
					auto* const lead = new QLabel{ words, report };
					lead->setObjectName(QStringLiteral("workbenchFeedbackFixReport"));
					lead->setProperty("bprOutcome", QString::fromUtf8(core::stable_name(fix->Outcome).data()));
					lead->setTextFormat(Qt::PlainText);
					lead->setWordWrap(true);
					lead->setTextInteractionFlags(Qt::TextSelectableByMouse);
					apply_agent_accent(*lead, card->palette());
					// RFC-BPR-0145 AC05 ([[BPR-2572]]). What the last round on
					// the result changed for this item.
					if (core::feedback_changed_since(*LocalDraft->projection().Draft, item.Id) && LocalDraft->projection().Draft->FeedbackFix->WordsRun == fix->Run) {
						auto* const said = new QHBoxLayout{ };
						said->setSpacing(6);
						said->addWidget(lead, 1);
						auto* const changed = mark_label(tr("Changed"), report, QStringLiteral("workbenchFeedbackFixChanged"), feedback_parts::new_ink(card->palette()));
						changed->setToolTip(tr("The agent changed this in the last round."));
						said->addWidget(changed, 0, Qt::AlignTop);
						told->addLayout(said);
					} else {
						told->addWidget(lead);
					}
					if (!fix->Summary.empty()) {
						auto* const said = new QLabel{ fix->Outcome == core::feedback_fix_outcome::could_not ? tr("Why: %1").arg(QString::fromStdString(fix->Summary)) : QString::fromStdString(fix->Summary), report };
						said->setObjectName(QStringLiteral("workbenchFeedbackFixSummary"));
						said->setTextFormat(Qt::PlainText);
						said->setWordWrap(true);
						said->setTextInteractionFlags(Qt::TextSelectableByMouse);
						told->addWidget(said);
					}
					if (fix->Claim) {
						told->addWidget(quiet_label(tr("Check the fix: %1, the agent claims. %2").arg(QString::fromUtf8(core::check_claim_words(*fix->Claim).data()), QString::fromStdString(fix->Evidence)).trimmed(),
													report, QStringLiteral("workbenchFeedbackCheckClaim")));
					}
					lines->addWidget(report);
				}
				if (fixable || checkable) {
					auto* const tools = new QWidget{ report };
					auto* const row   = new detail::wrapping_row{ tools, 6, 4 };
					row->setContentsMargins(0, 2, 0, 0);
					if (fixable) {
						row->addWidget(fixButton(tools));
					}
					if (checkable) {
						auto* const button = new quiet_push_button{ tr("Check the fix"), tools };
						button->setAttribute(Qt::WA_LayoutUsesWidgetRect);
						button->setObjectName(QStringLiteral("workbenchFeedbackItemCheck"));
						button->setProperty("bprFeedbackItem", QString::fromStdString(item.Id));
						wear_agent_accent(*button, palette());
						connect(button, &QPushButton::clicked, this, [this, id = item.Id] { check_feedback({ id }); });
						row->addWidget(button);
					}
					told->addWidget(tools);
				}
			}

			// RFC-BPR-0123 ([[BPR-2110]]). The reply, once one is drafted.
			add_reply_place(*lines, *card, item, [this] { open_replies(); });
			show_feedback_selected(*card, selected);
			column->addWidget(card);
		}
		if (!aList.Awaiting.empty()) {
			if (!first) {
				auto* const rule = new feedback_parts::hairline{ FeedbackItems, 10 };
				rule->setObjectName(QStringLiteral("workbenchFeedbackRule"));
				column->addWidget(rule);
			}
			auto* const waiting = new QWidget{ FeedbackItems };
			waiting->setObjectName(QStringLiteral("workbenchFeedbackAwaitingPart"));
			auto* const told = new QVBoxLayout{ waiting };
			told->setContentsMargins(10, 9, 10, 9);
			told->setSpacing(3);
			auto* const heading = mark_label(tr("Waiting on the reviewer"), waiting, QStringLiteral("workbenchFeedbackAwaitingHeading"));
			auto        font    = heading->font();
			font.setWeight(QFont::DemiBold);
			heading->setFont(font);
			heading->setToolTip(tr("Your reply is the latest on each."));
			told->addWidget(heading);
			for (const auto& item : aList.Awaiting) {
				told->addWidget(quiet_label(tr("%1 on %2").arg(login_words(item.RaisedBy), author_worktree_wrappable(QString::fromStdString(item.Path) + (item.Line ? QStringLiteral(":%1").arg(*item.Line) : QString{ }))),
											waiting, QStringLiteral("workbenchFeedbackAwaiting")));
			}
			column->addWidget(waiting);
		}
		column->addStretch(1);
		show_feedback_rules(*FeedbackItems);
		present_feedback_fix_controls();
		restore();
	}

	// --- RFC-BPR-0123 ([[BPR-2109]]): Fix accepted items and Check the fix ----------------

	auto workbench_window::feedback_item_words(const std::string& aItem) const -> QString
	{
		// [[BPR-2112]]. An item waiting on the reviewer, or Done, is named too.
		const core::feedback_item* found = nullptr;
		for (const auto* const items : { &FeedbackShown.Items, &FeedbackShown.Awaiting, &FeedbackShown.Done }) {
			if (const auto at = std::ranges::find(*items, aItem, &core::feedback_item::Id); found == nullptr && at != items->end()) {
				found = &*at;
			}
		}
		if (found == nullptr) {
			return QString::fromStdString(aItem);
		}
		switch (found->Kind) {
		case core::feedback_item_kind::conversation:
			return tr("%1 on %2").arg(login_words(found->RaisedBy), QString::fromStdString(found->Path) + (found->Line ? QStringLiteral(":%1").arg(*found->Line) : QString{ }));
		case core::feedback_item_kind::review: return tr("%1's review").arg(login_words(found->RaisedBy));
		case core::feedback_item_kind::failed_check:
			return FeedbackSource && found->Source < FeedbackSource->Checks.size() ? tr("the %1 check").arg(QString::fromStdString(FeedbackSource->Checks[found->Source].Name))
																				   : QString::fromStdString(aItem);
		}
		return QString::fromStdString(aItem);
	}

	void workbench_window::set_feedback_change_dispatch(local_change_card_dispatch aDispatch)
	{
		FeedbackChangeDispatch = std::move(aDispatch);
	}

	// --- [[BPR-2663]]: the fix run as a session of the drawer's chats ---------

	auto workbench_window::change_session_draft() const -> const core::local_draft*
	{
		return ChangeSessionHeld && LocalDraft != nullptr && LocalDraft->projection().Draft ? &*LocalDraft->projection().Draft : nullptr;
	}

	auto workbench_window::open_change_session_chat() -> bool
	{
		if (ChangeSessionChat == nullptr || ReportChats == nullptr || !FeedbackReportShown || !ChangeSessionHeld) {
			return false;
		}
		// As an item's chat opens beside a report: the drawer comes open on
		// its chats, and the report keeps its width.
		if (Dispatch && Drawers[1].Panel->state() != core::workbench_drawer_state::expanded) {
			Dispatch(core::set_workbench_drawer_intent{ .Drawer = core::workbench_drawer::conversations, .State = core::workbench_drawer_state::expanded });
		}
		if (TrayTabs != nullptr && TrayTabs->currentIndex() != tray_comments_tab) {
			TrayTabs->setCurrentIndex(tray_comments_tab);
		}
		// The chat page holds one chat: an item's, open beside this report,
		// gives way and is kept for its item.
		if (ItemSideChat != nullptr && ItemSideChat->in_drawer() && ItemSideChat->column_open() && ItemSideChat->tab_shown()) {
			ItemSideChat->set_column_open(false);
		}
		ChangeSessionChat->set_open(true);
		refresh_report_chats();
		return true;
	}

	void workbench_window::note_change_session_seen()
	{
		const auto* const draft = change_session_draft();
		if (ChangeSessionChat == nullptr || draft == nullptr) {
			return;
		}
		ItemChatsSeen[std::string{ core::change_session_chat_key }] = core::summarize_change_session(*draft, ChangeSessionRun).Rounds;
	}

	void workbench_window::present_change_session()
	{
		if (ChangeSessionChat == nullptr) {
			return;
		}
		// The session is the draft's that Feedback's report is about: one
		// associated with its pull request.
		if (!feedback_tab_offered()) {
			if (ChangeSessionHeld) {
				ChangeSessionHeld = false;
				ChangeSessionRun  = { };
				ItemChatsSeen.erase(std::string{ core::change_session_chat_key });
				ChangeSessionChat->clear();
				refresh_report_chats();
			}
			return;
		}
		const auto& draft = *LocalDraft->projection().Draft;
		const auto& host  = FeedbackFixShown;
		auto        run   = core::change_session_run{ };
		// The host's run is this draft's while its change runs are open on it.
		if (host.Active && host.Subject.Draft == draft.Id.Value) {
			run.Agent = host.AgentName;
			switch (host.Stage) {
			case application::local_change_stage::recording: run.Stage = core::change_session_stage::starting; break;
			case application::local_change_stage::running:   run.Stage = core::change_session_stage::working; break;
			case application::local_change_stage::observing: run.Stage = core::change_session_stage::reading; break;
			case application::local_change_stage::idle:
			case application::local_change_stage::granting:
			case application::local_change_stage::confirming:
				// A question before the run starts nothing yet.
				run.Stage = host.Stage == application::local_change_stage::idle && host.Ended ? core::change_session_stage::ended : core::change_session_stage::idle;
				break;
			}
			run.Kind = run.Stage == core::change_session_stage::ended ? host.Ended : host.Kind;
			if (run.Stage == core::change_session_stage::working || run.Stage == core::change_session_stage::reading || run.Stage == core::change_session_stage::ended) {
				run.Question = host.Question;
			}
			if (run.Stage == core::change_session_stage::ended) {
				run.Answer  = host.Answer;
				run.Failure = host.Failure;
				// [[BPR-2664]]. What was found after a fix run, item by item,
				// under the agent's account.
				if (const auto product = feedback_product_shown()) {
					auto names = std::vector<std::pair<std::string, std::string>>{ };
					for (const auto& item : product->Items) {
						names.emplace_back(item.Item, feedback_item_words(item.Item).toStdString());
					}
					// The failure stands on the turn itself.
					auto said    = *product;
					said.Failure = { };
					run.Product  = core::feedback_product_markdown(said, names, host.AgentName);
				}
			}
		}
		const auto before = std::exchange(ChangeSessionRun, run);
		ChangeSessionHeld = true;
		ChangeSessionChat->present(draft, run, host.Activity, QString::fromStdString(draft.Branch));
		// [[BPR-2663]]. A fix run that starts where it was pressed is followed
		// where it is read: its session comes in front.
		if (core::change_session_reveals(before, run, FeedbackReportShown)) {
			static_cast<void>(open_change_session_chat());
			return;
		}
		refresh_report_chats();
	}

	void workbench_window::stop_feedback_agent()
	{
		// [[BPR-2109]]. A fix run stops where it is; a question ends.
		// RFC-BPR-0145 ([[BPR-2572]]). Stop ends Implement and Iterate…
		// where they are: nothing is drafted after a stopped run.
		FeedbackImplementPending.reset();
		FeedbackRedraftPending.reset();
		if (application::running(FeedbackFixShown) && FeedbackChangeDispatch.Stop) {
			FeedbackChangeDispatch.Stop();
		} else if (LocalDraft != nullptr) {
			LocalDraft->stop_asking();
		}
	}

	void workbench_window::present_feedback_recovery()
	{
		if (FeedbackUpdateButton == nullptr || LocalDraft == nullptr || !LocalDraft->projection().Draft) {
			return;
		}
		const auto& draft    = *LocalDraft->projection().Draft;
		const auto  updating = WorktreeShown.Activity == core::worktree_activity::updating;
		const auto  busy     = application::running(FeedbackFixShown) || LocalDraft->projection().Asking || WorktreeShown.Activity != core::worktree_activity::idle
			|| LocalDraft->local_projection().Running != application::local_changes_operation::none;
		// The pull request the worktree host holds is this draft's own.
		const auto possible = static_cast<bool>(WorktreeDispatch.UpdateExisting) && WorktreeShown.GitAvailable && WorktreeShown.PullRequest.has_value() && draft.Association
			&& WorktreeShown.PullRequest->Number == draft.Association->Number;
		FeedbackRecoveryShown = core::decide_feedback_recovery(FeedbackHeadShown, possible, busy);
		// A branch its pull request is ahead of starts no run: what the run
		// changed there could not be pushed.
		FeedbackFixAvailable = FeedbackFixHostAvailable && !FeedbackRecoveryShown.BlocksRun;
		FeedbackFixWhy       = FeedbackRecoveryShown.BlocksRun ? QString::fromStdString(core::feedback_recovery_words(FeedbackRecoveryShown)) : FeedbackFixHostWhy;
		const auto step      = FeedbackRecoveryShown.Step == core::feedback_recovery_step::fetch_and_update && possible;
		// [[BPR-2677]]. The notice over the diff keeps the same press while something runs.
		FeedbackUpdatePossible = step;
		FeedbackUpdateButton->setVisible(step || (updating && FeedbackUpdatePressed));
		FeedbackUpdateButton->setEnabled(FeedbackRecoveryShown.Offered);
		FeedbackUpdateButton->setText(updating ? tr("Fetching and updating…") : tr("Fetch and Update"));
		// The press ended: GitHub's branch and the worktree are read again,
		// so the head says where the branch stands now.
		if (FeedbackUpdatePressed && WorktreeShown.Activity == core::worktree_activity::idle) {
			FeedbackUpdatePressed = false;
			if (FeedbackResponseLocal.CheckAgain) {
				FeedbackResponseLocal.CheckAgain();
			}
		}
		// What the last press came to, when it was refused: by name, with
		// what to do, and that nothing in the worktree changed.
		const auto* const outcome = WorktreeShown.Outcome && WorktreeShown.PullRequest && WorktreeShown.Outcome->Refusal != core::worktree_refusal::none && WorktreeShown.Outcome->Location == draft.Worktree.Location
			? &*WorktreeShown.Outcome
			: nullptr;
		const auto        refused = outcome != nullptr && FeedbackRecoveryShown.BlocksRun && !updating;
		FeedbackUpdateOutcome->setText(refused ? author_worktree_wrappable(author_worktree_refusal_text(*outcome, *WorktreeShown.PullRequest)) : QString{ });
		FeedbackUpdateOutcome->setVisible(refused);
		auto ink = palette();
		ink.setColor(QPalette::WindowText, agent_card::danger_red(palette()));
		FeedbackUpdateOutcome->setPalette(ink);
		// This update offers the same press under its standing line.
		LocalDraft->local_changes()->set_update(step && FeedbackRecoveryShown.Offered, updating && FeedbackUpdatePressed, [this] { update_feedback_worktree(); });
		// [[BPR-2663]]. The run's session says the same where it is read.
		if (ChangeSessionChat != nullptr) {
			ChangeSessionChat->set_standing(FeedbackRecoveryShown.BlocksRun ? QString::fromStdString(core::feedback_recovery_words(FeedbackRecoveryShown)) : QString{ });
		}
		// [[BPR-2677]]. The notice over Author's diff offers the same press.
		present_author_source();
	}

	void workbench_window::update_feedback_worktree()
	{
		if (LocalDraft == nullptr || !LocalDraft->projection().Draft || !FeedbackRecoveryShown.Offered || !WorktreeDispatch.UpdateExisting) {
			return;
		}
		FeedbackUpdatePressed = true;
		WorktreeDispatch.UpdateExisting(LocalDraft->projection().Draft->Worktree.Location);
	}

	auto workbench_window::feedback_product_shown() const -> std::optional<core::feedback_run_product>
	{
		if (LocalDraft == nullptr || !LocalDraft->projection().Draft) {
			return std::nullopt;
		}
		const auto& draft = *LocalDraft->projection().Draft;
		const auto& run   = FeedbackFixShown;
		if (!run.Active || run.Subject.Draft != draft.Id.Value || application::running(run) || run.Ended != std::optional{ core::change_run_kind::fix_feedback }) {
			return std::nullopt;
		}
		// What moved among branches and tags, when anything did; the run's
		// other notes (a file put back as the author left it) are not that.
		const auto refs = run.Unasked ? run.Report : std::vector<std::string>{ };
		return core::feedback_run_product_of({ .Changes = run.Changes, .Refs = refs, .Failure = run.Failure, .Account = run.Answer, .Record = draft.FeedbackFix ? &*draft.FeedbackFix : nullptr });
	}

	auto workbench_window::feedback_product_kept() const -> std::optional<core::feedback_run_product>
	{
		if (LocalDraft == nullptr || !LocalDraft->projection().Draft || !LocalDraft->projection().Draft->FeedbackFix) {
			return std::nullopt;
		}
		const auto& run = FeedbackFixShown;
		// A run going, ended or refused says its own; this is for after it.
		if (application::running(run) || run.Ended.has_value() || run.Refused.has_value()) {
			return std::nullopt;
		}
		return core::feedback_kept_product_of(*LocalDraft->projection().Draft->FeedbackFix);
	}

	void workbench_window::present_feedback_product()
	{
		if (FeedbackProduct == nullptr) {
			return;
		}
		const auto live    = feedback_product_shown();
		const auto product = live ? live : feedback_product_kept();
		if (!product || !FeedbackOurs) {
			FeedbackProduct->hide();
			return;
		}
		const auto agent = live ? FeedbackFixShown.AgentName : LocalDraft->projection().Draft->FeedbackFix->AgentName;
		auto       lines = QStringList{ QString::fromStdString(live ? core::feedback_product_headline(*product) : core::feedback_kept_headline(*product)) };
		for (const auto& item : product->Items) {
			lines.append(tr("%1: %2").arg(feedback_item_words(item.Item), QString::fromStdString(core::feedback_product_item_words(item, agent))));
		}
		FeedbackProduct->setText(author_worktree_wrappable(lines.join(QLatin1Char{ '\n' })));
		FeedbackProduct->setAccessibleName(tr("What the fix run came to"));
		FeedbackProduct->show();
	}

	void workbench_window::present_feedback_fix(const application::local_change_projection& aProjection, const bool aAvailable, const QString& aWhy)
	{
		FeedbackFixShown         = aProjection;
		FeedbackFixHostAvailable = aAvailable;
		FeedbackFixHostWhy       = aWhy;
		FeedbackFixAvailable     = aAvailable;
		FeedbackFixWhy           = aWhy;
		// [[BPR-2664]]. And what the branch's standing lets a run do.
		present_feedback_recovery();
		// [[BPR-2663]]. The run is a turn of the Changes session, followed in
		// the drawer's chats.
		present_change_session();
		if (FeedbackChangeCard == nullptr) {
			return;
		}
		// Only a feedback fix's run shows here; the chat shows every run.
		const auto ours = aProjection.Kind == std::optional{ core::change_run_kind::fix_feedback } || aProjection.Ended == std::optional{ core::change_run_kind::fix_feedback }
			|| aProjection.Refused == std::optional{ core::change_run_kind::fix_feedback };
		if (ours) {
			FeedbackChangeCard->present(aProjection);
		} else {
			FeedbackChangeCard->hide();
		}
		// [[BPR-2664]]. What the run came to, above its files.
		present_feedback_product();
		if (LocalDraftShown && LocalDraft != nullptr && LocalDraft->projection().Draft) {
			present_feedback_stage(FeedbackOurs);
			present_feedback_fix_controls();
		}
	}

	void workbench_window::present_feedback_fix_controls()
	{
		if (FeedbackFixButton == nullptr || LocalDraft == nullptr || !LocalDraft->projection().Draft) {
			return;
		}
		const auto& draft   = *LocalDraft->projection().Draft;
		const auto  offered = FeedbackOurs && LocalDraft->feedback_fix_offered();
		const auto  asking  = LocalDraft->projection().Asking || application::running(FeedbackFixShown);
		const auto  fixes   = core::feedback_fix_candidates(FeedbackShown);
		FeedbackFixButton->setText(tr("%1 (%2)").arg(QString::fromUtf8(core::fix_accepted_words.data())).arg(fixes.size()));
		FeedbackFixButton->setVisible(offered && !fixes.empty() && FeedbackStageShown != core::feedback_stage::proposal);
		FeedbackFixButton->setEnabled(FeedbackFixAvailable && !asking);
		FeedbackFixButton->setToolTip(!FeedbackFixAvailable ? FeedbackFixWhy
															: tr("One change run in your worktree for every item you decided Fix. It makes no commit; keep or revert each file after."));
		wear_agent_accent(*FeedbackFixButton, palette());
		const auto check = core::feedback_check_offered(draft, { });
		auto       fixed = 0;
		if (draft.FeedbackFix) {
			fixed = static_cast<int>(std::ranges::count(draft.FeedbackFix->Items, core::feedback_fix_outcome::changed, &core::feedback_fix_item::Outcome));
		}
		FeedbackCheckAllButton->setText(tr("Check all fixes (%1)").arg(fixed));
		FeedbackCheckAllButton->setVisible(offered && fixed > 1);
		FeedbackCheckAllButton->setEnabled(check == core::feedback_check_block::none && !asking);
		FeedbackCheckAllButton->setToolTip(check == core::feedback_check_block::none ? tr("The agent reads the candidate that holds the fixes and says, for each item, whether it was addressed. It resolves nothing.")
																					 : QString::fromStdString(core::feedback_check_block_words(check)));
		wear_agent_accent(*FeedbackCheckAllButton, palette());
		// RFC-BPR-0123 ([[BPR-2110]]). Draft replies, for every item decided
		// and not yet answered.
		const auto answered = feedback_answered();
		const auto replies  = core::feedback_reply_candidates(FeedbackShown, answered);
		FeedbackDraftRepliesButton->setText(tr("%1 (%2)").arg(QString::fromUtf8(core::draft_replies_words.data())).arg(replies.size()));
		FeedbackDraftRepliesButton->setVisible(FeedbackOurs && LocalDraft->feedback_replies_offered() && !replies.empty() && FeedbackStageShown != core::feedback_stage::proposal);
		FeedbackDraftRepliesButton->setEnabled(!asking && !FeedbackImplementPending);
		FeedbackDraftRepliesButton->setToolTip(tr("The agent drafts a reply for each item you decided that has none yet. They wait unsent in this pull request's replies for you to edit."));
		wear_agent_accent(*FeedbackDraftRepliesButton, palette());
		// Implement's replies follow its fix run once the run's report is kept;
		// a run that ended with nothing kept drafts nothing.
		if (FeedbackImplementPending && !application::running(FeedbackFixShown) && !LocalDraft->projection().Asking) {
			const auto run = draft.FeedbackFix ? draft.FeedbackFix->Run : std::uint64_t{ 0U };
			if (run > *FeedbackImplementPending) {
				FeedbackImplementPending.reset();
				draft_feedback_replies({ });
			} else if ((FeedbackFixShown.Ended == std::optional{ core::change_run_kind::fix_feedback } && !FeedbackFixShown.Failure.empty()) || FeedbackFixShown.Refused.has_value()
					   || (!FeedbackFixShown.Failure.empty() && !FeedbackFixShown.Ended)) {
				// [[BPR-2664]]. A run that did not start drafts nothing, and
				// leaves Draft replies to be pressed.
				FeedbackImplementPending.reset();
			}
		}
		// RFC-BPR-0145 AC05 ([[BPR-2572]]). Iterate… on the result: once its
		// report is kept, the replies it affected are drafted again.
		if (FeedbackRedraftPending && !application::running(FeedbackFixShown) && !LocalDraft->projection().Asking) {
			const auto run = draft.FeedbackFix ? draft.FeedbackFix->Run : std::uint64_t{ 0U };
			if (run > FeedbackRedraftPending->Run) {
				const auto selected = std::move(FeedbackRedraftPending->Selected);
				FeedbackRedraftPending.reset();
				redraft_feedback_replies(selected);
			} else if ((FeedbackFixShown.Ended == std::optional{ core::change_run_kind::fix_feedback } && !FeedbackFixShown.Failure.empty()) || FeedbackFixShown.Refused.has_value()
					   || (!FeedbackFixShown.Failure.empty() && !FeedbackFixShown.Ended)) {
				FeedbackRedraftPending.reset();
			}
		}
		// Each item's own reply, where it waits, and whose words they are.
		show_feedback_replies(*FeedbackItems, FeedbackOurs ? RepliesShown : core::replies_view{ }, FeedbackReviewsAnswered, &draft);
		// Each item's own Fix and Check the fix.
		for (auto* const button : FeedbackItems->findChildren<QPushButton*>(QStringLiteral("workbenchFeedbackItemFix"))) {
			button->setEnabled(FeedbackFixAvailable && !asking);
			button->setToolTip(FeedbackFixAvailable ? tr("A change run in your worktree for this item alone. It makes no commit.") : FeedbackFixWhy);
		}
		for (auto* const button : FeedbackItems->findChildren<QPushButton*>(QStringLiteral("workbenchFeedbackItemCheck"))) {
			const auto block = core::feedback_check_offered(draft, std::vector{ button->property("bprFeedbackItem").toString().toStdString() });
			button->setEnabled(block == core::feedback_check_block::none && !asking);
			button->setToolTip(block == core::feedback_check_block::none ? tr("The agent reads the candidate that holds the fix and says whether this item was addressed. It resolves nothing.")
																		 : QString::fromStdString(core::feedback_check_block_words(block)));
		}
		present_feedback_suggestions();
	}

	void workbench_window::fix_feedback(std::vector<std::string> aItems)
	{
		if (LocalDraft == nullptr || !FeedbackSource || !LocalDraft->projection().Draft || !FeedbackFixAvailable || LocalDraft->projection().Asking || application::running(FeedbackFixShown)) {
			return;
		}
		if (auto brief = core::brief_feedback_fix(*FeedbackSource, FeedbackShown, FeedbackEvaluationShown, aItems)) {
			LocalDraft->fix_feedback(std::move(*brief));
		}
	}

	void workbench_window::implement_feedback()
	{
		// [[BPR-2683]]. Only what the core decided may be pressed: a press that
		// only drafts replies needs no fix run.
		present_feedback_implement();
		if (LocalDraft == nullptr || !FeedbackSource || !LocalDraft->projection().Draft || !FeedbackImplementShown.enabled() || LocalDraft->projection().Asking || application::running(FeedbackFixShown)) {
			return;
		}
		// The proposal as it stands: what was proposed becomes the
		// disposition of every item not decided by hand, in one write; the
		// run is briefed from the same list, so nothing waits for that write.
		const auto list = core::with_proposals_accepted(FeedbackEvaluationShown, FeedbackShown);
		static_cast<void>(LocalDraft->accept_feedback(FeedbackShown, core::accept_all_candidates(FeedbackEvaluationShown, FeedbackShown)));
		if (auto brief = core::brief_feedback_fix(*FeedbackSource, list, FeedbackEvaluationShown, { })) {
			// RFC-BPR-0145 A8 ([[BPR-2110]]). The replies are drafted once the
			// run's report is kept, so they can say what was done.
			const auto& draft        = *LocalDraft->projection().Draft;
			FeedbackImplementPending = draft.FeedbackFix ? draft.FeedbackFix->Run : std::uint64_t{ 0U };
			LocalDraft->fix_feedback(std::move(*brief));
		} else if (auto replies = core::brief_feedback_replies(*FeedbackSource, list, *LocalDraft->projection().Draft, feedback_answered(), { })) {
			// Nothing to fix: the replies alone.
			FeedbackRepliesReplace = false;
			LocalDraft->draft_replies(std::move(*replies));
		}
	}

	void workbench_window::iterate_feedback_result()
	{
		if (LocalDraft == nullptr || !FeedbackSource || !LocalDraft->projection().Draft || !FeedbackFixAvailable || LocalDraft->projection().Asking || application::running(FeedbackFixShown)) {
			return;
		}
		const auto& draft = *LocalDraft->projection().Draft;
		auto        brief = core::brief_feedback_result_iteration(*FeedbackSource, FeedbackShown, draft, FeedbackIterateField->text().toStdString(), FeedbackSelected);
		if (!brief) {
			return;
		}
		FeedbackIterateField->clear();
		FeedbackIterateRow->hide();
		FeedbackRedraftPending = feedback_redraft{ .Run = draft.FeedbackFix ? draft.FeedbackFix->Run : std::uint64_t{ 0U }, .Selected = FeedbackSelected };
		// As on the proposal, the selection was for this round.
		FeedbackSelected.clear();
		for (auto* const card : feedback_cards(*FeedbackItems)) {
			show_feedback_selected(*card, false);
		}
		show_feedback_rules(*FeedbackItems);
		LocalDraft->fix_feedback(std::move(*brief));
	}

	void workbench_window::redraft_feedback_replies(const std::vector<std::string>& aSelected)
	{
		if (LocalDraft == nullptr || !FeedbackSource || !LocalDraft->projection().Draft || LocalDraft->projection().Asking) {
			return;
		}
		const auto& draft   = *LocalDraft->projection().Draft;
		auto        current = std::vector<core::feedback_current_reply>{ };
		for (const auto& entry : RepliesShown.Entries) {
			current.push_back({ .Item = "thread:" + entry.Thread, .Body = entry.Body });
		}
		// A review's reply waits in the comment box: it is the agent's while
		// the box still holds the words the agent drafted.
		auto* const composer = ConversationPanel != nullptr ? ConversationPanel->new_comment_editor() : nullptr;
		for (const auto& review : FeedbackReviewsAnswered) {
			const auto* const drafted = core::drafted_reply_of(draft, review);
			const auto        held    = drafted != nullptr && composer != nullptr && composer->toPlainText().contains(QString::fromStdString(drafted->Body));
			current.push_back({ .Item = review, .Body = held ? drafted->Body : std::string{ "\n" } });
		}
		const auto again    = core::feedback_redraft_items(draft, FeedbackShown, current, aSelected);
		auto       answered = std::vector<std::string>{ };
		for (const auto& item : FeedbackShown.Items) {
			if (std::ranges::find(again, item.Id) == again.end()) {
				answered.push_back(item.Id);
			}
		}
		if (auto brief = core::brief_feedback_replies(*FeedbackSource, FeedbackShown, draft, answered, { })) {
			FeedbackRepliesReplace = true;
			LocalDraft->draft_replies(std::move(*brief));
		}
	}

	auto workbench_window::feedback_answered() const -> std::vector<std::string>
	{
		auto out = FeedbackReviewsAnswered;
		for (const auto& entry : DraftRoster.Entries) {
			if (entry.ReplyToThread) {
				out.push_back("thread:" + *entry.ReplyToThread);
			}
		}
		if (FeedbackSource) {
			for (const auto& thread : FeedbackSource->Threads) {
				if (!thread.Posts.empty() && thread.Posts.back().Author == FeedbackSource->Viewer) {
					out.push_back("thread:" + thread.Id);
				}
			}
		}
		return out;
	}

	void workbench_window::draft_feedback_replies(std::vector<std::string> aItems)
	{
		if (LocalDraft == nullptr || !FeedbackSource || !LocalDraft->projection().Draft || LocalDraft->projection().Asking || application::running(FeedbackFixShown)) {
			return;
		}
		if (auto brief = core::brief_feedback_replies(*FeedbackSource, FeedbackShown, *LocalDraft->projection().Draft, feedback_answered(), aItems)) {
			FeedbackRepliesReplace = false;
			LocalDraft->draft_replies(std::move(*brief));
		}
	}

	void workbench_window::set_feedback_reply_dispatch(feedback_reply_dispatch aDispatch)
	{
		FeedbackReplyDispatch = std::move(aDispatch);
	}

	void workbench_window::feedback_replies_drafted(std::vector<core::feedback_drafted_reply> aReplies)
	{
		const auto delivered = [this, run = LocalDraft ? LocalDraft->projection().DraftedRepliesRun : 0U] {
			if (run != 0U && LocalDraft && LocalDraft->projection().DraftedRepliesRun == run) {
				DeliveredFeedbackRun = run;
				if (FeedbackOurs && FeedbackSource && LocalDraft->projection().Draft && feedback_tab_offered()) {
					present_feedback_stage(true);
				}
			}
		};
		auto threads = std::vector<std::pair<std::string, std::string>>{ };
		auto review  = QString{ };
		auto reviews = std::vector<std::string>{ };
		// RFC-BPR-0145 ([[BPR-2572]]). A redraft's words take the place of the
		// agent's earlier ones; a reply I edited was not asked for again.
		const auto replace = std::exchange(FeedbackRepliesReplace, false);
		auto*      box     = ConversationPanel != nullptr ? ConversationPanel->new_comment_editor() : nullptr;
		for (auto& reply : aReplies) {
			if (replace && reply.Thread.empty() && box != nullptr && !box->isReadOnly() && LocalDraft != nullptr && LocalDraft->projection().Draft) {
				// The earlier words in the comment box are the agent's own: the
				// new words go where they were.
				if (const auto* const earlier = core::drafted_reply_of(*LocalDraft->projection().Draft, reply.Item); earlier != nullptr && earlier->Body != reply.Body) {
					auto text = box->toPlainText();
					if (const auto at = text.indexOf(QString::fromStdString(earlier->Body)); at >= 0) {
						text.replace(at, static_cast<int>(QString::fromStdString(earlier->Body).size()), QString::fromStdString(reply.Body));
						box->setPlainText(text);
						continue;
					}
				}
			}
			if (!reply.Thread.empty()) {
				threads.emplace_back(std::move(reply.Thread), std::move(reply.Body));
				continue;
			}
			// A review's summary is answered in the pull request's comment.
			review += (review.isEmpty() ? QString{ } : QStringLiteral("\n\n")) + QString::fromStdString(reply.Body);
			reviews.push_back(reply.Item);
		}
		auto* const composer = ConversationPanel != nullptr ? ConversationPanel->new_comment_editor() : nullptr;
		if (!review.isEmpty() && composer != nullptr && !composer->isReadOnly()) {
			const auto existing = composer->toPlainText();
			composer->setPlainText(existing.trimmed().isEmpty() ? review : existing + QStringLiteral("\n\n") + review);
			FeedbackReviewsAnswered.insert(FeedbackReviewsAnswered.end(), reviews.begin(), reviews.end());
		} else {
			reviews.clear();
		}
		// Said as it is: how many, and where each kind waits. Replies counts
		// the conversations' alone, so the two are told apart.
		const auto said = [this, written = static_cast<int>(reviews.size())](const std::size_t aThreads) {
			const auto kept  = static_cast<int>(aThreads);
			const auto total = kept + written;
			auto       words = tr("The agent drafted no reply.");
			if (total != 0 && written == 0) {
				words = kept == 1 ? tr("1 reply drafted. It waits unsent in Replies.") : tr("%1 replies drafted. They wait unsent in Replies.").arg(kept);
			} else if (total != 0 && kept == 0) {
				words = written == 1 ? tr("1 reply drafted. It waits unsent in the pull request's comment box.")
									 : tr("%1 replies drafted. They wait unsent in the pull request's comment box.").arg(written);
			} else if (total != 0) {
				words = tr("%1 replies drafted: %2 in Replies, %3 in the pull request's comment box. None is sent.").arg(total).arg(kept).arg(written);
			}
			statusBar()->showMessage(words, 8000);
			present_feedback_fix_controls();
		};
		if (threads.empty() || !FeedbackReplyDispatch) {
			said(0U);
			delivered();
			return;
		}
		FeedbackReplyDispatch(std::move(threads), replace, [this, said, delivered](const std::optional<std::size_t> aMade) {
			delivered();
			if (!aMade) {
				statusBar()->showMessage(tr("The replies could not be kept as drafts. Nothing was sent."), 8000);
				return;
			}
			said(*aMade);
		});
	}

	void workbench_window::check_feedback(std::vector<std::string> aItems)
	{
		if (LocalDraft == nullptr || !FeedbackSource || !LocalDraft->projection().Draft) {
			return;
		}
		auto decided = core::decide_feedback_check(*LocalDraft->projection().Draft, *FeedbackSource, FeedbackShown, aItems, LocalDraft->projection().Asking);
		if (decided) {
			LocalDraft->check_feedback(std::move(*decided));
		} else {
			statusBar()->showMessage(QString::fromStdString(core::feedback_check_block_words(decided.error())), 6000);
		}
	}
} // namespace bpr::qt
