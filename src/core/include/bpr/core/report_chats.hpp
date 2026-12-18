#ifndef BPR_SRC_CORE_INCLUDE_BPR_CORE_REPORT_CHATS_HPP
#define BPR_SRC_CORE_INCLUDE_BPR_CORE_REPORT_CHATS_HPP

#include "bpr/core/agent_follow_up.hpp"

#include <cstddef>
#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <vector>

/// \file
/// \brief The side chats about a report's findings, as the Comments drawer
/// beside that report lists them.
///
/// \details The owner, 2026-11-30: "Actually I'm thinking now that when a
/// report is open maybe the drawer should just contain the side chat
/// sessions." With a report in front in Review the Comments drawer holds the
/// report's chats: a row for each finding whose chat has said something, in
/// the report's order, or the one chat opened from a row or from the
/// finding's Ask follow-up. What a row says (answering, a proposal waiting,
/// an answer not yet read) is decided here from the chat's state and how
/// many of its rounds the reviewer has seen. Pure.
namespace bpr::core {
	/// \brief What one item's chat is doing, as a list of chats says it.
	enum class item_chat_activity : std::uint8_t {
		/// Nothing new since the reviewer last read it.
		read,
		/// An answer came that the chat has not shown since.
		unread,
		/// A question's or a proposal's run is going.
		answering,
		/// A proposed text waits for Use or Discard.
		proposal_waiting,
	};

	/// \brief One item's chat in brief: what a list of chats is drawn from.
	struct item_chat_summary
	{
		/// The follow-up's key: the item's.
		std::string     Key;
		std::size_t     Rounds   = 0U;
		follow_up_phase Phase    = follow_up_phase::idle;
		bool            Proposal = false;
		/// The last thing said, on one line: the last answer's first line,
		/// or, while a run goes, what was asked of it.
		std::string Excerpt;
		/// The excerpt is what the reviewer asked, not the agent's answer.
		bool ExcerptAsked = false;

		auto operator==(const item_chat_summary&) const -> bool = default;
	};

	/// \brief The most bytes a summary's excerpt keeps.
	inline constexpr std::size_t maximum_item_chat_excerpt_bytes = 240U;

	/// \brief What a list of chats says of `aText` on one line: its first
	/// line that says something outside a fenced block, without its Markdown
	/// marks, within `maximum_item_chat_excerpt_bytes` and ended with an
	/// ellipsis where it was cut.
	[[nodiscard]] auto chat_excerpt(std::string_view aText) -> std::string;

	/// \brief `aState` in brief.
	[[nodiscard]] auto summarize_item_chat(const follow_up_state& aState) -> item_chat_summary;

	/// \brief What a row of a report's chats is.
	enum class report_chat_kind : std::uint8_t {
		/// The side chat about one finding or item: questions and answers.
		item,
		/// [[BPR-2663]]. The session of the agent's runs that change the
		/// worktree (`change_session_chat.hpp`): its rounds are runs, and
		/// while one goes the agent is working, not answering.
		changes,
	};
	[[nodiscard]] auto stable_name(report_chat_kind aKind) noexcept -> std::string_view;

	/// \brief One finding of the report in front, in the report's order.
	struct report_chat_finding
	{
		/// The key its chat has (its Ask follow-up's).
		std::string Key;
		/// The finding in a few words, as the report names it.
		std::string   Title;
		std::string   Path;
		std::uint32_t First = 0U;
		std::uint32_t Last  = 0U;
		/// How many of its chat's rounds the reviewer has seen.
		std::size_t Seen = 0U;
		/// What its chat is; a row says it as the finding does.
		report_chat_kind Kind = report_chat_kind::item;

		auto operator==(const report_chat_finding&) const -> bool = default;
	};

	/// \brief One row of the report's chats.
	struct report_chat_row
	{
		std::string        Key;
		std::string        Title;
		std::string        Path;
		std::uint32_t      First    = 0U;
		std::uint32_t      Last     = 0U;
		std::size_t        Rounds   = 0U;
		item_chat_activity Activity = item_chat_activity::read;
		std::string        Excerpt;
		bool               ExcerptAsked = false;
		report_chat_kind   Kind         = report_chat_kind::item;

		auto operator==(const report_chat_row&) const -> bool = default;
	};

	/// \brief The rows of a report's chats: one for each finding of
	/// `aFindings` whose chat in `aChats` holds a round, a run going or a
	/// proposal, in the report's order (so a row never moves while its answer
	/// comes), a key listed once.
	/// \details A row is answering while its run goes, then has a proposal
	/// waiting while one does, then is unread while it holds more rounds
	/// than its finding's `Seen`; otherwise it is read.
	[[nodiscard]] auto plan_report_chats(std::span<const report_chat_finding> aFindings, std::span<const item_chat_summary> aChats) -> std::vector<report_chat_row>;

	/// \brief What the drawer beside a report shows.
	enum class report_chats_page : std::uint8_t {
		/// No chat yet: how to start one.
		empty,
		/// The report's chats, a row each.
		list,
		/// One item's chat.
		chat,
	};

	/// \brief Decides the page: the chat while one of this report's tab is
	/// open, else the list, or the empty page when it has no rows.
	/// \param aChatOpen An item's chat is open and belongs to the report in
	/// front.
	/// \param aRows The rows `plan_report_chats` made.
	[[nodiscard]] auto decide_report_chats_page(bool aChatOpen, std::size_t aRows) noexcept -> report_chats_page;
} // namespace bpr::core

#endif // BPR_SRC_CORE_INCLUDE_BPR_CORE_REPORT_CHATS_HPP
