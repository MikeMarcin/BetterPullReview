#ifndef BPR_SRC_CORE_INCLUDE_BPR_CORE_UNINTERESTING_UPDATES_HPP
#define BPR_SRC_CORE_INCLUDE_BPR_CORE_UNINTERESTING_UPDATES_HPP

/// \file
/// \brief RFC-BPR-0140 ([[BPR-2558]]). Which files of an update to a pull
/// request I reviewed are uninteresting, and why.
///
/// \details The update is the change from my returning point (the later of my
/// last review and my last Seen, RFC-BPR-0116) to the new head. For each file
/// the pull request changes at either end, the host reads the file's change as
/// the pull request shows it at each end: its bytes at that end's merge base
/// and at that end's head. The core decides each file from those bytes, my
/// diff options and three facts the host observed, with the review's own diff
/// engine. It reads no clock, sends no request and holds no Qt type: the same
/// two heads, base and options give the same answer for every file.

#include "bpr/core/diff_compute.hpp"
#include "bpr/core/diff_model.hpp"
#include "bpr/core/review_ledger.hpp"

#include <compare>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

namespace bpr::core {
	class diff_components;

	/// \brief An update that changes more files than this is not classified:
	/// every file is interesting.
	inline constexpr std::size_t maximum_update_files = 300U;

	/// \brief One file of an update, as the host read it.
	///
	/// \details `Earlier*` is the file's change at the returning point and
	/// `Current*` at the new head: its bytes at that end's merge base
	/// (`*Base`) and at that end's head (`*Head`), none where the file is
	/// absent on that side. `Unreadable` says a side could not be read (too
	/// large, or not fetched): such a file is interesting.
	struct update_file
	{
		std::string                Path;
		std::optional<std::string> EarlierBase;
		std::optional<std::string> EarlierHead;
		std::optional<std::string> CurrentBase;
		std::optional<std::string> CurrentHead;
		/// The pull request changes the file at the new head.
		bool InPullRequest = true;
		/// Set aside as generated at the new head, by RFC-BPR-0089's rule.
		bool Generated = false;
		/// Excluded by me.
		bool Excluded   = false;
		bool Unreadable = false;

		auto operator<=>(const update_file&) const = default;
	};

	/// \brief Everything one classification is decided from.
	struct update_observation
	{
		/// The returning point's material could be read: false after a
		/// rewritten branch whose earlier commits are gone.
		bool EarlierReadable = true;
		/// How many files the update changes, as the host's tree comparison
		/// counted them; past `maximum_update_files` the host need not read
		/// any.
		std::size_t  ChangedFiles = 0U;
		diff_options Options;
		/// The files the pull request changes at either end, in any order.
		std::vector<update_file> Files;

		auto operator<=>(const update_observation&) const = default;
	};

	/// \brief Whether the classification could be computed.
	enum class update_verdict : std::uint8_t {
		computed,
		/// The returning point's material cannot be read.
		earlier_unreadable,
		/// The update changes more than `maximum_update_files` files.
		too_many_files,
	};

	/// \brief Returns the stable name for the supplied value.
	[[nodiscard]] auto name(update_verdict aVerdict) noexcept -> std::string_view;

	/// \brief One file's decision: uninteresting for a reason, or interesting.
	struct update_file_decision
	{
		std::string Path;
		/// The update changed the file: one of its four sides differs.
		bool Changed = false;
		/// None: interesting.
		std::optional<uninteresting_reason> Uninteresting;

		auto operator<=>(const update_file_decision&) const = default;
	};

	/// \brief What one classification decided.
	struct update_classification
	{
		update_verdict Verdict = update_verdict::computed;
		/// Every observed file, sorted by path, unique. When the verdict is
		/// not `computed`, every file is interesting.
		std::vector<update_file_decision> Files;
		/// Files the update changed, and how many of them are interesting.
		std::size_t Changed     = 0U;
		std::size_t Interesting = 0U;

		/// \brief Every changed file is uninteresting and the classification
		/// was computed: the update may be marked Seen.
		[[nodiscard]] auto uninteresting() const noexcept -> bool
		{
			return Verdict == update_verdict::computed && Interesting == 0U;
		}

		auto operator<=>(const update_classification&) const = default;
	};

	/// \brief Whether one file shows the same change at both ends.
	///
	/// \details Under `aOptions`, the lines the change removes and adds, hunk
	/// by hunk and in order, compared as the options compare lines (whitespace
	/// the options ignore is ignored), positions aside: a merge of the base or
	/// a clean rebase that moved the code around the change keeps it. With
	/// whitespace compared exactly, a whitespace edit is a different change.
	/// A side that is not text is the same only when its bytes are. None when
	/// either comparison cannot be computed.
	[[nodiscard]] auto same_shown_change(const update_file& aFile, const diff_options& aOptions, diff_components& aComponents) -> std::optional<bool>;

	/// \brief Decides every file of an update.
	///
	/// \details A file is uninteresting for the first of the four reasons that
	/// holds (`uninteresting_reason`'s order); every other file is
	/// interesting, and so is every file when the returning point cannot be
	/// read or the update changes more than `maximum_update_files` files.
	/// Nothing is guessed. A file observed twice is decided once, by its first
	/// observation.
	[[nodiscard]] auto classify_update(const update_observation& aObservation, diff_components& aComponents) -> update_classification;
} // namespace bpr::core

#endif // BPR_SRC_CORE_INCLUDE_BPR_CORE_UNINTERESTING_UPDATES_HPP
