#ifndef BPR_CORE_DISCUSS_LAYOUT_HPP
#define BPR_CORE_DISCUSS_LAYOUT_HPP

/// \file
/// \brief RFC-BPR-0146 ([[BPR-2576]]). Discuss's two layouts: which one a
/// gesture shows, and how List keeps the row acted on in place.
///
/// \details The owner, 2026-12-07: "perhaps threads is just better as a view
/// toggle within discuss instead of a full on modality." Threads, the page
/// that found a thread ([[BPR-1293]]), is Discuss's **List** layout; the
/// Discuss of before is **Cards**. Both show the same conversations with one
/// selection; only the List | Cards switch and Command-J while Discuss shows
/// change the layout, and that choice is remembered for the profile by
/// [[BPR-1844]]'s rules. Command-3 opens Discuss in the remembered layout and
/// does not switch it (the owner, 2026-12-08: "get rid of cmd3 as toggle and
/// just have cmdj toggle"). From elsewhere Command-J shows List with its
/// search for a look that Esc on the empty search ends, going back where it
/// was pressed without changing what is remembered.
///
/// In Tree (the List of before) one post at a time opens under its line,
/// and the row acted on does not move where the list can scroll (the owner:
/// "make sure that if i expand one thread and it collapses another that my
/// screen doesn't go wild"). Where it cannot, no blank space is made above
/// the first row: the row moves up by what closed above it (the owner,
/// 2026-12-08, withdrawing Q10: going back and forth near the top walked the
/// whole list down the window). At the list's end, space under the last row
/// keeps the row from being pulled down, and goes once it is out of sight.
///
/// Pure: equal inputs give equal answers. Lengths are the list's logical
/// pixels; a scroll value is the first row's distance above the list's top.

#include <cstddef>
#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace bpr::core {
	/// \brief Discuss's layouts. Ordinal values are stored ([[BPR-1844]]).
	enum class discuss_layout : std::uint8_t {
		/// Today's Discuss: each thread a card, one open.
		cards = 0,
		/// Today's Threads rows: each thread a row, one open under its row.
		list = 1,
	};

	/// \brief The layout that is not \p aLayout.
	[[nodiscard]] constexpr auto other_layout(const discuss_layout aLayout) noexcept -> discuss_layout
	{
		return aLayout == discuss_layout::list ? discuss_layout::cards : discuss_layout::list;
	}

	/// \brief A gesture that shows Discuss in a layout, or leaves it.
	enum class discuss_gesture : std::uint8_t {
		/// Command-3 or the Discuss segment: opens, never switches.
		choose,
		/// The List | Cards switch, on List.
		switch_to_list,
		/// The List | Cards switch, on Cards.
		switch_to_cards,
		/// Command-J: switches layout while Discuss shows, else finds.
		find,
		/// Esc on List's empty search.
		leave,
		/// An entry that lands in Cards: an Overview count, Replies to you,
		/// the new-comments line, a review link, Compose review, Maximize,
		/// Next new comment, Show in Discuss.
		cards_entry,
		/// An entry that lands in List: a draft roster's row, Show All, Draft
		/// or Local of mine, Go to them.
		list_entry,
	};

	/// \brief What the window observes when a gesture is made.
	struct discuss_layout_facts
	{
		/// Discuss shows now.
		bool Shown = false;
		/// The layout it shows in, when it does.
		discuss_layout Showing = discuss_layout::cards;
		/// The profile's remembered layout, as this window took it.
		discuss_layout Remembered = discuss_layout::cards;
		/// List shows for a look that Esc goes back from: Command-J's from
		/// another place, or an entry's.
		bool Finding = false;

		auto operator<=>(const discuss_layout_facts&) const = default;
	};

	/// \brief What the gesture does.
	struct discuss_layout_step
	{
		/// Show Discuss in `Layout`. False when nothing changes or the
		/// window goes back (`Return`).
		bool           Enter  = false;
		discuss_layout Layout = discuss_layout::cards;
		/// Remember `Layout` for the profile: the reviewer chose it.
		bool Remember = false;
		/// Put the keyboard in List's search.
		bool FocusSearch = false;
		/// After the step, List shows for a look that goes back.
		bool Finding = false;
		/// Go back to the modality and layout the look started in.
		bool Return = false;

		auto operator<=>(const discuss_layout_step&) const = default;
	};

	/// \brief Decides what a gesture does to Discuss's layout.
	[[nodiscard]] auto decide_discuss_layout(const discuss_layout_facts& aFacts, discuss_gesture aGesture) noexcept -> discuss_layout_step;

	/// \brief Which threads are open, in Tree and in Cards.
	/// \details Owner amendment, 2026-12-09: "I think both modes need expand
	/// all collapse all button and need to start expanded. There's no reason
	/// for the cards view to only show one thread open at a time either."
	/// Every thread is open, or every thread is closed, but for the threads
	/// the reviewer turned the other way since: a thread that arrives later
	/// follows the rule. Threads are named by their root's identity.
	struct discuss_expansion
	{
		/// What a thread is that nobody turned: open from the start.
		bool AllOpen = true;
		/// The threads turned the other way.
		std::set<std::string> Turned;

		auto operator==(const discuss_expansion&) const -> bool = default;
	};

	/// \brief Whether the thread is open.
	[[nodiscard]] auto discuss_thread_open(const discuss_expansion& aExpansion, std::string_view aThread) -> bool;
	/// \brief The thread opened or closed, as its counts or its key do.
	[[nodiscard]] auto turn_discuss_thread(discuss_expansion aExpansion, const std::string& aThread, bool aOpen) -> discuss_expansion;
	/// \brief Expand all (true) or Collapse all (false): every thread, and
	/// every one that arrives.
	[[nodiscard]] auto expand_all_discuss(bool aOpen) -> discuss_expansion;

	/// \brief What Expand all and Collapse all would change among the threads
	/// shown: each is enabled only when it would change something.
	struct discuss_expansion_offer
	{
		bool ExpandAll   = false;
		bool CollapseAll = false;

		auto operator==(const discuss_expansion_offer&) const -> bool = default;
	};

	/// \brief The offer over \p aThreads, the shown threads that have replies.
	[[nodiscard]] auto offer_discuss_expansion(const discuss_expansion& aExpansion, const std::set<std::string>& aThreads) -> discuss_expansion_offer;

	/// \brief Next file or Previous file in Discuss, over the files it lists
	/// in its order (owner amendment, 2026-12-09: "Next file and previous
	/// file shouldn't take me out of discuss"). From \p aAt, the next or
	/// previous file; from none, the first or the last. None at either end:
	/// the step stops there, as Review's does.
	[[nodiscard]] auto step_discuss_file(std::size_t aCount, std::optional<std::size_t> aAt, bool aForward) noexcept -> std::optional<std::size_t>;

	/// \brief The space List keeps under its last row.
	/// \details Owner amendment, 2026-12-08: there is no space above the
	/// first row; where the list cannot scroll far enough, the row acted on
	/// moves up instead.
	struct discuss_list_space
	{
		std::int32_t Bottom = 0;

		auto operator<=>(const discuss_list_space&) const = default;
	};

	/// \brief Where List scrolls to and the spaces it keeps.
	struct discuss_list_scroll
	{
		std::int32_t       Value = 0;
		discuss_list_space Space;

		auto operator<=>(const discuss_list_scroll&) const = default;
	};

	/// \brief A post opened or closed in Tree: where it scrolls so the row
	/// acted on stays where it is on screen, or, where the list cannot
	/// scroll that far, moves up by what it could not scroll.
	/// \param aValue The scroll value before.
	/// \param aShift How far the row moved down in the list's content: the
	///        negative height of a post that closed above it, zero for one
	///        below it.
	/// \param aContent The rows' height after, without the spaces.
	/// \param aViewport The list's visible height.
	[[nodiscard]] auto keep_list_row(std::int32_t aValue, std::int32_t aShift, std::int32_t aContent, std::int32_t aViewport) noexcept
		-> discuss_list_scroll;

	/// \brief The scroll values List allows: from its first row to its end
	/// with the space under its last row.
	[[nodiscard]] auto discuss_list_range(discuss_list_space aSpace, std::int32_t aContent, std::int32_t aViewport) noexcept
		-> std::pair<std::int32_t, std::int32_t>;

	/// \brief The reviewer scrolled List to \p aValue: the space under the
	/// last row goes once it is out of sight.
	[[nodiscard]] auto spend_list_space(std::int32_t aValue, discuss_list_space aSpace, std::int32_t aContent, std::int32_t aViewport) noexcept
		-> discuss_list_space;

	/// \brief Which page Command-F finds in: Home's filter, Discuss's Find a
	/// thread, Feedback's report in Author, or the file's Find. The owner,
	/// 2026-12-09: "cmd+j shows up as the hotkey for find here, but its the
	/// toggle. Looks like cmd+f is free here can probably use that."
	enum class find_key_owner : std::uint8_t {
		source,
		home,
		discuss,
		/// [[BPR-2643]]. The owner, 2026-12-15, of the Feedback report: "I
		/// wish cmd+f find worked on this page." View > Find and its Next
		/// and Previous act on the report's page while it stands.
		report,
		/// [[BPR-2672]]. The owner, 2026-12-18, of Author's Edit view: "Doesn't
		/// have find and replace or just find in file." View > Find, its Next
		/// and Previous and Find and Replace act on the file being edited
		/// while the Edit view stands in the document column.
		editor,
	};

	/// \brief The owner of Command-F: Home while it shows, Discuss while
	/// either layout shows, Feedback's report while its page stands,
	/// Author's Edit view while it stands, the file's Find otherwise. One
	/// action holds the key at a time, so no press is ambiguous. The
	/// report's page stands in Author alone, so it and Discuss never both
	/// ask; Home covers both. A report in front covers the Edit view, so the
	/// report is asked first.
	[[nodiscard]] constexpr auto decide_find_key(const bool aHome, const bool aDiscuss, const bool aReport, const bool aEditor) noexcept -> find_key_owner
	{
		return aHome ? find_key_owner::home : aDiscuss ? find_key_owner::discuss
			: aReport                                  ? find_key_owner::report
			: aEditor                                  ? find_key_owner::editor
													   : find_key_owner::source;
	}
}

#endif
