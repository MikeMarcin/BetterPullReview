#ifndef BPR_SRC_CORE_INCLUDE_BPR_CORE_TOUR_AUTHORING_HPP
#define BPR_SRC_CORE_INCLUDE_BPR_CORE_TOUR_AUTHORING_HPP

#include "bpr/core/author_mode.hpp"
#include "bpr/core/overview_tour.hpp"
#include "bpr/core/report_chats.hpp"
#include "bpr/core/review_tour.hpp"
#include "bpr/core/tour_agent_session.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

/// \file
/// \brief RFC-BPR-0133 ([[BPR-2445]]). A tour has two faces and each has one
/// place: it is written in its own tab in the main pane, by the pull
/// request's author, in Author; it is followed in the drawer's Tour tab, by
/// anyone, beside the code.
///
/// \details The owner, 2026-12-01: "I also think options like drafting a
/// tour and tour side chats should only appear for authors and should take
/// you into author mode." Everything a window asks about that is decided
/// here: whether tour writing is offered, where an entry point leads, what
/// the drawer's Tour tab holds, which of the chats' pages it shows, the
/// tour's chats in brief, the Workflow checklist's Review tour row, and
/// whether a stored draft is shown at all. Pure.
namespace bpr::core {
	/// \brief Whether tour writing is offered: to whoever the window offers
	/// Author to (`author_case_of`), and to nobody else. No second rule.
	[[nodiscard]] auto tour_writing_offered(std::optional<author_case> aCase) noexcept -> bool;

	/// \brief The ways into tour writing.
	enum class tour_entry_point : std::uint8_t {
		/// Prepare review tour: the Pull Request menu and its key.
		prepare,
		/// The Review tour row of Author's Workflow checklist.
		workflow_row,
		/// Overview's Tour tab: Prepare review tour or Open tour.
		overview,
		/// Edit tour, in the drawer's follower.
		edit_tour,
		/// Add tour stop: the code's context menu, the Pull Request menu and
		/// its key.
		add_stop,
	};
	[[nodiscard]] auto stable_name(tour_entry_point aPoint) noexcept -> std::string_view;

	/// \brief Where an entry point leads.
	struct tour_entry
	{
		/// The entry point exists for this viewer. False: no menu, context
		/// menu, drawer or Overview shows it, and nothing below applies.
		bool Offered = false;
		/// The tour's tab comes in front.
		bool OpenTab = false;
		/// The window goes to Author.
		bool EnterAuthor = false;
		/// The tab arrives at the follower's current stop (Edit tour).
		bool AtCurrentStop = false;
		/// The stop just added opens with its fields to write in (Add tour
		/// stop; the owner's answer to question 6: the tab at the new stop).
		bool EditNewStop = false;

		auto operator==(const tour_entry&) const -> bool = default;
	};

	/// \brief Decides one entry point for a viewer.
	/// \details Offered exactly when tour writing is. Every entry point then
	/// brings the tab in front in Author; Edit tour keeps the stop the
	/// follower is at, and Add tour stop opens the new stop's fields.
	[[nodiscard]] auto decide_tour_entry(tour_entry_point aPoint, std::optional<author_case> aCase) noexcept -> tour_entry;

	/// \brief Whether a stored draft is shown at all.
	/// \details The owner's answer to question 7: a private draft on a pull
	/// request the account did not open is kept on disk and shown nowhere. A
	/// tour imported to follow (read-only, bound to a published tour) is not
	/// such a draft: anyone follows it. A draft bound to a tour the viewer
	/// published keeps showing, as what is on GitHub.
	[[nodiscard]] auto tour_draft_shown(const review_tour& aDraft, std::optional<author_case> aCase) noexcept -> bool;

	/// \brief What the drawer's Tour tab holds.
	enum class tour_drawer_content : std::uint8_t {
		/// No tour and not the author: the drawer has no Tour tab.
		nothing,
		/// The author with no tour: one sentence and Prepare review tour.
		invitation,
		/// A tour to follow, beside a file's or a report's tab.
		follower,
		/// Beside the tour's tab: the tour's chats.
		chats,
	};
	[[nodiscard]] auto stable_name(tour_drawer_content aContent) noexcept -> std::string_view;

	/// \brief Decides the drawer's Tour tab.
	/// \param aTour What Overview's Tour tab decided for the same facts
	/// (`decide_overview_tour`): the one rule for whether there is a tour.
	/// \param aTourTabInFront The tour's tab is the document in front.
	/// \param aWriting Tour writing is offered to the viewer.
	/// \details Beside the tour's tab the author's drawer holds the chats.
	/// Otherwise a tour to follow shows the follower, the author with none
	/// is invited, and anyone else with none has no Tour tab.
	[[nodiscard]] auto decide_tour_drawer_content(overview_tour_kind aTour, bool aTourTabInFront, bool aWriting) noexcept -> tour_drawer_content;

	/// \brief [[BPR-2653]]. The mode a tour is followed in.
	/// \param aShown The mode the window shows.
	/// \param aPlaceFromTourTab The tour's own surface asked for a stop's
	/// place: pressed in the tour's tab, or a stop gone to as that tab opens.
	/// In Author the tour has no other surface.
	/// \details The owner, 2026-12-16: "I'm not sure that the tour drawer
	/// tab or feedback drawer tab justify their existence anymore", and "in
	/// author that is, in review tour tab is still fine." Author's drawer has
	/// no Tour tab, so a tour is followed in Review, where the drawer's Tour
	/// tab is: Start tour, a link to a published tour and Open in tour all
	/// go there, from Author too. One thing keeps Author: a stop's place
	/// pressed in the tour's tab, whose file opens beside that tab, one
	/// press back (RFC-BPR-0133, "Code and explanation stay together"). The
	/// author is writing then, not following.
	[[nodiscard]] auto tour_follow_mode(author_mode aShown, bool aPlaceFromTourTab) noexcept -> author_mode;

	/// \brief How many of a part's answers the author has seen.
	struct tour_chat_seen
	{
		tour_thread Thread;
		std::size_t Seen = 0U;

		auto operator==(const tour_chat_seen&) const -> bool = default;
	};

	/// \brief One row of the tour's chats.
	struct tour_chat_row
	{
		tour_thread Thread;
		/// The stop's one-based place on the route; zero for the whole tour
		/// and for a stop the tour no longer has.
		std::size_t Number = 0U;
		/// The stop's title; empty for the whole tour.
		std::string Title;
		/// The stop's place, one-based lines; empty and zero without one.
		std::string   Path;
		std::uint32_t First  = 0U;
		std::uint32_t Last   = 0U;
		std::size_t   Rounds = 0U;
		/// The turns that were answered: what a chat shown has let be seen.
		std::size_t        Answered = 0U;
		item_chat_activity Activity = item_chat_activity::read;
		/// The last thing said on one line: the last answer's first line,
		/// or, while a turn runs, what was asked.
		std::string Excerpt;
		bool        ExcerptAsked = false;

		auto operator==(const tour_chat_row&) const -> bool = default;
	};

	/// \brief The rows of the tour's chats: one for each part that has a
	/// turn, the whole tour first and then the stops in the tour's order (so
	/// a row never moves while its answer comes). A stop the tour no longer
	/// has keeps its chat's row after the tour's stops, in the order of its
	/// first turn.
	/// \details A row is answering while its last turn runs, then has a
	/// proposal waiting while a part that turn proposed is undecided in
	/// `aProposal`, then is unread while more of its turns were answered than
	/// `aSeen` says were seen; otherwise it is read.
	[[nodiscard]] auto plan_tour_chats(const review_tour& aTour, const tour_agent_session& aSession, const std::optional<tour_proposal>& aProposal, std::span<const tour_chat_seen> aSeen) -> std::vector<tour_chat_row>;

	/// \brief The key a list of chats knows a part by: "tour", or "stop:"
	/// and the stop's identity.
	[[nodiscard]] auto tour_chat_key(const tour_thread& aThread) -> std::string;
	/// \brief The part `aKey` names; none for any other text.
	[[nodiscard]] auto tour_thread_of_key(std::string_view aKey) noexcept -> std::optional<tour_thread>;

	/// \brief Which of the three pages the tour's chats show: the chat while
	/// one is open, else the list, or the empty page with no rows. The
	/// report's chats' own decision ([[BPR-2443]]).
	[[nodiscard]] auto decide_tour_chats_page(bool aChatOpen, std::size_t aRows) noexcept -> report_chats_page;

	/// \brief Where the tour stands, as Author's Workflow checklist says it.
	enum class tour_workflow_state : std::uint8_t {
		/// No tour yet: "Not started", with Prepare.
		not_started,
		/// A private draft: "Draft, 2 stops, 1 to accept", with Open tour.
		draft,
		/// On GitHub: "Published", with Open tour.
		published,
	};

	/// \brief The Review tour row of Author's Workflow checklist.
	struct tour_workflow_row
	{
		/// The row exists: tour writing is offered.
		bool                Shown = false;
		tour_workflow_state State = tour_workflow_state::not_started;
		std::size_t         Stops = 0U;
		/// Stops not accepted as they are now.
		std::size_t ToAccept = 0U;

		auto operator==(const tour_workflow_row&) const -> bool = default;
	};

	/// \brief Decides the row from the window's tour draft (null while none
	/// is loaded) and the viewer's case.
	/// \details A draft with no stop and no published binding is not
	/// started. A stop is to accept until its acceptance holds its title,
	/// text and destination as they are now.
	[[nodiscard]] auto decide_tour_workflow_row(const review_tour* aDraft, std::optional<author_case> aCase) -> tour_workflow_row;

	/// \brief The checklist row's ID.
	inline constexpr std::string_view tour_checklist_row_id = "tour";

	/// \brief `aChecklist` with the Review tour row under Prepare, after the
	/// workflow's own preparation rows (first, where there are none); the
	/// checklist as it was when the row is not shown.
	/// \details The row is the author's own and never required: it changes
	/// neither the checks not met nor whether the handoff is ready. Its mark
	/// is not yet run before a tour is begun, under way for a private draft
	/// and seen done once the tour is on GitHub.
	[[nodiscard]] auto with_tour_row(author_checklist aChecklist, const tour_workflow_row& aTour) -> author_checklist;
} // namespace bpr::core

#endif // BPR_SRC_CORE_INCLUDE_BPR_CORE_TOUR_AUTHORING_HPP
