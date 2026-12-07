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
/// The feedback items themselves are RFC-BPR-0122's next card.

#include "bpr/core/address_feedback.hpp"
#include "bpr/core/local_draft_publication.hpp"
#include "bpr/qt/author_worktree_dialog.hpp"
#include "bpr/qt/home_list.hpp"
#include "bpr/qt/local_draft_parts.hpp"
#include "bpr/qt/pull_request_overview_page.hpp"
#include "bpr/qt/review_landing_model.hpp"
#include "bpr/qt/workbench_window.hpp"
#include "workbench_window_support.hpp"

#include <QAction>
#include <QFileDialog>
#include <QLabel>
#include <QMenu>
#include <QSignalBlocker>
#include <QStackedWidget>
#include <QStatusBar>
#include <QTabBar>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>
#include <cstdint>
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
		column->addStretch(1);
		TrayPages->addWidget(AuthorFeedbackPage);

		// Pull Request > Address Feedback, beside the author's other actions on it.
		AddressFeedbackAction = new QAction{ tr("Address &Feedback"), this };
		AddressFeedbackAction->setObjectName(QStringLiteral("addressFeedbackAction"));
		AddressFeedbackAction->setStatusTip(tr("Open your worktree for this pull request on Feedback; nothing changes on GitHub and no agent starts"));
		AddressFeedbackAction->setVisible(false);
		AddressFeedbackAction->setEnabled(false);
		connect(AddressFeedbackAction, &QAction::triggered, this, [this] { address_feedback(); });
		if (PullRequestMenu != nullptr) {
			PullRequestMenu->insertAction(DraftStateAction, AddressFeedbackAction);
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
				if (FeedbackTabWanted) {
					WorktreeDispatch.ChooseExisting(chosen.toStdString());
				}
			}
			return;
		case core::address_feedback_step::wait:
			statusBar()->showMessage(tr("The pull request is still being read. Address feedback again in a moment."), 8000);
			return;
		}
	}

	void workbench_window::address_feedback_from_home(const core::queue_item& aItem)
	{
		if (!core::address_feedback_offered(aItem)) {
			return;
		}
		const auto mark = std::ranges::find_if(DraftHome.Marks, [&](const application::local_draft_mark& aMark) { return mark_names(aMark, aItem.Ref.Repository, aItem.Ref.Number); });
		if (mark != DraftHome.Marks.end() && ResumeDraftDispatch) {
			FeedbackTabWanted = true;
			ResumeDraftDispatch(mark->Id);
			return;
		}
		// The pull request opens; once its head is read the worktree is asked for.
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
	}
} // namespace bpr::qt
