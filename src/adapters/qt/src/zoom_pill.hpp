#ifndef BPR_SRC_ADAPTERS_QT_SRC_ZOOM_PILL_HPP
#define BPR_SRC_ADAPTERS_QT_SRC_ZOOM_PILL_HPP

#include <QFont>
#include <QPaintEvent>
#include <QString>
#include <QWidget>

#include <utility>

namespace bpr::qt {
	/// \brief [[BPR-1336]]. The zoom shown for a moment over the comparison.
	///
	/// \details A pill at the top centre of the panes: the percentage in the
	/// interface font's semibold weight with tabular figures, so stepping
	/// through the ladder does not make it twitch, then the size on screen
	/// in the regular weight. It takes the window's own surface
	/// and text roles, so every theme draws it in its own colours. It never
	/// takes the pointer or the keyboard, and it appears and leaves without
	/// animation: the code changing size is the motion.
	class zoom_pill final : public QWidget
	{
	public:
		explicit zoom_pill(QWidget* const aParent);

		/// \brief What the pill says it shows, first in its accessible name:
		/// "Code zoom" unless set.
		void set_subject(const QString& aSubject);

		void set_zoom(const QString& aPercent, const QString& aSize);

		[[nodiscard]] auto percent_text() const -> const QString&;
		[[nodiscard]] auto size_text() const -> const QString&;

	protected:
		void paintEvent(QPaintEvent*) override;

	private:
		static constexpr qreal inset_x = 14.0;
		static constexpr qreal inset_y = 6.0;
		static constexpr qreal gap     = 8.0;

		/// The interface font, not the comparison's code font this widget
		/// would otherwise inherit: the pill must not itself grow with the
		/// zoom it reports.
		[[nodiscard]] static auto pill_fonts() -> std::pair<QFont, QFont>;

		QString Subject = QStringLiteral("Code zoom");
		QString Percent;
		QString Size;
	};
} // namespace bpr::qt

#endif // BPR_SRC_ADAPTERS_QT_SRC_ZOOM_PILL_HPP
