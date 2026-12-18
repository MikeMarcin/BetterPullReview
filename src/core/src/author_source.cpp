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

		[[nodiscard]] auto target_named(const std::string& aTarget) -> std::string
		{
			return aTarget.empty() ? std::string{ "the target" } : aTarget;
		}

		[[nodiscard]] auto compares_words(const author_source& aSource) -> std::string
		{
			switch (aSource.View) {
			case author_source_view::captured: {
				auto right = "Local branch at " + named(aSource.Right);
				if (aSource.Working > 0U) {
					right += " with " + counted(aSource.Working, "uncommitted file", "uncommitted files");
				}
				return right + " against its merge base with " + target_named(aSource.Target) + ", " + named(aSource.Left) + ".";
			}
			case author_source_view::uncommitted: return "Files on disk against the last commit, " + named(aSource.Left) + ".";
			case author_source_view::not_pushed:  return "Files on disk against GitHub head " + named(aSource.Left) + ".";
			case author_source_view::whole_pull_request:
				return "Files on disk, over local branch " + named(aSource.Right) + ", against its merge base with " + target_named(aSource.Target) + ", " + named(aSource.Left) + ".";
			}
			return { };
		}

		[[nodiscard]] auto capture_words(const author_source& aSource) -> std::string
		{
			switch (aSource.Capture) {
			case author_source_capture::current: return { };
			case author_source_capture::earlier:
				return "This is capture " + std::to_string(aSource.Shown) + " of " + std::to_string(aSource.Kept) + ", not the latest.";
			case author_source_capture::behind:
				if (aSource.Head && aSource.Right && *aSource.Head != *aSource.Right) {
					return "The local branch has moved to " + short_commit_name(*aSource.Head) + " since this was captured.";
				}
				return "The worktree has changed since this was captured.";
			case author_source_capture::full:
				return "The worktree has changed since this was captured, and this draft already keeps " + counted(aSource.Ceiling, "capture", "captures")
					+ ", the most it holds, so it cannot take another.";
			}
			return { };
		}

		[[nodiscard]] auto hosted_words(const author_source& aSource) -> std::string
		{
			const auto& hosted = aSource.Hosted;
			if (aSource.HostedMissing) {
				return "The branch is not on GitHub.";
			}
			if (!hosted.PullRequest) {
				return { };
			}
			const auto head = "GitHub head " + short_commit_name(*hosted.PullRequest);
			switch (hosted.State) {
			case feedback_head_state::unobserved: return { };
			case feedback_head_state::same:       return head + " is the same commit.";
			case feedback_head_state::ahead:
				return hosted.Ahead > 0U ? head + " lacks " + counted(hosted.Ahead, "commit", "commits") + " of this branch: not pushed yet." : head + " lacks commits of this branch: not pushed yet.";
			case feedback_head_state::behind:
				return hosted.Behind > 0U ? head + " has " + counted(hosted.Behind, "commit", "commits") + " this branch lacks." : head + " has commits this branch lacks.";
			case feedback_head_state::diverged:     return head + " and this branch each have commits the other lacks.";
			case feedback_head_state::head_missing: return head + " is not in this worktree yet.";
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
		auto source          = author_source{ };
		source.Target        = aFacts.Target;
		source.Hosted        = aFacts.Hosted;
		source.HostedMissing = aFacts.HostedMissing;
		source.Shown         = aFacts.Shown;
		source.Kept          = aFacts.Kept;
		source.Ceiling       = aFacts.Ceiling;
		if (aFacts.Live) {
			// This update's comparisons read the files on disk every time
			// they are shown: nothing of them is behind the worktree.
			source.OnDisk = true;
			source.Left   = aFacts.LiveLeft;
			source.Right  = aFacts.Head;
			switch (*aFacts.Live) {
			case local_comparison::uncommitted:        source.View = author_source_view::uncommitted; break;
			case local_comparison::not_pushed:         source.View = author_source_view::not_pushed; break;
			case local_comparison::whole_pull_request: source.View = author_source_view::whole_pull_request; break;
			}
		} else {
			source.View            = author_source_view::captured;
			source.Left            = aFacts.CapturedBase;
			source.Right           = aFacts.CapturedHead;
			source.Working         = aFacts.CapturedWorking;
			source.FileUncommitted = aFacts.FileUncommitted;
			const auto moved       = aFacts.Head && aFacts.CapturedHead && *aFacts.Head != *aFacts.CapturedHead;
			if (aFacts.Shown != aFacts.Latest) {
				source.Capture = author_source_capture::earlier;
			} else if (aFacts.Differs || moved) {
				source.Capture = aFacts.Ceiling != 0U && aFacts.Kept >= aFacts.Ceiling ? author_source_capture::full : author_source_capture::behind;
				source.Head    = aFacts.Head;
			}
		}
		const auto hostedAhead = aFacts.Hosted.State == feedback_head_state::behind || aFacts.Hosted.State == feedback_head_state::head_missing;
		// The diff's own truth first: a capture behind its worktree is
		// refreshed before anything is fetched over it.
		if (source.Capture == author_source_capture::behind && !aFacts.Busy) {
			source.Offer = author_source_offer::refresh;
		} else if (hostedAhead && aFacts.UpdateOffered && !aFacts.Busy) {
			source.Offer = author_source_offer::fetch_and_update;
		}
		source.Attention = source.Capture == author_source_capture::behind || source.Capture == author_source_capture::full || source.FileUncommitted || aFacts.Hosted.recovery();
		return source;
	}

	auto author_source_words_of(const author_source& aSource) -> author_source_words
	{
		auto words     = author_source_words{ .Compares = compares_words(aSource) };
		words.Standing = capture_words(aSource);
		if (aSource.FileUncommitted) {
			words.Standing += std::string{ words.Standing.empty() ? "" : " " } + "This file has uncommitted changes on disk that this comparison does not show; Edit shows them.";
		}
		if (const auto hosted = hosted_words(aSource); !hosted.empty()) {
			words.Standing += (words.Standing.empty() ? "" : " ") + hosted;
		}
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
