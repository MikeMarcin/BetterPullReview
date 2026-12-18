#include "bpr/core/feedback_fix_product.hpp"

#include <algorithm>

namespace bpr::core {
	namespace {
		[[nodiscard]] auto counted(const std::size_t aCount, const std::string_view aOne, const std::string_view aMany) -> std::string
		{
			return aCount == 1U ? std::string{ aOne } : std::to_string(aCount) + " " + std::string{ aMany };
		}

		[[nodiscard]] auto name_of(const std::span<const std::pair<std::string, std::string>> aNames, const std::string& aItem) -> const std::string&
		{
			const auto found = std::ranges::find(aNames, aItem, &std::pair<std::string, std::string>::first);
			return found == aNames.end() || found->second.empty() ? aItem : found->second;
		}

		/// A path as inline code, whatever it holds.
		[[nodiscard]] auto coded(const std::string& aPath) -> std::string { return aPath.find('`') == std::string::npos ? "`" + aPath + "`" : "`` " + aPath + " ``"; }
	} // namespace

	auto stable_name(const feedback_product_standing aStanding) noexcept -> std::string_view
	{
		switch (aStanding) {
		case feedback_product_standing::uncommitted: return "uncommitted";
		case feedback_product_standing::refs_moved:  return "refs_moved";
		case feedback_product_standing::no_change:   return "no_change";
		}
		return "no_change";
	}

	auto feedback_run_product_of(const feedback_product_facts& aFacts) -> feedback_run_product
	{
		auto product    = feedback_run_product{ };
		product.Failure = std::string{ aFacts.Failure };
		product.Account = std::string{ aFacts.Account };
		product.Refs.assign(aFacts.Refs.begin(), aFacts.Refs.end());
		for (const auto& change : aFacts.Changes) {
			(change.State == run_change_state::reverted ? product.Reverted : product.Files).push_back(change.Path);
		}
		product.Standing = !product.Refs.empty() ? feedback_product_standing::refs_moved : !product.Files.empty() ? feedback_product_standing::uncommitted
																												  : feedback_product_standing::no_change;
		if (aFacts.Record != nullptr) {
			for (const auto& item : aFacts.Record->Items) {
				if (item.Run == aFacts.Record->Run) {
					product.Items.push_back({ .Item = item.Item, .Outcome = item.Outcome, .Summary = item.Summary, .Files = item.Files });
				}
			}
		}
		return product;
	}

	auto feedback_kept_product_of(const feedback_fix_record& aRecord) -> feedback_run_product
	{
		auto product     = feedback_run_product{ };
		product.Files    = aRecord.Observed.Paths;
		product.Standing = product.Files.empty() ? feedback_product_standing::no_change : feedback_product_standing::uncommitted;
		for (const auto& item : aRecord.Items) {
			if (item.Run == aRecord.Run) {
				product.Items.push_back({ .Item = item.Item, .Outcome = item.Outcome, .Summary = item.Summary, .Files = item.Files });
			}
		}
		return product;
	}

	auto feedback_kept_headline(const feedback_run_product& aProduct) -> std::string
	{
		return aProduct.Files.empty() ? std::string{ "The last fix run changed no file and made no commit." } : "The last fix run changed " + counted(aProduct.Files.size(), "1 file", "files") + ".";
	}

	auto feedback_product_headline(const feedback_run_product& aProduct) -> std::string
	{
		const auto reverted = aProduct.Reverted.empty() ? std::string{ } : " " + counted(aProduct.Reverted.size(), "One file it changed was reverted.", "files it changed were reverted.");
		switch (aProduct.Standing) {
		case feedback_product_standing::no_change:
			return aProduct.Reverted.empty() ? "The run changed no file and made no commit." : "No change of the run is left: every file it changed was reverted. It made no commit.";
		case feedback_product_standing::uncommitted:
			return "The run changed " + counted(aProduct.Files.size(), "1 file", "files") + ". Nothing is committed: the changes wait in your worktree." + reverted;
		case feedback_product_standing::refs_moved:
			return (aProduct.Files.empty() ? std::string{ "The run left no uncommitted change, and a branch or tag moved while it ran." }
										   : "The run changed " + counted(aProduct.Files.size(), "1 file", "files") + ", and a branch or tag moved while it ran.")
				+ reverted;
		}
		return { };
	}

	auto feedback_product_item_words(const feedback_product_item& aItem, const std::string_view aAgent) -> std::string
	{
		const auto agent = aAgent.empty() ? std::string{ "The agent" } : std::string{ aAgent };
		switch (aItem.Outcome) {
		case feedback_fix_outcome::changed:      return aItem.Summary.empty() ? "changed. " + agent + " gave no account of it." : "changed. " + aItem.Summary;
		case feedback_fix_outcome::could_not:    return aItem.Summary.empty() ? "not fixed. " + agent + " gave no reason." : "not fixed. " + aItem.Summary;
		case feedback_fix_outcome::not_reported: return agent + " said nothing of this item.";
		}
		return { };
	}

	auto feedback_product_markdown(const feedback_run_product& aProduct, const std::span<const std::pair<std::string, std::string>> aNames, const std::string_view aAgent) -> std::string
	{
		auto text = "**What BetterPullReview found after the run**\n\n" + feedback_product_headline(aProduct) + "\n";
		if (!aProduct.Failure.empty()) {
			text += "\n" + aProduct.Failure + "\n";
		}
		if (!aProduct.Files.empty()) {
			text += "\n";
			for (const auto& path : aProduct.Files) {
				text += "- " + coded(path) + "\n";
			}
		}
		if (!aProduct.Refs.empty()) {
			text += "\n";
			for (const auto& line : aProduct.Refs) {
				text += "- " + line + "\n";
			}
		}
		if (!aProduct.Items.empty()) {
			text += "\n**Each item**\n\n";
			for (const auto& item : aProduct.Items) {
				text += "- " + name_of(aNames, item.Item) + ": " + feedback_product_item_words(item, aAgent) + "\n";
			}
		}
		while (!text.empty() && text.back() == '\n') {
			text.pop_back();
		}
		return text;
	}

	auto stable_name(const feedback_recovery_step aStep) noexcept -> std::string_view
	{
		switch (aStep) {
		case feedback_recovery_step::none:             return "none";
		case feedback_recovery_step::fetch_and_update: return "fetch_and_update";
		case feedback_recovery_step::merge_by_hand:    return "merge_by_hand";
		}
		return "none";
	}

	auto decide_feedback_recovery(const feedback_head& aHead, const bool aAuthorGit, const bool aBusy) noexcept -> feedback_recovery
	{
		auto recovery = feedback_recovery{ };
		switch (aHead.State) {
		case feedback_head_state::unobserved:
		case feedback_head_state::same:
		case feedback_head_state::ahead:        return recovery;
		case feedback_head_state::behind:
		case feedback_head_state::head_missing: recovery.Step = feedback_recovery_step::fetch_and_update; break;
		case feedback_head_state::diverged:     recovery.Step = feedback_recovery_step::merge_by_hand; break;
		}
		recovery.BlocksRun = true;
		recovery.Offered   = recovery.Step == feedback_recovery_step::fetch_and_update && aAuthorGit && !aBusy;
		return recovery;
	}

	auto feedback_recovery_words(const feedback_recovery& aRecovery) -> std::string
	{
		if (!aRecovery.BlocksRun) {
			return { };
		}
		switch (aRecovery.Step) {
		case feedback_recovery_step::none: break;
		case feedback_recovery_step::fetch_and_update:
			return "The pull request has commits your branch does not, so what a run changed here could not be pushed. Fetch and Update first; then the agent works on the pull request as it is now.";
		case feedback_recovery_step::merge_by_hand:
			return "Your branch and the pull request each have commits the other lacks, so what a run changed here could not be pushed. Merge the pull request's branch into yours in your "
				   "worktree (nothing here forces or rewrites either), then Check Again.";
		}
		return { };
	}

	auto feedback_behind_words(const std::string_view aAgainst) -> std::string
	{
		const auto against = aAgainst.empty() ? std::string{ "GitHub's branch" } : std::string{ aAgainst };
		return against + " has commits this branch does not, so Push is not offered until they are in it. Bring them in first: Fetch and Update in the Feedback report where it is offered, or "
						 "pull in your worktree. Nothing was sent; nothing is forced.";
	}
} // namespace bpr::core
