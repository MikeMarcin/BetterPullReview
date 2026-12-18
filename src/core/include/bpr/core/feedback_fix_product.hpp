#ifndef BPR_SRC_CORE_INCLUDE_BPR_CORE_FEEDBACK_FIX_PRODUCT_HPP
#define BPR_SRC_CORE_INCLUDE_BPR_CORE_FEEDBACK_FIX_PRODUCT_HPP

#include "bpr/core/address_feedback.hpp"
#include "bpr/core/feedback_evaluation_record.hpp"
#include "bpr/core/local_draft_change_run.hpp"

#include <cstdint>
#include <span>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

/// \file
/// \brief [[BPR-2664]]. What a feedback fix run left, said whole: which
/// files it changed, whether it moved a branch, what came of each item, and
/// plainly when it changed nothing. And what stands between the author's
/// branch and a push when the pull request has commits it lacks.
///
/// \details The owner, 2026-12-17, after a fix run on a branch GitHub was
/// ahead of: "I have no idea what it was trying to push or what it changed I
/// never got to see any work product of addressing the feedback to fix.
/// Nothing is in this update or chat or the feedback report tab just a black
/// hole of visibility." The run had changed nothing, nothing was pushed, and
/// the one line on screen was This update's standing "Push refused". The
/// report and the run's session now say what the run came to
/// (`feedback_run_product_of`) before anything about a push, and a branch
/// behind its pull request is brought up to it before a run starts
/// (`decide_feedback_recovery`). Nothing here reads a file, runs Git or keeps
/// state. Pure.
namespace bpr::core {
	/// \brief How a fix run's work stands in the worktree once the run ended.
	enum class feedback_product_standing : std::uint8_t {
		/// Files changed and nothing was committed: they wait in the worktree.
		uncommitted,
		/// A branch or tag moved during the run (the run committed, though it
		/// is told not to); files may wait uncommitted as well.
		refs_moved,
		/// No file changed and no branch or tag moved.
		no_change,
	};
	[[nodiscard]] auto stable_name(feedback_product_standing aStanding) noexcept -> std::string_view;

	/// \brief What the run came to for one item it was asked to fix.
	struct feedback_product_item
	{
		std::string          Item;
		feedback_fix_outcome Outcome = feedback_fix_outcome::not_reported;
		/// The agent's words: what it did, or why it could not.
		std::string              Summary;
		std::vector<std::string> Files;

		auto operator==(const feedback_product_item&) const -> bool = default;
	};

	/// \brief What the product is read from: what the host observed after the
	/// run and what the draft keeps of the agent's report.
	struct feedback_product_facts
	{
		/// The files the host found changed, each kept or reverted since.
		std::span<const run_change> Changes;
		/// What moved among branches and tags during the run, as lines.
		std::span<const std::string> Refs;
		/// Why the run fell short, in the host's words; empty for none.
		std::string_view Failure;
		/// The agent's own account, without its report block.
		std::string_view Account;
		/// The report the draft keeps; null before any run reported.
		const feedback_fix_record* Record = nullptr;
	};

	/// \brief A fix run's work product.
	struct feedback_run_product
	{
		feedback_product_standing Standing = feedback_product_standing::no_change;
		/// The files changed and not reverted, in the host's order.
		std::vector<std::string> Files;
		/// The files changed and then reverted.
		std::vector<std::string> Reverted;
		std::vector<std::string> Refs;
		/// The items of the record's latest run, in the record's order.
		std::vector<feedback_product_item> Items;
		std::string                        Failure;
		std::string                        Account;

		/// Nothing was changed: no file stands changed and no branch moved.
		[[nodiscard]] auto nothing() const noexcept -> bool { return Standing == feedback_product_standing::no_change; }
		auto               operator==(const feedback_run_product&) const -> bool = default;
	};
	[[nodiscard]] auto feedback_run_product_of(const feedback_product_facts& aFacts) -> feedback_run_product;

	/// \brief The product in one sentence: "The run changed no file and made
	/// no commit.", "The run changed 2 files. Nothing is committed.", or that
	/// a branch moved during it.
	[[nodiscard]] auto feedback_product_headline(const feedback_run_product& aProduct) -> std::string;
	/// \brief What the draft keeps of its latest fix run, once the host no
	/// longer holds the run (the draft was opened again, the app restarted):
	/// each item of that run and the files found changed after it. The
	/// outcome is not lost with the run's card.
	[[nodiscard]] auto feedback_kept_product_of(const feedback_fix_record& aRecord) -> feedback_run_product;
	/// \brief The kept product's sentence: of the last run, in the past,
	/// claiming nothing about what the worktree holds now.
	[[nodiscard]] auto feedback_kept_headline(const feedback_run_product& aProduct) -> std::string;
	/// \brief What one item came to, after its name: "changed. <what>",
	/// "not fixed. <why>", or that `aAgent` said nothing of it.
	[[nodiscard]] auto feedback_product_item_words(const feedback_product_item& aItem, std::string_view aAgent) -> std::string;
	/// \brief The product as Markdown, read under the agent's account in the
	/// run's session turn: the headline, the files, what moved, and each item
	/// by the name `aNames` gives its id (the id where it gives none).
	[[nodiscard]] auto feedback_product_markdown(const feedback_run_product& aProduct, std::span<const std::pair<std::string, std::string>> aNames, std::string_view aAgent) -> std::string;

	// --- A branch its pull request is ahead of ----------------------------------------

	/// \brief What can be done about a branch that cannot answer its pull
	/// request as it stands.
	enum class feedback_recovery_step : std::uint8_t {
		/// Nothing to recover: at or ahead of the pull request, or not read.
		none,
		/// Fetch and Update can bring the pull request's commits in: the
		/// branch only lacks them ([[BPR-2633]]'s fetch and fast-forward).
		fetch_and_update,
		/// Each has commits the other lacks: no fast-forward exists, and
		/// nothing is forced. The author merges in their own Git.
		merge_by_hand,
	};
	[[nodiscard]] auto stable_name(feedback_recovery_step aStep) noexcept -> std::string_view;

	struct feedback_recovery
	{
		feedback_recovery_step Step = feedback_recovery_step::none;
		/// Fetch and Update is offered now: the step is it, the author's own
		/// Git runs here and nothing else is running.
		bool Offered = false;
		/// A fix run does not start until the branch is recovered, so no run
		/// ends on a branch that cannot be pushed.
		bool BlocksRun = false;

		auto operator==(const feedback_recovery&) const -> bool = default;
	};
	/// \brief The recovery for `aHead`. `aAuthorGit`: the author's own Git can
	/// run here. `aBusy`: a run, a question or an update is going.
	[[nodiscard]] auto decide_feedback_recovery(const feedback_head& aHead, bool aAuthorGit, bool aBusy) noexcept -> feedback_recovery;
	/// \brief Why a fix run does not start, and what to do: empty unless
	/// `BlocksRun`.
	[[nodiscard]] auto feedback_recovery_words(const feedback_recovery& aRecovery) -> std::string;
	/// \brief What stands where a push cannot go because the pull request has
	/// commits the branch lacks: said as the branch's standing and what
	/// brings them in, never as a push that was refused when none was tried.
	[[nodiscard]] auto feedback_behind_words(std::string_view aAgainst) -> std::string;
} // namespace bpr::core

#endif // BPR_SRC_CORE_INCLUDE_BPR_CORE_FEEDBACK_FIX_PRODUCT_HPP
