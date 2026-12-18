#ifndef BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_TOUR_LINE_PICK_BAND_HPP
#define BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_TOUR_LINE_PICK_BAND_HPP

#include "bpr/core/tour_fix_up.hpp"

#include <QString>
#include <QWidget>

#include <functional>
#include <optional>

class QEvent;
class QLabel;
class QPaintEvent;
class QPushButton;

namespace bpr::qt {
	/// \brief [[BPR-2679]]. The band over the code while a tour stop's new
	/// lines are picked. The owner, 2026-12-18, of Pick new lines: it landed
	/// on a plain diff with no idea what to do.
	///
	/// \details It says the mode the window is in: which stop, where it was,
	/// what to do, what is selected now, and its two ways out, Use these
	/// lines and Cancel. Every word and whether Use can be pressed is
	/// `core::plan_tour_line_pick`'s; the band decides nothing and performs
	/// nothing. It stands between the document tabs and the code, in the
	/// selection's own colour, and is hidden while nothing is picked.
	class tour_line_pick_band final : public QWidget
	{
	public:
		explicit tour_line_pick_band(QWidget* aParent = nullptr);

		/// \brief Shows the mode, or hides the band for none.
		void present(const std::optional<core::tour_line_pick>& aPick);
		void set_gestures(std::function<void()> aUse, std::function<void()> aCancel);

		[[nodiscard]] auto shown() const noexcept -> const std::optional<core::tour_line_pick>& { return Pick; }
		[[nodiscard]] auto use_button() const noexcept -> QPushButton* { return Use; }
		[[nodiscard]] auto cancel_button() const noexcept -> QPushButton* { return Cancel; }

	protected:
		void changeEvent(QEvent* aEvent) override;
		void paintEvent(QPaintEvent* aEvent) override;

	private:
		void restyle();

		std::optional<core::tour_line_pick> Pick;
		QLabel*                             Heading     = nullptr;
		QLabel*                             Was         = nullptr;
		QLabel*                             Instruction = nullptr;
		QLabel*                             Selected    = nullptr;
		QPushButton*                        Use         = nullptr;
		QPushButton*                        Cancel      = nullptr;
		std::function<void()>               UseGesture;
		std::function<void()>               CancelGesture;
		/// The stop the mode was last announced for.
		QString Announced;
		bool    Styling = false;
	};
} // namespace bpr::qt

#endif
