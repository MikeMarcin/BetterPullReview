#ifndef BPR_SRC_CORE_INCLUDE_BPR_CORE_AGENT_SESSION_OPTIONS_HPP
#define BPR_SRC_CORE_INCLUDE_BPR_CORE_AGENT_SESSION_OPTIONS_HPP

#include "bpr/core/agent_profile.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <vector>

namespace bpr::core {
	/// \brief RFC-BPR-0131 ([[BPR-2425]]). What a session option is for, as
	/// the agent names it in ACP's `category`.
	enum class agent_session_option_kind : std::uint8_t {
		model,
		/// ACP's `thought_level`: Antigravity's thinking level, BPR's effort.
		thinking_level,
		/// Any other option (a mode, say): kept as reported, never set.
		other,
	};

	/// \brief One value a session option offers: the agent's opaque token
	/// and the name it gives it.
	struct agent_session_option_value
	{
		std::string Value;
		std::string Name;

		auto operator<=>(const agent_session_option_value&) const = default;
	};

	/// \brief [[BPR-2425]]. One of a session's `configOptions` as the agent
	/// reported it: its identity, what it is for, its current value and the
	/// values it offers now.
	struct agent_session_option
	{
		std::string                             Id;
		agent_session_option_kind               Kind = agent_session_option_kind::other;
		std::string                             Current;
		std::vector<agent_session_option_value> Values;

		auto operator<=>(const agent_session_option&) const = default;
	};

	/// \brief The most options a session may report, and values one option may offer.
	inline constexpr std::size_t maximum_agent_session_options       = 16U;
	inline constexpr std::size_t maximum_agent_session_option_values = 64U;
	/// \brief The longest option identity, value or name kept.
	inline constexpr std::size_t maximum_agent_session_option_bytes = 128U;

	/// \brief [[BPR-2425]]. Whether reported options are within their bounds:
	/// at most `maximum_agent_session_options`, each a nonempty identity
	/// reported once, at most `maximum_agent_session_option_values` values,
	/// every text at most `maximum_agent_session_option_bytes`, and at most one
	/// model and one thinking-level option.
	[[nodiscard]] auto valid_agent_session_options(std::span<const agent_session_option> aOptions) -> bool;

	/// \brief What the next step on a session's options is.
	enum class agent_session_option_step_kind : std::uint8_t {
		/// Set `Option` to `Value` and read the options it answers with.
		set,
		/// The options hold what was asked: the prompt may go.
		ready,
		/// What was asked cannot apply; `Refusal` names it. Nothing is sent.
		refused,
	};

	/// \brief [[BPR-2425]]. One step of `plan_agent_session_options`.
	struct agent_session_option_step
	{
		agent_session_option_step_kind Kind = agent_session_option_step_kind::ready;
		std::string                    Option;
		std::string                    Value;
		std::string                    Refusal;

		auto operator<=>(const agent_session_option_step&) const = default;
	};

	/// \brief [[BPR-2425]], RFC-BPR-0131 AC06. The next step to bring a
	/// session's options to the model and effort a turn asks for.
	///
	/// \details The model is applied first; only then is the effort checked,
	/// against the options the model change answered with, since a model
	/// decides which thinking levels it offers. A choice the options do not
	/// offer (no such option, or a value it does not list) is refused by
	/// name, so a level a model change invalidated can never apply silently.
	/// Neither asked keeps the agent's own default. A value already current
	/// needs no step. \p aSet is what this turn already set: a value set once
	/// that the agent did not then report as current is refused rather than
	/// set again, so a turn takes at most one step per option.
	/// \param aOptions The options the agent reported last.
	/// \param aWanted The model and effort this turn asks for.
	/// \param aSet The options this turn has already set.
	[[nodiscard]] auto plan_agent_session_options(std::span<const agent_session_option> aOptions, const agent_setting_facts& aWanted, std::span<const std::string> aSet)
		-> agent_session_option_step;

	/// \brief [[BPR-2425]]. The current value of the option of \p aKind, if
	/// the session reports one.
	[[nodiscard]] auto current_agent_session_option(std::span<const agent_session_option> aOptions, agent_session_option_kind aKind) -> std::optional<std::string>;
} // namespace bpr::core

#endif // BPR_SRC_CORE_INCLUDE_BPR_CORE_AGENT_SESSION_OPTIONS_HPP
