/// \file
/// \brief RFC-BPR-0145 AC07 ([[BPR-2573]]). The replies view in the window.
///
/// \details Every unsent draft reply of the shown pull request, read together
/// on one sheet over the window: the core's `replies_view` from the draft
/// roster, the read's conversations and patches, and, on my own pull
/// request, Feedback's dispositions. It opens from Feedback's Replies and
/// from the Overview's title line, on a pull request I authored or one I
/// review. Each gesture is one draft command at the revision listed, through
/// the host's dispatch; nothing here is sent to GitHub and no reply needs a
/// press of its own to be sent.

#include "bpr/qt/destructive_question.hpp"
#include "bpr/qt/local_draft_parts.hpp"
#include "bpr/qt/pull_request_overview_page.hpp"
#include "bpr/qt/replies_sheet.hpp"
#include "bpr/qt/workbench_window.hpp"

#include <QEvent>
#include <QPainter>
#include <QPushButton>
#include <QVBoxLayout>

#include <algorithm>
#include <utility>
#include <vector>

namespace bpr::qt {
	namespace {
		/// The dimmed window behind the sheet; it follows its parent's size
		/// and a press on it closes the sheet.
		class replies_backdrop final : public QWidget
		{
		public:
			replies_backdrop(QWidget* aParent, QWidget* aCovered, std::function<void()> aPlace, std::function<void()> aClose)
				: QWidget(aParent)
				, Covered(aCovered)
				, Place(std::move(aPlace))
				, Close(std::move(aClose))
			{
				setObjectName(QStringLiteral("repliesBackdrop"));
				aCovered->installEventFilter(this);
			}

		protected:
			auto eventFilter(QObject* aWatched, QEvent* aEvent) -> bool override
			{
				if (aWatched == Covered && (aEvent->type() == QEvent::Resize || aEvent->type() == QEvent::Move) && Place) {
					Place();
				}
				return QWidget::eventFilter(aWatched, aEvent);
			}

			void paintEvent(QPaintEvent*) override
			{
				QPainter   painter{ this };
				const auto night = palette().color(QPalette::Window).lightness() < 128;
				painter.fillRect(rect(), night ? QColor{ 0, 0, 0, 120 } : QColor{ 0, 0, 0, 56 });
				if (Sheet == nullptr) {
					return;
				}
				// The sheet's shadow: it hangs over the page, lit from above.
				painter.setRenderHint(QPainter::Antialiasing, true);
				painter.setPen(Qt::NoPen);
				painter.setBrush(QColor{ 0, 0, 0, night ? 14 : 6 });
				const auto under = QRectF{ Sheet->geometry() };
				for (auto spread = 2; spread <= 18; spread += 2) {
					const auto reach = static_cast<qreal>(spread);
					painter.drawRoundedRect(under.adjusted(-reach * 0.6, 0.0, reach * 0.6, reach), 10.0 + reach, 10.0 + reach);
				}
			}

			void mousePressEvent(QMouseEvent* aEvent) override
			{
				if (Close) {
					Close();
				}
				QWidget::mousePressEvent(aEvent);
			}

		public:
			/// The sheet this dims the window for, whose shadow it draws.
			QWidget* Sheet = nullptr;

		private:
			QWidget*              Covered = nullptr;
			std::function<void()> Place;
			std::function<void()> Close;
		};
	} // namespace

	void workbench_window::build_replies()
	{
		if (RepliesOverlay != nullptr || centralWidget() == nullptr) {
			return;
		}
		// Over the window's centre, above whichever page it shows.
		auto* const backdrop = new replies_backdrop{ this, centralWidget(), [this] { place_replies(); }, [this] { close_replies(); } };
		RepliesOverlay       = backdrop;
		RepliesOverlay->hide();
		RepliesSheet    = new replies_sheet{ RepliesOverlay };
		backdrop->Sheet = RepliesSheet;
		// The excerpts' code is coloured by the window's one highlighter, as
		// a comment's code is.
		RepliesSheet->set_code_syntax_dispatch([this](std::vector<application::markdown_code_syntax_request> aRequests) {
			if (MarkdownCodeDispatch) {
				MarkdownCodeDispatch(std::move(aRequests));
			}
		});
		RepliesSheet->set_refit([this] {
			if (replies_open()) {
				place_replies();
			}
		});
		RepliesSheet->set_dispatch(replies_sheet::dispatch{
			.Edit     = [this](const core::review_draft_id aDraft, std::string aWords) { act_on_listed_reply(aDraft, std::move(aWords), std::nullopt, false); },
			.HoldBack = [this](const core::review_draft_id aDraft, const bool aHeld, std::string aWords) { act_on_listed_reply(aDraft, std::move(aWords), aHeld, false); },
			.Discard  = [this](const core::review_draft_id aDraft) { act_on_listed_reply(aDraft, std::nullopt, std::nullopt, true); },
			.Done     = [this] { close_replies(); },
		});
		if (OverviewPage != nullptr) {
			OverviewPage->set_replies_dispatch([this] { open_replies(); });
		}
		present_replies();
	}

	void workbench_window::place_replies()
	{
		if (RepliesOverlay == nullptr || centralWidget() == nullptr) {
			return;
		}
		const auto area = centralWidget()->geometry();
		RepliesOverlay->setGeometry(area);
		// The sheet: a reading column hung from the top, as long as its
		// replies and no longer than the window lets it be, the page showing
		// beside and under it.
		const auto width  = std::max(std::min(area.width() - 32, 860), 0);
		const auto height = std::min(RepliesSheet->fitting_height(width), std::max(area.height() - 24, 0));
		RepliesSheet->setGeometry((area.width() - width) / 2, 0, width, height);
		RepliesOverlay->update();
	}

	void workbench_window::set_replies_context(replies_context aContext)
	{
		if (RepliesContext == aContext) {
			return;
		}
		RepliesContext = std::move(aContext);
		present_replies();
	}

	void workbench_window::set_replies_dispatch(std::function<void(core::revisioned_review_draft_command)> aDispatch)
	{
		RepliesDispatch = std::move(aDispatch);
	}

	void workbench_window::present_replies()
	{
		if (RepliesSheet == nullptr) {
			return;
		}
		// On my own pull request, Feedback's dispositions of the same one.
		auto dispositions = std::vector<core::feedback_disposition_record>{ };
		if (LocalDraftShown && LocalDraft != nullptr && LocalDraft->projection().Draft) {
			const auto& draft = *LocalDraft->projection().Draft;
			if (draft.Association && draft.Association->Number == RepliesContext.Number) {
				dispositions = draft.Feedback;
			}
		}
		auto       view  = core::project_replies_view(DraftRoster, { .Viewer = RepliesContext.Viewer, .Threads = RepliesContext.Threads, .Patches = RepliesContext.Patches, .Dispositions = dispositions });
		const auto count = view.Entries.size();
		if (OverviewPage != nullptr) {
			OverviewPage->set_replies_offered(count);
		}
		if (FeedbackRepliesButton != nullptr) {
			FeedbackRepliesButton->setText(count == 0U ? tr("Replies") : tr("Replies (%1)").arg(count));
			FeedbackRepliesButton->setEnabled(count > 0U || replies_open());
			// [[BPR-2607]]. Not drawn to say there is none.
			FeedbackRepliesButton->setVisible(count > 0U || replies_open());
		}
		if (view == RepliesShown && RepliesSheet->shown() == view) {
			return;
		}
		RepliesShown = std::move(view);
		RepliesSheet->present(RepliesShown, RepliesContext.Number);
		// RFC-BPR-0145 ([[BPR-2571]]). Unsent replies move Feedback's stage.
		if (FeedbackStages != nullptr && LocalDraft != nullptr && LocalDraftShown) {
			present_feedback_stage(FeedbackOurs);
			// RFC-BPR-0123 ([[BPR-2110]]). And what Draft replies counts.
			present_feedback_fix_controls();
		}
	}

	void workbench_window::open_replies()
	{
		build_replies();
		if (RepliesOverlay == nullptr) {
			return;
		}
		present_replies();
		place_replies();
		RepliesOverlay->show();
		RepliesOverlay->raise();
		RepliesSheet->focus_first();
	}

	void workbench_window::close_replies()
	{
		if (!replies_open()) {
			return;
		}
		// What was written is kept, never sent.
		RepliesSheet->commit_edits();
		RepliesOverlay->hide();
		if (DiscardListedReply != nullptr) {
			DiscardListedReply->close();
		}
	}

	auto workbench_window::replies_open() const -> bool
	{
		return RepliesOverlay != nullptr && RepliesOverlay->isVisible();
	}

	void workbench_window::act_on_listed_reply(const core::review_draft_id aDraft, std::optional<std::string> aWords, const std::optional<bool> aHeldBack, const bool aDiscard)
	{
		const auto found = std::ranges::find(RepliesShown.Entries, aDraft, &core::reply_view_entry::Id);
		if (found == RepliesShown.Entries.end() || !RepliesDispatch) {
			return;
		}
		if (aDiscard) {
			// As Discard does on a reply in its conversation: asked once.
			if (DiscardListedReply != nullptr) {
				DiscardListedReply->close();
			}
			auto* const box    = new destructive_question{ *this, QStringLiteral("repliesDiscardConfirmation"), tr("Discard this reply?"),
														   tr("It was never sent, so GitHub does not have these words. This cannot be undone."), tr("Discard reply") };
			DiscardListedReply = box;
			connect(box, &QDialog::accepted, this, [this, entry = *found] {
				if (RepliesDispatch) {
					RepliesDispatch(core::plan_reply_discard(entry));
				}
			});
			box->open();
			return;
		}
		auto command = aHeldBack ? core::plan_reply_held_back(*found, *aHeldBack) : std::optional<core::revisioned_review_draft_command>{ };
		if (aHeldBack && command && aWords && *aWords != found->Body) {
			// Hold back carries the words as they stand, in the same change.
			if (const auto edit = core::plan_reply_edit(*found, *aWords)) {
				command->Command.Body = edit->Command.Body;
			}
		}
		if (!aHeldBack && aWords) {
			command = core::plan_reply_edit(*found, std::move(*aWords));
		}
		if (command) {
			RepliesDispatch(std::move(*command));
		}
	}
} // namespace bpr::qt
