#include "bpr/core/discuss_bar.hpp"

#include <algorithm>
#include <iterator>
#include <limits>
#include <optional>

namespace bpr::core {
	namespace {
		[[nodiscard]] auto index_of(const discuss_filter aFilter) noexcept -> std::size_t
		{
			return static_cast<std::size_t>(aFilter);
		}

		[[nodiscard]] auto known(const discuss_filter aFilter) noexcept -> bool
		{
			return index_of(aFilter) < discuss_filter_count;
		}

		[[nodiscard]] auto filter_named(const std::string_view aId) noexcept -> std::optional<discuss_filter>
		{
			const auto found = std::ranges::find(every_discuss_filter, aId, [](const discuss_filter aFilter) { return stable_id(aFilter); });
			return found == every_discuss_filter.end() ? std::nullopt : std::optional{ *found };
		}

		void saturating_increment(std::uint8_t& aCount) noexcept
		{
			if (aCount < std::numeric_limits<std::uint8_t>::max()) {
				++aCount;
			}
		}

		/// \brief The selection holding \p aFilters in order; storage past the
		/// count is the first filter, as `valid` requires.
		[[nodiscard]] auto selection_of(const std::span<const discuss_filter> aFilters) noexcept -> discuss_quick_filters
		{
			auto quick = discuss_quick_filters{ };
			std::ranges::copy(aFilters.first(std::min(aFilters.size(), discuss_filter_count)), quick.Filters.begin());
			quick.Count = static_cast<std::uint8_t>(std::min(aFilters.size(), discuss_filter_count));
			return quick;
		}
	}

	auto stable_id(const discuss_filter aFilter) noexcept -> std::string_view
	{
		switch (aFilter) {
		case discuss_filter::only_new:
			return "only-new";
		case discuss_filter::replies_to_you:
			return "replies-to-you";
		case discuss_filter::threads_you_are_in:
			return "threads-you-are-in";
		case discuss_filter::hide_resolved:
			return "hide-resolved";
		case discuss_filter::hide_bots:
			return "hide-bots";
		case discuss_filter::label:
			return "label";
		case discuss_filter::show:
			return "show";
		case discuss_filter::file:
			return "file";
		}
		return "unknown";
	}

	auto valid(const discuss_quick_filters& aQuick) noexcept -> bool
	{
		if (aQuick.Count > discuss_filter_count) {
			return false;
		}
		auto taken = std::array<bool, discuss_filter_count>{ };
		for (const auto filter : filters_of(aQuick)) {
			if (!known(filter) || taken[index_of(filter)]) {
				return false;
			}
			taken[index_of(filter)] = true;
		}
		return std::ranges::all_of(std::span{ aQuick.Filters }.subspan(aQuick.Count), [](const discuss_filter aFilter) { return aFilter == discuss_filter{ }; });
	}

	auto filters_of(const discuss_quick_filters& aQuick) noexcept -> std::span<const discuss_filter>
	{
		return std::span{ aQuick.Filters }.first(std::min<std::size_t>(aQuick.Count, discuss_filter_count));
	}

	auto is_quick(const discuss_quick_filters& aQuick, const discuss_filter aFilter) noexcept -> bool
	{
		return std::ranges::contains(filters_of(aQuick), aFilter);
	}

	auto pin_quick_filter(const discuss_quick_filters& aQuick, const discuss_filter aFilter, const bool aQuickFilter) noexcept -> discuss_quick_filters
	{
		if (!known(aFilter) || is_quick(aQuick, aFilter) == aQuickFilter) {
			return aQuick;
		}
		auto kept = std::array<discuss_filter, discuss_filter_count>{ };
		auto end  = std::ranges::copy_if(filters_of(aQuick), kept.begin(), [aFilter](const discuss_filter aOther) { return aOther != aFilter; }).out;
		if (aQuickFilter) {
			*end++ = aFilter;
		}
		return selection_of(std::span{ kept.begin(), end });
	}

	auto move_quick_filter(const discuss_quick_filters& aQuick, const discuss_filter aFilter, const int aStep) noexcept -> discuss_quick_filters
	{
		const auto shown = filters_of(aQuick);
		const auto found = std::ranges::find(shown, aFilter);
		if (found == shown.end()) {
			return aQuick;
		}
		const auto from = static_cast<int>(found - shown.begin());
		const auto to   = std::clamp(from + aStep, 0, static_cast<int>(shown.size()) - 1);
		auto       next = aQuick;
		auto       row  = std::span{ next.Filters }.first(shown.size());
		if (to < from) {
			std::rotate(row.begin() + to, row.begin() + from, row.begin() + from + 1);
		} else if (to > from) {
			std::rotate(row.begin() + from, row.begin() + from + 1, row.begin() + to + 1);
		}
		return next;
	}

	auto discuss_quick_filters_text(const discuss_quick_filters& aQuick) -> std::string
	{
		auto text = std::string{ };
		for (const auto filter : filters_of(aQuick)) {
			if (!text.empty()) {
				text += ',';
			}
			text += stable_id(filter);
		}
		return text;
	}

	auto read_discuss_quick_filters(std::string_view aText) -> discuss_quick_filters_reading
	{
		auto reading = discuss_quick_filters_reading{ };
		if (aText.size() > maximum_discuss_quick_filters_text) {
			const auto bounded = aText.substr(0U, maximum_discuss_quick_filters_text);
			const auto comma   = bounded.rfind(',');
			aText              = comma == std::string_view::npos ? std::string_view{ } : bounded.substr(0U, comma);
			saturating_increment(reading.Unknown);
		}
		if (aText.empty()) {
			return reading;
		}
		auto taken = std::array<bool, discuss_filter_count>{ };
		auto start = std::size_t{ 0U };
		for (;;) {
			const auto end   = aText.find(',', start);
			const auto entry = aText.substr(start, end == std::string_view::npos ? std::string_view::npos : end - start);
			if (const auto filter = filter_named(entry); !filter.has_value()) {
				saturating_increment(reading.Unknown);
			} else if (taken[index_of(*filter)]) {
				saturating_increment(reading.Repeated);
			} else {
				taken[index_of(*filter)]                   = true;
				reading.Quick.Filters[reading.Quick.Count] = *filter;
				++reading.Quick.Count;
			}
			if (end == std::string_view::npos) {
				break;
			}
			start = end + 1U;
		}
		return reading;
	}

	auto discuss_bar_items() -> std::vector<discuss_bar_item>
	{
		return {
			discuss_bar_item::find,
			discuss_bar_item::quick_filters,
			discuss_bar_item::filters,
			discuss_bar_item::pills,
			discuss_bar_item::listing,
			discuss_bar_item::clear_filters,
			discuss_bar_item::counts,
			discuss_bar_item::collapse_all,
			discuss_bar_item::expand_all,
			discuss_bar_item::layout,
		};
	}

	auto plan_discuss_bar(const discuss_bar_facts& aFacts) -> discuss_bar_plan
	{
		auto       plan  = discuss_bar_plan{ };
		const auto quick = valid(aFacts.Quick) ? aFacts.Quick : read_discuss_quick_filters(discuss_quick_filters_text(aFacts.Quick)).Quick;
		plan.Quick.assign(filters_of(quick).begin(), filters_of(quick).end());
		std::ranges::copy_if(every_discuss_filter, std::back_inserter(plan.Pills),
							 [&aFacts, &quick](const discuss_filter aFilter) { return aFacts.On[index_of(aFilter)] && !is_quick(quick, aFilter); });
		plan.ClearFilters = aFacts.Listing || aFacts.Finding || std::ranges::contains(aFacts.On, true);
		return plan;
	}
}
