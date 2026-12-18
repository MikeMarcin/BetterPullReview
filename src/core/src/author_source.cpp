#include "bpr/core/author_source.hpp"

namespace bpr::core {
	namespace {
		[[nodiscard]] auto named(const std::optional<git_commit_oid>& aCommit) -> std::string
		{
			return aCommit ? short_commit_name(*aCommit) : std::string{ "a commit not read" };
		}

		[[nodiscard]] auto counted(const std::uint64_t aCount, const std::string_view aOne, const std::string_view aMany) -> std::string
		{
			return std::to_string(aCount) + " " + std::string{ aCount == 1U ? aOne : aMany };
		}

		/// The branch's head is another commit than the capture's.
		[[nodiscard]] auto head_moved(const author_source& aSource) noexcept -> bool
		{
			return aSource.Head && aSource.Right && *aSource.Head != *aSource.Right;
		}

		/// "your branch" where a commit moved it, "your worktree" where the
		/// target, the merge base or a selected working file did.
		[[nodiscard]] auto behind_words(const author_source& aSource) -> std::string
		{
			return head_moved(aSource) ? "This diff is behind your branch." : "This diff is behind your worktree.";
		}

		/// The second sentence of a capture behind: what moved since it was
		/// captured, in words. The commits stay in the detail.
		[[nodiscard]] auto moved_words(const author_source& aSource) -> std::string
		{
			return head_moved(aSource) ? "Your branch has moved since this diff was captured." : "Your worktree has changed since this diff was captured.";
		}

		[[nodiscard]] auto notice_words(const author_source& aSource) -> std::string
		{
			switch (aSource.Notice) {
			case author_source_notice::none:           return { };
			case author_source_notice::capture_behind: return behind_words(aSource) + " " + moved_words(aSource);
			case author_source_notice::github_ahead:
				return (aSource.Hosted.Behind > 0U ? "GitHub has " + counted(aSource.Hosted.Behind, "commit", "commits") + " your branch does not." : std::string{ "GitHub has commits your branch does not." })
					+ " Your branch is behind GitHub's.";
			case author_source_notice::diverged: return "Your branch and GitHub each have commits the other lacks. Merge GitHub's branch into yours in your worktree.";
			case author_source_notice::capture_full:
				return behind_words(aSource) + " This draft keeps " + counted(aSource.Ceiling, "capture", "captures") + " at most, so it cannot be refreshed.";
			case author_source_notice::file_uncommitted: return "This file has uncommitted changes that this diff does not show. Edit shows them.";
			}
			return { };
		}

		[[nodiscard]] auto detail_words(const author_source& aSource) -> std::string
		{
			switch (aSource.Notice) {
			case author_source_notice::none: return { };
			case author_source_notice::capture_behind:
			case author_source_notice::capture_full:
				return "This diff shows your branch at " + named(aSource.Right) + "."
					+ (head_moved(aSource) ? " It is now at " + short_commit_name(*aSource.Head) + "." : " Your worktree has changed since it was captured.");
			case author_source_notice::github_ahead:
			case author_source_notice::diverged:         return "Your branch is at " + named(aSource.Hosted.Local) + ". GitHub's is at " + named(aSource.Hosted.PullRequest) + ".";
			case author_source_notice::file_uncommitted: return "This diff shows your branch at " + named(aSource.Right) + ", as it was captured.";
			}
			return { };
		}
	} // namespace

	auto stable_name(const candidate_follow aFollow) noexcept -> std::string_view
	{
		switch (aFollow) {
		case candidate_follow::none:    return "none";
		case candidate_follow::offer:   return "offer";
		case candidate_follow::capture: return "capture";
		}
		return "none";
	}

	auto decide_candidate_follow(const candidate_follow_facts& aFacts) noexcept -> candidate_follow
	{
		if (!aFacts.SameWorktree || !aFacts.Differs) {
			return candidate_follow::none;
		}
		if (aFacts.Pressed) {
			return candidate_follow::capture;
		}
		if (aFacts.Engaged || aFacts.WorkingSelected || !aFacts.OnGitHub) {
			return candidate_follow::offer;
		}
		return candidate_follow::capture;
	}

	auto stable_name(const author_diff_source aSource) noexcept -> std::string_view
	{
		switch (aSource) {
		case author_diff_source::captured: return "captured";
		case author_diff_source::live:     return "live";
		}
		return "captured";
	}

	auto decide_author_diff(const author_diff_facts& aFacts) noexcept -> author_diff_source
	{
		if (!aFacts.Live) {
			return author_diff_source::captured;
		}
		if (aFacts.ThisUpdateInFront) {
			return author_diff_source::live;
		}
		return aFacts.OnGitHub && aFacts.SamePath && *aFacts.Live == local_comparison::whole_pull_request ? author_diff_source::live : author_diff_source::captured;
	}

	auto stable_name(const author_standing aStanding) noexcept -> std::string_view
	{
		switch (aStanding) {
		case author_standing::counts:     return "counts";
		case author_standing::up_to_date: return "up_to_date";
		case author_standing::silent:     return "silent";
		}
		return "silent";
	}

	auto decide_author_standing(const author_standing_facts& aFacts) noexcept -> author_standing
	{
		if (aFacts.Uncommitted > 0U || aFacts.ToPush > 0U) {
			return author_standing::counts;
		}
		const auto moved   = aFacts.Captured && aFacts.Head && *aFacts.Captured != *aFacts.Head;
		const auto lacking = aFacts.Hosted == feedback_head_state::behind || aFacts.Hosted == feedback_head_state::diverged || aFacts.Hosted == feedback_head_state::head_missing;
		return moved || aFacts.Differs || lacking ? author_standing::silent : author_standing::up_to_date;
	}

	auto stable_name(const author_source_view aView) noexcept -> std::string_view
	{
		switch (aView) {
		case author_source_view::captured:           return "captured";
		case author_source_view::uncommitted:        return "uncommitted";
		case author_source_view::not_pushed:         return "not_pushed";
		case author_source_view::whole_pull_request: return "whole_pull_request";
		}
		return "captured";
	}

	auto stable_name(const author_source_capture aCapture) noexcept -> std::string_view
	{
		switch (aCapture) {
		case author_source_capture::current: return "current";
		case author_source_capture::earlier: return "earlier";
		case author_source_capture::behind:  return "behind";
		case author_source_capture::full:    return "full";
		}
		return "current";
	}

	auto stable_name(const author_source_notice aNotice) noexcept -> std::string_view
	{
		switch (aNotice) {
		case author_source_notice::none:             return "none";
		case author_source_notice::capture_behind:   return "capture_behind";
		case author_source_notice::github_ahead:     return "github_ahead";
		case author_source_notice::diverged:         return "diverged";
		case author_source_notice::capture_full:     return "capture_full";
		case author_source_notice::file_uncommitted: return "file_uncommitted";
		}
		return "none";
	}

	auto stable_name(const author_source_offer aOffer) noexcept -> std::string_view
	{
		switch (aOffer) {
		case author_source_offer::none:             return "none";
		case author_source_offer::refresh:          return "refresh";
		case author_source_offer::fetch_and_update: return "fetch_and_update";
		}
		return "none";
	}

	auto decide_author_source(const author_source_facts& aFacts) -> author_source
	{
		auto source      = author_source{ };
		source.Hosted    = aFacts.Hosted;
		source.Head      = aFacts.Head;
		source.Ceiling   = aFacts.Ceiling;
		auto uncommitted = false;
		if (aFacts.Live) {
			// This update's comparisons read the files on disk every time
			// they are shown: nothing of them is behind the worktree.
			source.OnDisk = true;
			source.Right  = aFacts.Head;
			switch (*aFacts.Live) {
			case local_comparison::uncommitted:        source.View = author_source_view::uncommitted; break;
			case local_comparison::not_pushed:         source.View = author_source_view::not_pushed; break;
			case local_comparison::whole_pull_request: source.View = author_source_view::whole_pull_request; break;
			}
		} else {
			source.View      = author_source_view::captured;
			source.Right     = aFacts.CapturedHead;
			uncommitted      = aFacts.FileUncommitted;
			const auto moved = aFacts.Head && aFacts.CapturedHead && *aFacts.Head != *aFacts.CapturedHead;
			if (aFacts.Shown != aFacts.Latest) {
				// The author's own choice in the menu, which names it.
				source.Capture = author_source_capture::earlier;
			} else if (aFacts.Differs || moved) {
				source.Capture = aFacts.Ceiling != 0U && aFacts.Kept >= aFacts.Ceiling ? author_source_capture::full : author_source_capture::behind;
			}
		}
		// One notice, the one the author can act on first. The diff's own
		// truth leads: a capture behind its worktree is refreshed before
		// anything is fetched over it. A full draft has no action, so what
		// GitHub has is said before it.
		const auto hostedAhead = aFacts.Hosted.State == feedback_head_state::behind || aFacts.Hosted.State == feedback_head_state::head_missing;
		// The Edit view shows the file on disk: a captured diff is not in
		// front, so nothing is said of it there.
		const auto diff = !aFacts.Editing;
		if (diff && source.Capture == author_source_capture::behind) {
			source.Notice = author_source_notice::capture_behind;
			source.Offer  = author_source_offer::refresh;
		} else if (hostedAhead) {
			source.Notice = author_source_notice::github_ahead;
			source.Offer  = aFacts.UpdatePossible ? author_source_offer::fetch_and_update : author_source_offer::none;
		} else if (aFacts.Hosted.State == feedback_head_state::diverged) {
			source.Notice = author_source_notice::diverged;
		} else if (diff && source.Capture == author_source_capture::full) {
			source.Notice = author_source_notice::capture_full;
		} else if (diff && uncommitted) {
			source.Notice = author_source_notice::file_uncommitted;
		}
		// The action stays where it is while something runs, and waits.
		source.OfferEnabled = source.Offer != author_source_offer::none && !aFacts.Busy;
		return source;
	}

	auto author_source_words_of(const author_source& aSource) -> author_source_words
	{
		auto words = author_source_words{ .Notice = notice_words(aSource), .Detail = detail_words(aSource) };
		switch (aSource.Offer) {
		case author_source_offer::none:             break;
		case author_source_offer::refresh:          words.Offer = "Refresh"; break;
		case author_source_offer::fetch_and_update: words.Offer = "Fetch and Update"; break;
		}
		return words;
	}

	auto short_commit_name(const git_commit_oid& aCommit) -> std::string
	{
		return std::string{ canonical_hex(aCommit).view().substr(0U, 7U) };
	}
} // namespace bpr::core
