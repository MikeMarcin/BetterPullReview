#include "bpr/qt/local_draft_workflow_area.hpp"

#include "bpr/core/local_draft_change_run.hpp"
#include "bpr/core/local_draft_publication.hpp"
#include "bpr/core/tour_authoring.hpp"

#include "bpr/qt/agent_feature.hpp"
#include "bpr/qt/author_worktree_dialog.hpp"
#include "bpr/qt/disclosure_button.hpp"
#include "bpr/qt/tour_publication_surfaces.hpp"
#include "held_editor.hpp"
#include "local_draft_publish_words.hpp"
#include "wrapping_row.hpp"

#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QFontDatabase>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QPushButton>
#include <QRadioButton>
#include <QSignalBlocker>
#include <QTimer>
#include <QVBoxLayout>

#include <algorithm>

namespace bpr::qt {
	namespace {
		/// The indent that puts a row's second line under its name, past the mark.
		constexpr int row_indent = 24;
		constexpr int mark_size  = 16;
		/// The longest publisher and agent names a button shows whole: a
		/// button does not elide, and no drawer pans sideways (owner, look
		/// workflow-v002). The whole name is in the button's tooltip.
		constexpr qsizetype publisher_name_length = 28;
		constexpr qsizetype agent_name_length     = 20;

		/// Whether \p aWidget, or what holds it below \p aWithin, was hidden on
		/// purpose. A row just added is not shown until its layout runs; asking
		/// `isVisibleTo` then would say the row is not there.
		[[nodiscard]] auto put_away(const QWidget* aWidget, const QWidget* const aWithin) -> bool
		{
			for (; aWidget != nullptr && aWidget != aWithin; aWidget = aWidget->parentWidget()) {
				if (aWidget->isHidden() && aWidget->testAttribute(Qt::WA_WState_ExplicitShowHide)) {
					return true;
				}
			}
			return false;
		}

		/// Lays a native control out by the whole of what it paints. The macOS
		/// style's own layout rect is smaller, so at the edge of a row's widget
		/// a button lost its lower edge and a check box its descenders.
		void lay_out_whole(QWidget& aControl) { aControl.setAttribute(Qt::WA_LayoutUsesWidgetRect); }

		[[nodiscard]] auto shortened(const QString& aName, const qsizetype aLength) -> QString
		{
			return aName.size() > aLength ? aName.left(aLength - 1).trimmed() + QStringLiteral("…") : aName;
		}

		[[nodiscard]] auto text_of(const std::string_view aText) -> QString { return QString::fromUtf8(aText.data(), static_cast<qsizetype>(aText.size())); }

		[[nodiscard]] auto label(const QString& aText, QWidget* aParent, const QString& aName = { }) -> QLabel*
		{
			auto* const line = new QLabel{ aText, aParent };
			line->setWordWrap(true);
			line->setTextInteractionFlags(Qt::TextSelectableByMouse);
			if (!aName.isEmpty()) {
				line->setObjectName(aName);
			}
			return line;
		}

		[[nodiscard]] auto secondary(QLabel* aLabel) -> QLabel*
		{
			auto palette = aLabel->palette();
			palette.setColor(QPalette::WindowText, palette.color(QPalette::PlaceholderText));
			aLabel->setPalette(palette);
			return aLabel;
		}

		[[nodiscard]] auto weighted(QLabel* aLabel, const QFont::Weight aWeight) -> QLabel*
		{
			auto font = aLabel->font();
			font.setWeight(aWeight);
			aLabel->setFont(font);
			return aLabel;
		}

		[[nodiscard]] auto dark(const QPalette& aPalette) -> bool { return aPalette.color(QPalette::Window).lightness() < 128; }
		[[nodiscard]] auto success_ink(const QPalette& aPalette) -> QColor { return dark(aPalette) ? QColor{ 63, 185, 80 } : QColor{ 26, 127, 55 }; }
		[[nodiscard]] auto danger_ink(const QPalette& aPalette) -> QColor { return dark(aPalette) ? QColor{ 248, 81, 73 } : QColor{ 207, 34, 46 }; }

		/// \brief A checklist row's mark: filled is seen by BetterPullReview,
		/// outlined is reported, dotted waits, a ring has not run, and a red
		/// ring with a dot is BetterPullReview's own step that stopped.
		class checklist_mark_view final : public QWidget
		{
		public:
			checklist_mark_view(const core::checklist_mark aMark, QWidget* aParent)
				: QWidget{ aParent }
				, Mark{ aMark }
			{
				setFixedSize(mark_size, mark_size);
				setObjectName(QStringLiteral("localDraftChecklistMark"));
				setProperty("bprMark", text_of(core::stable_name(aMark)));
				setAccessibleName(accessible());
			}

			void set_mark(const core::checklist_mark aMark)
			{
				Mark = aMark;
				setProperty("bprMark", text_of(core::stable_name(aMark)));
				setAccessibleName(accessible());
				update();
			}

		protected:
			void paintEvent(QPaintEvent* aEvent) override
			{
				static_cast<void>(aEvent);
				auto painter = QPainter{ this };
				painter.setRenderHint(QPainter::Antialiasing, true);
				const auto  box     = QRectF{ rect() }.adjusted(1.5, 1.5, -1.5, -1.5);
				const auto  quiet   = palette().color(QPalette::PlaceholderText);
				const auto  good    = success_ink(palette());
				const auto  bad     = danger_ink(palette());
				const auto& surface = palette().color(QPalette::Base);
				switch (Mark) {
				case core::checklist_mark::not_yet:
					painter.setPen(QPen{ quiet, 1.4 });
					painter.drawEllipse(box);
					return;
				case core::checklist_mark::waiting: {
					auto pen = QPen{ quiet, 1.4 };
					pen.setStyle(Qt::DotLine);
					painter.setPen(pen);
					painter.drawEllipse(box);
					return;
				}
				case core::checklist_mark::in_hand:
					painter.setPen(QPen{ quiet, 1.4 });
					painter.drawEllipse(box);
					painter.setBrush(quiet);
					painter.setPen(Qt::NoPen);
					painter.drawEllipse(box.center(), 2.5, 2.5);
					return;
				case core::checklist_mark::observed:
					painter.setPen(Qt::NoPen);
					painter.setBrush(good);
					painter.drawEllipse(box);
					tick(painter, box, surface);
					return;
				case core::checklist_mark::reported:
					painter.setPen(QPen{ good, 1.4 });
					painter.drawEllipse(box);
					tick(painter, box, good);
					return;
				case core::checklist_mark::reported_unmet:
					painter.setPen(QPen{ bad, 1.4 });
					painter.drawEllipse(box);
					cross(painter, box, bad);
					return;
				case core::checklist_mark::stopped:
					painter.setPen(QPen{ bad, 1.4 });
					painter.drawEllipse(box);
					painter.setBrush(bad);
					painter.setPen(Qt::NoPen);
					painter.drawEllipse(box.center(), 2.5, 2.5);
					return;
				}
			}

		private:
			[[nodiscard]] auto accessible() const -> QString
			{
				switch (Mark) {
				case core::checklist_mark::not_yet:        return QObject::tr("Not run");
				case core::checklist_mark::waiting:        return QObject::tr("Waiting");
				case core::checklist_mark::in_hand:        return QObject::tr("Under way");
				case core::checklist_mark::observed:       return QObject::tr("Done, seen by BetterPullReview");
				case core::checklist_mark::reported:       return QObject::tr("Reported done");
				case core::checklist_mark::reported_unmet: return QObject::tr("Reported not met");
				case core::checklist_mark::stopped:        return QObject::tr("Stopped");
				}
				return { };
			}

			static void tick(QPainter& aPainter, const QRectF& aBox, const QColor& aInk)
			{
				aPainter.setPen(QPen{ aInk, 1.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin });
				aPainter.setBrush(Qt::NoBrush);
				const auto unit = aBox.width() / 12.0;
				aPainter.drawPolyline(QList<QPointF>{ aBox.topLeft() + QPointF{ 3.2 * unit, 6.3 * unit }, aBox.topLeft() + QPointF{ 5.2 * unit, 8.3 * unit },
													  aBox.topLeft() + QPointF{ 8.8 * unit, 4.2 * unit } });
			}

			static void cross(QPainter& aPainter, const QRectF& aBox, const QColor& aInk)
			{
				aPainter.setPen(QPen{ aInk, 1.6, Qt::SolidLine, Qt::RoundCap });
				const auto inset = aBox.width() * 0.32;
				const auto inner = aBox.adjusted(inset, inset, -inset, -inset);
				aPainter.drawLine(inner.topLeft(), inner.bottomRight());
				aPainter.drawLine(inner.topRight(), inner.bottomLeft());
			}

			core::checklist_mark Mark;
		};

		/// Who runs a row and what it says it does, said once in the glyph's tooltip.
		[[nodiscard]] auto runner_text(const core::checklist_runner aRunner, const QString& aAgent) -> QString
		{
			switch (aRunner) {
			case core::checklist_runner::agent:
				static_cast<void>(aAgent);
				return QObject::tr("Asked in BetterPullReview's read-only writing lane.");
			case core::checklist_runner::companion:
				return QObject::tr("You run it. BetterPullReview does not start or restrict it.");
			case core::checklist_runner::betterpullreview:
				return QObject::tr("BetterPullReview does this and sees it itself.");
			case core::checklist_runner::author:
				return QObject::tr("You do this.");
			}
			return { };
		}

		[[nodiscard]] auto runner_glyph(const core::checklist_runner aRunner) -> QString
		{
			switch (aRunner) {
			case core::checklist_runner::agent:            return QStringLiteral("✦");
			case core::checklist_runner::companion:        return QStringLiteral("⌨");
			case core::checklist_runner::betterpullreview:
			case core::checklist_runner::author:           return QString{ };
			}
			return { };
		}

		/// What an action declares, never a restriction BPR enforces on a program.
		[[nodiscard]] auto declared_text(const core::workflow_action& aAction) -> QString
		{
			auto effects = QStringList{ };
			for (const auto effect : aAction.Effects) {
				effects << text_of(core::describe(effect));
			}
			return effects.isEmpty() ? QString{ } : QObject::tr("It says it %1.").arg(effects.join(QStringLiteral(", ")));
		}

		[[nodiscard]] auto finding_lines(const core::workflow_action_record& aRecord) -> QStringList
		{
			auto lines = QStringList{ };
			for (const auto& finding : aRecord.Findings) {
				if (finding.State == core::workflow_finding_state::met && finding.Detail.empty()) {
					continue;
				}
				lines << (finding.Detail.empty() ? text_of(finding.Check) : text_of(finding.Detail));
			}
			for (const auto& limitation : aRecord.Limitations) {
				lines << text_of(core::describe(limitation.Kind)) + (limitation.Detail.empty() ? QString{ } : QStringLiteral(" (") + text_of(limitation.Detail) + QLatin1Char(')'));
			}
			for (const auto& reference : aRecord.References) {
				lines << QObject::tr("%1 %2: %3")
							 .arg(text_of(core::stable_name(reference.Kind)).replace(QLatin1Char('_'), QLatin1Char(' ')), text_of(reference.Id), text_of(core::stable_name(reference.State)));
			}
			if (lines.isEmpty() && !aRecord.Message.empty()) {
				lines << text_of(aRecord.Message);
			}
			return lines;
		}

		[[nodiscard]] auto refusal_text(const core::workflow_refusal aRefusal) -> QString
		{
			switch (aRefusal) {
			case core::workflow_refusal::stale:            return QObject::tr("The draft changed meanwhile; try again.");
			case core::workflow_refusal::unknown:          return QObject::tr("That workflow or action is no longer here.");
			case core::workflow_refusal::state:            return QObject::tr("That is not possible in the action's current state.");
			case core::workflow_refusal::mismatched:       return QObject::tr("The answer is for another handoff or draft; nothing was taken from it.");
			case core::workflow_refusal::invalid:          return QObject::tr("The answer has something BetterPullReview cannot record.");
			case core::workflow_refusal::publication_open: return QObject::tr("A pull request is being created, is uncertain or is linked already.");
			case core::workflow_refusal::no_plan:          return QObject::tr("Check the plan on GitHub first, then hand off the plan shown.");
			case core::workflow_refusal::checks_unmet:     return QObject::tr("A required check is not met, so its publisher is not handed the plan.");
			case core::workflow_refusal::not_linked:       return QObject::tr("The pull request is not linked to this draft yet.");
			case core::workflow_refusal::other_publisher:  return QObject::tr("The built-in publisher is chosen for this draft.");
			case core::workflow_refusal::external_open:    return QObject::tr("A publication handoff is unresolved: check GitHub before anything else.");
			}
			return { };
		}

		/// [[BPR-2602]]. The Update from target row's words: running, why it
		/// cannot start, or that it pushes nothing by itself.
		[[nodiscard]] auto update_state_words(const author_update_offer& aOffer) -> QString
		{
			if (aOffer.Running) {
				return QObject::tr("The agent is merging %1 in…").arg(QString::fromStdString(aOffer.Target));
			}
			if (!aOffer.Outcome.isEmpty()) {
				return aOffer.Outcome;
			}
			if (!aOffer.Enabled && !aOffer.Why.isEmpty()) {
				return aOffer.Why;
			}
			return QObject::tr("Merges %1 here; you push it").arg(QString::fromStdString(aOffer.Target));
		}

		/// A row's short state, in the author's words.
		[[nodiscard]] auto short_state(const core::checklist_row& aRow, const application::local_draft_workflow_action_view* aAction) -> QString
		{
			switch (aRow.Wait) {
			case core::checklist_wait::pull_request:   return QObject::tr("After the pull request exists");
			case core::checklist_wait::required_check: return QObject::tr("Waits for the required check");
			case core::checklist_wait::worktree:       return QObject::tr("Author works in your worktree");
			case core::checklist_wait::push:           return QObject::tr("After the push");
			case core::checklist_wait::none:           break;
			}
			if (aAction != nullptr && aAction->Prerequisite != core::workflow_prerequisite::ready) {
				return text_of(core::describe(aAction->Prerequisite));
			}
			const auto* const record = aAction != nullptr && aAction->Record ? &*aAction->Record : nullptr;
			switch (aRow.Mark) {
			case core::checklist_mark::not_yet: return QObject::tr("Not run");
			case core::checklist_mark::waiting: return QObject::tr("Waiting");
			case core::checklist_mark::in_hand:
				if (record != nullptr && record->State == core::workflow_action_state::awaiting_input) {
					return QObject::tr("It asks: %1").arg(text_of(record->Question));
				}
				return aRow.Runner == core::checklist_runner::agent ? QObject::tr("Asked") : QObject::tr("Handed off");
			case core::checklist_mark::observed:
				if (aRow.Runner == core::checklist_runner::agent) {
					return QObject::tr("Answered");
				}
				return aRow.Id == core::pull_request_checklist_row_id ? QObject::tr("Seen on GitHub") : QObject::tr("Done");
			case core::checklist_mark::reported: return QObject::tr("Reported");
			case core::checklist_mark::reported_unmet:
				if (record != nullptr && record->State == core::workflow_action_state::uncertain) {
					return QObject::tr("Reported: uncertain");
				}
				if (record != nullptr && (record->State == core::workflow_action_state::failed || record->State == core::workflow_action_state::interrupted)) {
					return QObject::tr("Reported: failed");
				}
				return QObject::tr("Reported: not met");
			case core::checklist_mark::stopped: return QObject::tr("Stopped");
			}
			return { };
		}

		/// The failure card in the checklist's own words: its one action is
		/// the branch step's Check GitHub / Check Again.
		void name_checks(const tour_publication_banner_view& aBanner, const bool aEnabled)
		{
			for (auto* const action : aBanner.buttons()) {
				if (action->objectName() == QStringLiteral("tourBannerCheckStatus")) {
					action->setText(QObject::tr("Check GitHub"));
					action->setToolTip(QObject::tr("Read GitHub for the draft pull request. Nothing is sent."));
				} else if (action->objectName() == QStringLiteral("tourBannerPreviewAgain")) {
					action->setText(QObject::tr("Check Again"));
					action->setToolTip(QObject::tr("Read GitHub again before creating it."));
				}
				action->setEnabled(aEnabled);
			}
		}
	} // namespace

	auto workflow_state_text(const application::local_draft_workflow_action_view& aAction) -> QString
	{
		if (aAction.Prerequisite != core::workflow_prerequisite::ready) {
			return text_of(core::describe(aAction.Prerequisite)) + QLatin1Char('.');
		}
		if (!aAction.Record || aAction.Record->Invocation == 0U) {
			return QObject::tr("Not run on this draft.");
		}
		const auto& record   = *aAction.Record;
		const auto  reported = record.Message.empty() ? QString{ } : QStringLiteral(" “") + text_of(record.Message) + QStringLiteral("”");
		switch (record.State) {
		case core::workflow_action_state::idle:           return QObject::tr("Reconciled; it can be handed off again.");
		case core::workflow_action_state::handed_off:     return QObject::tr("Handed off; waiting for its answer.");
		case core::workflow_action_state::awaiting_input: return QObject::tr("It asks: %1").arg(text_of(record.Question));
		case core::workflow_action_state::reported:
			return (record.Reconciled ? QObject::tr("Reported by the companion, and read on GitHub.") : QObject::tr("Reported by the companion; not observed by BetterPullReview.")) + reported;
		case core::workflow_action_state::failed:      return QObject::tr("The companion reported a failure.") + reported;
		case core::workflow_action_state::interrupted: return QObject::tr("The companion reported it was stopped.") + reported;
		case core::workflow_action_state::uncertain:   return QObject::tr("Uncertain: nobody knows what happened yet.") + reported;
		}
		return { };
	}

	local_draft_workflow_area::local_draft_workflow_area(QWidget* aParent)
		: QWidget{ aParent }
	{
		setObjectName(QStringLiteral("localDraftWorkflowArea"));
		setAccessibleName(QObject::tr("Workflow"));
		auto* const column = new QVBoxLayout{ this };
		column->setContentsMargins(12, 10, 12, 12);
		column->setSpacing(10);

		// The headline: where the pull request stands, and what is left.
		auto* const top = new QHBoxLayout{ };
		top->setSpacing(8);
		HeadlineMark = new QLabel{ this };
		HeadlineMark->setFixedWidth(mark_size);
		top->addWidget(HeadlineMark);
		// Both wrap: no drawer pans sideways (owner, look workflow-v002).
		Headline = weighted(label({ }, this, QStringLiteral("localDraftWorkflowHeadline")), QFont::DemiBold);
		top->addWidget(Headline, 1);
		HeadlineAside = secondary(label({ }, this, QStringLiteral("localDraftWorkflowHeadlineAside")));
		HeadlineAside->setAlignment(Qt::AlignRight | Qt::AlignTop);
		top->addWidget(HeadlineAside, 0, Qt::AlignTop);
		column->addLayout(top);

		Summary = label({ }, this, QStringLiteral("localDraftWorkflowSummary"));
		Summary->hide();
		column->addWidget(Summary);

		PublisherRow             = new QWidget{ this };
		auto* const publisherRow = new detail::wrapping_row{ PublisherRow, 10, 4 };
		publisherRow->addWidget(secondary(new QLabel{ QObject::tr("Created by"), PublisherRow }));
		BuiltIn = new QRadioButton{ QObject::tr("BetterPullReview"), PublisherRow };
		BuiltIn->setObjectName(QStringLiteral("localDraftWorkflowPublisherBuiltIn"));
		BuiltIn->setToolTip(QObject::tr("It does not run this workflow's checks."));
		External = new QRadioButton{ PublisherRow };
		External->setObjectName(QStringLiteral("localDraftWorkflowPublisherExternal"));
		lay_out_whole(*BuiltIn);
		lay_out_whole(*External);
		PublisherGroup = new QButtonGroup{ PublisherRow };
		PublisherGroup->addButton(BuiltIn, 0);
		PublisherGroup->addButton(External, 1);
		publisherRow->addWidget(BuiltIn);
		publisherRow->addWidget(External);
		PublisherRow->hide();

		Actions = new QWidget{ this };
		Actions->setObjectName(QStringLiteral("localDraftWorkflowActions"));
		Rows = new QVBoxLayout{ Actions };
		Rows->setContentsMargins(0, 0, 0, 0);
		Rows->setSpacing(10);
		column->addWidget(Actions);

		// The workflow itself, quiet at the foot: which one, and its revision.
		Footer                = new QWidget{ this };
		auto* const footerRow = new detail::wrapping_row{ Footer, 8, 4 };
		footerRow->setContentsMargins(0, 6, 0, 0);
		Chooser = new QComboBox{ Footer };
		Chooser->setObjectName(QStringLiteral("localDraftWorkflowChooser"));
		Chooser->setAccessibleName(QObject::tr("Workflow for this draft"));
		Chooser->setToolTip(QObject::tr("Optional, and selecting one runs nothing."));
		// The full name when there is room; elided, never wider, when not.
		Chooser->setSizeAdjustPolicy(QComboBox::AdjustToContents);
		Chooser->setMinimumWidth(96);
		footerRow->addWidget(Chooser);
		Revision = secondary(label({ }, Footer, QStringLiteral("localDraftWorkflowRevision")));
		Revision->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
		footerRow->addWidget(Revision);
		Update = new QPushButton{ QObject::tr("Use the Newer Revision"), Footer };
		Update->setObjectName(QStringLiteral("localDraftWorkflowUpdate"));
		lay_out_whole(*Update);
		Update->hide();
		footerRow->addWidget(Update);
		column->addWidget(Footer);

		connect(Chooser, &QComboBox::activated, this, [this](const int aIndex) {
			if (Presenting || !Dispatch.Select) {
				return;
			}
			const auto id = Chooser->itemData(aIndex).toString();
			Dispatch.Select(id.isEmpty() ? std::nullopt : std::optional{ id.toStdString() });
		});
		connect(Update, &QPushButton::clicked, this, [this] {
			if (Dispatch.AcceptUpdate) {
				Dispatch.AcceptUpdate();
			}
		});
		connect(PublisherGroup, &QButtonGroup::idClicked, this, [this](const int aId) {
			if (!Presenting && Dispatch.Publisher) {
				Dispatch.Publisher(aId == 1 ? core::workflow_publisher::external : core::workflow_publisher::built_in);
			}
		});
	}

	void local_draft_workflow_area::set_dispatch(local_draft_workflow_dispatch aDispatch) { Dispatch = std::move(aDispatch); }

	void local_draft_workflow_area::set_push_dispatch(std::function<void()> aPush)
	{
		PushDispatch = std::move(aPush);
		rebuild();
	}

	void local_draft_workflow_area::present_push(local_draft_push_view aPush)
	{
		if (Push == aPush) {
			return;
		}
		Push = std::move(aPush);
		rebuild();
	}

	void local_draft_workflow_area::set_publication_dispatch(local_draft_publication_dispatch aDispatch)
	{
		Publication = std::move(aDispatch);
		rebuild();
	}

	auto local_draft_workflow_area::manual_push(const core::checklist_row& aRow) const -> QString
	{
		// [[BPR-2511]]. The push GitHub's read named carries this candidate,
		// which is what the creation needs; it is the author's to run only
		// when the window offers no Push of its own.
		if (aRow.Id == core::branch_checklist_row_id) {
			// Nothing to push: the candidate is there, or is what is behind.
			if (aRow.Mark == core::checklist_mark::observed || Checklist.CandidateBehind) {
				return { };
			}
			if (Push.ByHand && Projection.Publishing.Push) {
				return text_of(Projection.Publishing.Push->Command);
			}
			return Push.Command;
		}
		return aRow.Id == core::push_checklist_row_id ? Push.Command : QString{ };
	}

	void local_draft_workflow_area::present_update(author_update_offer aOffer)
	{
		const auto same = UpdateOffer.Target == aOffer.Target && UpdateOffer.Enabled == aOffer.Enabled && UpdateOffer.Why == aOffer.Why && UpdateOffer.Tip == aOffer.Tip
			&& UpdateOffer.Running == aOffer.Running && static_cast<bool>(UpdateOffer.Start) == static_cast<bool>(aOffer.Start) && UpdateOffer.Outcome == aOffer.Outcome
			&& static_cast<bool>(UpdateOffer.SetPushWhenDone) == static_cast<bool>(aOffer.SetPushWhenDone);
		UpdateOffer = std::move(aOffer);
		if (!same) {
			rebuild();
		} else if (UpdatePushBox != nullptr && UpdatePushBox->isChecked() != UpdateOffer.PushWhenDone) {
			// The choice alone changed: the box keeps its focus.
			const auto blocked = QSignalBlocker{ UpdatePushBox };
			UpdatePushBox->setChecked(UpdateOffer.PushWhenDone);
		}
	}

	void local_draft_workflow_area::set_worktree_dispatch(local_draft_worktree_dispatch aDispatch)
	{
		Worktree = std::move(aDispatch);
		rebuild();
	}

	void local_draft_workflow_area::present_worktree(const application::author_worktree_projection& aWorktree)
	{
		if (WorktreeShown == aWorktree) {
			return;
		}
		WorktreeShown = aWorktree;
		// Only the worktree row reads it; a draft's checklist has none.
		if (std::ranges::any_of(Checklist.Rows, [](const core::checklist_row& aRow) { return aRow.Id == core::worktree_checklist_row_id; })) {
			rebuild();
		}
	}

	void local_draft_workflow_area::present(const application::local_draft_workbench_projection& aProjection)
	{
		Projection = aProjection;
		if (auto id = aProjection.Draft ? aProjection.Draft->Id.Value : std::string{ }; id != PresentedDraft) {
			PresentedDraft  = std::move(id);
			ManualPushShown = false;
			SentOpen.reset();
		}
		present_footer();
		rebuild();
	}

	void local_draft_workflow_area::set_tour_dispatch(std::function<void()> aOpen) { OpenTour = std::move(aOpen); }

	void local_draft_workflow_area::present_tour(const core::tour_workflow_row& aTour)
	{
		if (TourRow == aTour) {
			return;
		}
		TourRow = aTour;
		// The row's words follow the tour: the checklist is drawn again.
		Checklist = { };
	}

	void local_draft_workflow_area::set_feedback_dispatch(std::function<void()> aOpen) { OpenFeedback = std::move(aOpen); }

	void local_draft_workflow_area::present_feedback(const local_draft_feedback_view& aFeedback)
	{
		if (Feedback == aFeedback) {
			return;
		}
		Feedback = aFeedback;
		// The row's words follow Feedback: the checklist is drawn again.
		Checklist = { };
	}

	auto local_draft_workflow_area::tour_state_words(const core::tour_workflow_row& aTour) -> QString
	{
		switch (aTour.State) {
		case core::tour_workflow_state::not_started: return QObject::tr("Not started");
		case core::tour_workflow_state::published:   return QObject::tr("Published");
		case core::tour_workflow_state::draft:       break;
		}
		const auto stops = aTour.Stops == 1U ? QObject::tr("1 stop") : QObject::tr("%1 stops").arg(aTour.Stops);
		return aTour.ToAccept == 0U ? QObject::tr("Draft, %1, all accepted").arg(stops) : QObject::tr("Draft, %1, %2 to accept").arg(stops).arg(aTour.ToAccept);
	}

	void local_draft_workflow_area::present_checklist(const core::author_checklist& aChecklist, const core::author_case aCase)
	{
		if (Checklist == aChecklist && Case == aCase) {
			return;
		}
		Checklist = aChecklist;
		Case      = aCase;
		present_footer();
		rebuild();
	}

	void local_draft_workflow_area::present_footer()
	{
		const auto& view = Projection.Workflow;
		// [[BPR-2460]]. A workflow belongs to a local draft. A pull request
		// read from GitHub with no worktree has none to pick, so the foot
		// says nothing rather than "None is set up" under the worktree row.
		const auto* draft = Checklist.Drafted && Projection.Draft ? &*Projection.Draft : nullptr;
		const auto  guard = QSignalBlocker{ Chooser };
		Footer->setVisible(draft != nullptr);
		Presenting = true;
		Chooser->clear();
		Chooser->addItem(QObject::tr("No workflow"), QString{ });
		for (const auto& option : view.Available) {
			Chooser->addItem(text_of(option.Name), text_of(option.Id));
			Chooser->setItemData(Chooser->count() - 1, option.Origin.empty() ? QString{ } : QObject::tr("From %1").arg(text_of(option.Origin)), Qt::ToolTipRole);
		}
		const auto* selected = draft != nullptr && draft->Workflow ? &*draft->Workflow : nullptr;
		if (selected != nullptr) {
			auto index = Chooser->findData(text_of(selected->Workflow.PortableId));
			if (index < 0) {
				Chooser->addItem(QObject::tr("%1 (no longer in Settings)").arg(text_of(selected->Workflow.Name)), text_of(selected->Workflow.PortableId));
				index = Chooser->count() - 1;
			}
			Chooser->setCurrentIndex(index);
		} else {
			Chooser->setCurrentIndex(0);
		}
		// With nothing to choose the picker is one quiet line, not a control.
		Chooser->setEnabled(draft != nullptr && (selected != nullptr || !view.Available.empty()));
		Chooser->setVisible(draft != nullptr);
		Update->setVisible(view.UpdateAvailable);
		Revision->setText(selected == nullptr ? (draft != nullptr && view.Available.empty() ? QObject::tr("None is set up. Changes, Description and Tour need none.") : QString{ })
											  : QObject::tr("From %1, %2").arg(selected->Workflow.Origin.empty() ? QObject::tr("an unnamed source") : text_of(selected->Workflow.Origin), text_of(selected->Revision.substr(0U, 7U))));
		Revision->setToolTip(selected == nullptr ? QString{ } : QObject::tr("Revision %1").arg(text_of(selected->Revision.substr(0U, 40U))));
		const auto hasPublisher = selected != nullptr
			&& std::ranges::any_of(selected->Workflow.Actions, [](const core::workflow_action& aAction) { return aAction.Slot == core::workflow_slot::publish_draft; });
		if (hasPublisher) {
			const auto publish = std::ranges::find(selected->Workflow.Actions, core::workflow_slot::publish_draft, &core::workflow_action::Slot);
			// A radio button does not elide: a long name is shortened here, whole in its tooltip.
			const auto publisher = text_of(selected->Workflow.Origin.empty() ? publish->Task : selected->Workflow.Origin);
			External->setText(shortened(publisher, publisher_name_length));
			External->setToolTip(publisher.size() > publisher_name_length ? QObject::tr("%1. Handed to your terminal once its checks are met.").arg(publisher)
																		  : QObject::tr("Handed to your terminal once its checks are met."));
			(selected->Publisher == core::workflow_publisher::external ? External : BuiltIn)->setChecked(true);
		}
		PublisherShown = hasPublisher && Case == core::author_case::local_draft;
		auto notes     = QStringList{ };
		if (view.Refusal) {
			notes << refusal_text(*view.Refusal);
		}
		if (!view.Failure.empty()) {
			notes << text_of(view.Failure);
		}
		Summary->setText(notes.join(QLatin1Char('\n')));
		Summary->setVisible(!notes.isEmpty());
		Presenting = false;
	}

	void local_draft_workflow_area::hold_focus()
	{
		auto* const at = window()->focusWidget();
		if (at == Actions) {
			// Still waiting for the control a press left disabled.
			return;
		}
		HeldFocus.reset();
		if (at == nullptr || !Actions->isAncestorOf(at)) {
			return;
		}
		if (const auto* const answer = qobject_cast<QLineEdit*>(at); answer != nullptr && answer->objectName() == QStringLiteral("localDraftWorkflowAnswer") && answer->isModified()) {
			// RFC-BPR-0136. An answer being typed keeps its own focus.
			return;
		}
		auto* row = at;
		while (row->parentWidget() != Actions) {
			row = row->parentWidget();
		}
		HeldFocus = held_focus{ .Row = row->objectName(), .Control = at->objectName() };
		Actions->setFocus(Qt::OtherFocusReason);
	}

	void local_draft_workflow_area::give_focus_back()
	{
		if (!HeldFocus || window()->focusWidget() != Actions) {
			return;
		}
		const auto  named = [this](const QString& aRow) { return Actions->findChild<QWidget*>(aRow, Qt::FindDirectChildrenOnly); };
		const auto* row   = named(HeldFocus->Row);
		if (row == nullptr && HeldFocus->Row == QStringLiteral("localDraftChecklist_create")) {
			// One is open already: the creation became the link.
			row = named(QStringLiteral("localDraftChecklist_link"));
		}
		if (row == nullptr) {
			return;
		}
		auto* control = row->findChild<QWidget*>(HeldFocus->Control);
		if (control != nullptr && !control->isEnabled()) {
			return;
		}
		if (control == nullptr || control->isHidden()) {
			// The row's next action; with none yet (it is creating), wait on.
			// What is sent is a fold, not what a press leads to.
			const auto buttons = row->findChildren<QPushButton*>();
			const auto next    = std::ranges::find_if(buttons, [row](const QPushButton* const aButton) { return aButton->isEnabled() && aButton->isVisibleTo(row); });
			control            = next == buttons.end() ? nullptr : *next;
		}
		if (control != nullptr) {
			HeldFocus.reset();
			control->setFocus(Qt::OtherFocusReason);
		}
	}

	void local_draft_workflow_area::add_sent(QWidget& aGroup, QVBoxLayout& aRows)
	{
		// What is sent is read before Create is pressed, so it opens itself
		// once the creation is offered; the author's own choice stands until then.
		if (SentReady != Checklist.CreateReady) {
			SentReady = Checklist.CreateReady;
			SentOpen.reset();
		}
		const auto  open = SentOpen.value_or(SentReady);
		auto* const fold = new QHBoxLayout{ };
		fold->setContentsMargins(row_indent, 3, 0, 0);
		auto* const toggle = new disclosure_button{ &aGroup };
		toggle->setObjectName(QStringLiteral("localDraftPublicationSentToggle"));
		toggle->setText(QObject::tr("What is sent"));
		toggle->setCheckable(true);
		toggle->setChecked(open);
		fold->addWidget(toggle);
		fold->addStretch(1);
		aRows.addLayout(fold);
		auto* const sent = new QWidget{ &aGroup };
		sent->setObjectName(QStringLiteral("localDraftPublicationSent"));
		auto* const form = new QFormLayout{ sent };
		form->setContentsMargins(row_indent, 3, 0, 4);
		form->setHorizontalSpacing(14);
		form->setVerticalSpacing(4);
		form->setLabelAlignment(Qt::AlignLeft);
		// [[BPR-2506]]. Each value wraps at the row's width and is as tall as
		// its words there. The macOS style keeps a form's fields at their size
		// hint, and a wrapped value then got one line's height for two or three.
		form->setFieldGrowthPolicy(QFormLayout::AllNonFixedFieldsGrow);
		for (const auto& line : detail::sent_lines(*Projection.Draft)) {
			auto* const name = new QLabel{ line.Label, sent };
			name->setForegroundRole(QPalette::PlaceholderText);
			auto* const value = label(line.Value, sent);
			value->setTextFormat(Qt::PlainText);
			form->addRow(name, value);
		}
		sent->setVisible(open);
		aRows.addWidget(sent);
		connect(toggle, &QToolButton::toggled, sent, [this, sent](const bool aOpen) {
			SentOpen = aOpen;
			sent->setVisible(aOpen);
		});
	}

	void local_draft_workflow_area::rebuild()
	{
		// [[BPR-2629]]. A press that presents keeps keyboard focus in its row.
		hold_focus();
		// RFC-BPR-0136 ([[BPR-2539]]). An answer being typed stays, cursor
		// and focus too, when the draft is presented again.
		for (auto* const answer : findChildren<QLineEdit*>(QStringLiteral("localDraftWorkflowAnswer"))) {
			if (answer->isModified()) {
				detail::keep_line(KeptAnswers.emplace_back(), answer, *this);
			}
		}
		while (auto* const item = Rows->takeAt(0)) {
			if (auto* const widget = item->widget(); widget == PublisherRow) {
				// The publisher choice is the tab's own; it only visits the rows.
				widget->hide();
				widget->setParent(this);
			} else if (widget != nullptr) {
				// A button's own click may be presenting: it goes once that returns.
				widget->hide();
				widget->setParent(nullptr);
				widget->deleteLater();
			}
			delete item;
		}
		const auto& view = Projection.Workflow;
		// The publication's own link: what its follow-up needs (the core refuses it otherwise).
		const auto linked = Projection.Draft && Projection.Draft->Publication && Projection.Draft->Publication->Journal.Phase == core::local_publication_phase::linked;
		// [[BPR-2507]]. On GitHub by the checklist's rule: linked, or associated
		// with a pull request opened from GitHub. Nothing offers to publish it.
		const auto draftOnGitHub = Projection.Draft && core::draft_on_github(*Projection.Draft);
		const auto external      = Projection.Draft && Projection.Draft->Workflow && Projection.Draft->Workflow->Publisher == core::workflow_publisher::external;
		const auto digest        = Projection.Publishing.Digest;
		// [[BPR-2629]]. What stopped the creation, under the step that makes
		// it. While it offers to read GitHub, the branch step does not too.
		const auto& publishing = Projection.Publishing;
		const auto  busy       = publishing.Checking || publishing.Creating || Projection.Busy || Checklist.PushRun == core::push_run::running;
		const auto  stopped    = std::ranges::any_of(Checklist.Rows, [](const core::checklist_row& aRow) { return aRow.Id == core::create_checklist_row_id && aRow.Mark == core::checklist_mark::stopped; });
		const auto  trouble    = Checklist.Publishable && Projection.Draft && (linked || stopped || external) ? detail::publication_banner(*Projection.Draft) : std::nullopt;

		// The headline.
		const auto onGithub = std::ranges::any_of(Checklist.Rows, [](const core::checklist_row& aRow) {
			return (aRow.Id == core::create_checklist_row_id || aRow.Id == core::pull_request_checklist_row_id) && aRow.Mark == core::checklist_mark::observed;
		});
		switch (Case) {
		case core::author_case::local_draft:
			switch (Checklist.Stage) {
			case core::publish_stage::ready:         Headline->setText(QObject::tr("Ready to create")); break;
			case core::publish_stage::unknown:       Headline->setText(QObject::tr("Not known yet")); break;
			case core::publish_stage::open_already:  Headline->setText(QObject::tr("#%1 is open from this branch").arg(Checklist.OpenAlready)); break;
			case core::publish_stage::none:
			case core::publish_stage::not_on_github:
			case core::publish_stage::on_github:     Headline->setText(onGithub || draftOnGitHub ? QObject::tr("On GitHub") : QObject::tr("Not on GitHub")); break;
			}
			break;
		case core::author_case::draft_pull_request:
			Headline->setText(Checklist.PullRequest != 0U ? QObject::tr("Draft pull request #%1").arg(Checklist.PullRequest) : QObject::tr("Draft pull request"));
			break;
		case core::author_case::open_pull_request:
			Headline->setText(Checklist.PullRequest != 0U ? QObject::tr("Revising my pull request #%1").arg(Checklist.PullRequest) : QObject::tr("Revising my pull request"));
			break;
		}
		// [[BPR-2629]]. Ready is not said while commits wait to go, nor of a
		// local draft, whose headline says where it stands.
		const auto settled = Checklist.Ready && Case != core::author_case::local_draft && !Checklist.PushOffered;
		HeadlineAside->setText(Checklist.RequiredUnmet > 0U ? (Checklist.RequiredUnmet == 1U ? QObject::tr("1 check not met") : QObject::tr("%1 checks not met").arg(Checklist.RequiredUnmet))
								   : settled                ? QObject::tr("Ready")
															: QString{ });
		auto asidePalette = HeadlineAside->palette();
		asidePalette.setColor(QPalette::WindowText, Checklist.RequiredUnmet > 0U ? danger_ink(palette()) : palette().color(QPalette::PlaceholderText));
		HeadlineAside->setPalette(asidePalette);
		auto* const headMark = static_cast<checklist_mark_view*>(HeadlineMark->findChild<QWidget*>(QStringLiteral("localDraftChecklistMark"), Qt::FindDirectChildrenOnly));
		const auto  near     = Checklist.Stage == core::publish_stage::ready || Checklist.Stage == core::publish_stage::open_already;
		const auto  headKind = onGithub || draftOnGitHub ? core::checklist_mark::observed
			: stopped                                    ? core::checklist_mark::stopped
			: Checklist.RequiredUnmet > 0U               ? core::checklist_mark::reported_unmet
			: near                                       ? core::checklist_mark::in_hand
														 : core::checklist_mark::not_yet;
		if (headMark == nullptr) {
			new checklist_mark_view{ headKind, HeadlineMark };
		} else {
			headMark->set_mark(headKind);
		}

		auto section = std::optional<core::checklist_section>{ };
		for (const auto& entry : Checklist.Rows) {
			// One heading per section; follow-up sits under publishing.
			const auto heading = entry.Section == core::checklist_section::follow_up ? core::checklist_section::publish : entry.Section;
			if (section != heading) {
				section             = heading;
				const auto  title   = heading == core::checklist_section::prepare ? QObject::tr("Prepare")
					: Case == core::author_case::local_draft                      ? QObject::tr("Create draft pull request")
																				  : QObject::tr("On GitHub");
				auto* const caption = secondary(weighted(label(title, Actions), QFont::DemiBold));
				caption->setContentsMargins(0, 6, 0, 0);
				Rows->addWidget(caption);
				if (heading == core::checklist_section::publish && PublisherShown) {
					// The publisher choice heads publishing, where it applies.
					Rows->addWidget(PublisherRow);
					PublisherRow->show();
				}
			}
			const auto  found  = std::ranges::find(view.Actions, entry.Id, [](const application::local_draft_workflow_action_view& aView) { return aView.Action.Id; });
			const auto* action = found == view.Actions.end() ? nullptr : &*found;
			const auto  id     = entry.Id;
			auto* const group  = new QWidget{ Actions };
			group->setObjectName(action != nullptr ? QStringLiteral("localDraftWorkflowAction_") + text_of(id) : QStringLiteral("localDraftChecklist_") + text_of(id));
			group->setAccessibleName(text_of(entry.Task));
			group->setProperty("bprMark", text_of(core::stable_name(entry.Mark)));
			auto* const rows = new QVBoxLayout{ group };
			rows->setContentsMargins(0, 0, 0, 0);
			rows->setSpacing(3);

			auto* const first = new QHBoxLayout{ };
			first->setSpacing(8);
			first->addWidget(new checklist_mark_view{ entry.Mark, group }, 0, Qt::AlignTop);
			auto* const task = weighted(label(text_of(entry.Task), group, QStringLiteral("localDraftWorkflowTask")), QFont::Medium);
			if (action != nullptr) {
				task->setToolTip(declared_text(action->Action));
			}
			const auto waiting = entry.Mark == core::checklist_mark::waiting;
			if (waiting) {
				static_cast<void>(secondary(task));
			}
			first->addWidget(task, 1);
			if (entry.Required) {
				auto* const required = secondary(new QLabel{ QObject::tr("Required"), group });
				required->setObjectName(QStringLiteral("localDraftWorkflowRequired"));
				required->setToolTip(QObject::tr("The workflow's own publisher requires it before it acts."));
				first->addWidget(required, 0, Qt::AlignTop);
			}
			const auto branch = entry.Id == core::branch_checklist_row_id;
			if (const auto* const latest = branch && entry.Mark == core::checklist_mark::observed && Projection.Draft ? core::latest_candidate(*Projection.Draft) : nullptr; latest != nullptr) {
				first->addWidget(secondary(new QLabel{ QObject::tr("Candidate %1").arg(latest->Ordinal), group }), 0, Qt::AlignTop);
			}
			rows->addLayout(first);

			// The second line: who runs it, where it stands, one button.
			// It wraps inside the drawer: the state first, the buttons after
			// it, or below it when the row is narrow.
			auto* const second = new detail::wrapping_row{ nullptr, 6, 4 };
			second->setContentsMargins(row_indent, 0, 0, 0);
			auto* const where   = new QWidget{ group };
			auto* const whereAt = new QHBoxLayout{ where };
			whereAt->setContentsMargins(0, 0, 0, 0);
			whereAt->setSpacing(6);
			where->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
			second->addWidget(where);
			if (const auto glyph = runner_glyph(entry.Runner); !glyph.isEmpty()) {
				auto* const who = new QLabel{ glyph, group };
				who->setObjectName(QStringLiteral("localDraftWorkflowRunner"));
				who->setToolTip(runner_text(entry.Runner, action != nullptr ? text_of(action->AgentName) : QString{ }));
				who->setAccessibleName(who->toolTip());
				auto whoPalette = who->palette();
				whoPalette.setColor(QPalette::WindowText, entry.Runner == core::checklist_runner::agent ? agent_accent(palette()) : palette().color(QPalette::PlaceholderText));
				who->setPalette(whoPalette);
				whereAt->addWidget(who, 0, Qt::AlignTop);
			}
			// RFC-BPR-0133. The Review tour row says where the tour stands.
			const auto tour = entry.Id == core::tour_checklist_row_id;
			// [[BPR-2653]]. And the Feedback row where Feedback does.
			const auto feedback = entry.Id == core::feedback_checklist_row_id;
			const auto worktree = entry.Id == core::worktree_checklist_row_id;
			const auto pushRow  = entry.Id == core::push_checklist_row_id;
			const auto update   = entry.Id == core::update_checklist_row_id;
			// [[BPR-2629]]. The publish steps: the creation and the link to one
			// already open, the tour that waits, and the pull request itself.
			const auto  creation    = entry.Id == core::create_checklist_row_id;
			const auto  linking     = entry.Id == core::link_checklist_row_id;
			const auto  publishTour = entry.Id == core::publish_tour_checklist_row_id;
			const auto  pullRequest = entry.Id == core::pull_request_checklist_row_id && Projection.Draft;
			const auto  pushing     = Checklist.PushRun == core::push_run::running;
			auto* const state       = label(tour                      ? tour_state_words(TourRow)
												: feedback            ? text_of(core::feedback_row_words(Feedback.Row))
												: worktree            ? author_worktree_state_text(WorktreeShown)
												: branch              ? detail::branch_step_words(Projection, Checklist, Push.Failure)
												: creation || linking ? detail::creation_step_words(Projection, Checklist, entry)
												: publishTour         ? QObject::tr("After the pull request, from the tour's tab")
												: pullRequest         ? detail::pull_request_step_words(*Projection.Draft)
												: pushRow && pushing  ? QObject::tr("Pushing…")
												: pushRow             ? detail::push_state_words(Checklist.Push)
												: update              ? update_state_words(UpdateOffer)
																	  : short_state(entry, action),
											group, QStringLiteral("localDraftWorkflowState"));
			state->setTextFormat(Qt::PlainText);
			// A step that stopped says so in its card, not on this line.
			where->setHidden(state->text().isEmpty());
			// Feedback's own line stays quiet: what stopped it is said under it.
			if (entry.Mark == core::checklist_mark::reported_unmet || (entry.Mark == core::checklist_mark::stopped && !branch && !feedback)
				|| (branch && entry.Mark == core::checklist_mark::stopped && !publishing.Checking)) {
				auto statePalette = state->palette();
				statePalette.setColor(QPalette::WindowText, danger_ink(palette()));
				state->setPalette(statePalette);
			} else {
				static_cast<void>(secondary(state));
			}
			auto tip = QStringList{ };
			if (action != nullptr) {
				tip << workflow_state_text(*action);
				// The selected context the request carried, and where it is.
				if (action->Record && action->Record->Invocation != 0U && !action->RequestPath.empty() && Projection.Draft) {
					const auto& draft = *Projection.Draft;
					const auto* shown = core::latest_candidate(draft);
					tip << QObject::tr("Sent candidate %1: the title, the description, the tour's problem and solution, %2 notes and %3 changed paths%4. In %5.")
							   .arg(action->Record->Candidate)
							   .arg(draft.Notes.size())
							   .arg(shown == nullptr ? 0U : shown->Changes.size())
							   .arg(action->Record->PlanDigest.empty() ? QString{ } : QObject::tr(", and the plan %1").arg(text_of(action->Record->PlanDigest.substr(0U, 12U))))
							   .arg(text_of(action->RequestPath));
				}
			}
			if (pushRow) {
				tip << QObject::tr("Your worktree's branch against the pull request's branch on GitHub. Push sends the commits you made here; it never forces.");
			}
			if (branch) {
				tip << QObject::tr("The pull request is created from this branch on GitHub, at this candidate. Push sends the commits you made here; it never forces.");
				if (entry.Mark == core::checklist_mark::stopped) {
					tip << Push.Failure;
				}
			}
			if (update) {
				tip << UpdateOffer.Tip;
			}
			if (worktree) {
				tip << QObject::tr("Author works in a folder where this pull request's branch is checked out. Set one up from a clone you have, or choose one you already made.");
			}
			if (feedback) {
				if (!Feedback.Counts.isEmpty()) {
					tip << Feedback.Counts;
				}
				tip << QObject::tr("The pull request's review, answered from your worktree. The report says every item; its chats are in the drawer beside it.");
			}
			state->setToolTip(tip.join(QLatin1Char('\n')));
			whereAt->addWidget(state, 1);

			const auto button = [this, group, second](const QString& aText, const QString& aName, auto aDo) {
				auto* const control = new QPushButton{ aText, group };
				control->setObjectName(aName);
				lay_out_whole(*control);
				connect(control, &QPushButton::clicked, this, aDo);
				second->addWidget(control);
				return control;
			};
			if (tour) {
				// Its one button: the tour's tab, in Author. [[BPR-2653]]: the
				// drawer has no Tour tab here, so the button says what it
				// prepares by itself.
				const auto started = TourRow.State != core::tour_workflow_state::not_started;
				button(started ? QObject::tr("Open tour") : QObject::tr("Prepare tour"), QStringLiteral("authorReviewTour"), [this] {
					if (OpenTour) {
						OpenTour();
					}
				})->setToolTip(started ? QObject::tr("Open the tour in its tab, to write it") : QObject::tr("Prepare a review tour: it opens in its own tab"));
			}
			if (feedback && OpenFeedback) {
				// [[BPR-2653]]. Its one button: Feedback's report, in its tab.
				auto* const open = button(text_of(core::open_feedback_report_words), QStringLiteral("workbenchFeedbackOpenReport"), [this] {
					if (OpenFeedback) {
						OpenFeedback();
					}
				});
				open->setToolTip(QObject::tr("Open the feedback as a report, in its own tab"));
				open->setAccessibleDescription(open->toolTip());
			}
			if (worktree) {
				// [[BPR-2460]]. The core's offer, and only buttons that go
				// somewhere: Choose Worktree… once stood here wired to nothing.
				const auto& offer = WorktreeShown.Offer;
				if (offer.Open && Worktree.Open) {
					button(QObject::tr("Open Worktree"), QStringLiteral("authorOpenWorktree"), [this] { Worktree.Open(); })
						->setToolTip(QObject::tr("Open the worktree set up for this pull request, to work on it."));
				}
				// [[BPR-2510]]. One found in a clone is used; Set Up is not
				// offered beside it. Owner, 2026-12-08: the only one found is
				// used on this press; several open the dialog to choose.
				if (offer.UseFound && Worktree.UseFound) {
					button(author_use_found_text(WorktreeShown), QStringLiteral("authorUseFoundWorktree"), [this] { Worktree.UseFound(); })->setToolTip(author_use_found_tip(WorktreeShown));
				}
				// [[BPR-2633]]. Beside the refusal it mends: the way on from it.
				if (offer.Update && Worktree.Update) {
					auto* const fetchAndUpdate = button(QObject::tr("Fetch and Update"), QStringLiteral("authorUpdateWorktree"), [this] { Worktree.Update(); });
					fetchAndUpdate->setToolTip(author_update_worktree_tip(WorktreeShown));
					fetchAndUpdate->setAccessibleDescription(fetchAndUpdate->toolTip());
				}
				if (offer.SetUp && Worktree.SetUp) {
					button(QObject::tr("Set Up a Worktree…"), QStringLiteral("authorSetUpWorktree"), [this] { Worktree.SetUp(); })
						->setToolTip(QObject::tr("Fetch this pull request's branch into a clone you have, and add a worktree on it."));
				}
				if (offer.ChooseExisting && Worktree.ChooseExisting) {
					button(QObject::tr("Choose Existing…"), QStringLiteral("authorChooseWorktree"), [this] { Worktree.ChooseExisting(); })
						->setToolTip(QObject::tr("A folder where this pull request's branch is already checked out."));
				}
			}
			// [[BPR-2602]], owner 2026-12-09. Update from target with agent: an
			// agent control (the accent), in the author's worktree; it pushes
			// nothing, so the push row below it sends what it made.
			if (update && UpdateOffer.Start && !UpdateOffer.Running) {
				auto* const start = button(QObject::tr("Update with Agent"), QStringLiteral("authorUpdateFromTarget"), [this] {
					if (UpdateOffer.Start && UpdateOffer.Enabled) {
						UpdateOffer.Start();
					}
				});
				start->setEnabled(UpdateOffer.Enabled);
				start->setToolTip(UpdateOffer.Enabled ? UpdateOffer.Tip : UpdateOffer.Why);
				start->setAccessibleDescription(start->toolTip());
				wear_agent_accent(*start, palette());
			}
			// [[BPR-2602]], owner 2026-12-10. While the update runs, this
			// run's choice stands where its push will show up, as GitHub's
			// auto-merge does: a plain check box, keyboard reachable, its
			// words the whole promise. It is the author's control, not the
			// agent's: no accent.
			if (update && UpdateOffer.Running && UpdateOffer.SetPushWhenDone) {
				auto* const box = new QCheckBox{ QString::fromUtf8(core::update_push_when_done_words.data(), static_cast<qsizetype>(core::update_push_when_done_words.size())), group };
				box->setObjectName(QStringLiteral("authorUpdatePushWhenDone"));
				lay_out_whole(*box);
				box->setChecked(UpdateOffer.PushWhenDone);
				box->setToolTip(QObject::tr("For this update only: when the merge finishes cleanly, push it to the pull request's branch. The push never forces, and stops if the branch on GitHub moved."));
				box->setAccessibleDescription(box->toolTip());
				connect(box, &QCheckBox::toggled, this, [this](const bool aOn) {
					UpdateOffer.PushWhenDone = aOn;
					if (UpdateOffer.SetPushWhenDone) {
						UpdateOffer.SetPushWhenDone(aOn);
					}
				});
				second->addWidget(box);
				UpdatePushBox = box;
			}
			// [[BPR-2508]]. Push, on the push row (a pull request's) or the
			// branch row (a local draft's), only while commits wait to go;
			// the command itself only when the push must be run by hand.
			const auto pushHere = pushRow || (branch && entry.Mark != core::checklist_mark::observed);
			if (pushHere && pushing && PushDispatch) {
				// The same press as the Changes tab's: while it pushes, it stops.
				button(QObject::tr("Stop"), QStringLiteral("localDraftWorkflowStopPush"), [this] { PushDispatch(); })->setToolTip(QObject::tr("Stop the push."));
			} else if (pushHere && Checklist.PushOffered && PushDispatch) {
				auto* const push = button(QObject::tr("Push"), QStringLiteral("localDraftWorkflowPush"), [this] { PushDispatch(); });
				push->setToolTip(pushRow ? QObject::tr("Push your commits to the pull request's branch on GitHub.") : QObject::tr("Push your commits to this branch on GitHub, then check it."));
				push->setEnabled(Push.Idle);
			}
			// GitHub's branch is read when the author asks, by a button that
			// says what it does; a pull request's worktree reads it on opening
			// too (owner, 2026-12-08), so this shows only until that read
			// answers or when it failed. A local draft's branch has the one
			// Check GitHub below instead ([[BPR-2629]]).
			if (pushRow && !pushing && Checklist.Push == core::local_push_state::unobserved && PushDispatch) {
				button(QObject::tr("Compare with GitHub"), QStringLiteral("localDraftWorkflowComparePush"), [this] { PushDispatch(); })
					->setToolTip(QObject::tr("Read the pull request's branch on GitHub and compare it with your worktree's. Nothing is sent."));
			}
			const auto byHand = manual_push(entry);
			if (pushHere && byHand.isEmpty()) {
				ManualPushShown = false;
			}
			if (!byHand.isEmpty()) {
				auto* const show = button(ManualPushShown ? QObject::tr("Hide command") : QObject::tr("Show command"), QStringLiteral("localDraftWorkflowShowPush"), [this] {
					ManualPushShown = !ManualPushShown;
					rebuild();
				});
				show->setToolTip(QObject::tr("The push to run in your terminal."));
			}
			// GitHub's branch against the candidate, and the worktree's against
			// GitHub's, in one read. Not beside a Push that does the same when
			// it ends, nor beside a failure card that offers it.
			const auto pushes = pushHere && Checklist.PushOffered && PushDispatch && !Push.ByHand;
			if (branch && Checklist.CandidateBehind && Publication.Refresh) {
				auto* const refresh = button(QObject::tr("Refresh"), QStringLiteral("localDraftPublicationRefresh"), [this] { Publication.Refresh(); });
				refresh->setToolTip(QObject::tr("Take your newer commits as a candidate, then check it."));
				refresh->setEnabled(!busy);
			} else if (branch && Publication.Check && !pushes && !pushing && !(trouble && !trouble->Actions.empty())) {
				auto* const check = button(publishing.Checked ? QObject::tr("Check Again") : QObject::tr("Check GitHub"), QStringLiteral("localDraftPublicationCheck"),
										   [this] { Publication.Check(); });
				check->setToolTip(QObject::tr("Check that the branch on GitHub is this candidate."));
				check->setEnabled(!busy);
			}
			if (creation && Checklist.CreateReady && Publication.Create) {
				auto* const create = button(QObject::tr("Create Draft PR"), QStringLiteral("localDraftPublicationCreate"), [this, digest] { Publication.Create(digest); });
				create->setToolTip(QObject::tr("Create the draft pull request as shown under What is sent."));
				create->setEnabled(!busy);
				create->setDefault(true);
			}
			if (linking && entry.Mark != core::checklist_mark::in_hand && Publication.Associate) {
				auto* const associate = button(QObject::tr("Link to this draft"), QStringLiteral("localDraftPublicationAssociate"), [this, number = Checklist.OpenAlready] { Publication.Associate(number); });
				associate->setToolTip(QObject::tr("Link the open pull request to this draft."));
				associate->setEnabled(!busy && publishing.AccountAvailable);
				associate->setDefault(true);
			}
			const auto recordState = action != nullptr && action->Record ? action->Record->State : core::workflow_action_state::idle;
			const auto ready       = action != nullptr && action->Prerequisite == core::workflow_prerequisite::ready;
			if (action != nullptr) {
				switch (action->Action.Slot) {
				case core::workflow_slot::gather_context:
				case core::workflow_slot::propose_description:
				case core::workflow_slot::check_preparation:
					if (action->Action.Binding == core::workflow_binding::agent) {
						const auto  agent = action->AgentName.empty() ? QObject::tr("the Agent") : text_of(action->AgentName);
						auto* const ask   = button(QObject::tr("Ask %1").arg(shortened(agent, agent_name_length)), QStringLiteral("localDraftWorkflowAsk"), [this, id] {
							if (Dispatch.Ask) {
								Dispatch.Ask(id);
							}
						});
						ask->setEnabled(ready && !Projection.Asking && Projection.AgentAvailable);
						if (agent.size() > agent_name_length) {
							ask->setToolTip(QObject::tr("Ask %1").arg(agent));
						}
						wear_agent_accent(*ask, palette());
					} else if (recordState != core::workflow_action_state::handed_off && recordState != core::workflow_action_state::awaiting_input) {
						button(action->Record && action->Record->Invocation != 0U ? QObject::tr("Hand Off Again") : QObject::tr("Hand Off"), QStringLiteral("localDraftWorkflowHandOff"), [this, id] {
							if (Dispatch.HandOff) {
								Dispatch.HandOff(id, { });
							}
						})->setEnabled(ready);
					}
					break;
				case core::workflow_slot::publish_draft:
					if (!draftOnGitHub && recordState != core::workflow_action_state::handed_off) {
						button(QObject::tr("Hand Off Plan"), QStringLiteral("localDraftWorkflowPublish"), [this, id, digest] {
							if (Dispatch.Publish) {
								Dispatch.Publish(id, digest);
							}
						})->setEnabled(ready && external && !digest.empty());
					}
					if (recordState != core::workflow_action_state::idle && action->Record && !action->Record->Reconciled && !draftOnGitHub) {
						button(QObject::tr("Check GitHub"), QStringLiteral("localDraftWorkflowReconcile"), [this, id] {
							if (Dispatch.Reconcile) {
								Dispatch.Reconcile(id);
							}
						});
					}
					break;
				case core::workflow_slot::finish_publication:
					if (linked && recordState != core::workflow_action_state::handed_off) {
						button(QObject::tr("Hand Off"), QStringLiteral("localDraftWorkflowFollowUp"), [this, id] {
							if (Dispatch.FollowUp) {
								Dispatch.FollowUp(id);
							}
						})->setEnabled(ready);
					}
					if (action->Record && action->Record->Invocation != 0U && !action->Record->Reconciled && recordState != core::workflow_action_state::awaiting_input) {
						button(QObject::tr("I Checked What It Made"), QStringLiteral("localDraftWorkflowReconcileFollowUp"), [this, id] {
							if (Dispatch.ReconcileFollowUp) {
								Dispatch.ReconcileFollowUp(id);
							}
						});
					}
					break;
				}
				if (action->Action.Binding == core::workflow_binding::command && (recordState == core::workflow_action_state::handed_off || recordState == core::workflow_action_state::uncertain)) {
					button(QObject::tr("Read Its Answer"), QStringLiteral("localDraftWorkflowRead"), [this, id] {
						if (Dispatch.ReadAnswer) {
							Dispatch.ReadAnswer(id);
						}
					});
				}
			}
			rows->addLayout(second);

			// Why the folder last chosen is not this pull request's, or why a
			// set-up stopped: one sentence that says what to do.
			// [[BPR-2510]]. Or that the worktree remembered for it no longer serves.
			if (const auto notice = worktree ? author_worktree_notice_text(WorktreeShown) : QString{ }; !notice.isEmpty()) {
				const auto  refused = WorktreeShown.Outcome && WorktreeShown.Outcome->Refusal != core::worktree_refusal::none;
				auto* const reason  = label(notice, group, QStringLiteral("authorWorktreeReason"));
				reason->setContentsMargins(row_indent, 0, 0, 0);
				if (refused) {
					auto reasonPalette = reason->palette();
					reasonPalette.setColor(QPalette::WindowText, danger_ink(palette()));
					reason->setPalette(reasonPalette);
				}
				reason->setTextFormat(Qt::PlainText);
				reason->setToolTip(text_of(refused ? WorktreeShown.Outcome->Location : WorktreeShown.Stale->Worktree.Location));
				rows->addWidget(reason);
			}

			// [[BPR-2653]]. The branch's standing while it is a recovery task,
			// with its steps, as the Feedback tab said them: it must not wait
			// behind the report's tab ([[BPR-2634]]).
			if (feedback && Feedback.Row.Recovery && !Feedback.Standing.isEmpty()) {
				auto* const standing = label(Feedback.StandingDetail.isEmpty() ? Feedback.Standing : Feedback.Standing + QLatin1Char('\n') + Feedback.StandingDetail, group, QStringLiteral("workbenchFeedbackStanding"));
				standing->setContentsMargins(row_indent, 0, 0, 0);
				auto standingPalette = standing->palette();
				standingPalette.setColor(QPalette::WindowText, danger_ink(palette()));
				standing->setPalette(standingPalette);
				standing->setTextFormat(Qt::PlainText);
				rows->addWidget(standing);
			}

			if (action != nullptr && action->Record && entry.Mark != core::checklist_mark::in_hand) {
				if (const auto lines = finding_lines(*action->Record); !lines.isEmpty()) {
					auto* const detail = secondary(label(lines.join(QLatin1Char('\n')), group, QStringLiteral("localDraftWorkflowFindings")));
					detail->setContentsMargins(row_indent, 0, 0, 0);
					rows->addWidget(detail);
				}
			}
			if (!byHand.isEmpty() && ManualPushShown) {
				auto* const commandRow = new detail::wrapping_row{ nullptr, 6, 4 };
				commandRow->setContentsMargins(row_indent, 0, 0, 0);
				auto* const command = new QLineEdit{ byHand, group };
				command->setObjectName(QStringLiteral("localDraftWorkflowPushCommand"));
				command->setAccessibleName(QObject::tr("Push command to run in your terminal"));
				command->setReadOnly(true);
				command->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
				command->setCursorPosition(0);
				command->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
				commandRow->addWidget(command);
				auto* const copy = new QPushButton{ QObject::tr("Copy"), group };
				copy->setObjectName(QStringLiteral("localDraftWorkflowPushCopy"));
				lay_out_whole(*copy);
				commandRow->addWidget(copy);
				connect(copy, &QPushButton::clicked, this, [this, line = byHand.toStdString()] {
					if (Dispatch.Copy) {
						Dispatch.Copy(line);
					} else if (Publication.Copy) {
						Publication.Copy(line);
					}
				});
				rows->addLayout(commandRow);
			}
			// A handed-off command: the exact line to paste, and Copy.
			if (action != nullptr && !action->CommandLine.empty() && (recordState == core::workflow_action_state::handed_off || recordState == core::workflow_action_state::uncertain)) {
				auto* const commandRow = new detail::wrapping_row{ nullptr, 6, 4 };
				commandRow->setContentsMargins(row_indent, 0, 0, 0);
				auto* const command = new QLineEdit{ text_of(action->CommandLine), group };
				command->setObjectName(QStringLiteral("localDraftWorkflowCommand"));
				command->setAccessibleName(QObject::tr("Command to run in your terminal"));
				command->setReadOnly(true);
				command->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
				command->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
				commandRow->addWidget(command);
				auto* const copy = new QPushButton{ QObject::tr("Copy"), group };
				copy->setObjectName(QStringLiteral("localDraftWorkflowCopy"));
				lay_out_whole(*copy);
				commandRow->addWidget(copy);
				connect(copy, &QPushButton::clicked, this, [this, line = action->CommandLine] {
					if (Dispatch.Copy) {
						Dispatch.Copy(line);
					}
				});
				if (recordState == core::workflow_action_state::handed_off) {
					auto* const lost = new QPushButton{ QObject::tr("Its Answer Was Lost"), group };
					lost->setObjectName(QStringLiteral("localDraftWorkflowLost"));
					lay_out_whole(*lost);
					commandRow->addWidget(lost);
					connect(lost, &QPushButton::clicked, this, [this, id] {
						if (Dispatch.Lost) {
							Dispatch.Lost(id);
						}
					});
				}
				rows->addLayout(commandRow);
			}
			if (recordState == core::workflow_action_state::awaiting_input) {
				auto* const answerRow = new detail::wrapping_row{ nullptr, 6, 4 };
				answerRow->setContentsMargins(row_indent, 0, 0, 0);
				auto* answer = static_cast<QLineEdit*>(nullptr);
				for (auto& kept : KeptAnswers) {
					if (kept && kept->property("localDraftWorkflowActionId").toString() == text_of(id)) {
						answer = detail::adopt_line(kept, *group, *this);
						break;
					}
				}
				if (answer == nullptr) {
					answer = new QLineEdit{ group };
					answer->setObjectName(QStringLiteral("localDraftWorkflowAnswer"));
					answer->setProperty("localDraftWorkflowActionId", text_of(id));
					answer->setAccessibleName(QObject::tr("Your answer"));
					answer->setPlaceholderText(QObject::tr("Your answer"));
					answer->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Fixed);
				}
				answerRow->addWidget(answer);
				detail::show_kept(*answer);
				auto* const proceed = new QPushButton{ QObject::tr("Continue"), group };
				proceed->setObjectName(QStringLiteral("localDraftWorkflowContinue"));
				lay_out_whole(*proceed);
				answerRow->addWidget(proceed);
				connect(proceed, &QPushButton::clicked, this, [this, id, answer] {
					if (Dispatch.HandOff && !answer->text().isEmpty()) {
						Dispatch.HandOff(id, answer->text().toStdString());
					}
				});
				rows->addLayout(answerRow);
			}
			// [[BPR-2629]]. Under the step that makes the pull request: what
			// stopped it, and what it sends. Under the pull request itself:
			// where it is, and a follow-up that failed.
			const auto publishes = creation || (external && action != nullptr && action->Action.Slot == core::workflow_slot::publish_draft);
			if (pullRequest && Checklist.Publishable && !publishing.Linked.empty()) {
				auto* const link = label(text_of(publishing.Linked), group, QStringLiteral("localDraftPublicationLink"));
				link->setTextFormat(Qt::PlainText);
				link->setTextInteractionFlags(Qt::TextSelectableByMouse | Qt::TextSelectableByKeyboard);
				link->setContentsMargins(row_indent, 0, 0, 0);
				rows->addWidget(link);
			}
			if (trouble && (publishes || pullRequest)) {
				auto* const indented = new QHBoxLayout{ };
				indented->setContentsMargins(row_indent, 2, 0, 2);
				auto* const card = new tour_publication_banner_view{ group };
				card->setObjectName(QStringLiteral("localDraftPublicationBanner"));
				card->present(trouble);
				name_checks(*card, !busy);
				card->set_dispatch([this](const application::tour_publication_remedy aRemedy, core::tour_stop_id) {
					if (aRemedy == application::tour_publication_remedy::check_status && Publication.Recover) {
						Publication.Recover();
					} else if (aRemedy == application::tour_publication_remedy::preview_again && Publication.Check) {
						Publication.Check();
					}
				});
				indented->addWidget(card);
				rows->addLayout(indented);
			}
			if (publishes && Projection.Draft && !draftOnGitHub) {
				add_sent(*group, *rows);
			}
			Rows->addWidget(group);
		}
		for (auto& kept : KeptAnswers) {
			detail::drop_line(kept);
		}
		KeptAnswers.clear();
		Actions->setVisible(!Checklist.Rows.empty());
		if (HeldFocus) {
			// Once the new rows are shown: a hidden control cannot hold focus.
			QTimer::singleShot(0, this, [this] { give_focus_back(); });
		}
	}

	auto local_draft_workflow_area::control(const QString& aName) const -> QPushButton*
	{
		auto* const found = Actions->findChild<QPushButton*>(aName);
		return found != nullptr && !put_away(found, Actions) ? found : nullptr;
	}

	auto local_draft_workflow_area::row_text(const std::string_view aId) const -> QString
	{
		const auto* const row = Actions->findChild<QWidget*>(QStringLiteral("localDraftChecklist_") + text_of(aId), Qt::FindDirectChildrenOnly);
		if (row == nullptr) {
			return { };
		}
		const auto* const task  = row->findChild<QLabel*>(QStringLiteral("localDraftWorkflowTask"));
		const auto* const state = row->findChild<QLabel*>(QStringLiteral("localDraftWorkflowState"));
		return state->text().isEmpty() ? task->text() : task->text() + QStringLiteral(": ") + state->text();
	}

	auto local_draft_workflow_area::banner() const -> tour_publication_banner_view*
	{
		return static_cast<tour_publication_banner_view*>(Actions->findChild<QWidget*>(QStringLiteral("localDraftPublicationBanner")));
	}

	auto local_draft_workflow_area::sent_text() const -> QString
	{
		const auto* const sent = Actions->findChild<QWidget*>(QStringLiteral("localDraftPublicationSent"));
		if (sent == nullptr || !Projection.Draft) {
			return { };
		}
		auto lines = QStringList{ };
		for (const auto& line : detail::sent_lines(*Projection.Draft)) {
			lines << line.Label + QLatin1Char{ ' ' } + line.Value;
		}
		return lines.join(QLatin1Char{ '\n' });
	}

	auto local_draft_workflow_area::text() const -> QString
	{
		auto lines = QStringList{ Headline->text(), HeadlineAside->text(), Summary->text() };
		for (auto* const child : Actions->findChildren<QLabel*>()) {
			if (put_away(child, Actions)) {
				// What is sent, folded, is not said.
				continue;
			}
			lines << child->text();
			if (!child->toolTip().isEmpty()) {
				lines << child->toolTip();
			}
		}
		for (auto* const child : Actions->findChildren<QLineEdit*>()) {
			lines << child->text();
		}
		// The workflow's foot is a local draft's; hidden, it says nothing.
		if (!Footer->isHidden()) {
			lines << Chooser->currentText() << Revision->text();
		}
		return lines.join(QLatin1Char('\n'));
	}
} // namespace bpr::qt
