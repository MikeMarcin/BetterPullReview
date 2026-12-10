#include "bpr/qt/babysat_count.hpp"

#include <QColor>
#include <QFont>
#include <QGuiApplication>
#include <QIcon>
#include <QPainter>
#include <QPixmap>
#include <QPointer>
#include <QRect>
#include <QSystemTrayIcon>
#include <QVariant>

#include <algorithm>
#include <map>

namespace bpr::qt {
	namespace {
		/// The tray's icon and tip before a count was drawn on them.
		constexpr auto base_icon = "bprBabysatBaseIcon";
		constexpr auto base_tip  = "bprBabysatBaseTip";

		struct share
		{
			QPointer<QSystemTrayIcon> Tray;
			std::size_t               Count = 0;
		};

		auto shares() -> std::map<const void*, share>&
		{
			static auto all = std::map<const void*, share>{ };
			return all;
		}

		auto shown() noexcept -> std::size_t&
		{
			static auto count = std::size_t{ 0 };
			return count;
		}

		/// The tray's icon with the count in a disc at its lower right.
		auto counted(const QIcon& aBase, const std::size_t aCount) -> QIcon
		{
			auto icon = QIcon{ };
			for (const auto side : { 16, 18, 22, 32, 36, 44, 64 }) {
				auto pixmap = aBase.pixmap(side, side);
				if (pixmap.isNull()) {
					continue;
				}
				pixmap.setDevicePixelRatio(1.0);
				auto painter = QPainter{ &pixmap };
				painter.setRenderHint(QPainter::Antialiasing);
				const auto disc  = side * 5 / 8;
				const auto where = QRect{ pixmap.width() - disc, pixmap.height() - disc, disc, disc };
				painter.setPen(Qt::NoPen);
				painter.setBrush(QColor{ 0xd0, 0x3a, 0x2f });
				painter.drawEllipse(where);
				auto font = painter.font();
				font.setPixelSize(std::max(7, disc * 3 / 4));
				font.setBold(true);
				painter.setFont(font);
				painter.setPen(Qt::white);
				painter.drawText(where, Qt::AlignCenter, aCount > 9 ? QStringLiteral("9+") : QString::number(aCount));
				painter.end();
				icon.addPixmap(pixmap);
			}
			return icon.isNull() ? aBase : icon;
		}

		void show_on(QSystemTrayIcon& aTray, const std::size_t aCount)
		{
			if (!aTray.property(base_icon).isValid()) {
				aTray.setProperty(base_icon, QVariant::fromValue(aTray.icon()));
				aTray.setProperty(base_tip, aTray.toolTip());
			}
			const auto icon = aTray.property(base_icon).value<QIcon>();
			const auto tip  = aTray.property(base_tip).toString();
			if (aCount == 0) {
				aTray.setIcon(icon);
				aTray.setToolTip(tip);
				return;
			}
			aTray.setIcon(counted(icon, aCount));
			const auto line = aCount == 1 ? QStringLiteral("1 babysat pull request needs you") : QStringLiteral("%1 babysat pull requests need you").arg(aCount);
			aTray.setToolTip(tip.isEmpty() ? line : tip + QStringLiteral("\n") + line);
		}
	} // namespace

	void show_babysat_count(const void* const aOwner, QSystemTrayIcon* const aTray, const std::size_t aCount)
	{
		auto& all = shares();
		if (aCount == 0) {
			all.erase(aOwner);
		} else {
			all[aOwner] = share{ .Tray = aTray, .Count = aCount };
		}
		auto total = std::size_t{ 0 };
		for (const auto& [owner, each] : all) {
			total += each.Count;
		}
		if (total != shown()) {
			shown() = total;
			if (auto* const application = qGuiApp) {
				application->setBadgeNumber(static_cast<qint64>(total));
			}
		}
		if (aTray == nullptr) {
			return;
		}
		auto onTray = std::size_t{ 0 };
		for (const auto& [owner, each] : all) {
			if (each.Tray == aTray) {
				onTray += each.Count;
			}
		}
		show_on(*aTray, onTray);
	}

	auto babysat_count_shown() noexcept -> std::size_t
	{
		return shown();
	}
} // namespace bpr::qt
