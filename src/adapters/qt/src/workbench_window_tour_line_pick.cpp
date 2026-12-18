/// \file
/// \brief [[BPR-2679]]. Picking a tour stop's new lines is a mode the window
/// says it is in.
///
/// The owner, 2026-12-18, of [[BPR-2676]]'s Pick new lines: it brought the
/// stop's file in front and left a plain diff, with the one sentence that
/// said what to do on the tour's tab behind it. Here the window places
/// `tour_line_pick_band` over the code while the tour's tab names a stop
/// whose lines are being picked: the stop, where it was, what to do, what is
/// selected, Use these lines and Cancel. The words and whether Use can be
/// pressed are `core::plan_tour_line_pick`'s; the selection as a place in
/// the pull request is the host's (`set_tour_line_pick_source`).

#include "bpr/core/review_tour.hpp"
#include "bpr/core/tour_authoring.hpp"
#include "bpr/core/tour_fix_up.hpp"
#include "bpr/qt/diff_workbench.hpp"
#include "bpr/qt/review_tour_editor.hpp"
#include "bpr/qt/tour_line_pick_band.hpp"
#include "bpr/qt/workbench_window.hpp"

#include <QBoxLayout>
#include <QPushButton>

#include <optional>
#include <utility>

namespace bpr::qt {
	void workbench_window::set_tour_line_pick_source(std::function<std::optional<core::tour_code_destination>()> aSelection)
	{
		TourLinePickSource = std::move(aSelection);
		present_tour_line_pick();
	}

	void workbench_window::build_tour_line_pick()
	{
		if (TourLinePick != nullptr || DocumentColumn == nullptr || ComparisonSurface == nullptr || TourEditor == nullptr) {
			return;
		}
		auto* const column = qobject_cast<QBoxLayout*>(DocumentColumn->layout());
		if (column == nullptr) {
			return;
		}
		TourLinePick = new qt::tour_line_pick_band{ DocumentColumn };
		// Between the document tabs and the code it is about.
		column->insertWidget(column->indexOf(ComparisonSurface), TourLinePick);
		TourLinePick->set_gestures(
			[this] { use_tour_line_pick(); },
			[this] {
				// Back to the tour, with the stop as it was.
				open_tour_tab(core::tour_entry_point::edit_tour);
				TourEditor->cancel_line_pick();
				present_tour_line_pick();
			});
		TourEditor->set_line_pick_observer([this] { present_tour_line_pick(); });
	}

	void workbench_window::use_tour_line_pick()
	{
		if (TourEditor == nullptr) {
			return;
		}
		// Only lines the host can place go to the stop; without them the
		// stop being written keeps its own and the tab says why.
		const auto placed = TourLinePickSource && TourLinePickSource().has_value();
		TourEditor->trigger(tour_editor_action::retarget_stop);
		// Back to the stop, with its new lines.
		open_tour_tab(core::tour_entry_point::edit_tour);
		if (placed) {
			TourEditor->finish_line_pick();
		}
		present_tour_line_pick();
	}

	void workbench_window::present_tour_line_pick()
	{
		if (TourEditor == nullptr) {
			return;
		}
		const auto picking = TourEditor->picking_lines();
		const auto draft   = TourEditor->shown().Draft;
		// Over the code alone: a report or the tour's own tab stands alone.
		const auto shown = picking && draft && !ReportShown && !TourShown;
		if (!shown) {
			if (TourLinePick != nullptr) {
				TourLinePick->present(std::nullopt);
			}
			return;
		}
		build_tour_line_pick();
		if (TourLinePick == nullptr) {
			return;
		}
		TourLinePick->present(core::plan_tour_line_pick(*draft, *picking, TourLinePickSource ? TourLinePickSource() : std::nullopt));
	}
} // namespace bpr::qt
