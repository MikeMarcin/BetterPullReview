#ifndef BPR_SRC_CORE_INCLUDE_BPR_CORE_FEEDBACK_REPORT_HPP
#define BPR_SRC_CORE_INCLUDE_BPR_CORE_FEEDBACK_REPORT_HPP

/// \file
/// \brief [[BPR-2634]]. Address feedback as a report in a document tab: the
/// report's tab, a suggestion asked of the agent for one item or for all of
/// them, and the chat about one item.
///
/// \details The owner, 2026-12-15: "for address feedback I'm finding the
/// drawer super constraining, I have to scroll forever to get to the bottom,
/// I think it needs to move to a document tab report style. I also feel like
/// there needs to be a way to ask agent for a suggestion on each item if we
/// should resolve it as fix, reply only, wont fix etc, and the option to chat
/// about them like we can in the pr review report." And of the suggestions:
/// "Should also be one ask for all".
///
/// A suggestion is a proposal of the draft's evaluation (RFC-BPR-0123) for
/// the items one ask covers: the same verdicts (Fix, Reply only, Won't
/// change, Already addressed, Not from this change, Needs your answer), the
/// same reason, the same Accept. What is new is that an ask covers one item,
/// or every open item that has neither a disposition nor a current
/// suggestion, and that its answer joins the evaluation instead of replacing
/// it: the other items keep theirs. Each ask is one request with its own
/// identity; only the answer of the request in force is taken.
///
/// The chat about an item is the side chat about one review item
/// (`agent_follow_up.hpp`), with the item as its subject. Nothing here reads
/// a file, runs an agent or talks to GitHub.

#include "bpr/core/agent_follow_up.hpp"
#include "bpr/core/feedback_evaluation.hpp"
#include "bpr/core/feedback_items.hpp"
#include "bpr/core/local_draft.hpp"
#include "bpr/core/report_chats.hpp"

#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace bpr::core {
	// --- The report's tab -------------------------------------------------------------

	/// \brief The key of the report tab Feedback opens in
	/// (`open_report_tab_intent::Report`). A window has one: opening it again
	/// brings the open tab in front. No agent report has this key (theirs are
	/// a turn's number).
	inline constexpr std::string_view feedback_report_key = "bpr-feedback";

	/// \brief Whether a report tab's key is Feedback's.
	[[nodiscard]] auto is_feedback_report(std::string_view aKey) noexcept -> bool;

	// --- A suggestion -----------------------------------------------------------------

	/// \brief The controls' names. Each starts a run, so each wears the agent
	/// accent.
	inline constexpr std::string_view ask_for_suggestion_words = "Ask for a suggestion";
	inline constexpr std::string_view ask_again_words          = "Ask again";
	inline constexpr std::string_view ask_for_all_words        = "Ask for all";
	inline constexpr std::string_view ask_again_for_all_words  = "Ask again for all";

	/// \brief What one ask covers.
	enum class feedback_suggestion_scope : std::uint8_t {
		/// One item, named by the author: asked whatever it already has.
		item,
		/// Every open item of the report.
		all,
	};
	[[nodiscard]] auto stable_name(feedback_suggestion_scope aScope) noexcept -> std::string_view;

	/// \brief Why Ask for all passed an item over.
	enum class feedback_suggestion_skip : std::uint8_t {
		/// The author already chose its disposition.
		resolved,
		/// It has a suggestion made for its latest comment.
		suggested,
	};
	[[nodiscard]] auto stable_name(feedback_suggestion_skip aSkip) noexcept -> std::string_view;

	/// \brief One item an ask passed over, and why.
	struct feedback_suggestion_skipped
	{
		std::string              Item;
		feedback_suggestion_skip Why                                                   = feedback_suggestion_skip::resolved;
		auto                     operator<=>(const feedback_suggestion_skipped&) const = default;
	};

	/// \brief Why an ask did nothing, or none.
	enum class feedback_suggestion_refusal : std::uint8_t {
		none,
		/// A request is already with the agent.
		busy,
		/// The item named is not one of the report's open items.
		unknown_item,
		/// Every open item has a disposition or a current suggestion (or
		/// there is none): Ask again covers them.
		nothing_to_ask,
		/// The answer names a request that is not the one in force.
		stale,
	};
	[[nodiscard]] auto stable_name(feedback_suggestion_refusal aRefusal) noexcept -> std::string_view;

	/// \brief What one ask would cover: the items, in the report's order, and
	/// the ones passed over.
	struct feedback_suggestion_plan
	{
		feedback_suggestion_scope Scope = feedback_suggestion_scope::item;
		/// The author asked again: nothing is passed over.
		bool                                     Again = false;
		std::vector<std::string>                 Items;
		std::vector<feedback_suggestion_skipped> Skipped;
		auto                                     operator<=>(const feedback_suggestion_plan&) const = default;
	};

	/// \brief Ask for a suggestion on one item. It is asked whatever it has:
	/// with a suggestion already, the press is Ask again. Refused as
	/// `unknown_item` when the report does not list it as open.
	[[nodiscard]] auto plan_feedback_suggestion(const feedback_list& aList, const std::optional<feedback_evaluation>& aEvaluation, std::string_view aItem)
		-> std::expected<feedback_suggestion_plan, feedback_suggestion_refusal>;

	/// \brief Ask for all: every open item, in the report's order. Unless
	/// `aAgain`, an item with a disposition (`resolved`) or with a suggestion
	/// made for its latest comment (`suggested`) is passed over; an item whose
	/// suggestion a later comment made stale, or that was asked about and got
	/// none, is asked. Refused as `nothing_to_ask` when no item is left.
	[[nodiscard]] auto plan_feedback_suggestions(const feedback_list& aList, const std::optional<feedback_evaluation>& aEvaluation, bool aAgain)
		-> std::expected<feedback_suggestion_plan, feedback_suggestion_refusal>;

	/// \brief One ask as the host runs it: its identity, what it covers, and
	/// each item asked about with what was latest on it then, in identity
	/// order.
	struct feedback_suggestion_request
	{
		/// Minted by `begin_feedback_suggestions`; never 0 and never reused
		/// by the state that minted it.
		std::uint64_t                    Id    = 0U;
		feedback_suggestion_scope        Scope = feedback_suggestion_scope::item;
		bool                             Again = false;
		std::vector<feedback_asked_item> Asked;
		auto                             operator<=>(const feedback_suggestion_request&) const = default;
	};

	/// \brief The suggestions' state: the last identity minted and the
	/// request in force. One request at a time.
	struct feedback_suggestion_state
	{
		std::uint64_t                              Last = 0U;
		std::optional<feedback_suggestion_request> Pending;
		auto                                       operator<=>(const feedback_suggestion_state&) const = default;
	};

	/// \brief Begins a request for `aAsked` (the brief's items, in identity
	/// order). Refused as `busy` while one is in force and as
	/// `nothing_to_ask` for no item; the state is then unchanged.
	[[nodiscard]] auto begin_feedback_suggestions(feedback_suggestion_state& aState, feedback_suggestion_scope aScope, bool aAgain, std::vector<feedback_asked_item> aAsked)
		-> std::expected<feedback_suggestion_request, feedback_suggestion_refusal>;

	/// \brief Ends the request `aRequest`, answered, stopped or failed: it is
	/// taken out of force and returned. Refused as `stale` for any other
	/// identity, which changes nothing, so a late answer is never taken for
	/// the request that replaced it.
	[[nodiscard]] auto end_feedback_suggestions(feedback_suggestion_state& aState, std::uint64_t aRequest) -> std::expected<feedback_suggestion_request, feedback_suggestion_refusal>;

	/// \brief Keeps a request's answer with the draft: the proposals for the
	/// items it asked about take the place of what the evaluation held for
	/// those items, and every other item keeps its own. An asked item the
	/// answer said nothing of shows as not evaluated. With no evaluation yet,
	/// this is the first. A proposal for an item the request did not ask
	/// about is dropped. The round is one more; what changed is marked only
	/// on an item asked again whose suggestion differs. Refused as `invalid`
	/// for a request with no identity or no item, or an evaluation past its
	/// bounds; as `stale` against another version.
	[[nodiscard]] auto record_feedback_suggestions(const local_draft& aDraft, std::uint64_t aExpectedVersion, const feedback_suggestion_request& aRequest, std::span<const feedback_proposal> aProposals,
												   std::uint64_t aCandidate, std::string_view aAgent, std::string_view aAgentName, std::int64_t aNow) -> std::expected<local_draft, draft_refusal>;

	/// \brief What an item shows of its suggestion.
	enum class feedback_suggestion_phase : std::uint8_t {
		/// Never asked: Ask for a suggestion.
		none,
		/// The request in force asks about it.
		asking,
		/// A suggestion made for its latest comment.
		suggested,
		/// A suggestion a later comment made stale: Ask again.
		outdated,
		/// Asked about, and the answer said nothing of it.
		not_suggested,
	};
	[[nodiscard]] auto stable_name(feedback_suggestion_phase aPhase) noexcept -> std::string_view;

	/// \brief The phase of one item, from the evaluation and the request in
	/// force. A request in force that asks about the item comes first.
	[[nodiscard]] auto suggestion_phase_of(const std::optional<feedback_evaluation>& aEvaluation, const std::optional<feedback_suggestion_request>& aPending, const feedback_item& aItem)
		-> feedback_suggestion_phase;

	/// \brief The item's press: Ask for a suggestion, or Ask again once it
	/// was asked about.
	[[nodiscard]] auto suggestion_press_words(feedback_suggestion_phase aPhase) noexcept -> std::string_view;

	// --- The chat about one item ------------------------------------------------------

	/// \brief The key of the side chat about a feedback item: the item's
	/// identity under `feedback:`. It is not the conversation's own key, so
	/// Ask about this in Comments keeps its own chat.
	[[nodiscard]] auto feedback_chat_key(std::string_view aItem) -> std::string;

	/// \brief The item a chat key names; none for any other chat's key.
	[[nodiscard]] auto feedback_chat_item(std::string_view aKey) noexcept -> std::optional<std::string_view>;

	/// \brief The item as the side chat's subject: a conversation with its
	/// posts and its lines, a review with its summary as its one post, or a
	/// failed check by name. A conversation and a review take a reply, so
	/// Draft reply is offered; a check has none. None when the item's place
	/// in the source is out of range.
	[[nodiscard]] auto feedback_chat_subject(const feedback_source& aSource, const feedback_item& aItem) -> std::optional<follow_up_subject>;

	/// \brief The report's items as the drawer beside it lists their chats
	/// (`plan_report_chats`), in the report's order, each with its chat's key.
	/// `Seen` is left 0 for the window to fill.
	[[nodiscard]] auto feedback_chat_findings(const feedback_source& aSource, const feedback_list& aList) -> std::vector<report_chat_finding>;

	/// \brief What Use on a chat's drafted reply makes: the reply for the
	/// item, on its conversation, or for a review the pull request's comment
	/// (an empty `Thread`). None for a check, an item not listed or an empty
	/// text.
	struct feedback_chat_reply
	{
		std::string Item;
		std::string Thread;
		std::string Body;
		auto        operator<=>(const feedback_chat_reply&) const = default;
	};
	[[nodiscard]] auto feedback_chat_reply_of(const feedback_source& aSource, const feedback_list& aList, std::string_view aKey, std::string_view aText) -> std::optional<feedback_chat_reply>;
} // namespace bpr::core

#endif // BPR_SRC_CORE_INCLUDE_BPR_CORE_FEEDBACK_REPORT_HPP
