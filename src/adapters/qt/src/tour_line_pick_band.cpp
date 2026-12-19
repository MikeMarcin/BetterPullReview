#include "bpr/qt/tour_line_pick_band.hpp"

#include "agent_card_frame.hpp"
#include "wrapping_row.hpp"

#include <QAccessible>
#include <QAccessibleAnnouncementEvent>
#include <QEvent>
#include <QFontDatabase>
#include <QKeySequence>
#include <QLabel>
#include <QPaintEvent>
#include <QPainter>
#include <QPalette>
#include <QPushButton>
#include <QShortcut>
#include <QSizePolicy>
#include <QVBoxLayout>

#include <string>
#include <utility>

namespace bpr::qt {
	namespace {
		[[nodiscard]] auto text_of(const std::string& aText) -> QString
		{
			return QString::fromStdString(aText);
		}

		/// A wrapped label that is as tall as its words at its width.
		[[nodiscard]] auto wrapped(QWidget* const aParent, const QString& aName) -> QLabel*
		{
			auto* const label = new QLabel{ aParent };
			label->setObjectName(aName);
			label->setTextFormat(Qt::PlainText);
			label->setWordWrap(true);
			auto policy = QSizePolicy{ QSizePolicy::Expanding, QSizePolicy::Preferred };
			policy.setHeightForWidth(true);
			label->setSizePolicy(policy);
			// On a ground of its own, its ink is the window's text.
			label->setForegroundRole(QPalette::WindowText);
			return label;
		}
	} // namespace

	tour_line_pick_band::tour_line_pick_band(QWidget* const aParent)
		: QWidget{ aParent }
	{
		setObjectName(QStringLiteral("tourLinePickBand"));
		setAccessibleName(QStringLiteral("Picking a tour stop's lines"));
		auto* const column = new QVBoxLayout{ this };
		column->setContentsMargins(12, 8, 10, 9);
		column->setSpacing(3);
		Heading     = wrapped(this, QStringLiteral("tourLinePickHeading"));
		auto strong = Heading->font();
		strong.setWeight(QFont::DemiBold);
		Heading->setFont(strong);
		column->addWidget(Heading);
		Was = wrapped(this, QStringLiteral("tourLinePickWas"));
		Was->setTextInteractionFlags(Qt::TextSelectableByMouse);
		column->addWidget(Was);
		Instruction = wrapped(this, QStringLiteral("tourLinePickInstruction"));
		column->addWidget(Instruction);
		// What is selected, then the two ways out: Cancel, and Use these
		// lines at the row's right end, the mode's one primary action.
		auto* const row = new detail::wrapping_row{ nullptr, 8, 6 };
		row->set_last_trails(true);
		Selected = wrapped(this, QStringLiteral("tourLinePickSelected"));
		Selected->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
		Selected->setTextInteractionFlags(Qt::TextSelectableByMouse);
		row->addWidget(Selected);
		Cancel = new QPushButton{ this };
		Cancel->setObjectName(QStringLiteral("tourLinePickCancel"));
		Cancel->setAttribute(Qt::WA_LayoutUsesWidgetRect);
		Cancel->setToolTip(QStringLiteral("Leave the stop as it was and go back to the tour"));
		row->addWidget(Cancel);
		Use = new QPushButton{ this };
		Use->setObjectName(QStringLiteral("tourLinePickUse"));
		Use->setAttribute(Qt::WA_LayoutUsesWidgetRect);
		row->addWidget(Use);
		column->addSpacing(3);
		column->addLayout(row);
		connect(Use, &QPushButton::clicked, this, [this] {
			if (UseGesture && Pick && Pick->CanUse) {
				UseGesture();
			}
		});
		connect(Cancel, &QPushButton::clicked, this, [this] {
			if (CancelGesture) {
				CancelGesture();
			}
		});
		// Esc leaves the mode while the keyboard is in the band.
		auto* const escape = new QShortcut{ QKeySequence{ Qt::Key_Escape }, this };
		escape->setContext(Qt::WidgetWithChildrenShortcut);
		connect(escape, &QShortcut::activated, Cancel, &QPushButton::click);
		hide();
		restyle();
	}

	void tour_line_pick_band::present(const std::optional<core::tour_line_pick>& aPick)
	{
		if (aPick == Pick) {
			return;
		}
		Pick = aPick;
		restyle();
	}

	void tour_line_pick_band::set_gestures(std::function<void()> aUse, std::function<void()> aCancel)
	{
		UseGesture    = std::move(aUse);
		CancelGesture = std::move(aCancel);
	}

	void tour_line_pick_band::changeEvent(QEvent* const aEvent)
	{
		QWidget::changeEvent(aEvent);
		if (!Styling && (aEvent->type() == QEvent::PaletteChange || aEvent->type() == QEvent::FontChange || aEvent->type() == QEvent::StyleChange)) {
			restyle();
		}
	}

	void tour_line_pick_band::paintEvent(QPaintEvent* const aEvent)
	{
		QWidget::paintEvent(aEvent);
		// The selection's own colour, laid flat across the column: the code
		// under it is being selected for the stop. A line of it closes the
		// band, and a bar of it stands at its start.
		auto       painter = QPainter{ this };
		const auto accent  = palette().color(QPalette::Active, QPalette::Highlight);
		const auto window  = palette().color(QPalette::Active, QPalette::Window);
		painter.fillRect(rect(), agent_card::mixed(window, accent, agent_card::dark(palette()) ? 0.20 : 0.14));
		painter.fillRect(QRect{ 0, 0, 3, height() }, accent);
		painter.setPen(agent_card::mixed(window, accent, 0.60));
		painter.drawLine(0, height() - 1, width(), height() - 1);
	}

	void tour_line_pick_band::restyle()
	{
		if (Heading == nullptr || Use == nullptr) {
			return;
		}
		Styling = true;
		if (Pick) {
			const auto heading = text_of(Pick->Heading);
			Heading->setText(heading);
			Was->setText(text_of(Pick->Was));
			Was->setVisible(!Pick->Was.empty());
			Instruction->setText(text_of(Pick->Instruction));
			Selected->setText(text_of(Pick->Selected));
			Selected->setAccessibleName(text_of(Pick->Selected));
			Use->setText(text_of(Pick->Use));
			Use->setEnabled(Pick->CanUse);
			Use->setDefault(Pick->CanUse);
			Use->setToolTip(Pick->CanUse ? QStringLiteral("Point the stop at the selected lines, accept it there and go back to the tour. No code is copied or changed.") : text_of(Pick->Why));
			Use->setAccessibleDescription(Use->toolTip());
			Cancel->setText(text_of(Pick->Cancel));
			setAccessibleDescription(heading + QStringLiteral(". ") + text_of(Pick->Instruction) + QLatin1Char{ ' ' } + text_of(Pick->Selected));
			setVisible(true);
			// One polite announcement when the mode begins for a stop.
			if (heading != Announced) {
				Announced  = heading;
				auto event = QAccessibleAnnouncementEvent{ this, heading + QStringLiteral(". ") + text_of(Pick->Instruction) };
				event.setPoliteness(QAccessible::AnnouncementPoliteness::Polite);
				QAccessible::updateAccessibility(&event);
			}
		} else {
			Announced.clear();
			setVisible(false);
		}
		updateGeometry();
		update();
		Styling = false;
	}
} // namespace bpr::qt
