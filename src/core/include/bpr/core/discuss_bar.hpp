#ifndef BPR_CORE_DISCUSS_BAR_HPP
#define BPR_CORE_DISCUSS_BAR_HPP

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

/// \file
/// \brief RFC-BPR-0146 ([[BPR-2577]]). Discuss's one bar: its filters, the
/// quick filters the reviewer keeps on it, the pills for the others that are
/// on, and whether it takes one row or two.
/// \details The owner, 2026-12-07: "Could we do something like filters menu
/// but let you select quick filters which also show up in the one row bar,
/// maybe as a settings option [...] I think some version of 2 rows is
/// probably right when the window is too narrow."
///
/// The quick filters are a profile preference, stored as text of stable IDs
/// separated by commas (`only-new,hide-resolved`), as the Overview chips are
/// ([[BPR-1088]]). Reading it never fails: an unknown or repeated ID is left
/// out and counted, and every valid ID keeps its place.
namespace bpr::core {
	/// \brief Every filter Discuss's bar holds, in the Filters menu's order.
	enum class discuss_filter : std::uint8_t {
		/// Only threads with a post newer than what I have read.
		only_new,
		/// Only threads with a reply to me that still waits.
		replies_to_you,
		/// Only threads I posted in.
		threads_you_are_in,
		/// Leave out resolved threads.
		hide_resolved,
		/// Tree leaves out threads only bots wrote; Cards folds each run of
		/// bot comments to one row.
		hide_bots,
		/// One Conventional Comments label.
		label,
		/// All, Published, Draft or Local.
		show,
		/// One file's threads.
		file,
	};

	inline constexpr std::size_t discuss_filter_count = 8U;

	/// \brief Every filter, in the Filters menu's order.
	inline constexpr std::array<discuss_filter, discuss_filter_count> every_discuss_filter{
		discuss_filter::only_new,
		discuss_filter::replies_to_you,
		discuss_filter::threads_you_are_in,
		discuss_filter::hide_resolved,
		discuss_filter::hide_bots,
		discuss_filter::label,
		discuss_filter::show,
		discuss_filter::file,
	};

	/// \brief The filter's stable ID in the stored preference.
	[[nodiscard]] auto stable_id(discuss_filter aFilter) noexcept -> std::string_view;

	/// \brief The Filters menu's groups.
	enum class discuss_filter_group : std::uint8_t {
		/// Only new, Replies to you, Threads you're in.
		waiting_on_me,
		/// Resolved threads and bot threads.
		leave_out,
		label,
		show,
		file,
	};

	/// \brief The group a filter is listed under in the Filters menu.
	[[nodiscard]] constexpr auto group_of(const discuss_filter aFilter) noexcept -> discuss_filter_group
	{
		switch (aFilter) {
		case discuss_filter::hide_resolved:
		case discuss_filter::hide_bots:
			return discuss_filter_group::leave_out;
		case discuss_filter::label:
			return discuss_filter_group::label;
		case discuss_filter::show:
			return discuss_filter_group::show;
		case discuss_filter::file:
			return discuss_filter_group::file;
		case discuss_filter::only_new:
		case discuss_filter::replies_to_you:
		case discuss_filter::threads_you_are_in:
			break;
		}
		return discuss_filter_group::waiting_on_me;
	}

	/// \brief The quick filters: an ordered subset of the filters, each at
	/// most once.
	/// \details Fixed-size and trivially copyable, so the settings record that
	/// carries it needs no allocation. Entries past `Count` are always the
	/// first filter, so two selections are equal exactly when their filters
	/// and order are.
	struct discuss_quick_filters
	{
		std::array<discuss_filter, discuss_filter_count> Filters{ };
		std::uint8_t                                     Count = 0U;

		auto operator<=>(const discuss_quick_filters&) const = default;
	};

	/// \brief A fresh profile's quick filters: Only new, Replies to you,
	/// Threads you're in and Hide resolved (RFC-BPR-0146 Q7).
	[[nodiscard]] constexpr auto default_discuss_quick_filters() noexcept -> discuss_quick_filters
	{
		return discuss_quick_filters{
			.Filters = { discuss_filter::only_new, discuss_filter::replies_to_you, discuss_filter::threads_you_are_in, discuss_filter::hide_resolved, discuss_filter{ }, discuss_filter{ },
						 discuss_filter{ }, discuss_filter{ } },
			.Count   = 4U,
		};
	}

	/// \brief Whether \p aQuick is a selection: no unknown or repeated filter,
	/// and canonical storage past `Count`.
	[[nodiscard]] auto valid(const discuss_quick_filters& aQuick) noexcept -> bool;

	/// \brief The quick filters in the bar's order; they view \p aQuick.
	[[nodiscard]] auto filters_of(const discuss_quick_filters& aQuick) noexcept -> std::span<const discuss_filter>;
	/// Refused: the span would view a selection that dies at the end of the
	/// call's full expression.
	auto filters_of(const discuss_quick_filters&& aQuick) noexcept -> std::span<const discuss_filter> = delete;

	/// \brief Whether \p aFilter is on the bar.
	[[nodiscard]] auto is_quick(const discuss_quick_filters& aQuick, discuss_filter aFilter) noexcept -> bool;

	/// \brief Ticks or unticks one filter: a tick adds it at the bar's end; an
	/// untick removes it and keeps the others' order. A no-op when it already
	/// is as asked.
	[[nodiscard]] auto pin_quick_filter(const discuss_quick_filters& aQuick, discuss_filter aFilter, bool aQuickFilter) noexcept -> discuss_quick_filters;

	/// \brief Moves a quick filter \p aStep places along the bar, stopping at
	/// either end. A filter that is not quick leaves the selection as it is.
	[[nodiscard]] auto move_quick_filter(const discuss_quick_filters& aQuick, discuss_filter aFilter, int aStep) noexcept -> discuss_quick_filters;

	/// \brief The longest stored text a reader accepts, in bytes.
	/// \details All eight IDs and their commas take 98 bytes; the bound leaves
	/// room for a hand-edited value to be read and explained rather than
	/// refused, and bounds the work of reading one.
	inline constexpr std::size_t maximum_discuss_quick_filters_text = 256U;

	/// \brief The stored text: stable IDs and commas.
	[[nodiscard]] auto discuss_quick_filters_text(const discuss_quick_filters& aQuick) -> std::string;

	/// \brief What reading stored text found: every known ID once, at its
	/// first place; how many entries were not an ID, and how many repeated one.
	struct discuss_quick_filters_reading
	{
		discuss_quick_filters Quick;
		std::uint8_t          Unknown  = 0U;
		std::uint8_t          Repeated = 0U;

		auto operator<=>(const discuss_quick_filters_reading&) const = default;
	};

	/// \brief Reads stored text, keeping every valid ID in order.
	/// \details Only exact stable IDs are filters. Empty text is no quick
	/// filter at all. Text past `maximum_discuss_quick_filters_text` is read
	/// up to the last comma inside that bound, and the rest counts as one
	/// unknown entry. Counts saturate at 255.
	[[nodiscard]] auto read_discuss_quick_filters(std::string_view aText) -> discuss_quick_filters_reading;

	/// \brief Discuss's bar, left to right, in one row.
	/// \details In two rows, Find, the counts, Collapse all, Expand all and
	/// the layout switch are the first row; the quick filters, Filters, the
	/// pills, a count's listing and Clear filters are the second.
	enum class discuss_bar_item : std::uint8_t {
		find,
		quick_filters,
		filters,
		pills,
		listing,
		clear_filters,
		counts,
		collapse_all,
		expand_all,
		layout,
	};

	/// \brief The bar's items, left to right, whichever layout shows.
	[[nodiscard]] auto discuss_bar_items() -> std::vector<discuss_bar_item>;

	/// \brief Whether an item sits on the first row when the bar takes two.
	[[nodiscard]] constexpr auto on_first_row(const discuss_bar_item aItem) noexcept -> bool
	{
		switch (aItem) {
		case discuss_bar_item::find:
		case discuss_bar_item::counts:
		case discuss_bar_item::collapse_all:
		case discuss_bar_item::expand_all:
		case discuss_bar_item::layout:
			return true;
		case discuss_bar_item::quick_filters:
		case discuss_bar_item::filters:
		case discuss_bar_item::pills:
		case discuss_bar_item::listing:
		case discuss_bar_item::clear_filters:
			break;
		}
		return false;
	}

	/// \brief What the bar shows now: the reviewer's quick filters, which
	/// filters are on, and whether anything else narrows the list.
	struct discuss_bar_facts
	{
		discuss_quick_filters                  Quick;
		std::array<bool, discuss_filter_count> On{ };
		/// An Overview count's listing is on.
		bool Listing = false;
		/// Find a thread holds words.
		bool Finding = false;
	};

	/// \brief The bar's filters for \p aFacts.
	struct discuss_bar_plan
	{
		/// The quick filters, in the reviewer's order.
		std::vector<discuss_filter> Quick;
		/// A pill for each filter that is on and not quick, in the Filters
		/// menu's order. Filters shows how many there are.
		std::vector<discuss_filter> Pills;
		/// Clear filters shows while anything narrows the list.
		bool ClearFilters = false;

		auto operator<=>(const discuss_bar_plan&) const = default;
	};

	/// \brief Decides the bar's quick filters, pills and Clear filters.
	[[nodiscard]] auto plan_discuss_bar(const discuss_bar_facts& aFacts) -> discuss_bar_plan;

	/// \brief The widths the row decision needs, measured by the bar.
	struct discuss_bar_widths
	{
		/// The bar's width inside its margins.
		int Available = 0;
		/// Find a thread at its least width.
		int FindLeast = 0;
		/// The second row's items laid side by side, with their gaps.
		int Filters = 0;
		/// The counts, the expansion buttons and the switch, with their gaps.
		int Trailing = 0;
		/// The gap between neighbouring items.
		int Gap = 0;
	};

	/// \brief One row when Find at its least width, the filters and the
	/// trailing items fit side by side; two otherwise. Nothing on the bar ever
	/// shrinks or loses its words to stay on one row.
	[[nodiscard]] constexpr auto discuss_bar_rows(const discuss_bar_widths& aWidths) noexcept -> int
	{
		const auto filtersGap = aWidths.Filters > 0 ? aWidths.Gap : 0;
		const auto trailing   = aWidths.Trailing > 0 ? aWidths.Gap + aWidths.Trailing : 0;
		return aWidths.FindLeast + filtersGap + aWidths.Filters + trailing <= aWidths.Available ? 1 : 2;
	}
}

#endif
