/// \file
/// \brief RFC-BPR-0122 ([[BPR-2105]]). Address feedback and Author's
/// Feedback tab.
///
/// \details Address feedback is offered on a Returned row of Home and on
/// the Overview's title line of the viewer's own pull request when the same
/// facts make it Returned (the core decides both). It is an ordinary control:
/// it starts no agent and sends nothing to GitHub. Pressed, the associated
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

#include "bpr/core/address_feedback.hpp"
#include "bpr/core/feedback_evaluation.hpp"
#include "bpr/core/feedback_fix.hpp"
#include "bpr/core/feedback_replies.hpp"
#include "bpr/core/local_draft_publication.hpp"
#include "bpr/qt/agent_feature.hpp"
#include "bpr/qt/author_worktree_dialog.hpp"
#include "bpr/qt/github_conversation_panel.hpp"
#include "bpr/qt/home_list.hpp"
#include "bpr/qt/local_draft_parts.hpp"
#include "bpr/qt/markdown_body_view.hpp"
#include "bpr/qt/pull_request_overview_page.hpp"
#include "bpr/qt/review_landing_model.hpp"
#include "bpr/qt/workbench_window.hpp"
#include "workbench_window_support.hpp"

#include <QAction>
#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QEvent>
#include <QFileDialog>
#include <QFontDatabase>
#include <QFrame>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMenu>
#include <QMouseEvent>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollArea>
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
		[[nodiscard]] auto mark_names(const application::local_draft_mark& aMark, const std::string_view aRepository, const std::int64_t aNumber) -> bool
		{
			return aMark.Owner + "/" + aMark.Name == aRepository && static_cast<std::int64_t>(aMark.Number) == aNumber;
		}
	} // namespace

	void workbench_window::build_author_feedback_page()
	{
		if (AuthorTabs == nullptr || TrayPages == nullptr) {
			return;
		}
		// The tab: last in Author's row, shown only for a draft associated
		// with a pull request (`feedback_tab_offered`).
		const auto index = AuthorTabs->addTab(tr("Feedback"));
		AuthorTabs->setTabToolTip(index, tr("The pull request's review, answered from your worktree. Nothing here changes GitHub."));
		AuthorTabs->setTabVisible(index, false);
		AuthorFeedbackPage = new QWidget{ TrayPages };
		AuthorFeedbackPage->setObjectName(QStringLiteral("workbenchAuthorFeedback"));
		AuthorFeedbackPage->setAccessibleName(tr("Feedback"));
		auto* const column = new QVBoxLayout{ AuthorFeedbackPage };
		column->setContentsMargins(12, 12, 12, 12);
		column->setSpacing(6);
		FeedbackHeading = new QLabel{ AuthorFeedbackPage };
		FeedbackHeading->setObjectName(QStringLiteral("workbenchFeedbackHeading"));
		FeedbackHeading->setTextFormat(Qt::PlainText);
		FeedbackHeading->setForegroundRole(QPalette::PlaceholderText);
		column->addWidget(FeedbackHeading);
		// RFC-BPR-0145 ([[BPR-2571]]). The four stages, the current one
		// marked, and its decision at the right; Iterate… opens a one-line
		// field under them, never a dialog.
		{
			auto* const strip = new QHBoxLayout{ };
			FeedbackStages    = new QLabel{ AuthorFeedbackPage };
			FeedbackStages->setObjectName(QStringLiteral("workbenchFeedbackStages"));
			FeedbackStages->setTextFormat(Qt::RichText);
			FeedbackStages->setWordWrap(true);
			column->addWidget(FeedbackStages);
			strip->addStretch(1);
			FeedbackAddressButton = new QToolButton{ AuthorFeedbackPage };
			FeedbackAddressButton->setObjectName(QStringLiteral("workbenchFeedbackAddress"));
			FeedbackAddressButton->setToolButtonStyle(Qt::ToolButtonTextOnly);
			FeedbackAddressButton->setPopupMode(QToolButton::MenuButtonPopup);
			auto* const menu           = new QMenu{ FeedbackAddressButton };
			FeedbackWithoutAgentAction = menu->addAction(tr("Without an Agent"));
			FeedbackWithoutAgentAction->setObjectName(QStringLiteral("workbenchFeedbackWithoutAgent"));
			FeedbackWithoutAgentAction->setStatusTip(tr("Decide each item yourself; no agent starts"));
			FeedbackAddressButton->setMenu(menu);
			connect(FeedbackAddressButton, &QToolButton::clicked, this, [this] { press_address_feedback(false); });
			connect(FeedbackWithoutAgentAction, &QAction::triggered, this, [this] { press_address_feedback(true); });
			strip->addWidget(FeedbackAddressButton, 0, Qt::AlignTop);
			FeedbackIterateButton = new QPushButton{ tr("Iterate…"), AuthorFeedbackPage };
			FeedbackIterateButton->setObjectName(QStringLiteral("workbenchFeedbackIterate"));
			FeedbackIterateButton->setFlat(true);
			connect(FeedbackIterateButton, &QPushButton::clicked, this, [this] {
				FeedbackIterateRow->setVisible(!FeedbackIterateRow->isVisible());
				if (FeedbackIterateRow->isVisible()) {
					FeedbackIterateField->setFocus(Qt::OtherFocusReason);
				}
			});
			strip->addWidget(FeedbackIterateButton, 0, Qt::AlignTop);
			FeedbackImplementButton = new QPushButton{ tr("Implement"), AuthorFeedbackPage };
			FeedbackImplementButton->setObjectName(QStringLiteral("workbenchFeedbackImplement"));
			FeedbackImplementButton->setDefault(true);
			connect(FeedbackImplementButton, &QPushButton::clicked, this, [this] { implement_feedback(); });
			strip->addWidget(FeedbackImplementButton, 0, Qt::AlignTop);
			FeedbackStopButton = new QPushButton{ tr("Stop"), AuthorFeedbackPage };
			FeedbackStopButton->setObjectName(QStringLiteral("workbenchFeedbackStop"));
			FeedbackStopButton->setToolTip(tr("Stop the agent. The last proposal stays as it was."));
			connect(FeedbackStopButton, &QPushButton::clicked, this, [this] {
				// [[BPR-2109]]. A fix run stops where it is; a question ends.
				if (application::running(FeedbackFixShown) && FeedbackChangeDispatch.Stop) {
					FeedbackChangeDispatch.Stop();
				} else if (LocalDraft != nullptr) {
					LocalDraft->stop_asking();
				}
			});
			strip->addWidget(FeedbackStopButton, 0, Qt::AlignTop);
			column->addLayout(strip);
			FeedbackIterateRow = new QWidget{ AuthorFeedbackPage };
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
			column->addWidget(FeedbackIterateRow);
			FeedbackIterateRow->hide();
		}
		// The one emphasis on the page: where the worktree stands.
		FeedbackHeadState = new QLabel{ AuthorFeedbackPage };
		FeedbackHeadState->setObjectName(QStringLiteral("workbenchFeedbackHeadState"));
		FeedbackHeadState->setTextFormat(Qt::PlainText);
		FeedbackHeadState->setWordWrap(true);
		auto stateFont = FeedbackHeadState->font();
		stateFont.setWeight(QFont::DemiBold);
		FeedbackHeadState->setFont(stateFont);
		column->addWidget(FeedbackHeadState);
		FeedbackHeadDetail = new QLabel{ AuthorFeedbackPage };
		FeedbackHeadDetail->setObjectName(QStringLiteral("workbenchFeedbackHeadDetail"));
		FeedbackHeadDetail->setTextFormat(Qt::PlainText);
		FeedbackHeadDetail->setWordWrap(true);
		FeedbackHeadDetail->setTextInteractionFlags(Qt::TextSelectableByMouse);
		column->addWidget(FeedbackHeadDetail);
		column->addSpacing(6);
		FeedbackItemsNote = new QLabel{ tr("Nothing you do here is sent to GitHub until you publish it, and no agent starts unless you ask one."), AuthorFeedbackPage };
		FeedbackItemsNote->setObjectName(QStringLiteral("workbenchFeedbackNote"));
		FeedbackItemsNote->setTextFormat(Qt::PlainText);
		FeedbackItemsNote->setWordWrap(true);
		FeedbackItemsNote->setForegroundRole(QPalette::PlaceholderText);
		column->addWidget(FeedbackItemsNote);
		// [[BPR-2106]]. How many there are, then the items, scrolling.
		FeedbackCounts = new QLabel{ AuthorFeedbackPage };
		FeedbackCounts->setObjectName(QStringLiteral("workbenchFeedbackCounts"));
		FeedbackCounts->setTextFormat(Qt::PlainText);
		FeedbackCounts->setWordWrap(true);
		// RFC-BPR-0145 AC07 ([[BPR-2573]]). Every unsent reply, read together.
		auto* const countsRow = new QHBoxLayout{ };
		countsRow->addWidget(FeedbackCounts, 1);
		FeedbackRepliesButton = new QPushButton{ tr("Replies"), AuthorFeedbackPage };
		FeedbackRepliesButton->setObjectName(QStringLiteral("workbenchFeedbackReplies"));
		FeedbackRepliesButton->setToolTip(tr("Read and edit every unsent reply on this pull request together. Nothing is sent."));
		connect(FeedbackRepliesButton, &QPushButton::clicked, this, [this] { open_replies(); });
		countsRow->addWidget(FeedbackRepliesButton, 0, Qt::AlignTop);
		column->addLayout(countsRow);
		// What the evaluation did, and Accept all.
		auto* const evaluationRow = new QHBoxLayout{ };
		FeedbackEvaluationLine    = new QLabel{ AuthorFeedbackPage };
		FeedbackEvaluationLine->setObjectName(QStringLiteral("workbenchFeedbackEvaluation"));
		FeedbackEvaluationLine->setTextFormat(Qt::PlainText);
		FeedbackEvaluationLine->setWordWrap(true);
		FeedbackEvaluationLine->setForegroundRole(QPalette::PlaceholderText);
		evaluationRow->addWidget(FeedbackEvaluationLine, 1);
		FeedbackAcceptAllButton = new QPushButton{ AuthorFeedbackPage };
		FeedbackAcceptAllButton->setObjectName(QStringLiteral("workbenchFeedbackAcceptAll"));
		FeedbackAcceptAllButton->setToolTip(tr("Take the agent's proposal as the disposition of every item you have not decided. Items you decided keep yours."));
		connect(FeedbackAcceptAllButton, &QPushButton::clicked, this, [this] {
			if (LocalDraft != nullptr && LocalDraft->projection().Draft) {
				static_cast<void>(LocalDraft->accept_feedback(FeedbackShown, core::accept_all_candidates(LocalDraft->projection().Draft->Evaluation, FeedbackShown)));
			}
		});
		evaluationRow->addWidget(FeedbackAcceptAllButton, 0, Qt::AlignTop);
		column->addLayout(evaluationRow);
		// RFC-BPR-0123 ([[BPR-2109]], [[BPR-2110]]). Fix accepted items, Check
		// the fix for every fixed item and Draft replies: each starts the
		// agent, so each wears its accent. The drawer is narrow, so they stand
		// one under another at their own width rather than squeeze the line.
		auto* const runs = new QVBoxLayout{ };
		runs->setSpacing(4);
		FeedbackFixButton = new QPushButton{ AuthorFeedbackPage };
		FeedbackFixButton->setObjectName(QStringLiteral("workbenchFeedbackFixAccepted"));
		connect(FeedbackFixButton, &QPushButton::clicked, this, [this] { fix_feedback({ }); });
		runs->addWidget(FeedbackFixButton, 0, Qt::AlignLeft);
		FeedbackCheckAllButton = new QPushButton{ AuthorFeedbackPage };
		FeedbackCheckAllButton->setObjectName(QStringLiteral("workbenchFeedbackCheckAll"));
		connect(FeedbackCheckAllButton, &QPushButton::clicked, this, [this] { check_feedback({ }); });
		runs->addWidget(FeedbackCheckAllButton, 0, Qt::AlignLeft);
		// RFC-BPR-0123 ([[BPR-2110]]). Draft replies asks the agent too.
		FeedbackDraftRepliesButton = new QPushButton{ AuthorFeedbackPage };
		FeedbackDraftRepliesButton->setObjectName(QStringLiteral("workbenchFeedbackDraftReplies"));
		connect(FeedbackDraftRepliesButton, &QPushButton::clicked, this, [this] { draft_feedback_replies({ }); });
		runs->addWidget(FeedbackDraftRepliesButton, 0, Qt::AlignLeft);
		column->addLayout(runs);
		FeedbackDraftRepliesButton->hide();
		FeedbackEvaluationLine->hide();
		FeedbackAcceptAllButton->hide();
		FeedbackFixButton->hide();
		FeedbackCheckAllButton->hide();
		// The fix run's changes, each file with the items the agent says it
		// is for (AC04); Keep and Revert as RFC-BPR-0115 defines.
		FeedbackChangeCard = new local_change_card{ AuthorFeedbackPage };
		FeedbackChangeCard->setObjectName(QStringLiteral("workbenchFeedbackChanges"));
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
		column->addWidget(FeedbackChangeCard);
		FeedbackChangeCard->hide();
		auto* const scroll = new QScrollArea{ AuthorFeedbackPage };
		scroll->setObjectName(QStringLiteral("workbenchFeedbackScroll"));
		scroll->setWidgetResizable(true);
		scroll->setFrameShape(QFrame::NoFrame);
		scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
		FeedbackItems = new QWidget{ scroll };
		FeedbackItems->setObjectName(QStringLiteral("workbenchFeedbackItems"));
		auto* const items = new QVBoxLayout{ FeedbackItems };
		items->setContentsMargins(0, 4, 0, 4);
		items->setSpacing(8);
		scroll->setWidget(FeedbackItems);
		column->addWidget(scroll, 1);
		TrayPages->addWidget(AuthorFeedbackPage);

		// Pull Request > Address Feedback, beside the author's other actions on it.
		AddressFeedbackAction = new QAction{ tr("Address &Feedback"), this };
		AddressFeedbackAction->setObjectName(QStringLiteral("addressFeedbackAction"));
		AddressFeedbackAction->setStatusTip(tr("Open your worktree for this pull request on Feedback; nothing changes on GitHub and no agent starts"));
		AddressFeedbackAction->setVisible(false);
		AddressFeedbackAction->setEnabled(false);
		connect(AddressFeedbackAction, &QAction::triggered, this, [this] { address_feedback(); });
		// RFC-BPR-0145 AC01: the same, starting no agent.
		AddressFeedbackPlainAction = new QAction{ tr("Address Feedback Without an Agent"), this };
		AddressFeedbackPlainAction->setObjectName(QStringLiteral("addressFeedbackPlainAction"));
		AddressFeedbackPlainAction->setStatusTip(tr("Open your worktree for this pull request on Feedback to decide each item yourself; no agent starts"));
		AddressFeedbackPlainAction->setVisible(false);
		AddressFeedbackPlainAction->setEnabled(false);
		connect(AddressFeedbackPlainAction, &QAction::triggered, this, [this] {
			FeedbackPressWaiting = false;
			address_feedback();
		});
		if (PullRequestMenu != nullptr) {
			PullRequestMenu->insertAction(DraftStateAction, AddressFeedbackAction);
			PullRequestMenu->insertAction(DraftStateAction, AddressFeedbackPlainAction);
		}
		if (OverviewPage != nullptr) {
			OverviewPage->set_address_feedback_dispatch([this] { address_feedback(); });
		}
		// Home: the Returned row's own button, and its menu.
		if (HomeList != nullptr) {
			HomeList->set_address_feedback_dispatch([this](const core::queue_item& aItem) { address_feedback_from_home(aItem); });
		}
		if (HomeRowMenu != nullptr && HomeOpenPreparationAction != nullptr) {
			auto* const homeAction = new QAction{ home_address_feedback_text(), HomeRowMenu };
			homeAction->setObjectName(QStringLiteral("homeAddressFeedbackAction"));
			homeAction->setStatusTip(tr("Opens your worktree for this pull request on Feedback; nothing changes on GitHub and no agent starts"));
			homeAction->setVisible(false);
			HomeRowMenu->insertAction(HomeOpenPreparationAction, homeAction);
			connect(homeAction, &QAction::triggered, this, [this] {
				if (const auto target = home_review_target(); target && std::holds_alternative<core::queue_item>(*target)) {
					address_feedback_from_home(std::get<core::queue_item>(*target));
				}
			});
			connect(HomeRowMenu, &QMenu::aboutToShow, this, [this, homeAction] {
				const auto target = home_review_target();
				homeAction->setVisible(target && std::holds_alternative<core::queue_item>(*target) && core::address_feedback_offered(std::get<core::queue_item>(*target)));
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
		// The pull request's own header: not while its draft shows in its place.
		const auto offered = AddressFeedbackOffered && !LocalDraftShown;
		if (OverviewPage != nullptr) {
			OverviewPage->set_address_feedback_offered(offered);
		}
		if (AddressFeedbackAction != nullptr) {
			AddressFeedbackAction->setVisible(offered);
			AddressFeedbackAction->setEnabled(offered);
		}
		if (AddressFeedbackPlainAction != nullptr) {
			AddressFeedbackPlainAction->setVisible(offered);
			AddressFeedbackPlainAction->setEnabled(offered);
		}
	}

	void workbench_window::address_feedback()
	{
		const auto& pullRequest = WorktreeShown.PullRequest;
		// The draft associated with the shown pull request: the host's, once
		// it has checked it is still there; until then Home's mark.
		auto associated = WorktreeShown.Associated;
		if (!associated && pullRequest) {
			const auto repository = pullRequest->Repository.Owner + "/" + pullRequest->Repository.Name;
			const auto mark       = std::ranges::find_if(DraftHome.Marks, [&](const application::local_draft_mark& aMark) {
				return mark_names(aMark, repository, static_cast<std::int64_t>(pullRequest->Number));
			});
			if (mark != DraftHome.Marks.end()) {
				associated = mark->Id;
			}
		}
		// RFC-BPR-0145 AC01. Once the items are read the press is decided:
		// Evaluate feedback starts, or the workflow only opens.
		if (!FeedbackPressWaiting) {
			FeedbackPressWaiting = true;
		}
		switch (core::decide_address_feedback(pullRequest.has_value(), associated.has_value())) {
		case core::address_feedback_step::open_feedback:
			FeedbackTabWanted = true;
			if (WorktreeDispatch.Open) {
				WorktreeDispatch.Open(*associated);
			} else if (ResumeDraftDispatch) {
				ResumeDraftDispatch(*associated);
			}
			return;
		case core::address_feedback_step::choose_worktree:
			// In Author, where the reason shows if the folder is refused.
			if (author_case().has_value() && current_modality() != review_modality::author) {
				choose_modality(review_modality::author);
			}
			if (!WorktreeDispatch.ChooseExisting) {
				return;
			}
			{
				// The folder chooser Choose Existing… and Prepare Pull Request… use.
				const auto title  = tr("Choose the Folder Where the Branch Is Checked Out");
				const auto chosen = WorktreeFolderChooser ? WorktreeFolderChooser(title, QString{ }) : QFileDialog::getExistingDirectory(this, title);
				// Cancelled: nothing is asked, so nothing opens on Feedback later.
				FeedbackTabWanted = !chosen.isEmpty();
				if (!FeedbackTabWanted) {
					FeedbackPressWaiting.reset();
				}
				if (FeedbackTabWanted) {
					WorktreeDispatch.ChooseExisting(chosen.toStdString());
				}
			}
			return;
		case core::address_feedback_step::wait:
			FeedbackPressWaiting.reset();
			statusBar()->showMessage(tr("The pull request is still being read. Address feedback again in a moment."), 8000);
			return;
		}
	}

	void workbench_window::address_feedback_from_home(const core::queue_item& aItem)
	{
		if (!core::address_feedback_offered(aItem)) {
			return;
		}
		// The pull request opens, so its conversations are read behind the
		// draft ([[BPR-2106]]); once its head is read its associated draft
		// opens on Feedback, or the worktree is asked for.
		AddressFeedbackWaiting = address_feedback_wait{ .Repository = aItem.Ref.Repository, .Number = aItem.Ref.Number };
		open_pull_request_item(aItem);
		follow_address_feedback();
	}

	void workbench_window::follow_address_feedback()
	{
		// A press waiting for its pull request: acted on once the worktree
		// host has that pull request's head.
		if (AddressFeedbackWaiting && WorktreeShown.PullRequest && !LocalDraftShown) {
			const auto& shown = *WorktreeShown.PullRequest;
			if (shown.Repository.Owner + "/" + shown.Repository.Name == AddressFeedbackWaiting->Repository
				&& static_cast<std::int64_t>(shown.Number) == AddressFeedbackWaiting->Number && author_case().has_value()) {
				AddressFeedbackWaiting.reset();
				// After the host's publication returns: the folder chooser is modal.
				QTimer::singleShot(0, this, [this] { address_feedback(); });
				return;
			}
		}
		// A folder refused: nothing opens on Feedback; the reason shows in Author.
		if (FeedbackTabWanted && !LocalDraftShown && WorktreeShown.Activity == core::worktree_activity::idle && WorktreeShown.Outcome
			&& WorktreeShown.Outcome->Refusal != core::worktree_refusal::none) {
			FeedbackTabWanted = false;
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
		apply_author_offer();
		if (current_modality() != review_modality::author) {
			choose_modality(review_modality::author);
		}
		AuthorTabs->setTabVisible(author_feedback_tab, true);
		if (AuthorTabs->currentIndex() != author_feedback_tab) {
			AuthorTabs->setCurrentIndex(author_feedback_tab);
		} else {
			show_author_tab(author_feedback_tab);
		}
		remember_author_mode();
	}

	void workbench_window::present_author_feedback()
	{
		if (AuthorFeedbackPage == nullptr || AuthorTabs == nullptr) {
			return;
		}
		const auto offered = feedback_tab_offered();
		if (AuthorTabs->isTabVisible(author_feedback_tab) != offered) {
			AuthorTabs->setTabVisible(author_feedback_tab, offered);
		}
		if (!offered) {
			if (AuthorTabs->currentIndex() == author_feedback_tab) {
				AuthorTabs->setCurrentIndex(author_workflow_tab);
			}
			FeedbackHeadShown = { };
			FeedbackBuilt     = false;
			// A draft shown again asks again where its conversations are.
			FeedbackAnchorsAsked.clear();
			FeedbackAskedFor = 0U;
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
		const auto number = draft.Association ? draft.Association->Number : std::uint64_t{ 0U };
		FeedbackHeading->setText(number == 0U ? tr("Feedback") : tr("Feedback on #%1").arg(number));
		const auto words = feedback_head_words_of(head, QString::fromStdString(draft.Branch));
		FeedbackHeadState->setText(words.State);
		FeedbackHeadDetail->setText(author_worktree_wrappable(words.Detail));
		FeedbackHeadDetail->setVisible(!words.Detail.isEmpty());
		// A recovery task in the danger ink; a label in the ordinary one.
		auto statePalette = palette();
		if (head.recovery()) {
			statePalette.setColor(QPalette::WindowText, palette().color(QPalette::Window).lightness() < 128 ? QColor{ 248, 81, 73 } : QColor{ 207, 34, 46 });
		}
		FeedbackHeadState->setPalette(statePalette);
		present_feedback_items();
		// Feedback's dispositions show on the replies.
		present_replies();
	}

	// --- RFC-BPR-0122 ([[BPR-2106]]): the items ---------------------------------

	namespace {
		[[nodiscard]] auto disposition_words(const core::feedback_disposition aDisposition) -> QString
		{
			switch (aDisposition) {
			case core::feedback_disposition::fix:                  return workbench_window::tr("Fix");
			case core::feedback_disposition::reply_only:           return workbench_window::tr("Reply only");
			case core::feedback_disposition::wont_change:          return workbench_window::tr("Won't change");
			case core::feedback_disposition::already_addressed:    return workbench_window::tr("Already addressed");
			case core::feedback_disposition::not_from_this_change: return workbench_window::tr("Not from this change");
			}
			return { };
		}

		[[nodiscard]] auto login_words(const std::string& aLogin) -> QString
		{
			return aLogin.empty() ? workbench_window::tr("Someone") : QStringLiteral("@") + QString::fromStdString(aLogin);
		}

		[[nodiscard]] auto same_repository(const std::string& aLeft, const std::string& aRight) -> bool
		{
			return QString::fromStdString(aLeft).compare(QString::fromStdString(aRight), Qt::CaseInsensitive) == 0;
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

		/// A body as tall as its text at its width, or at the page's before
		/// it is laid out.
		void fit_body(markdown_body_view& aBody)
		{
			const auto* const page  = aBody.window();
			const auto        guess = (aBody.parentWidget() != nullptr && aBody.parentWidget()->width() > 40 ? aBody.parentWidget()->width() : (page != nullptr ? page->width() / 3 : 360)) - 20;
			const auto        width = aBody.isVisible() && aBody.width() > 16 ? aBody.width() : guess;
			aBody.setFixedHeight(aBody.heightForWidth(std::max(1, width)));
		}

		/// Fits every post body among the items.
		void fit_bodies(QWidget& aItems)
		{
			for (auto* const widget : aItems.findChildren<QWidget*>(QStringLiteral("workbenchFeedbackPostBody"))) {
				fit_body(*static_cast<markdown_body_view*>(widget));
			}
		}

		/// Fits every body of the items again when their width changes.
		class feedback_body_fitter final : public QObject
		{
		public:
			explicit feedback_body_fitter(QWidget* aItems)
				: QObject(aItems)
			{
				aItems->installEventFilter(this);
			}

		protected:
			auto eventFilter(QObject* aWatched, QEvent* aEvent) -> bool override
			{
				if (aEvent->type() == QEvent::Resize) {
					fit_bodies(*static_cast<QWidget*>(aWatched));
				}
				return QObject::eventFilter(aWatched, aEvent);
			}
		};

		/// One comment or summary, as Comments renders it: its author, then
		/// its body through the safe Markdown reader.
		void add_post(QVBoxLayout& aColumn, QWidget* aParent, const std::string& aAuthor, const std::string& aBody, const std::string& aIdentity)
		{
			auto* const author = new QLabel{ login_words(aAuthor), aParent };
			author->setObjectName(QStringLiteral("workbenchFeedbackPostAuthor"));
			author->setTextFormat(Qt::PlainText);
			auto font = author->font();
			font.setWeight(QFont::DemiBold);
			author->setFont(font);
			aColumn.addWidget(author);
			auto* const body = new markdown_body_view{ aParent };
			body->setObjectName(QStringLiteral("workbenchFeedbackPostBody"));
			body->set_in_place(true);
			auto policy = body->sizePolicy();
			policy.setHorizontalPolicy(QSizePolicy::Ignored);
			body->setSizePolicy(policy);
			body->setMinimumWidth(0);
			// In place, as tall as its text at the card's width; the page scrolls.
			body->set_height_observer([body] { fit_body(*body); });
			body->set_body(aBody, "feedback-" + aIdentity);
			aColumn.addWidget(body);
		}

		/// RFC-BPR-0145 ([[BPR-2571]]). A card selected for Iterate… is drawn
		/// with a heavier frame in the selection's ink.
		void show_feedback_selected(QFrame& aCard, const bool aSelected)
		{
			aCard.setProperty("bprSelected", aSelected);
			aCard.setFrameShape(aSelected ? QFrame::Box : QFrame::StyledPanel);
			aCard.setFrameShadow(aSelected ? QFrame::Plain : QFrame::Raised);
			aCard.setLineWidth(aSelected ? 2 : 1);
			auto ink = aCard.palette();
			ink.setColor(QPalette::WindowText, aSelected ? aCard.palette().color(QPalette::Highlight) : QApplication::palette(&aCard).color(QPalette::WindowText));
			aCard.setPalette(ink);
			aCard.setAccessibleDescription(aSelected ? workbench_window::tr("Selected: Iterate… is about it") : QString{ });
			// [[BPR-2607]]. Its Select box says the same.
			for (auto* const box : aCard.findChildren<QCheckBox*>(QStringLiteral("workbenchFeedbackSelect"))) {
				const QSignalBlocker quiet{ box };
				box->setChecked(aSelected);
			}
		}

		/// A click on a card, or Space on it, selects it for Iterate….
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
				const auto item = aWatched->property("bprFeedbackItem").toString().toStdString();
				if (aEvent->type() == QEvent::MouseButtonRelease && static_cast<QMouseEvent*>(aEvent)->button() == Qt::LeftButton) {
					Toggle(item);
					return false;
				}
				if (aEvent->type() == QEvent::KeyPress && static_cast<QKeyEvent*>(aEvent)->key() == Qt::Key_Space) {
					Toggle(item);
					return true;
				}
				return false;
			}

		private:
			std::function<void(std::string)> Toggle;
		};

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

		/// [[BPR-2607]]. The agent's words as a label, each code reference the
		/// core finds in them (`core::references_in`) a link that opens those
		/// lines of the candidate. A link names its place in the label's own
		/// list, never an address, and nothing else in the words is markup.
		[[nodiscard]] auto linked_words(const QString& aLead, const std::string& aText, const core::local_draft_candidate* aCandidate, QWidget* aParent, const QString& aName,
										const open_lines& aOpen) -> QLabel*
		{
			auto        references = aCandidate == nullptr ? std::vector<core::feedback_text_reference>{ } : core::references_in(aText, *aCandidate);
			auto* const label      = new QLabel{ aParent };
			label->setObjectName(aName);
			label->setWordWrap(true);
			if (references.empty()) {
				label->setTextFormat(Qt::PlainText);
				label->setText(aLead + QString::fromStdString(aText));
				label->setTextInteractionFlags(Qt::TextSelectableByMouse);
				return label;
			}
			auto html = aLead.toHtmlEscaped();
			auto at   = std::size_t{ 0U };
			for (std::size_t index = 0U; index < references.size(); ++index) {
				const auto& reference = references[index];
				html += QString::fromUtf8(aText.data() + at, static_cast<qsizetype>(reference.At - at)).toHtmlEscaped();
				html += QStringLiteral("<a href=\"%1\">%2</a>").arg(index).arg(QString::fromUtf8(aText.data() + reference.At, static_cast<qsizetype>(reference.Length)).toHtmlEscaped());
				at = reference.At + reference.Length;
			}
			html += QString::fromUtf8(aText.data() + at, static_cast<qsizetype>(aText.size() - at)).toHtmlEscaped();
			html.replace(QLatin1Char('\n'), QStringLiteral("<br>"));
			label->setTextFormat(Qt::RichText);
			label->setText(html);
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

		/// RFC-BPR-0123 ([[BPR-2108]]). The agent's proposal on an item, in
		/// the agent's ink until it is taken: what it proposes, why, its plan
		/// for a Fix and the lines it cites; Accept takes it as the
		/// disposition. An item asked about and not answered says so.
		/// [[BPR-2607]]: a code reference in the reason or plan opens its lines.
		void add_proposal(QVBoxLayout& aColumn, QWidget& aCard, const core::feedback_item_evaluation& aState, const QString& aAgent, const bool aAcceptable,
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
			auto* const block    = new QWidget{ &aCard };
			block->setObjectName(QStringLiteral("workbenchFeedbackProposal"));
			block->setProperty("bprVerdict", QString::fromUtf8(core::stable_name(proposal.Verdict).data()));
			auto* const lines = new QVBoxLayout{ block };
			lines->setContentsMargins(0, 2, 0, 2);
			lines->setSpacing(2);
			auto* const head = new QHBoxLayout{ };
			auto* const lead = new QLabel{ aState.Accepted ? workbench_window::tr("%1 proposed %2. Accepted.").arg(aAgent, verdict_words(proposal.Verdict))
														   : workbench_window::tr("%1 proposes %2").arg(aAgent, verdict_words(proposal.Verdict)),
										   block };
			lead->setObjectName(QStringLiteral("workbenchFeedbackProposalLead"));
			lead->setTextFormat(Qt::PlainText);
			lead->setWordWrap(true);
			auto leadFont = lead->font();
			leadFont.setWeight(QFont::DemiBold);
			lead->setFont(leadFont);
			if (aState.Accepted) {
				lead->setForegroundRole(QPalette::PlaceholderText);
			} else {
				apply_agent_accent(*lead, aCard.palette());
			}
			head->addWidget(lead, 1);
			// RFC-BPR-0145 AC03. What this round changed.
			if (aState.Revised) {
				auto* const changed = new QLabel{ workbench_window::tr("Changed"), block };
				changed->setObjectName(QStringLiteral("workbenchFeedbackProposalChanged"));
				changed->setToolTip(workbench_window::tr("The agent proposed something else for this item in the round before."));
				auto ink = changed->palette();
				ink.setColor(QPalette::WindowText, aCard.palette().color(QPalette::Highlight));
				changed->setPalette(ink);
				changed->setFont(leadFont);
				head->addWidget(changed, 0, Qt::AlignTop);
			}
			if (!aState.Accepted && aAcceptable) {
				auto* const accept = new QPushButton{ workbench_window::tr("Accept"), block };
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
			if (proposal.Verdict == core::feedback_verdict::needs_your_answer) {
				auto* const answer = new QLineEdit{ QString::fromStdString(aState.Answer), block };
				answer->setObjectName(QStringLiteral("workbenchFeedbackAnswer"));
				answer->setAccessibleName(workbench_window::tr("Your answer"));
				answer->setPlaceholderText(workbench_window::tr("Answer in a sentence, or leave it open"));
				answer->setMaxLength(static_cast<int>(core::maximum_feedback_answer_bytes / 4U));
				QObject::connect(answer, &QLineEdit::editingFinished, block, [answer, was = aState.Answer, give = std::move(aAnswer)] {
					if (const auto text = answer->text().trimmed().toStdString(); text != was) {
						give(text);
					}
				});
				lines->addWidget(answer);
			}
			if (!aState.Current) {
				lines->addWidget(quiet_label(workbench_window::tr("Someone commented since this was proposed."), block, QStringLiteral("workbenchFeedbackProposalStale")));
			}
			aColumn.addWidget(block);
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
		present_author_feedback();
	}

	void workbench_window::present_feedback_items()
	{
		const auto& draft  = *LocalDraft->projection().Draft;
		const auto* latest = core::latest_candidate(draft);
		// The read is this draft's pull request's, or Feedback claims nothing.
		const auto ours = FeedbackSource && draft.Association && FeedbackSource->Number == draft.Association->Number
			&& same_repository(FeedbackSource->Repository, draft.Association->Owner + "/" + draft.Association->Name);
		auto list = ours ? core::select_feedback_items(*FeedbackSource, draft.Feedback) : core::feedback_list{ };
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
			FeedbackCounts->setText(tr("%n to answer", nullptr, static_cast<int>(list.Items.size())) + QStringLiteral(". ")
									+ tr("%n waiting on the reviewer", nullptr, static_cast<int>(list.Awaiting.size())) + QStringLiteral(". ")
									+ tr("%n resolved", nullptr, static_cast<int>(list.Resolved)) + QStringLiteral("."));
		}
		// [[BPR-2607]]. A card has its Select box while an agent can be asked.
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
		}
		// RFC-BPR-0145 AC01. A press from Home, the header or the menu, now
		// that its items are read: Evaluate feedback starts, or nothing does.
		if (FeedbackPressWaiting && ours && !LocalDraft->projection().Asking) {
			const auto withoutAgent = !*FeedbackPressWaiting;
			FeedbackPressWaiting.reset();
			press_address_feedback(withoutAgent);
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

	void workbench_window::present_feedback_stage(const bool aOurs)
	{
		FeedbackOurs           = aOurs;
		const auto& projection = LocalDraft->projection();
		const auto  evaluating = (projection.Asking && projection.AskingThread == core::local_feedback_thread) || application::running(FeedbackFixShown);
		const auto  current    = aOurs && core::evaluation_current(FeedbackEvaluationShown, FeedbackShown);
		const auto& local      = LocalDraft->local_projection();
		const auto  unpushed   = local.Push.State == core::local_push_state::ahead;
		// The stage, from what exists ([[BPR-2571]]); nothing here is a mode.
		FeedbackStageShown = core::decide_feedback_stage({ .Evaluated = current, .Unpushed = unpushed, .UnsentReplies = aOurs ? RepliesShown.Entries.size() : std::size_t{ 0U } });
		auto strip         = QString{ };
		for (const auto stage : { core::feedback_stage::feedback, core::feedback_stage::proposal, core::feedback_stage::changes_and_replies, core::feedback_stage::published }) {
			// A stage's name never breaks; the strip wraps between stages.
			const auto words = QString::fromUtf8(core::stage_words(stage).data()).toHtmlEscaped().replace(QLatin1Char(' '), QStringLiteral("&nbsp;"));
			if (!strip.isEmpty()) {
				strip += QStringLiteral("&nbsp; › ");
			}
			// Done, here, still to come: no colour of its own.
			strip += stage == FeedbackStageShown ? QStringLiteral("<b>%1</b>").arg(words) : stage < FeedbackStageShown ? QStringLiteral("✓&nbsp;%1").arg(words)
																													   : words;
		}
		FeedbackStages->setText(strip);
		FeedbackStages->setAccessibleName(tr("Stage: %1").arg(QString::fromUtf8(core::stage_words(FeedbackStageShown).data())));
		FeedbackStages->setVisible(aOurs);

		// The stage's decision; while the agent works, only Stop.
		const auto agent    = projection.AgentAvailable && LocalDraft->evaluation_offered();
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
		FeedbackIterateButton->setVisible(proposal);
		FeedbackIterateButton->setEnabled(agent && !projection.Asking);
		FeedbackIterateButton->setToolTip(agent ? tr("Say what to change, about the whole proposal or the items you selected. The agent revises it; nothing else changes.")
												: tr("Choose an agent in the status bar to iterate on the proposal."));
		FeedbackImplementButton->setVisible(proposal);
		// RFC-BPR-0145 AC04 ([[BPR-2109]]). The proposal as shown, accepted,
		// then one fix run over the items to fix. No question between.
		const auto fixes     = core::feedback_fix_candidates(core::with_proposals_accepted(FeedbackEvaluationShown, FeedbackShown));
		const auto implement = LocalDraft->feedback_fix_offered() && FeedbackFixAvailable && !projection.Asking;
		FeedbackImplementButton->setEnabled(implement && (!fixes.empty() || !core::accept_all_candidates(FeedbackEvaluationShown, FeedbackShown).empty()));
		FeedbackImplementButton->setToolTip(!LocalDraft->feedback_fix_offered() ? tr("Implementing needs your own Git and an agent. Decide and fix each item yourself.")
												: !FeedbackFixAvailable         ? FeedbackFixWhy
												: fixes.empty()                 ? tr("Take every proposal as shown. Nothing is proposed to fix.")
																				: tr("Take every proposal as shown and have the agent fix the %n item(s) to fix in your worktree. It makes no commit and sends nothing.",
																					 nullptr, static_cast<int>(fixes.size())));
		if (!fixes.empty()) {
			wear_agent_accent(*FeedbackImplementButton, palette());
		} else {
			wear_ordinary_roles(*FeedbackImplementButton);
		}
		if (!proposal && FeedbackIterateRow->isVisible()) {
			FeedbackIterateRow->hide();
		}
		const auto selected = static_cast<int>(FeedbackSelected.size());
		FeedbackIterateAbout->setText(selected == 0       ? tr("About the whole proposal. Return sends it; click an item to make it about that item.")
										  : selected == 1 ? tr("About the 1 selected item. Return sends it.")
														  : tr("About the %1 selected items. Return sends it.").arg(selected));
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
		const auto agent   = projection.AgentAvailable && LocalDraft->evaluation_offered();
		if (core::decide_feedback_press(FeedbackStageShown, current, agent, !FeedbackShown.Items.empty(), aWithoutAgent) != core::feedback_press::evaluate) {
			return;
		}
		// RFC-BPR-0123 AC01 ([[BPR-2607]]): the selected items, or every open one.
		if (auto brief = core::brief_feedback_evaluation(*FeedbackSource, FeedbackShown, FeedbackSelected)) {
			// As Iterate… does, the selection was for this press.
			FeedbackSelected.clear();
			for (auto* const card : FeedbackItems->findChildren<QFrame*>(QStringLiteral("workbenchFeedbackItem"), Qt::FindDirectChildrenOnly)) {
				show_feedback_selected(*card, false);
			}
			LocalDraft->evaluate_feedback(std::move(*brief));
		}
	}

	void workbench_window::send_feedback_iteration()
	{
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
		for (auto* const card : FeedbackItems->findChildren<QFrame*>(QStringLiteral("workbenchFeedbackItem"), Qt::FindDirectChildrenOnly)) {
			show_feedback_selected(*card, std::ranges::find(FeedbackSelected, card->property("bprFeedbackItem").toString().toStdString()) != FeedbackSelected.end());
		}
		present_feedback_stage(FeedbackOurs);
	}

	void workbench_window::build_feedback_items(const core::feedback_list& aList)
	{
		auto* const column = static_cast<QVBoxLayout*>(FeedbackItems->layout());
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
		const auto  newInk  = palette().color(QPalette::Highlight);
		const auto  placeOf = [this](const std::string& aItem) -> const core::feedback_placement* {
			const auto found = std::ranges::find(FeedbackPlacementsShown, aItem, &core::feedback_placement::Item);
			return found == FeedbackPlacementsShown.end() ? nullptr : &*found;
		};
		for (const auto& item : aList.Items) {
			auto* const card = new QFrame{ FeedbackItems };
			card->setObjectName(QStringLiteral("workbenchFeedbackItem"));
			card->setProperty("bprFeedbackItem", QString::fromStdString(item.Id));
			card->setFocusPolicy(Qt::StrongFocus);
			card->installEventFilter(new feedback_card_selector{ card, [this](std::string aItem) { toggle_feedback_selection(aItem); } });
			show_feedback_selected(*card, std::ranges::find(FeedbackSelected, item.Id) != FeedbackSelected.end());
			auto* const lines = new QVBoxLayout{ card };
			lines->setContentsMargins(10, 8, 10, 10);
			lines->setSpacing(4);
			// Who raised it and what it is; under it its marks and the
			// disposition, so a narrow tray wraps the title, never the card.
			auto* const top   = new QHBoxLayout{ };
			auto        title = QString{ };
			switch (item.Kind) {
			case core::feedback_item_kind::conversation:
				title = tr("%1 on %2").arg(login_words(item.RaisedBy), QString::fromStdString(item.Path) + (item.Line ? QStringLiteral(":%1").arg(*item.Line) : QString{ }));
				break;
			case core::feedback_item_kind::review:       title = tr("%1's review").arg(login_words(item.RaisedBy)); break;
			case core::feedback_item_kind::failed_check: title = tr("%1 failed on the head").arg(QString::fromStdString(source.Checks[item.Source].Name)); break;
			}
			auto* const heading = new QLabel{ title, card };
			heading->setObjectName(QStringLiteral("workbenchFeedbackItemTitle"));
			heading->setTextFormat(Qt::PlainText);
			heading->setWordWrap(true);
			auto headingFont = heading->font();
			headingFont.setWeight(QFont::DemiBold);
			heading->setFont(headingFont);
			// [[BPR-2607]]. The selection's visible control leads the title,
			// as a list's does: a click on the card selects it too. Selected,
			// Iterate… is about it, and a first evaluation asks about it alone.
			if (FeedbackSelectable) {
				auto* const headRow = new QHBoxLayout{ };
				auto* const select  = new QCheckBox{ card };
				select->setObjectName(QStringLiteral("workbenchFeedbackSelect"));
				select->setProperty("bprFeedbackItem", QString::fromStdString(item.Id));
				select->setAccessibleName(tr("Select %1").arg(title));
				select->setToolTip(tr("Select items to have the agent evaluate, or iterate on, only those. With none selected it is about every item."));
				select->setChecked(std::ranges::find(FeedbackSelected, item.Id) != FeedbackSelected.end());
				connect(select, &QCheckBox::toggled, this, [this, id = item.Id](const bool aOn) {
					if (aOn != (std::ranges::find(FeedbackSelected, id) != FeedbackSelected.end())) {
						toggle_feedback_selection(id);
					}
				});
				headRow->addWidget(select, 0, Qt::AlignTop);
				headRow->addWidget(heading, 1);
				lines->addLayout(headRow);
			} else {
				lines->addWidget(heading);
			}
			if (item.NewReply) {
				// The one emphasis of a card: someone answered since.
				auto* const mark = new QLabel{ item.Kind == core::feedback_item_kind::failed_check ? tr("Failed again") : tr("New reply"), card };
				mark->setObjectName(QStringLiteral("workbenchFeedbackNewReply"));
				auto markPalette = mark->palette();
				markPalette.setColor(QPalette::WindowText, newInk);
				mark->setPalette(markPalette);
				mark->setFont(headingFont);
				top->addWidget(mark);
			}
			if (item.Outdated) {
				top->addWidget(quiet_label(tr("Outdated"), card, QStringLiteral("workbenchFeedbackOutdated")));
			}
			auto* const choice = new QComboBox{ card };
			choice->setObjectName(QStringLiteral("workbenchFeedbackDisposition"));
			choice->setAccessibleName(tr("Disposition"));
			choice->setToolTip(tr("Your plan for this item. It is kept with your draft; nothing is sent to GitHub."));
			choice->addItem(tr("Not decided"));
			for (const auto disposition : core::dispositions_for(item.Kind)) {
				choice->addItem(disposition_words(disposition), QString::fromUtf8(core::stable_name(disposition).data()));
				if (item.Disposition == std::optional{ disposition }) {
					choice->setCurrentIndex(choice->count() - 1);
				}
			}
			connect(choice, &QComboBox::activated, this, [this, id = item.Id, seen = item.Latest, choice](const int aIndex) {
				if (LocalDraft != nullptr) {
					LocalDraft->set_feedback_disposition(id, core::parse_feedback_disposition(choice->itemData(aIndex).toString().toStdString()), seen);
				}
			});
			top->addStretch(1);
			top->addWidget(choice);
			lines->addLayout(top);
			{
				const auto state = core::evaluation_of(FeedbackEvaluationShown, item);
				const auto agent = QString::fromStdString(FeedbackEvaluationShown && !FeedbackEvaluationShown->AgentName.empty() ? FeedbackEvaluationShown->AgentName : std::string{ "The agent" });
				add_proposal(
					*lines, *card, state, agent, state.Proposal && core::disposition_of(state.Proposal->Verdict).has_value(),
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

			// RFC-BPR-0123 ([[BPR-2109]]) AC04. What the fix run says it did
			// for the item, as its claim; an item's own Fix; Check the fix.
			{
				const auto* const fix   = core::fix_of(*LocalDraft->projection().Draft, item.Id);
				const auto        agent = QString::fromStdString(LocalDraft->projection().Draft->FeedbackFix && !LocalDraft->projection().Draft->FeedbackFix->AgentName.empty()
																	 ? LocalDraft->projection().Draft->FeedbackFix->AgentName
																	 : std::string{ "The agent" });
				if (fix != nullptr) {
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
					auto* const lead = new QLabel{ words, card };
					lead->setObjectName(QStringLiteral("workbenchFeedbackFixReport"));
					lead->setProperty("bprOutcome", QString::fromUtf8(core::stable_name(fix->Outcome).data()));
					lead->setTextFormat(Qt::PlainText);
					lead->setWordWrap(true);
					lead->setTextInteractionFlags(Qt::TextSelectableByMouse);
					apply_agent_accent(*lead, card->palette());
					lines->addWidget(lead);
					if (!fix->Summary.empty()) {
						auto* const said = new QLabel{ fix->Outcome == core::feedback_fix_outcome::could_not ? tr("Why: %1").arg(QString::fromStdString(fix->Summary)) : QString::fromStdString(fix->Summary), card };
						said->setObjectName(QStringLiteral("workbenchFeedbackFixSummary"));
						said->setTextFormat(Qt::PlainText);
						said->setWordWrap(true);
						said->setTextInteractionFlags(Qt::TextSelectableByMouse);
						lines->addWidget(said);
					}
					if (fix->Claim) {
						lines->addWidget(quiet_label(tr("Check the fix: %1, the agent claims. %2").arg(QString::fromUtf8(core::check_claim_words(*fix->Claim).data()), QString::fromStdString(fix->Evidence)).trimmed(),
													 card, QStringLiteral("workbenchFeedbackCheckClaim")));
					}
				}
				const auto fixable   = LocalDraft->feedback_fix_offered() && item.Disposition == std::optional{ core::feedback_disposition::fix };
				const auto checkable = LocalDraft->feedback_fix_offered() && fix != nullptr && fix->Outcome == core::feedback_fix_outcome::changed;
				if (fixable || checkable) {
					auto* const row = new QHBoxLayout{ };
					if (fixable) {
						auto* const button = new QPushButton{ fix != nullptr ? tr("Fix again") : tr("Fix"), card };
						button->setObjectName(QStringLiteral("workbenchFeedbackItemFix"));
						button->setProperty("bprFeedbackItem", QString::fromStdString(item.Id));
						wear_agent_accent(*button, palette());
						connect(button, &QPushButton::clicked, this, [this, id = item.Id] { fix_feedback({ id }); });
						row->addWidget(button);
					}
					if (checkable) {
						auto* const button = new QPushButton{ tr("Check the fix"), card };
						button->setObjectName(QStringLiteral("workbenchFeedbackItemCheck"));
						button->setProperty("bprFeedbackItem", QString::fromStdString(item.Id));
						wear_agent_accent(*button, palette());
						connect(button, &QPushButton::clicked, this, [this, id = item.Id] { check_feedback({ id }); });
						row->addWidget(button);
					}
					row->addStretch(1);
					lines->addLayout(row);
				}
			}

			if (item.Kind == core::feedback_item_kind::conversation) {
				const auto& thread = source.Threads[item.Source];
				// Its place on the candidate, or why there is none.
				if (thread.FileLevel) {
					lines->addWidget(quiet_label(tr("On the file as a whole."), card, QStringLiteral("workbenchFeedbackPlace")));
				} else if (thread.LeftSide) {
					lines->addWidget(quiet_label(tr("On lines the pull request removes; they have no place in the candidate."), card, QStringLiteral("workbenchFeedbackPlace")));
				} else if (const auto* const placement = placeOf(item.Id); placement == nullptr) {
					lines->addWidget(quiet_label(core::feedback_item_anchor_of(thread, source.Head) ? tr("Finding these lines in the candidate…")
																									: tr("GitHub no longer places these lines, and the read did not name the commit they were on."),
												 card, QStringLiteral("workbenchFeedbackPlace")));
				} else if (placement->State == core::feedback_place_state::placed) {
					auto* const show = new QPushButton{ placement->First == placement->Last ? tr("Show line %1 in the candidate").arg(placement->First)
																							: tr("Show lines %1–%2 in the candidate").arg(placement->First).arg(placement->Last),
														card };
					show->setObjectName(QStringLiteral("workbenchFeedbackShow"));
					show->setFlat(true);
					show->setCursor(Qt::PointingHandCursor);
					connect(show, &QPushButton::clicked, this, [this, path = thread.Path, first = placement->First, last = placement->Last] {
						if (LocalDraft != nullptr) {
							LocalDraft->reveal(path, first, last);
						}
					});
					lines->addWidget(show, 0, Qt::AlignLeft);
				} else {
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
				for (const auto& post : thread.Posts) {
					if (!post.Deleted) {
						add_post(*lines, card, post.Author, post.Body, post.Id);
					}
				}
			} else if (item.Kind == core::feedback_item_kind::review) {
				const auto& review = source.Reviews[item.Source];
				lines->addWidget(quiet_label(review.Kind == core::feedback_review_kind::changes_requested ? tr("Requested changes.") : tr("Commented."), card,
											 QStringLiteral("workbenchFeedbackPlace")));
				add_post(*lines, card, review.Author, review.Body, review.Id);
			} else {
				lines->addWidget(quiet_label(tr("A required check. It has no reply: fix it, or mark it as not from this change."), card, QStringLiteral("workbenchFeedbackPlace")));
			}
			column->addWidget(card);
		}
		if (!aList.Awaiting.empty()) {
			column->addSpacing(8);
			auto* const heading = new QLabel{ tr("Waiting on the reviewer"), FeedbackItems };
			heading->setObjectName(QStringLiteral("workbenchFeedbackAwaitingHeading"));
			auto font = heading->font();
			font.setWeight(QFont::DemiBold);
			heading->setFont(font);
			column->addWidget(heading);
			for (const auto& item : aList.Awaiting) {
				column->addWidget(quiet_label(tr("%1 on %2: your reply is the latest.")
												  .arg(login_words(item.RaisedBy), QString::fromStdString(item.Path) + (item.Line ? QStringLiteral(":%1").arg(*item.Line) : QString{ })),
											  FeedbackItems, QStringLiteral("workbenchFeedbackAwaiting")));
			}
		}
		column->addStretch(1);
		if (!FeedbackItems->property("bprFeedbackFitted").toBool()) {
			FeedbackItems->setProperty("bprFeedbackFitted", true);
			new feedback_body_fitter{ FeedbackItems };
		}
		present_feedback_fix_controls();
		// Laid out: each body at the width it was given.
		QTimer::singleShot(0, FeedbackItems, [items = FeedbackItems] {
			fit_bodies(*items);
		});
	}

	// --- RFC-BPR-0123 ([[BPR-2109]]): Fix accepted items and Check the fix ----------------

	auto workbench_window::feedback_item_words(const std::string& aItem) const -> QString
	{
		const auto found = std::ranges::find(FeedbackShown.Items, aItem, &core::feedback_item::Id);
		if (found == FeedbackShown.Items.end()) {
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

	void workbench_window::present_feedback_fix(const application::local_change_projection& aProjection, const bool aAvailable, const QString& aWhy)
	{
		FeedbackFixShown     = aProjection;
		FeedbackFixAvailable = aAvailable;
		FeedbackFixWhy       = aWhy;
		if (FeedbackChangeCard == nullptr) {
			return;
		}
		// Only a feedback fix's run shows here; the chat shows every run.
		const auto ours = aProjection.Kind == std::optional{ core::change_run_kind::fix_feedback } || aProjection.Ended == std::optional{ core::change_run_kind::fix_feedback };
		if (ours) {
			FeedbackChangeCard->present(aProjection);
		} else {
			FeedbackChangeCard->hide();
		}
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
			} else if (FeedbackFixShown.Ended == std::optional{ core::change_run_kind::fix_feedback } && !FeedbackFixShown.Failure.empty()) {
				FeedbackImplementPending.reset();
			}
		}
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
		if (LocalDraft == nullptr || !FeedbackSource || !LocalDraft->projection().Draft || !FeedbackFixAvailable || LocalDraft->projection().Asking || application::running(FeedbackFixShown)) {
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
			LocalDraft->draft_replies(std::move(*replies));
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
			LocalDraft->draft_replies(std::move(*brief));
		}
	}

	void workbench_window::set_feedback_reply_dispatch(feedback_reply_dispatch aDispatch)
	{
		FeedbackReplyDispatch = std::move(aDispatch);
	}

	void workbench_window::feedback_replies_drafted(std::vector<core::feedback_drafted_reply> aReplies)
	{
		auto threads = std::vector<std::pair<std::string, std::string>>{ };
		auto review  = QString{ };
		auto reviews = std::vector<std::string>{ };
		for (auto& reply : aReplies) {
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
		const auto said = [this, written = static_cast<int>(reviews.size())](const std::size_t aThreads) {
			const auto total = static_cast<int>(aThreads) + written;
			statusBar()->showMessage(total == 0 ? tr("The agent drafted no reply.")
												: tr("%n reply(s) drafted. They wait unsent in this pull request's replies.", nullptr, total),
									 8000);
			present_feedback_fix_controls();
		};
		if (threads.empty() || !FeedbackReplyDispatch) {
			said(0U);
			return;
		}
		FeedbackReplyDispatch(std::move(threads), [this, said](const std::optional<std::size_t> aMade) {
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
