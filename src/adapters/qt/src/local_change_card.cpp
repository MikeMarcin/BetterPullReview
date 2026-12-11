#include "bpr/qt/local_change_card.hpp"

#include <QHBoxLayout>
#include <QLabel>
#include <QPushButton>
#include <QScrollArea>
#include <QStyleOptionButton>
#include <QStylePainter>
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
		class path_button final : public QPushButton
		{
		public:
			using QPushButton::QPushButton;

			[[nodiscard]] auto minimumSizeHint() const -> QSize override
			{
				auto option = QStyleOptionButton{ };
				initStyleOption(&option);
				option.text        = text().left(4) + QStringLiteral("…");
				const auto content = QSize{ fontMetrics().horizontalAdvance(option.text), fontMetrics().height() };
				return style()->sizeFromContents(QStyle::CT_PushButton, &option, content, this);
			}

		protected:
			void paintEvent(QPaintEvent* const aEvent) override
			{
				static_cast<void>(aEvent);
				auto painter = QStylePainter{ this };
				auto option  = QStyleOptionButton{ };
				initStyleOption(&option);
				const auto room = style()->subElementRect(QStyle::SE_PushButtonContents, &option, this).width();
				option.text     = fontMetrics().elidedText(text(), Qt::ElideMiddle, std::max(0, room));
				painter.drawControl(QStyle::CE_PushButton, option);
			}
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
		setFrameShape(QFrame::StyledPanel);
		setAutoFillBackground(true);
		setBackgroundRole(QPalette::Base);
		auto* const column = new QVBoxLayout{ this };
		column->setContentsMargins(12, 10, 12, 10);
		column->setSpacing(6);
		Title     = line({ }, this, QStringLiteral("localChangeTitle"));
		auto bold = Title->font();
		bold.setBold(true);
		Title->setFont(bold);
		column->addWidget(Title);
		// The rows scroll inside a bounded height: a run may change many
		// files, and the chat's composer stays where it is.
		auto* const scroll = new QScrollArea{ this };
		scroll->setObjectName(QStringLiteral("localChangeScroll"));
		scroll->setFrameShape(QFrame::NoFrame);
		scroll->setWidgetResizable(true);
		scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
		scroll->setBackgroundRole(QPalette::Base);
		scroll->setMaximumHeight(fontMetrics().height() * 14);
		Body = new QWidget{ scroll };
		Body->setBackgroundRole(QPalette::Base);
		Rows = new QVBoxLayout{ Body };
		Rows->setContentsMargins(0, 0, 0, 0);
		Rows->setSpacing(4);
		Rows->setAlignment(Qt::AlignTop);
		scroll->setWidget(Body);
		column->addWidget(scroll);
		hide();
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
		const auto visible = aProjection.Active && (application::running(aProjection) || aProjection.Ended.has_value());
		setVisible(visible);
		if (!visible) {
			return;
		}
		if (application::running(aProjection)) {
			Title->setText(stage == application::local_change_stage::observing ? tr("Reading what the run changed…") : tr("The agent is changing this worktree…"));
		} else {
			const auto count = static_cast<int>(aProjection.Changes.size());
			Title->setText(count == 0 ? tr("The run changed no file") : tr("The run changed %n file(s)", nullptr, count));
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
		if (!aProjection.Question.empty()) {
			Rows->addWidget(line(tr("Asked: %1").arg(from(aProjection.Question)), Body, QStringLiteral("localChangeQuestion")));
		}
		if (application::running(aProjection)) {
			return;
		}
		// What the agent says it did is its claim; the list below is what BPR observed.
		if (!aProjection.Answer.empty()) {
			auto* const claim = line(tr("The agent says: %1").arg(from(aProjection.Answer)), Body, QStringLiteral("localChangeClaim"));
			claim->setToolTip(tr("The agent's own account. The files below are what BetterPullReview found changed."));
			Rows->addWidget(claim);
		}
		for (const auto& report : aProjection.Report) {
			auto* const moved = line(from(report), Body, QStringLiteral("localChangeReport"));
			moved->setToolTip(tr("Found after the run by comparing branches and tags with what was recorded before it."));
			Rows->addWidget(moved);
		}
		if (!aProjection.Failure.empty()) {
			Rows->addWidget(line(from(aProjection.Failure), Body, QStringLiteral("localChangeFailure")));
		}
		for (const auto& change : aProjection.Changes) {
			auto* const row    = new QWidget{ Body };
			auto* const layout = new QHBoxLayout{ row };
			layout->setContentsMargins(0, 0, 0, 0);
			layout->setSpacing(6);
			auto* const path = new path_button{ letter(change.Kind) + QStringLiteral("  ") + from(change.Path), row };
			path->setToolTip(from(change.Path));
			// A push button grows only; this one shortens its path instead.
			path->setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Fixed);
			path->setFlat(true);
			path->setObjectName(QStringLiteral("localChangeFile:") + from(change.Path));
			path->setAccessibleName(tr("%1, %2. Show its difference").arg(from(change.Path), kind_words(change.Kind)));
			path->setStyleSheet(QStringLiteral("text-align: left"));
			connect(path, &QPushButton::clicked, this, [this, file = change.Path] {
				if (Dispatch.Show) {
					Dispatch.Show(file);
				}
			});
			layout->addWidget(path, 1);
			if (change.State == core::run_change_state::pending) {
				auto* const keep = new QPushButton{ tr("Keep"), row };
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
			if (change.State != core::run_change_state::reverted) {
				auto* const revert = new QPushButton{ tr("Revert"), row };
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
			if (change.State != core::run_change_state::pending) {
				layout->addWidget(line(change.State == core::run_change_state::kept ? tr("Kept") : tr("Reverted"), row, QStringLiteral("localChangeState:") + from(change.Path)));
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
