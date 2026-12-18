#include "bpr/qt/local_change_card.hpp"

#include "agent_card_frame.hpp"
#include "bpr/qt/quiet_push_button.hpp"

#include <QClipboard>
#include <QEnterEvent>
#include <QFontMetrics>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QLabel>
#include <QPainter>
#include <QPushButton>
#include <QScrollArea>
#include <QSizePolicy>
#include <QVBoxLayout>

#include <algorithm>
#include <utility>

namespace bpr::qt {
	namespace {
		auto from(const std::string& aText) -> QString { return QString::fromStdString(aText); }

		auto line(const QString& aText, QWidget* const aParent, const QString& aName = { }) -> QLabel*
		{
			auto* const label = new QLabel{ aText, aParent };
			label->setTextFormat(Qt::PlainText);
			label->setWordWrap(true);
			label->setTextInteractionFlags(Qt::TextSelectableByMouse);
			if (!aName.isEmpty()) {
				label->setObjectName(aName);
			}
			return label;
		}

		/// A, M, D: the letter Local Changes gives the same change.
		auto letter(const core::run_change_kind aKind) -> QString
		{
			switch (aKind) {
			case core::run_change_kind::created:  return QStringLiteral("A");
			case core::run_change_kind::modified: return QStringLiteral("M");
			case core::run_change_kind::deleted:  return QStringLiteral("D");
			}
			return QStringLiteral("M");
		}

		/// A file's row: its letter and path, shortened in the middle when the
		/// column is narrow, with the whole path as its tooltip.
		/// [[BPR-2607]]. It is a line that is itself its action, drawn as the
		/// drawer draws one: the letter quiet, the path in the words' ink,
		/// underlined under the pointer and on the keyboard's focus.
		class path_button final : public QPushButton
		{
		public:
			path_button(const QString& aLetter, const QString& aPath, QWidget* const aParent)
				: QPushButton{ aLetter + QStringLiteral("  ") + aPath, aParent }
				, Letter{ aLetter }
				, Path{ aPath }
			{
				setFlat(true);
				setCursor(Qt::PointingHandCursor);
				setAttribute(Qt::WA_Hover, true);
				// A push button grows only; this one shortens its path instead.
				setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
			}

			[[nodiscard]] auto sizeHint() const -> QSize override { return { fontMetrics().horizontalAdvance(text()) + 4, fontMetrics().height() + 6 }; }
			[[nodiscard]] auto minimumSizeHint() const -> QSize override
			{
				return { fontMetrics().horizontalAdvance(text().left(4) + QStringLiteral("…")) + 4, fontMetrics().height() + 6 };
			}

		protected:
			void paintEvent(QPaintEvent* const aEvent) override
			{
				static_cast<void>(aEvent);
				auto       painter = QPainter{ this };
				const auto metrics = fontMetrics();
				const auto lead    = metrics.horizontalAdvance(Letter + QStringLiteral("  "));
				const auto over    = isEnabled() && (underMouse() || hasFocus() || isDown());
				painter.setPen(palette().color(QPalette::Active, QPalette::PlaceholderText));
				painter.drawText(QRect{ 2, 0, lead, height() }, Qt::AlignVCenter | Qt::AlignLeft, Letter);
				auto face = font();
				face.setUnderline(over);
				painter.setFont(face);
				painter.setPen(palette().color(QPalette::Active, QPalette::WindowText));
				const auto room = std::max(0, width() - lead - 4);
				painter.drawText(QRect{ 2 + lead, 0, room, height() }, Qt::AlignVCenter | Qt::AlignLeft, metrics.elidedText(Path, Qt::ElideMiddle, room));
			}
			void enterEvent(QEnterEvent* const aEvent) override
			{
				update();
				QPushButton::enterEvent(aEvent);
			}
			void leaveEvent(QEvent* const aEvent) override
			{
				update();
				QPushButton::leaveEvent(aEvent);
			}

		private:
			QString Letter;
			QString Path;
		};

		auto kind_words(const core::run_change_kind aKind) -> QString
		{
			switch (aKind) {
			case core::run_change_kind::created:  return local_change_card::tr("created");
			case core::run_change_kind::modified: return local_change_card::tr("changed");
			case core::run_change_kind::deleted:  return local_change_card::tr("deleted");
			}
			return { };
		}
	}

	local_change_card::local_change_card(QWidget* const aParent)
		: QFrame{ aParent }
	{
		setObjectName(QStringLiteral("localChangeCard"));
		// [[BPR-2607]]. The rounded card the Agent tab and every chat notice
		// are drawn as, not the platform's panel.
		setFrameShape(QFrame::NoFrame);
		auto* const column = new QVBoxLayout{ this };
		column->setContentsMargins(12, 10, 12, 10);
		column->setSpacing(6);
		Title     = line({ }, this, QStringLiteral("localChangeTitle"));
		auto bold = Title->font();
		bold.setWeight(QFont::DemiBold);
		Title->setFont(bold);
		column->addWidget(Title);
		// The rows scroll inside a bounded height: a run may change many
		// files, and the chat's composer stays where it is.
		auto* const scroll = new QScrollArea{ this };
		Scroll             = scroll;
		scroll->setObjectName(QStringLiteral("localChangeScroll"));
		scroll->setFrameShape(QFrame::NoFrame);
		scroll->setWidgetResizable(true);
		scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
		scroll->setMaximumHeight(fontMetrics().height() * 14);
		// The card's own ground shows through its rows.
		scroll->viewport()->setAutoFillBackground(false);
		Body = new QWidget{ scroll };
		Rows = new QVBoxLayout{ Body };
		Rows->setContentsMargins(0, 0, 0, 0);
		Rows->setSpacing(4);
		Rows->setAlignment(Qt::AlignTop);
		scroll->setWidget(Body);
		// A scroll area fills the widget it is given; the card's ground shows instead.
		Body->setAutoFillBackground(false);
		column->addWidget(scroll);
		hide();
	}

	void local_change_card::set_bounded(const bool aBounded)
	{
		auto* const column = static_cast<QVBoxLayout*>(layout());
		if (aBounded == (Scroll->widget() == Body)) {
			return;
		}
		if (aBounded) {
			column->removeWidget(Body);
			Scroll->setWidget(Body);
			Body->setAutoFillBackground(false);
			Scroll->show();
		} else {
			Scroll->takeWidget();
			Body->setParent(this);
			Body->setAutoFillBackground(false);
			column->addWidget(Body);
			Body->show();
			Scroll->hide();
		}
	}

	void local_change_card::set_kept_unless_reverted(const bool aKept)
	{
		KeptUnlessReverted = aKept;
	}

	void local_change_card::paintEvent(QPaintEvent* const aEvent)
	{
		static_cast<void>(aEvent);
		agent_card::paint_card(*this, agent_card::card_look::card);
	}

	void local_change_card::set_dispatch(local_change_card_dispatch aDispatch)
	{
		Dispatch = std::move(aDispatch);
	}

	void local_change_card::set_attribution(std::function<QString(const std::string&)> aWords)
	{
		Attribution = std::move(aWords);
	}

	auto local_change_card::button(const std::string& aPath, const bool aKeep) const -> QPushButton*
	{
		const auto name = (aKeep ? QStringLiteral("localChangeKeep:") : QStringLiteral("localChangeRevert:")) + from(aPath);
		return findChild<QPushButton*>(name);
	}

	void local_change_card::present(const application::local_change_projection& aProjection)
	{
		const auto stage   = aProjection.Stage;
		// [[BPR-2664]]. A run that did not start is shown too, with why.
		const auto visible = aProjection.Active && (application::running(aProjection) || aProjection.Ended.has_value() || aProjection.Refused.has_value());
		setVisible(visible);
		if (!visible) {
			return;
		}
		Scroll->setMinimumHeight(aProjection.PreviousHead ? fontMetrics().height() * 8 : 0);
		if (application::running(aProjection)) {
			Title->setText(stage == application::local_change_stage::observing ? tr("Reading what the run changed…") : tr("The agent is changing this worktree…"));
		} else if (aProjection.Refused) {
			Title->setText(tr("The run did not start"));
		} else if (aProjection.PreviousHead && aProjection.Ended) {
			const auto words = core::change_run_words(*aProjection.Ended);
			Title->setText(tr("%1 · Git report").arg(QString::fromUtf8(words.data(), static_cast<qsizetype>(words.size()))));
		} else {
			const auto count = static_cast<int>(aProjection.Changes.size());
			Title->setText(count == 0 ? tr("The run changed no file") : count == 1 ? tr("The run changed 1 file")
																				   : tr("The run changed %1 files").arg(count));
		}
		rebuild(aProjection);
	}

	void local_change_card::rebuild(const application::local_change_projection& aProjection)
	{
		while (auto* const item = Rows->takeAt(0)) {
			// A press can present again from inside its own click, so the row
			// goes later; it leaves the card now, so no name finds it.
			if (auto* const widget = item->widget()) {
				widget->hide();
				widget->setParent(nullptr);
				widget->deleteLater();
			}
			delete item;
		}
		if (!aProjection.PreviousHead && !aProjection.Question.empty()) {
			// What was asked is the author's own, read once: quiet beside what came of it.
			auto* const asked = line(tr("Asked: %1").arg(from(aProjection.Question)), Body, QStringLiteral("localChangeQuestion"));
			asked->setForegroundRole(QPalette::PlaceholderText);
			Rows->addWidget(asked);
		}
		if (application::running(aProjection)) {
			return;
		}
		// What the agent says it did is its claim; the list below is what BPR observed.
		if (!aProjection.PreviousHead && !aProjection.Answer.empty()) {
			auto* const claim = line(tr("The agent says: %1").arg(from(aProjection.Answer)), Body, QStringLiteral("localChangeClaim"));
			claim->setToolTip(tr("The agent's own account. The files below are what BetterPullReview found changed."));
			Rows->addWidget(claim);
		}
		for (const auto& report : aProjection.Report) {
			auto* const moved = line(from(report), Body, QStringLiteral("localChangeReport"));
			if (aProjection.PreviousHead) {
				// A long line never widens the narrow chat, and still wraps there
				// at its full height: a policy set whole drops the word wrap's
				// height for width, and a second line was cut to the first's.
				auto policy = QSizePolicy{ QSizePolicy::Ignored, QSizePolicy::Preferred };
				policy.setHeightForWidth(true);
				moved->setSizePolicy(policy);
				moved->setToolTip(from(report));
			} else {
				moved->setToolTip(tr("Found after the run by comparing branches and tags with what was recorded before it."));
			}
			Rows->addWidget(moved);
		}
		if (aProjection.PreviousHead) {
			// A full object ID does not fit in a narrow side chat. Keep
			// every digit available without widening or clipping the report.
			const auto  oid  = QString::fromStdString(std::string{ core::canonical_hex(*aProjection.PreviousHead).view() });
			auto* const copy = new quiet_push_button{ tr("Copy previous head · %1").arg(oid.left(7)), Body };
			copy->setObjectName(QStringLiteral("localChangeCopyHead"));
			copy->setAccessibleDescription(oid);
			copy->setToolTip(oid);
			copy->setFlat(true);
			copy->setFocusPolicy(Qt::TabFocus);
			connect(copy, &QPushButton::clicked, this, [oid] {
				if (auto* const clipboard = QGuiApplication::clipboard()) {
					clipboard->setText(oid);
				}
			});
			Rows->addWidget(copy, 0, Qt::AlignLeft);
		}
		if (!aProjection.Failure.empty()) {
			// [[BPR-2664]]. BetterPullReview's own words, named as its own:
			// never read as the agent's account.
			auto* const failure = line(tr("BetterPullReview: %1").arg(from(aProjection.Failure)), Body, QStringLiteral("localChangeFailure"));
			failure->setToolTip(aProjection.Refused ? tr("Why the run did not start. No agent was asked and no file was changed.") : tr("What BetterPullReview found when it read the worktree after the run."));
			Rows->addWidget(failure);
		}
		for (const auto& change : aProjection.Changes) {
			auto* const row    = new QWidget{ Body };
			auto* const layout = new QHBoxLayout{ row };
			layout->setContentsMargins(0, 0, 0, 0);
			layout->setSpacing(6);
			auto* const path = new path_button{ letter(change.Kind), from(change.Path), row };
			path->setToolTip(from(change.Path));
			path->setObjectName(QStringLiteral("localChangeFile:") + from(change.Path));
			path->setAccessibleName(tr("%1, %2. Show its difference").arg(from(change.Path), kind_words(change.Kind)));
			connect(path, &QPushButton::clicked, this, [this, file = change.Path] {
				if (Dispatch.Show) {
					Dispatch.Show(file);
				}
			});
			layout->addWidget(path, 1);
			// RFC-BPR-0145 ([[BPR-2572]]). Where nothing needs a press, a file
			// not reverted is kept already.
			const auto state = KeptUnlessReverted && change.State == core::run_change_state::pending ? core::run_change_state::kept : change.State;
			if (!aProjection.PreviousHead && state == core::run_change_state::pending) {
				auto* const keep = new quiet_push_button{ tr("Keep"), row };
				// Laid out by the rect it paints, so neither chip stands over the other.
				keep->setAttribute(Qt::WA_LayoutUsesWidgetRect);
				keep->setObjectName(QStringLiteral("localChangeKeep:") + from(change.Path));
				keep->setToolTip(tr("Select this file for the next candidate. Refresh to capture it."));
				keep->setEnabled(!application::running(aProjection));
				connect(keep, &QPushButton::clicked, this, [this, file = change.Path] {
					if (Dispatch.Keep) {
						Dispatch.Keep(file);
					}
				});
				layout->addWidget(keep);
			}
			if (!aProjection.PreviousHead && change.State != core::run_change_state::reverted) {
				auto* const revert = new quiet_push_button{ tr("Revert"), row };
				// Laid out by the rect it paints, so neither chip stands over the other.
				revert->setAttribute(Qt::WA_LayoutUsesWidgetRect);
				revert->setObjectName(QStringLiteral("localChangeRevert:") + from(change.Path));
				revert->setEnabled(change.Revertible && !application::running(aProjection));
				revert->setToolTip(!change.Revertible                                  ? from(core::revert_refusal_words(core::revert_refusal::not_recorded))
									   : change.Kind == core::run_change_kind::created ? tr("Remove the file the run created.")
									   : change.Kind == core::run_change_kind::deleted ? tr("Restore the file the run deleted.")
																					   : tr("Put back the bytes it had before the run."));
				connect(revert, &QPushButton::clicked, this, [this, file = change.Path] {
					if (Dispatch.Revert) {
						Dispatch.Revert(file);
					}
				});
				layout->addWidget(revert);
			}
			if (state != core::run_change_state::pending) {
				auto* const told = line(state == core::run_change_state::kept ? tr("Kept") : tr("Reverted"), row, QStringLiteral("localChangeState:") + from(change.Path));
				told->setWordWrap(false);
				if (state == core::run_change_state::kept && change.State == core::run_change_state::pending) {
					told->setToolTip(tr("It goes with your response unless you revert it."));
				}
				// Kept is done, and green means only that; reverted is quiet.
				if (state == core::run_change_state::kept) {
					auto ink = told->palette();
					ink.setColor(QPalette::WindowText, agent_card::ready_green(palette()));
					told->setPalette(ink);
				} else {
					told->setForegroundRole(QPalette::PlaceholderText);
				}
				layout->addWidget(told);
			}
			Rows->addWidget(row);
			// RFC-BPR-0123 AC04. The items the agent says the file is for.
			if (Attribution) {
				if (const auto words = Attribution(change.Path); !words.isEmpty()) {
					auto* const claimed = line(words, Body, QStringLiteral("localChangeAttribution:") + from(change.Path));
					claimed->setForegroundRole(QPalette::PlaceholderText);
					claimed->setContentsMargins(fontMetrics().horizontalAdvance(QStringLiteral("M  ")), 0, 0, 0);
					claimed->setToolTip(tr("The agent's claim of which items this file is for."));
					Rows->addWidget(claimed);
				}
			}
			if (aProjection.RevertPath == change.Path && !aProjection.RevertRefusal.empty()) {
				Rows->addWidget(line(from(aProjection.RevertRefusal), Body, QStringLiteral("localChangeRefusal")));
			}
		}
	}
}
