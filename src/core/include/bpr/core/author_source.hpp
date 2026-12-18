#ifndef BPR_SRC_CORE_INCLUDE_BPR_CORE_AUTHOR_SOURCE_HPP
#define BPR_SRC_CORE_INCLUDE_BPR_CORE_AUTHOR_SOURCE_HPP

/// \file
/// \brief [[BPR-2674]], [[BPR-2677]]. Whether a draft's captured comparison
/// follows its worktree, which comparison Author's diff shows, and the one
/// notice over the diff when it is not current.
/// \details The owner, 2026-12-18, in Author on their own pull request's
/// worktree: "I am currently looking at the diff of a file and it doesn't
/// match what's on GitHub. It matches an earlier commit and refreshing
/// doesn't seem to update what I'm seeing in the app." The file's Edit view
/// showed the commit they had just pushed from that worktree. The diff was
/// the draft's captured candidate (RFC-BPR-0108): a comparison kept in the
/// profile's store, which only the candidate menu's Refresh replaced. The
/// window's Refresh read GitHub and never the worktree, and a commit captured
/// nothing.
///
/// `decide_candidate_follow`: a read of the worktree captures a successor
/// without a press where the draft is a pull request's worktree (RFC-BPR-0113's
/// amendment: "In a pull request opened by its author there is no candidate,
/// and a save is simply a worktree change"), and on the author's Refresh
/// anywhere.
///
/// `decide_author_source` ([[BPR-2677]]). [[BPR-2674]] stood a line over
/// every diff that named both sides by commit; the owner accepted what it
/// flagged and rejected the line ("This is garbage ux"). A diff that is
/// current now says nothing. When it is behind its branch, or GitHub has
/// commits the branch lacks, one notice says so in a headline with no commit
/// in it, names the commits short on a second line ([[BPR-2682]]) and offers
/// the one action that mends it.
///
/// Everything here is a decision over observations the host supplies. Nothing
/// runs Git, reads a file or talks to GitHub.

#include "bpr/core/address_feedback.hpp"
#include "bpr/core/git_objects.hpp"
#include "bpr/core/local_changes.hpp"

#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace bpr::core {
	// --- Whether the captured comparison follows the worktree ---------------------

	/// \brief What a read of the worktree does to the draft's captured comparison.
	enum class candidate_follow : std::uint8_t {
		/// The capture is what the worktree proposes, or the worktree is not
		/// the draft's: nothing is captured and nothing is offered.
		none,
		/// The worktree proposes something else and the author decides when
		/// it is captured: Refresh is offered (RFC-BPR-0108).
		offer,
		/// A successor is captured now; the earlier captures stay.
		capture,
	};
	[[nodiscard]] auto stable_name(candidate_follow aFollow) noexcept -> std::string_view;

	/// \brief What the decision is made from, all read after the worktree was.
	struct candidate_follow_facts
	{
		/// The draft is on GitHub (`draft_on_github`): its worktree is a pull
		/// request's.
		bool OnGitHub = false;
		/// The worktree read is the draft's own, on its branch, with one
		/// comparison base.
		bool SameWorktree = false;
		/// The worktree proposes something other than the latest capture: its
		/// head, the target's tip, the merge base, the selected working files
		/// or their bytes.
		bool Differs = false;
		/// Working files are still selected for the next capture. They are the
		/// author's explicit choice (RFC-BPR-0108 AC02), so the capture is too.
		bool WorkingSelected = false;
		/// A question is with an agent about the capture shown: it ends first.
		bool Engaged = false;
		/// The author pressed Refresh.
		bool Pressed = false;
	};

	/// \brief Decides whether a read of the worktree captures a successor.
	/// \details The author's own Refresh always captures what differs: it is
	/// RFC-BPR-0108's accepted refresh. Without a press, a pull request's
	/// worktree is followed while no working file is selected and no agent is
	/// answering about the capture, so a commit, a push or a fetch there is in
	/// the diff when it is next read. A local draft with no pull request keeps
	/// its capture until the author refreshes, as RFC-BPR-0108 says.
	[[nodiscard]] auto decide_candidate_follow(const candidate_follow_facts& aFacts) noexcept -> candidate_follow;

	// --- Which comparison the diff shows -------------------------------------------

	/// \brief Where Author's diff of a file comes from.
	enum class author_diff_source : std::uint8_t {
		/// The draft's captured comparison, from the draft store.
		captured,
		/// A comparison of the worktree: its right side is the file on disk.
		live,
	};
	[[nodiscard]] auto stable_name(author_diff_source aSource) noexcept -> std::string_view;

	/// \brief What is known when the diff viewer is given a comparison.
	struct author_diff_facts
	{
		/// This update is the drawer tab in front; otherwise Files or Search.
		bool ThisUpdateInFront = false;
		/// The worktree's host holds a file: its comparison and whether it
		/// is the file the draft has in front.
		std::optional<local_comparison> Live;
		bool                            SamePath = false;
		/// The draft is a pull request's worktree (`draft_on_github`).
		bool OnGitHub = false;
	};

	/// \brief Which comparison the viewer shows.
	///
	/// \details This update always shows the worktree's. Files shows the
	/// draft's captured comparison, except in a pull request's worktree: there
	/// the same file is shown against its merge base with the files on disk on
	/// the right, once the worktree's host has read it so. A pull request's
	/// worktree compares itself (RFC-BPR-0114 as amended 2026-12-08), so the
	/// diff and the Edit view, which reads the same file on disk, never show
	/// different contents for the after side, and a capture that cannot follow
	/// its worktree (a draft that already keeps the most captures it may) is
	/// not what the author is shown.
	[[nodiscard]] auto decide_author_diff(const author_diff_facts& aFacts) noexcept -> author_diff_source;

	// --- What needs the author over the diff ---------------------------------------

	/// \brief Which comparison is in front in Author.
	enum class author_source_view : std::uint8_t {
		/// The draft's captured comparison: the branch as captured against its
		/// merge base with the target. Files' comparison, and This update's
		/// while it lists no file.
		captured,
		/// This update's comparisons: the files on disk against the last
		/// commit, GitHub's head, or the merge base.
		uncommitted,
		not_pushed,
		whole_pull_request,
	};
	[[nodiscard]] auto stable_name(author_source_view aView) noexcept -> std::string_view;

	/// \brief Where a captured comparison stands against the branch.
	enum class author_source_capture : std::uint8_t {
		/// The capture is the branch as it was last read.
		current,
		/// An earlier capture, shown by the author's own choice in the menu.
		earlier,
		/// The worktree proposes something else now: the capture is behind it.
		behind,
		/// Behind, and the draft holds as many captures as it keeps.
		full,
	};
	[[nodiscard]] auto stable_name(author_source_capture aCapture) noexcept -> std::string_view;

	/// \brief [[BPR-2677]]. The one thing the notice over the diff says. A diff
	/// that is current says nothing: `none` shows no notice at all.
	enum class author_source_notice : std::uint8_t {
		none,
		/// The captured diff is behind the branch or the worktree; Refresh
		/// captures it.
		capture_behind,
		/// GitHub's branch has commits this one lacks; Fetch and Update
		/// brings them in where it can run.
		github_ahead,
		/// The branch and GitHub's each have commits the other lacks: the
		/// author merges by hand, and nothing is offered.
		diverged,
		/// The captured diff is behind and the draft cannot keep another.
		capture_full,
		/// The file in front has uncommitted changes the captured diff does
		/// not show.
		file_uncommitted,
	};
	[[nodiscard]] auto stable_name(author_source_notice aNotice) noexcept -> std::string_view;

	/// \brief The one action the notice offers.
	enum class author_source_offer : std::uint8_t {
		none,
		/// Read the worktree again and capture what it proposes.
		refresh,
		/// Fetch the pull request's head and fast-forward the branch
		/// ([[BPR-2633]]).
		fetch_and_update,
	};
	[[nodiscard]] auto stable_name(author_source_offer aOffer) noexcept -> std::string_view;

	/// \brief What the window knows when the notice is decided.
	struct author_source_facts
	{
		/// This update's comparison when its file is in front; none when the
		/// draft's captured comparison is.
		std::optional<local_comparison> Live;
		/// The capture shown and the latest, by ordinal, how many are kept
		/// and how many a draft keeps at most.
		std::uint64_t Shown   = 0U;
		std::uint64_t Latest  = 0U;
		std::size_t   Kept    = 0U;
		std::size_t   Ceiling = 0U;
		/// The shown capture's head.
		std::optional<git_commit_oid> CapturedHead;
		/// The branch's head as the worktree was last read.
		std::optional<git_commit_oid> Head;
		/// The worktree proposes something other than the latest capture.
		bool Differs = false;
		/// A read, a capture or a question is under way: the offered action
		/// waits for it.
		bool Busy = false;
		/// The branch against the pull request's head, or GitHub's branch.
		feedback_head Hosted;
		/// Fetch and Update can run in this worktree once nothing else does.
		bool UpdatePossible = false;
		/// The captured view only: the file in front has changes on disk that
		/// are not committed and that the capture does not hold, so the Edit
		/// view shows contents the diff does not.
		bool FileUncommitted = false;
		/// The Edit view is in front. It shows the file on disk, so nothing
		/// about a captured diff is said over it; what GitHub has still is.
		bool Editing = false;
	};

	/// \brief The decision: which comparison is in front, whether anything
	/// needs the author, and the one action that mends it.
	struct author_source
	{
		author_source_view View = author_source_view::captured;
		/// The branch head the right side stands at: the capture's, or the
		/// head the files on disk are over.
		std::optional<git_commit_oid> Right;
		/// The right side is the files on disk, not a capture.
		bool                  OnDisk  = false;
		author_source_capture Capture = author_source_capture::current;
		/// The branch's head as the worktree was last read.
		std::optional<git_commit_oid> Head;
		/// How many captures a draft keeps, for the notice that it is full.
		std::size_t   Ceiling = 0U;
		feedback_head Hosted;
		/// What the notice says; `none` shows nothing.
		author_source_notice Notice = author_source_notice::none;
		author_source_offer  Offer  = author_source_offer::none;
		/// The offered action can be pressed now: nothing else is running.
		bool OfferEnabled = false;

		/// \brief Something needs the author: the notice is shown.
		[[nodiscard]] auto attention() const noexcept -> bool { return Notice != author_source_notice::none; }
		auto               operator==(const author_source&) const -> bool = default;
	};
	[[nodiscard]] auto decide_author_source(const author_source_facts& aFacts) -> author_source;

	/// \brief The notice's words. All empty when nothing needs the author.
	/// \details [[BPR-2682]]. Card C's words exactly, as the owner chose
	/// them: a headline and a second line under it that names the commits
	/// short. This overrides [[BPR-2677]]'s rule that the row names no commit.
	struct author_source_words
	{
		/// What is wrong, as a person would say it, set bold: "This diff is
		/// behind your branch." No commit is named here.
		std::string Headline;
		/// The second line, set secondary under the headline: "This diff
		/// shows your branch at abc1234. It is now at def5678."
		std::string Line;
		/// The offered action's name; empty for none.
		std::string Offer;

		auto operator==(const author_source_words&) const -> bool = default;
	};
	[[nodiscard]] auto author_source_words_of(const author_source& aSource) -> author_source_words;

	/// \brief A commit as the notice's second line names it: its first seven
	/// hex digits.
	[[nodiscard]] auto short_commit_name(const git_commit_oid& aCommit) -> std::string;

	/// What the status line under Author's code may say of the worktree.
	enum class author_standing : std::uint8_t {
		/// Files are uncommitted or commits wait to be pushed: their counts.
		counts,
		/// Nothing is left to commit, push, capture or fetch.
		up_to_date,
		/// The capture or GitHub's head differs, which the notice over the code
		/// says; the status line claims nothing.
		silent,
	};

	[[nodiscard]] auto stable_name(author_standing aStanding) noexcept -> std::string_view;

	/// What the standing is decided from.
	struct author_standing_facts
	{
		std::size_t Uncommitted = 0U;
		std::size_t ToPush      = 0U;
		/// The head of the capture shown and the head last read from the
		/// worktree.
		std::optional<git_commit_oid> Captured;
		std::optional<git_commit_oid> Head;
		/// The draft's own read found the worktree differs from its capture.
		bool Differs = false;
		/// Where GitHub's head stands to the branch.
		feedback_head_state Hosted = feedback_head_state::unobserved;
	};

	/// "Up to date" is a claim about everything the author could be behind
	/// on: it is not made while the capture shown is behind its branch or
	/// GitHub's head is one the branch lacks.
	[[nodiscard]] auto decide_author_standing(const author_standing_facts& aFacts) noexcept -> author_standing;
} // namespace bpr::core

#endif // BPR_SRC_CORE_INCLUDE_BPR_CORE_AUTHOR_SOURCE_HPP
