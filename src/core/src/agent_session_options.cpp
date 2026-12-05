#include "bpr/core/agent_session_options.hpp"

#include <algorithm>
#include <ranges>
#include <string_view>
#include <utility>

namespace bpr::core {
	namespace {
		[[nodiscard]] auto bounded(const std::string_view aText) noexcept -> bool { return aText.size() <= maximum_agent_session_option_bytes; }

		[[nodiscard]] auto valid_option(const agent_session_option& aOption) -> bool
		{
			return !aOption.Id.empty() && bounded(aOption.Id) && bounded(aOption.Current) && aOption.Values.size() <= maximum_agent_session_option_values
				&& std::ranges::all_of(aOption.Values, [](const agent_session_option_value& aValue) { return !aValue.Value.empty() && bounded(aValue.Value) && bounded(aValue.Name); });
		}

		[[nodiscard]] auto option_of(const std::span<const agent_session_option> aOptions, const agent_session_option_kind aKind) -> const agent_session_option*
		{
			const auto found = std::ranges::find(aOptions, aKind, &agent_session_option::Kind);
			return found == aOptions.end() ? nullptr : &*found;
		}

		// The presentation boundary reads UTF-8 on every platform.
		[[nodiscard]] auto quoted(const std::string_view aText) -> std::string { return "\xE2\x80\x9C" + std::string{ aText } + "\xE2\x80\x9D"; }

		// Built member by member: GCC 15 at -O3 misreads a moved designated
		// temporary's defaulted strings (tests/AGENTS.md).
		[[nodiscard]] auto refused(std::string aWhy) -> agent_session_option_step
		{
			auto step    = agent_session_option_step{ };
			step.Kind    = agent_session_option_step_kind::refused;
			step.Refusal = std::move(aWhy);
			return step;
		}

		/// The step for one wanted value of one option, or none when it is
		/// already current.
		[[nodiscard]] auto step_for(const agent_session_option* aOption, const std::string& aWanted, const std::span<const std::string> aSet, const std::string_view aWhat, const std::string_view aAbsent)
			-> std::optional<agent_session_option_step>
		{
			if (aOption == nullptr) {
				return refused(std::string{ aAbsent });
			}
			if (!std::ranges::contains(aOption->Values, aWanted, &agent_session_option_value::Value)) {
				return refused(quoted(aWanted) + " is not " + std::string{ aWhat } + " Antigravity offers now. Choose another, or the agent's default; nothing was sent.");
			}
			if (aOption->Current == aWanted) {
				return std::nullopt;
			}
			if (std::ranges::contains(aSet, aOption->Id)) {
				return refused("Antigravity did not take " + quoted(aWanted) + " as " + std::string{ aWhat } + ". Choose another, or the agent's default; nothing was sent.");
			}
			auto step   = agent_session_option_step{ };
			step.Kind   = agent_session_option_step_kind::set;
			step.Option = aOption->Id;
			step.Value  = aWanted;
			return step;
		}
	} // namespace

	auto valid_agent_session_options(const std::span<const agent_session_option> aOptions) -> bool
	{
		if (aOptions.size() > maximum_agent_session_options || !std::ranges::all_of(aOptions, valid_option)) {
			return false;
		}
		for (auto index = std::size_t{ 0U }; index < aOptions.size(); ++index) {
			const auto later = aOptions.subspan(index + 1U);
			if (std::ranges::contains(later, aOptions[index].Id, &agent_session_option::Id)
				|| (aOptions[index].Kind != agent_session_option_kind::other && std::ranges::contains(later, aOptions[index].Kind, &agent_session_option::Kind))) {
				return false;
			}
		}
		return true;
	}

	auto plan_agent_session_options(const std::span<const agent_session_option> aOptions, const agent_setting_facts& aWanted, const std::span<const std::string> aSet)
		-> agent_session_option_step
	{
		if (aWanted.Model) {
			if (auto step = step_for(option_of(aOptions, agent_session_option_kind::model), *aWanted.Model, aSet, "a model",
									 "Antigravity offers no model choice for this session, so " + quoted(*aWanted.Model) + " cannot be used. Choose the agent's default; nothing was sent.")) {
				return *step;
			}
		}
		if (aWanted.Effort) {
			if (auto step = step_for(option_of(aOptions, agent_session_option_kind::thinking_level), *aWanted.Effort, aSet, "a thinking level",
									 "Antigravity offers no thinking level for this model, so " + quoted(*aWanted.Effort) + " cannot be used. Choose the agent's default; nothing was sent.")) {
				return *step;
			}
		}
		return { };
	}

	auto current_agent_session_option(const std::span<const agent_session_option> aOptions, const agent_session_option_kind aKind) -> std::optional<std::string>
	{
		const auto* option = option_of(aOptions, aKind);
		if (option == nullptr || option->Current.empty()) {
			return std::nullopt;
		}
		return option->Current;
	}
} // namespace bpr::core
