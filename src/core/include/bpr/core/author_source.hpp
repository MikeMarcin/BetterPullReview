#ifndef BPR_SRC_CORE_INCLUDE_BPR_CORE_AUTHOR_SOURCE_HPP
#define BPR_SRC_CORE_INCLUDE_BPR_CORE_AUTHOR_SOURCE_HPP

/// \file
/// \brief [[BPR-2674]]. What Author's diff compares, said over the diff, and
/// whether a draft's captured comparison follows its worktree.
/// \details The owner, 2026-12-18, in Author on their own pull request's
/// worktree: "I am currently looking at the diff of a file and it doesn't
/// match what's on GitHub. It matches an earlier commit and refreshing
/// doesn't seem to update what I'm seeing in the app." The file's Edit view
/// showed the commit they had just pushed from that worktree. The diff was
/// the draft's captured candidate (RFC-BPR-0108): a comparison kept in the
/// profile's store, which only the candidate menu's Refresh replaced. The
/// window's Refresh read GitHub and never the worktree, a commit captured
/// nothing, and nothing on the diff said which commit it showed.
///
/// Two decisions answer it. `decide_candidate_follow`: a read of the worktree
/// captures a successor without a press where the draft is a pull request's
/// worktree (RFC-BPR-0113's amendment: "In a pull request opened by its
/// author there is no candidate, and a save is simply a worktree change"),
/// and on the author's Refresh anywhere. `decide_author_source`: the line
/// over the diff names both sides by commit, says where GitHub's head is, and
/// offers Refresh or Fetch and Update when they differ.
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

	// --- What the diff compares ---------------------------------------------------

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

	/// \brief The one action the line offers.
	enum class author_source_offer : std::uint8_t {
		none,
		/// Read the worktree again and capture what it proposes.
		refresh,
		/// Fetch the pull request's head and fast-forward the branch
		/// ([[BPR-2633]]).
		fetch_and_update,
	};
	[[nodiscard]] auto stable_name(author_source_offer aOffer) noexcept -> std::string_view;

	/// \brief What the window knows when it words the line.
	struct author_source_facts
	{
		/// This update's comparison when its file is in front; none when the
		/// draft's captured comparison is.
		std::optional<local_comparison> Live;
		/// The commit on the left of This update's file; none for a side that
		/// could not be read.
		std::optional<git_commit_oid> LiveLeft;
		/// The capture shown and the latest, by ordinal, and how many are kept.
		std::uint64_t Shown   = 0U;
		std::uint64_t Latest  = 0U;
		std::size_t   Kept    = 0U;
		std::size_t   Ceiling = 0U;
		/// The shown capture's head and merge base, and its working files.
		std::optional<git_commit_oid> CapturedHead;
		std::optional<git_commit_oid> CapturedBase;
		std::size_t                   CapturedWorking = 0U;
		/// The target branch's name ("main").
		std::string Target;
		/// The branch's head as the worktree was last read.
		std::optional<git_commit_oid> Head;
		/// The worktree proposes something other than the latest capture.
		bool Differs = false;
		/// A read, a capture or a question is under way: nothing is offered.
		bool Busy = false;
		/// The branch against the pull request's head, or GitHub's branch.
		feedback_head Hosted;
		/// GitHub was asked and has no such branch.
		bool HostedMissing = false;
		/// Fetch and Update can run here now.
		bool UpdateOffered = false;
		/// The captured view only: the file in front has changes on disk that
		/// are not committed and that the capture does not hold, so the Edit
		/// view shows contents the diff does not.
		bool FileUncommitted = false;
	};

	/// \brief The line's decision: both sides by commit, where GitHub is, and
	/// what is offered.
	struct author_source
	{
		author_source_view View = author_source_view::captured;
		/// The left side's commit: the merge base, the last commit or
		/// GitHub's head.
		std::optional<git_commit_oid> Left;
		/// The branch head the right side stands at: the capture's, or the
		/// head the files on disk are over.
		std::optional<git_commit_oid> Right;
		/// The right side is the files on disk, not a capture.
		bool OnDisk = false;
		/// Working files a capture holds beside its head.
		std::size_t           Working = 0U;
		std::string           Target;
		author_source_capture Capture = author_source_capture::current;
		/// The branch's head now, when the capture is not at it.
		std::optional<git_commit_oid> Head;
		std::uint64_t                 Shown   = 0U;
		std::size_t                   Kept    = 0U;
		std::size_t                   Ceiling = 0U;
		feedback_head                 Hosted;
		bool                          HostedMissing = false;
		author_source_offer           Offer         = author_source_offer::none;
		/// The captured view: the file in front has uncommitted changes on
		/// disk that this comparison does not show.
		bool FileUncommitted = false;
		/// Something differs that the author acts on: the line is not quiet.
		bool Attention = false;

		auto operator==(const author_source&) const -> bool = default;
	};
	[[nodiscard]] auto decide_author_source(const author_source_facts& aFacts) -> author_source;

	/// \brief The line's sentences.
	struct author_source_words
	{
		/// What the diff compares: "Local branch at abc1234 against its merge
		/// base with main, 9f8e7d6."
		std::string Compares;
		/// Where the capture and GitHub stand: "GitHub head def5678 has 2
		/// commits this branch lacks." Empty when nothing is known.
		std::string Standing;
		/// The offered action's name; empty for none.
		std::string Offer;

		auto operator==(const author_source_words&) const -> bool = default;
	};
	[[nodiscard]] auto author_source_words_of(const author_source& aSource) -> author_source_words;

	/// \brief A commit as the line names it: its first seven hex digits.
	[[nodiscard]] auto short_commit_name(const git_commit_oid& aCommit) -> std::string;

	/// What the status line under Author's code may say of the worktree.
	enum class author_standing : std::uint8_t {
		/// Files are uncommitted or commits wait to be pushed: their counts.
		counts,
		/// Nothing is left to commit, push, capture or fetch.
		up_to_date,
		/// The capture or GitHub's head differs, which the line over the code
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
