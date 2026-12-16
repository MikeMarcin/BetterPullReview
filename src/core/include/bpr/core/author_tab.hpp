#ifndef BPR_SRC_CORE_INCLUDE_BPR_CORE_AUTHOR_TAB_HPP
#define BPR_SRC_CORE_INCLUDE_BPR_CORE_AUTHOR_TAB_HPP

/// \file
/// \brief [[BPR-2639]], [[BPR-2644]]. A document tab that is Author's: it
/// stands in the strip in Author alone, leaves it with the mode and comes
/// back with it.
///
/// \details [[BPR-2639]] made Feedback's report such a tab. The owner,
/// rejecting the tour's tab on 2026-12-16 (attended session
/// `9f8c59baa19939056007b3a5d8230194`, candidate `tour-tab-close`): "The
/// tour tab closes but tour tab stays open in review and discuss when it
/// should be author only." [[BPR-2644]] makes the tour's tab one too, with
/// the same decision. The reader's follower of a published tour is the
/// drawer's Tour tab, not a document tab, and is not decided here.
///
/// Nothing here reads the window: the host says the mode, whether the tab is
/// offered, whether it is open and where, and what was kept from the last
/// decision, and performs the step through the tab host.

#include "bpr/core/document_tabs.hpp"

#include <cstdint>
#include <optional>
#include <string_view>

namespace bpr::core {
	/// \brief What the window does with an Author document's tab.
	enum class author_tab_step : std::uint8_t {
		none,
		/// The tab leaves the strip.
		close,
		/// The tab opens again, as it was left.
		open,
	};
	[[nodiscard]] auto stable_name(author_tab_step aStep) noexcept -> std::string_view;

	/// \brief What an Author document's tab is decided from.
	struct author_tab_facts
	{
		/// The window stands in Author.
		bool Author = false;
		/// The document exists for this window: a draft on GitHub has
		/// feedback to report; the author may write the tour.
		bool Offered = false;
		/// The tab is in the strip.
		bool Open = false;
		/// The tab was open when Author was last left (`Kept` of the
		/// decision before this one).
		bool Kept = false;
		/// [[BPR-2643]]. The open tab stands behind another tab.
		bool Behind = false;
		/// It stood behind another tab when Author was last left (`Behind`
		/// of the decision before this one).
		bool KeptBehind = false;
		/// [[BPR-2644]]. Where the open tab stands among the code's tabs.
		std::optional<document_tab_place> Place = std::nullopt;
		/// Where it stood when Author was last left (`Place` of the decision
		/// before this one).
		std::optional<document_tab_place> KeptPlace = std::nullopt;

		auto operator==(const author_tab_facts&) const -> bool = default;
	};

	/// \brief The step to take, and what to keep for the next decision.
	struct author_tab_decision
	{
		author_tab_step Step = author_tab_step::none;
		bool            Kept = false;
		/// [[BPR-2643]]. With `open`: the tab opens behind the tab in front,
		/// as it was left. With `Kept`: it was behind when Author was left.
		bool Behind = false;
		/// [[BPR-2644]]. With `open`: where it opens. With `Kept`: where it
		/// stood when Author was left.
		std::optional<document_tab_place> Place = std::nullopt;

		auto operator==(const author_tab_decision&) const -> bool = default;
	};

	/// \brief [[BPR-2639]], [[BPR-2644]]. An Author document's tab belongs to
	/// Author. Leaving Author with it open closes it and keeps that it was
	/// open, whether it stood behind the tab in front and where it stood;
	/// coming back opens it again, once, there. A tab the author closed in
	/// Author stays closed. With the document not offered an open tab closes
	/// and nothing is kept. Opening it by a gesture (Open Feedback Report,
	/// Prepare review tour, Edit tour) is the author's and owes nothing kept.
	[[nodiscard]] auto decide_author_tab(const author_tab_facts& aFacts) noexcept -> author_tab_decision;

	/// \brief Whether an Author document's page stands where the comparison
	/// stands: its tab is the one in front, it is offered, and the window is
	/// in Author. In Review, Discuss and Overview it never does.
	[[nodiscard]] auto author_tab_stands(bool aAuthor, bool aOffered, bool aTabInFront) noexcept -> bool;
} // namespace bpr::core

#endif // BPR_SRC_CORE_INCLUDE_BPR_CORE_AUTHOR_TAB_HPP
