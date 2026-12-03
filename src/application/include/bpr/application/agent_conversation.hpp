#ifndef BPR_SRC_APPLICATION_INCLUDE_BPR_APPLICATION_AGENT_CONVERSATION_HPP
#define BPR_SRC_APPLICATION_INCLUDE_BPR_APPLICATION_AGENT_CONVERSATION_HPP

#include "bpr/core/agent_cost.hpp"
#include "bpr/core/agent_session.hpp"
#include "bpr/core/agent_steering.hpp"
#include "bpr/core/agent_turn.hpp"
#include "bpr/core/antigravity_review_scope.hpp"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace bpr::application {
	/// \brief [[BPR-1753]], owner decision (b) 2026-10-23 ("Continuous
	/// session per PR with an option to clear session"). Which pull request a
	/// conversation is about: its host name, owner, repository name and
	/// number, the names a reopening reads again, not this run's identities.
	struct agent_conversation_key
	{
		std::string   Host;
		std::string   Owner;
		std::string   Name;
		std::uint64_t Number = 0U;
		/// Owner decision 2026-10-23 ("separate session for each agent"):
		/// whose conversation it is, the agent entry's identity; 0 for an
		/// agent that is not in the list.
		std::uint32_t Agent = 0U;

		auto operator<=>(const agent_conversation_key&) const = default;
	};

	/// \brief [[BPR-2153]], RFC-BPR-0126 AC05. A message the reviewer
	/// steered into a turn; the core's, so every chat shows it alike
	/// ([[BPR-2154]]: the tour chats and a local draft's discussion).
	using agent_steered_message = core::agent_steered_message;

	/// \brief One turn of a pull request's conversation, as the Agent tab
	/// shows it: what was asked, what the agent answered, and how the turn
	/// ended (who answered, in how long, at what cost).
	struct agent_conversation_turn
	{
		std::string Asked;
		std::string Answered;
		std::string Ending;
		/// [[BPR-1847]]. How it ended: an answer, or a way a run ends
		/// without one.
		core::agent_turn_outcome Outcome = core::agent_turn_outcome::answered;
		/// [[BPR-2153]]. What the reviewer steered into it, in the order sent.
		std::vector<agent_steered_message> Steered = { };
		/// [[BPR-2241]]. How long the run took, in whole seconds, where the
		/// host kept it with a turn whose `Ending` is not yet worded (a native
		/// session's, or one no window saw end), so the turn restored says how
		/// it ended as the live one did. Absent when not known.
		std::optional<std::uint32_t> Seconds = std::nullopt;

		auto operator<=>(const agent_conversation_turn&) const = default;
	};

	/// \brief A bounded presentation of one retained native generation. No backend handle or path.
	struct native_agent_history_entry
	{
		std::string                  Id;
		core::agent_revision_binding Binding;
		/// What History shows: its name, else its first question, else "New session".
		std::string Title;
		/// [[BPR-2377]] The name the reviewer gave it; empty for none.
		std::string Name;
		std::string Scope;
		std::size_t Turns   = 0U;
		bool        Pending = false;
		bool        Replay  = false;
		std::string ReplaySource;
		/// [[BPR-2377]] What it has cost, once known, for its row's i.
		std::optional<core::agent_cost> Cost = std::nullopt;
	};
	struct native_agent_history_projection
	{
		std::string                             Scope;
		std::string                             Selected;
		std::vector<native_agent_history_entry> Entries;
		std::vector<native_agent_history_entry> OtherChats;
		bool                                    ReadOnly        = false;
		bool                                    Replay          = false;
		bool                                    NativeSupported = true;
		std::string                             ReplaySource;
		std::size_t                             ReplayTurnsOmitted = 0U;
		std::size_t                             ReplayTextCutBytes = 0U;
		std::vector<agent_conversation_turn>    Turns;
		bool                                    Loading = false;
		std::string                             Failure;
		/// [[BPR-1999]]. What the selected conversation has cost, once known.
		std::optional<core::agent_cost> SessionCost;
		/// RFC-BPR-0096, owner continue-at-latest amendment. The heads the
		/// selected conversation's checkout moved from and to while another
		/// conversation of the pull request asked, until its own next turn is
		/// told; none otherwise.
		std::optional<std::pair<core::git_commit_oid, core::git_commit_oid>> SelectedMove;
		/// RFC-BPR-0131 ([[BPR-2427]]). The review scope the selected
		/// conversation's first Antigravity turn bound it to; none otherwise.
		std::optional<core::agent_review_scope> SelectedScope;
	};

	/// \brief RFC-BPR-0130 stage 7. The native scope of the side chat about
	/// one review item: `item:` and the window's key for the item.
	[[nodiscard]] inline auto item_chat_native_scope(const std::string_view aKey) -> std::string { return "item:" + std::string{ aKey }; }
	/// \brief Whether a native scope's conversations run with read-only
	/// tools: a tour part's chat (`tour:`) and an item's chat (`item:`).
	[[nodiscard]] constexpr auto read_only_native_scope(const std::string_view aScope) noexcept -> bool { return aScope.starts_with("tour:") || aScope.starts_with("item:"); }

	/// The most turns one pull request keeps; older ones go first.
	inline constexpr std::size_t maximum_conversation_turns = 50U;
	/// The longest question, answer or ending one turn keeps.
	inline constexpr std::size_t maximum_conversation_text_bytes = 64U * 1024U;
	/// The most pull requests whose conversations a profile keeps.
	inline constexpr std::size_t maximum_conversations = 500U;

	[[nodiscard]] inline auto valid(const agent_conversation_key& aKey) noexcept -> bool
	{
		constexpr auto bound = std::size_t{ 1024U };
		return !aKey.Host.empty() && !aKey.Owner.empty() && !aKey.Name.empty() && aKey.Number > 0U && aKey.Host.size() <= bound && aKey.Owner.size() <= bound
			&& aKey.Name.size() <= bound && aKey.Agent <= 64U;
	}

	/// \brief [[BPR-2241]]. A turn's `Seconds`: the whole seconds since
	/// `aStarted`, as the Agent tab counts a live turn's.
	[[nodiscard]] inline auto agent_turn_seconds(const std::chrono::steady_clock::time_point aStarted) noexcept -> std::uint32_t
	{
		const auto seconds = std::chrono::duration_cast<std::chrono::seconds>(std::chrono::steady_clock::now() - aStarted).count();
		return static_cast<std::uint32_t>(std::clamp<std::chrono::seconds::rep>(seconds, 0, UINT32_MAX));
	}

	[[nodiscard]] inline auto valid(const std::vector<agent_conversation_turn>& aTurns) noexcept -> bool
	{
		if (aTurns.size() > maximum_conversation_turns) {
			return false;
		}
		for (const auto& turn : aTurns) {
			if (turn.Asked.size() > maximum_conversation_text_bytes || turn.Answered.size() > maximum_conversation_text_bytes
				|| turn.Ending.size() > maximum_conversation_text_bytes || turn.Steered.size() > core::maximum_steers_per_run) {
				return false;
			}
			for (const auto& steered : turn.Steered) {
				if (steered.Text.empty() || steered.Text.size() > maximum_conversation_text_bytes || steered.At > turn.Answered.size()) {
					return false;
				}
			}
		}
		return true;
	}

	/// \brief Where a profile keeps each pull request's conversation, so it
	/// survives closing the pull request and the application.
	///
	/// \details Prose the reviewer typed and the agent wrote, keyed by pull
	/// request; no credential, token or environment value. Storing no turns
	/// clears the pull request's conversation (Clear session).
	class agent_conversation_store_port
	{
	public:
		virtual ~agent_conversation_store_port() = default;
		/// \brief The pull request's turns, oldest first; none when it has
		/// none, and nothing when the store cannot be read.
		[[nodiscard]] virtual auto load(const agent_conversation_key& aKey) -> std::optional<std::vector<agent_conversation_turn>>       = 0;
		[[nodiscard]] virtual auto store(const agent_conversation_key& aKey, const std::vector<agent_conversation_turn>& aTurns) -> bool = 0;
		/// \brief The agent the pull request was last asked with (the key's
		/// `Agent` is not read), and keeping the key's `Agent` as that.
		[[nodiscard]] virtual auto load_agent(const agent_conversation_key& aKey) -> std::optional<std::uint32_t> = 0;
		[[nodiscard]] virtual auto store_agent(const agent_conversation_key& aKey) -> bool                        = 0;
		/// \brief [[BPR-1755]]. Forgets which agent every pull request
		/// was last asked with, so a reset's new agent, whose id may be an old
		/// one's, does not open on that agent's thread. Every turn stays.
		[[nodiscard]] virtual auto forget_agents() -> bool = 0;
		/// \brief [[BPR-2007]], RFC-BPR-0104. The scratch folder choice the
		/// reviewer made in this pull request for the key's agent, or none
		/// when they made none (the agent's starting state applies).
		[[nodiscard]] virtual auto load_scratch_choice(const agent_conversation_key& aKey) -> std::optional<bool>
		{
			static_cast<void>(aKey);
			return std::nullopt;
		}
		[[nodiscard]] virtual auto store_scratch_choice(const agent_conversation_key& aKey, bool aOn) -> bool
		{
			static_cast<void>(aKey);
			static_cast<void>(aOn);
			return false;
		}
		/// \brief [[BPR-2008]]. This pull request's answer to the build
		/// question (the key's `Agent` is not read), or none before it is asked.
		[[nodiscard]] virtual auto load_build_answer(const agent_conversation_key& aKey) -> std::optional<bool>
		{
			static_cast<void>(aKey);
			return std::nullopt;
		}
		[[nodiscard]] virtual auto store_build_answer(const agent_conversation_key& aKey, bool aAllowed) -> bool
		{
			static_cast<void>(aKey);
			static_cast<void>(aAllowed);
			return false;
		}
		/// \brief Re-review N3, N4 (2026-11-11). The scratch folder (its name
		/// under the root) the key's agent last kept in this pull request, so
		/// the picker and Clear scratch folders know it after a restart or
		/// a switch; none before one was kept.
		[[nodiscard]] virtual auto load_scratch_folder(const agent_conversation_key& aKey) -> std::optional<std::string>
		{
			static_cast<void>(aKey);
			return std::nullopt;
		}
		[[nodiscard]] virtual auto store_scratch_folder(const agent_conversation_key& aKey, std::string_view aFolder) -> bool
		{
			static_cast<void>(aKey);
			static_cast<void>(aFolder);
			return false;
		}
	};
} // namespace bpr::application

#endif // BPR_SRC_APPLICATION_INCLUDE_BPR_APPLICATION_AGENT_CONVERSATION_HPP
