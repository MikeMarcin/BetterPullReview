#include "bpr/qt/draft_state_chip.hpp"

#include <QFontMetrics>
#include <QPainter>
#include <QPen>

#include <algorithm>

namespace bpr::qt {
	namespace {
		constexpr int pad_x  = 7;
		constexpr int gap    = 5;
		constexpr int pad_y  = 2;
		constexpr int ring_d = 8;
	} // namespace

	draft_state_chip::draft_state_chip(QWidget* const aParent)
		: QLabel{ QStringLiteral("Draft"), aParent }
	{
		setObjectName(QStringLiteral("draftStateChip"));
		setTextFormat(Qt::PlainText);
		setFocusPolicy(Qt::NoFocus);
		setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Fixed);
		auto bold = font();
		bold.setWeight(QFont::DemiBold);
		setFont(bold);
		setAccessibleName(QStringLiteral("Draft pull request"));
		setToolTip(QStringLiteral("This pull request is a draft: GitHub does not ask anyone to review it until it is marked ready for review."));
	}

	void draft_state_chip::set_kind(const core::title_chip aKind)
	{
		// `none` is the owner's to hide; the chip keeps the words it had.
		if (aKind == Kind || aKind == core::title_chip::none) {
			return;
		}
		Kind = aKind;
		if (aKind == core::title_chip::local) {
			setText(QStringLiteral("Local"));
			setAccessibleName(QStringLiteral("Local draft, not on GitHub"));
			setToolTip(QStringLiteral("This draft is only on this computer. It has no pull request on GitHub until you create one."));
		} else {
			setText(QStringLiteral("Draft"));
			setAccessibleName(QStringLiteral("Draft pull request"));
			setToolTip(QStringLiteral("This pull request is a draft: GitHub does not ask anyone to review it until it is marked ready for review."));
		}
		updateGeometry();
		update();
	}

	auto draft_state_chip::kind() const noexcept -> core::title_chip
	{
		return Kind;
	}

	auto draft_state_chip::sizeHint() const -> QSize
	{
		return draft_state_chip_size(font(), text());
	}

	auto draft_state_chip::minimumSizeHint() const -> QSize
	{
		return sizeHint();
	}

	void draft_state_chip::paintEvent(QPaintEvent* /*aEvent*/)
	{
		auto painter = QPainter{ this };
		paint_draft_state_chip(painter, 0.0, height() / 2.0, palette(), isEnabled() ? QPalette::Active : QPalette::Disabled, font(), text());
	}

	auto draft_state_chip_size(const QFont& aFont, const QString& aText) -> QSize
	{
		const auto metrics = QFontMetrics{ aFont };
		return { pad_x + ring_d + gap + metrics.horizontalAdvance(aText) + pad_x + 1, metrics.height() + 2 * pad_y };
	}

	void paint_draft_state_chip(QPainter& aPainter, const qreal aLeft, const qreal aCentreY, const QPalette& aPalette, const QPalette::ColorGroup aGroup, const QFont& aFont, const QString& aText)
	{
		aPainter.save();
		aPainter.setRenderHint(QPainter::Antialiasing, true);
		// GitHub's draft grey is the theme's quiet ink; the word is the paper's
		// colour on it, so it holds its contrast in light and dark themes.
		const auto fill = aPalette.color(aGroup, QPalette::PlaceholderText);
		const auto ink  = aPalette.color(aGroup, QPalette::Base);
		const auto hint = draft_state_chip_size(aFont, aText);
		const auto box  = QRectF{ aLeft, std::max(0.0, aCentreY - hint.height() / 2.0), static_cast<qreal>(hint.width()), static_cast<qreal>(hint.height()) };
		aPainter.setPen(Qt::NoPen);
		aPainter.setBrush(fill);
		aPainter.drawRoundedRect(box, box.height() / 2.0, box.height() / 2.0);
		// A dashed ring: the circle GitHub's open mark is, not yet closed.
		auto ring = QPen{ ink, 1.4 };
		ring.setDashPattern({ 1.6, 1.4 });
		aPainter.setPen(ring);
		aPainter.setBrush(Qt::NoBrush);
		const auto ringBox = QRectF{ box.left() + pad_x, box.center().y() - ring_d / 2.0, static_cast<qreal>(ring_d), static_cast<qreal>(ring_d) };
		aPainter.drawEllipse(ringBox.adjusted(0.7, 0.7, -0.7, -0.7));
		aPainter.setPen(ink);
		aPainter.setFont(aFont);
		const auto textLeft = box.left() + pad_x + ring_d + gap;
		aPainter.drawText(QRectF{ textLeft, box.top(), box.right() - textLeft, box.height() }, Qt::AlignLeft | Qt::AlignVCenter | Qt::TextSingleLine, aText);
		aPainter.restore();
	}
} // namespace bpr::qt
