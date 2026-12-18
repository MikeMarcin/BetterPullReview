#include "bpr/qt/author_source_notice_view.hpp"

#include "agent_card_frame.hpp"
#include "conversation_glyphs.hpp"

#include <QAccessible>
#include <QAccessibleAnnouncementEvent>
#include <QEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QPaintEvent>
#include <QPainter>
#include <QPalette>
#include <QPushButton>
#include <QSizePolicy>
#include <QVBoxLayout>

#include <string>
#include <utility>

namespace bpr::qt {
	namespace {
		constexpr auto mark_side = 16;

		[[nodiscard]] auto text_of(const std::string& aText) -> QString
		{
			return QString::fromStdString(aText);
		}

		/// A wrapped label, as tall as its words at its width.
		[[nodiscard]] auto wrapped(QWidget* const aParent, const QString& aName) -> QLabel*
		{
			auto* const label = new QLabel{ aParent };
			label->setObjectName(aName);
			label->setTextFormat(Qt::PlainText);
			label->setWordWrap(true);
			label->setTextInteractionFlags(Qt::TextSelectableByMouse);
			auto policy = QSizePolicy{ QSizePolicy::Expanding, QSizePolicy::Preferred };
			policy.setHeightForWidth(true);
			label->setSizePolicy(policy);
			return label;
		}
	} // namespace

	author_source_notice_view::author_source_notice_view(QWidget* const aParent)
		: QWidget{ aParent }
	{
		setObjectName(QStringLiteral("authorSourceNotice"));
		setAccessibleName(QStringLiteral("Diff notice"));
		auto* const row = new QHBoxLayout{ this };
		row->setContentsMargins(10, 5, 6, 6);
		row->setSpacing(8);
		Mark = new QLabel{ this };
		Mark->setObjectName(QStringLiteral("authorSourceMark"));
		Mark->setFixedSize(mark_side, mark_side);
		Mark->setAccessibleName(QStringLiteral("Warning"));
		// The mark stands beside the headline, as card C drew it.
		row->addWidget(Mark, 0, Qt::AlignTop);
		auto* const lines = new QVBoxLayout{ };
		lines->setContentsMargins(0, 0, 0, 0);
		lines->setSpacing(1);
		Words = wrapped(this, QStringLiteral("authorSourceWords"));
		lines->addWidget(Words);
		Line = wrapped(this, QStringLiteral("authorSourceLine"));
		lines->addWidget(Line);
		row->addLayout(lines, 1);
		// A push button of the platform's own: the row's one action.
		Offer = new QPushButton{ this };
		Offer->setObjectName(QStringLiteral("authorSourceOffer"));
		// The macOS style lays a push button out by less than it paints,
		// and the row would cut its lower edge.
		Offer->setAttribute(Qt::WA_LayoutUsesWidgetRect);
		Offer->hide();
		row->addWidget(Offer, 0, Qt::AlignVCenter);
		connect(Offer, &QPushButton::clicked, this, [this] {
			switch (Source.Offer) {
			case core::author_source_offer::none: break;
			case core::author_source_offer::refresh:
				if (Refresh) {
					Refresh();
				}
				break;
			case core::author_source_offer::fetch_and_update:
				if (FetchAndUpdate) {
					FetchAndUpdate();
				}
				break;
			}
		});
		restyle();
	}

	void author_source_notice_view::present(const core::author_source& aSource)
	{
		if (aSource == Source) {
			return;
		}
		Source = aSource;
		restyle();
	}

	void author_source_notice_view::set_gestures(std::function<void()> aRefresh, std::function<void()> aFetchAndUpdate)
	{
		Refresh        = std::move(aRefresh);
		FetchAndUpdate = std::move(aFetchAndUpdate);
	}

	auto author_source_notice_view::text() const -> QString
	{
		return text_of(core::author_source_words_of(Source).Headline);
	}

	auto author_source_notice_view::line() const -> QString
	{
		return text_of(core::author_source_words_of(Source).Line);
	}

	void author_source_notice_view::changeEvent(QEvent* const aEvent)
	{
		QWidget::changeEvent(aEvent);
		if (!Styling && (aEvent->type() == QEvent::PaletteChange || aEvent->type() == QEvent::FontChange || aEvent->type() == QEvent::StyleChange)) {
			restyle();
		}
	}

	void author_source_notice_view::paintEvent(QPaintEvent* const aEvent)
	{
		QWidget::paintEvent(aEvent);
		// The Placement warning's ground laid flat across the column, and
		// its line between the notice and the code under it.
		auto       painter = QPainter{ this };
		const auto amber   = agent_card::warning_amber(palette());
		const auto window  = palette().color(QPalette::Active, QPalette::Window);
		painter.fillRect(rect(), agent_card::mixed(window, amber, agent_card::dark(palette()) ? 0.14 : 0.12));
		painter.setPen(agent_card::mixed(window, amber, 0.55));
		painter.drawLine(0, height() - 1, width(), height() - 1);
	}

	void author_source_notice_view::restyle()
	{
		if (Mark == nullptr || Words == nullptr || Line == nullptr || Offer == nullptr) {
			return;
		}
		Styling            = true;
		const auto words   = core::author_source_words_of(Source);
		const auto notice  = text_of(words.Headline);
		const auto commits = text_of(words.Line);
		Mark->setPixmap(conversation_icon(conversation_glyph::warning, agent_card::warning_ink(palette())).pixmap(QSize{ mark_side, mark_side }, devicePixelRatioF()));
		// The headline in the window's font made bold; the second line in
		// it as it is, in the secondary ink laid over the amber ground.
		auto bold = font();
		bold.setBold(true);
		Words->setFont(bold);
		Words->setText(notice);
		Words->setAccessibleName(notice);
		auto       secondary = Line->palette();
		const auto ink       = agent_card::mixed(palette().color(QPalette::Active, QPalette::WindowText), palette().color(QPalette::Active, QPalette::Window), 0.38);
		secondary.setColor(QPalette::Active, QPalette::WindowText, ink);
		secondary.setColor(QPalette::Inactive, QPalette::WindowText, ink);
		Line->setPalette(secondary);
		Line->setText(commits);
		Line->setAccessibleName(commits);
		Line->setVisible(!commits.isEmpty());
		setToolTip(QString{ });
		setAccessibleDescription(commits.isEmpty() ? notice : notice + QLatin1Char{ ' ' } + commits);
		const auto offered = Source.Offer != core::author_source_offer::none;
		Offer->setText(text_of(words.Offer));
		Offer->setAccessibleName(text_of(words.Offer));
		switch (Source.Offer) {
		case core::author_source_offer::none: Offer->setToolTip(QString{ }); break;
		case core::author_source_offer::refresh:
			Offer->setToolTip(QStringLiteral("Read the worktree again and show what it holds now."));
			break;
		case core::author_source_offer::fetch_and_update:
			Offer->setToolTip(QStringLiteral("Fetch the pull request's head and fast-forward your branch."));
			break;
		}
		Offer->setAccessibleDescription(Source.Offer == core::author_source_offer::fetch_and_update
											? QStringLiteral("Fetch the pull request's head and fast-forward your branch to it. It needs a clean tree. Nothing is merged, reset, stashed or forced.")
											: Offer->toolTip());
		Offer->setVisible(offered);
		// It stays where it is while something runs, and waits.
		Offer->setEnabled(Source.OfferEnabled);
		// The row's one action is the window's primary one while it stands.
		Offer->setDefault(offered);
		setVisible(Source.attention());
		updateGeometry();
		update();
		Styling = false;
		// One polite announcement for a notice that was not there before.
		if (notice != Announced) {
			Announced = notice;
			if (!notice.isEmpty() && isVisible()) {
				auto event = QAccessibleAnnouncementEvent{ this, notice };
				event.setPoliteness(QAccessible::AnnouncementPoliteness::Polite);
				QAccessible::updateAccessibility(&event);
			}
		}
	}
} // namespace bpr::qt
