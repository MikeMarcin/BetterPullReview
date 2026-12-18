#ifndef BPR_SRC_CORE_INCLUDE_BPR_CORE_FEEDBACK_IMPLEMENT_HPP
#define BPR_SRC_CORE_INCLUDE_BPR_CORE_FEEDBACK_IMPLEMENT_HPP

/// \file
/// \brief [[BPR-2683]]. Whether Implement may be pressed, what a press does,
/// and, when it may not be, why and what mends it.
///
/// \details The owner, 2026-12-18, of a real pull request's feedback: "There
/// were eight points by the reviewer. I addressed all of them even the ones
/// that had the yellow box that says it needs my answer. [...] But all eight
/// are either fix or reply only And the implement button is disabled, not
/// clickable. So I'm stuck. As far as I can tell, there's nothing I can do to
/// actually address this feedback".
///
/// The window had made that decision itself, from a fix run's availability
/// and the proposals left to accept, and said the reason in a tooltip. Three
/// things were wrong with it:
///
/// - A fix run waited for a refresh of the draft's capture
///   (`change_run_block::refresh_pending`). The report offers no Refresh,
///   and a feedback fix does not read the capture, so a capture behind its
///   worktree held Implement with nothing to do about it.
///   `decide_change_run` no longer holds a feedback fix for it.
/// - With every item decided by hand and none of them Fix, nothing was left
///   to accept or fix, so Implement was disabled, although a press drafts the
///   replies; and at the proposal no other control drafts them.
/// - A fix run that could not start disabled Implement even when nothing was
///   to fix and a press would only draft replies, which need no worktree.
///
/// The decision is made here, from the items, the evaluation and what the
/// host says of a run. Whenever Implement may not be pressed it carries its
/// reason in words, the items in the way and the one action that mends it:
/// the report shows them beside the button, never only in a tooltip.
///
/// Nothing here starts a run, reads a file or talks to GitHub.

#include "bpr/core/feedback_evaluation_record.hpp"
#include "bpr/core/feedback_fix_product.hpp"
#include "bpr/core/feedback_items.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace bpr::core {
	/// \brief Why Implement may not be pressed, first reason first.
	enum class feedback_implement_block : std::uint8_t {
		none,
		/// A press would do nothing, and items have no disposition: they are
		/// the ones in the way.
		undecided,
		/// A press would do nothing, and nothing is undecided: every item is
		/// decided and has its reply.
		nothing_left,
		/// Something of this draft is with the agent.
		asking,
		/// Items are to fix, and no change run is offered here at all.
		fix_not_offered,
		/// Items are to fix, and the branch must be brought together with its
		/// pull request first (`feedback_recovery`).
		recovery,
		/// Items are to fix, and the host says a fix run may not start now.
		run_blocked,
		/// Nothing is to fix, and no agent is set up to draft the replies.
		no_reply_agent,
	};
	[[nodiscard]] auto stable_name(feedback_implement_block aBlock) noexcept -> std::string_view;

	/// \brief What the host and the window know when Implement is decided.
	struct feedback_implement_facts
	{
		/// A question, a check or a run of this draft is with the agent.
		bool Asking = false;
		/// An agent is set up that can draft replies.
		bool RepliesReady = false;
		/// Change runs are offered here (the author's Git is qualified).
		bool FixOffered = false;
		/// A feedback fix run may start now (`decide_change_run`), and the
		/// host's reason when it may not.
		bool        RunAvailable = false;
		std::string RunWhy;
		/// Where the branch stands against its pull request.
		feedback_recovery Recovery;

		auto operator==(const feedback_implement_facts&) const -> bool = default;
	};

	/// \brief The one thing the reason line offers to do about a block.
	enum class feedback_implement_action : std::uint8_t {
		none,
		/// Go to the first item in the way.
		show_items,
		/// The report's own Fetch and Update.
		fetch_and_update,
	};
	[[nodiscard]] auto stable_name(feedback_implement_action aAction) noexcept -> std::string_view;

	/// \brief Implement, decided.
	struct feedback_implement
	{
		feedback_implement_block Block = feedback_implement_block::none;
		/// What a press does, in the list's order: the proposals it takes as
		/// dispositions, the items its one fix run covers, and the items a
		/// reply is drafted for (after the run, or alone when none is to fix).
		std::vector<std::string> Accepts;
		std::vector<std::string> Fixes;
		std::vector<std::string> Replies;
		/// The items in the way, in the list's order: those with no
		/// disposition when a press would do nothing. Empty otherwise.
		std::vector<std::string> Blocking;
		/// Why it may not be pressed and what to do, in the author's words;
		/// empty when it may be.
		std::string               Why;
		feedback_implement_action Action = feedback_implement_action::none;

		[[nodiscard]] auto enabled() const noexcept -> bool { return Block == feedback_implement_block::none; }
		auto               operator==(const feedback_implement&) const -> bool = default;
	};

	/// \brief Decides Implement for `aList` as the report shows it.
	/// \param aEvaluation The draft's evaluation, whose proposals a press takes.
	/// \param aAnswered The items that already have a reply drafted or sent.
	/// \details A press takes every proposal that names a disposition for an
	/// item not decided by hand, starts one fix run over the items then
	/// decided Fix, and drafts the replies; with nothing to fix it drafts the
	/// replies alone. It is offered whenever it would do any of that. An item
	/// with no disposition and no proposed one is left as it is and holds
	/// nothing, unless nothing else is left to do.
	[[nodiscard]] auto decide_feedback_implement(const feedback_list& aList, const std::optional<feedback_evaluation>& aEvaluation, std::span<const std::string> aAnswered,
												 const feedback_implement_facts& aFacts) -> feedback_implement;

	/// \brief What a press does, for the button's tooltip; empty when it may
	/// not be pressed (`feedback_implement::Why` says why).
	[[nodiscard]] auto feedback_implement_press_words(const feedback_implement& aImplement) -> std::string;

	/// \brief The action's name on the reason line; empty for none.
	[[nodiscard]] auto feedback_implement_action_words(const feedback_implement& aImplement) -> std::string;
} // namespace bpr::core

#endif // BPR_SRC_CORE_INCLUDE_BPR_CORE_FEEDBACK_IMPLEMENT_HPP
