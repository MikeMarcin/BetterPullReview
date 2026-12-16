#ifndef BPR_TESTS_SUPPORT_DOCUMENT_TAB_STAND_IN_HPP
#define BPR_TESTS_SUPPORT_DOCUMENT_TAB_STAND_IN_HPP

#include "bpr/application/document_tabs_projection.hpp"
#include "bpr/core/document_tabs.hpp"
#include "bpr/qt/workbench_window.hpp"

#include <QPushButton>

#include <memory>

/// \file
/// \brief [[BPR-2634]], [[BPR-2642]]. A stand-in for the application's tab
/// host in a course that composes a window without one. It keeps the core's
/// own state and applies the core's own transition, so a document's tab (a
/// report's, which Feedback's report is, or the tour's) and a local draft's
/// file tab open, come in front and close exactly as the host would publish
/// them; it publishes at once, where the host publishes on its lane.

namespace bpr::tests {
	/// \brief The tabs as the host projects them.
	[[nodiscard]] inline auto project_document_tabs(const core::document_tabs_state& aState) -> application::document_tabs_projection
	{
		auto tabs             = application::document_tabs_projection{ };
		tabs.WindowComparison = aState.WindowComparison;
		for (const auto& tab : aState.Tabs) {
			tabs.Tabs.push_back({ .Id            = tab.Id,
								  .View          = tab.View,
								  .State         = tab.State,
								  .Active        = aState.Active == tab.Id,
								  .OwnComparison = core::has_own_comparison(aState, tab),
								  .Report        = tab.Report,
								  .Tour          = tab.Tour,
								  .Local         = tab.Local });
		}
		return tabs;
	}

	/// \returns The state the stand-in keeps, for a course that reads it.
	inline auto stand_in_for_document_tabs(qt::workbench_window& aWindow) -> std::shared_ptr<core::document_tabs_state>
	{
		auto state = std::make_shared<core::document_tabs_state>();
		aWindow.set_document_tab_dispatch([&aWindow, state](const core::document_tab_intent& aIntent) {
			if (core::transition(*state, aIntent).Changed) {
				aWindow.publish(project_document_tabs(*state));
			}
		});
		return state;
	}

	/// \brief Opens Feedback's report from Author's Feedback tab, as a person
	/// does with Open Feedback Report; nothing when it is already in front.
	inline void open_feedback_report(qt::workbench_window& aWindow)
	{
		if (!aWindow.feedback_report_shown() && aWindow.feedback_open_report_button() != nullptr) {
			aWindow.feedback_open_report_button()->click();
		}
	}
} // namespace bpr::tests

#endif // BPR_TESTS_SUPPORT_DOCUMENT_TAB_STAND_IN_HPP
