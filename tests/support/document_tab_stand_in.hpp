#ifndef BPR_TESTS_SUPPORT_DOCUMENT_TAB_STAND_IN_HPP
#define BPR_TESTS_SUPPORT_DOCUMENT_TAB_STAND_IN_HPP

#include "bpr/application/document_tabs_projection.hpp"
#include "bpr/core/document_tabs.hpp"
#include "bpr/qt/workbench_window.hpp"

#include <QPushButton>

#include <variant>

/// \file
/// \brief [[BPR-2634]]. A stand-in for the application's tab host in a course
/// that composes a window without one: a document's tab (a report's, which
/// Feedback's report is, or the tour's) opens, comes in front and closes as
/// the host would publish it. One document at a time, as a local draft has:
/// opening another replaces it, and closing leaves the comparison.

namespace bpr::tests {
	inline void stand_in_for_document_tabs(qt::workbench_window& aWindow)
	{
		aWindow.set_document_tab_dispatch([&aWindow](const core::document_tab_intent& aIntent) {
			auto tabs = application::document_tabs_projection{ };
			if (const auto* const report = std::get_if<core::open_report_tab_intent>(&aIntent); report != nullptr) {
				tabs.Tabs.push_back({ .Id = core::document_tab_id{ 2 }, .State = core::document_tab_view_state::ready, .Active = true, .Report = report->Report });
			} else if (std::holds_alternative<core::open_tour_tab_intent>(aIntent)) {
				tabs.Tabs.push_back({ .Id = core::document_tab_id{ 1 }, .State = core::document_tab_view_state::ready, .Active = true, .Tour = true });
			}
			aWindow.publish(tabs);
		});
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
