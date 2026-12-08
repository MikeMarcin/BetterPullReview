#ifndef BPR_SRC_CORE_INCLUDE_BPR_CORE_CHECK_FAILURE_HPP
#define BPR_SRC_CORE_INCLUDE_BPR_CORE_CHECK_FAILURE_HPP

#include <compare>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

/// \file
/// \brief RFC-BPR-0119 ([[BPR-2080]]). Asking the agent why a check failed:
/// what one question carries about the checks it names, the chip's state as
/// the pull request moves, and the provider's text as quoted data.
///
/// \details Everything here is BetterPullReview's own read of the checks:
/// the name, the producer, the conclusion, the provider's summary, the
/// details address and the commit it ran on. No log is downloaded and no
/// credential is named; whether the agent reads the log is a matter of its
/// own GitHub access. Pure values and decisions.
namespace bpr::core {
	/// \brief The most checks one question names; the rest are counted.
	inline constexpr std::size_t maximum_check_failures = 8U;
	/// \brief The longest check name, producer and conclusion kept, in bytes.
	inline constexpr std::size_t maximum_check_name_bytes       = 256U;
	inline constexpr std::size_t maximum_check_producer_bytes   = 256U;
	inline constexpr std::size_t maximum_check_conclusion_bytes = 64U;
	/// \brief The longest provider summary kept, before quoting, in bytes.
	inline constexpr std::size_t maximum_check_summary_bytes = 8U * 1024U;
	/// \brief The longest details address kept; a longer one is dropped.
	inline constexpr std::size_t maximum_check_details_bytes = 2048U;

	/// \brief One check as the window read it, before its bounds.
	struct check_failure_input
	{
		std::string Name;
		/// The app or context that reported it; empty when unknown.
		std::string Producer;
		/// How it ended, in the words the Overview shows ("Failed",
		/// "Timed out", "Cancelled", "Action required", "Error").
		std::string Conclusion;
		/// The provider's own summary or description; untrusted.
		std::string Summary;
		/// The details address the provider supplied; empty when none.
		std::string DetailsUrl;
		/// The full commit ID it ran on; empty when the read does not name it.
		std::string Commit;

		auto operator<=>(const check_failure_input&) const = default;
	};

	/// \brief One check within its bounds.
	struct check_failure
	{
		std::string Name;
		std::string Producer;
		std::string Conclusion;
		/// The provider's summary, quoted (`quote_provider_text`).
		std::string Summary;
		/// The summary was cut to `maximum_check_summary_bytes`.
		bool        SummaryCut = false;
		std::string DetailsUrl;
		std::string Commit;

		auto operator<=>(const check_failure&) const = default;
	};

	/// \brief What one check question carries up front.
	struct supplement_check_failure
	{
		/// In the order asked: the chip's one check, or the failed checks of
		/// the head in the Overview's order.
		std::vector<check_failure> Checks;
		/// Failed checks left out past `maximum_check_failures`.
		std::size_t Omitted = 0U;
		/// The pull request's head when the question was asked, full ID.
		std::string Head;

		auto operator<=>(const supplement_check_failure&) const = default;
	};

	/// \brief The provider's text as quoted data: each line behind `> `, so
	/// no line of it can read as the request's own words. An empty text is
	/// empty.
	[[nodiscard]] auto quote_provider_text(std::string_view aText) -> std::string;

	/// \brief Bounds the checks of one question, deterministically, or
	/// refuses them.
	///
	/// \details Refused: no check, a check with no name, a commit or head
	/// that is neither empty nor a full lowercase hex ID, an empty head, or
	/// text that is not UTF-8. A name, producer or conclusion is one line,
	/// cut at a character's boundary; the summary is cut to
	/// `maximum_check_summary_bytes` and quoted; a details address longer
	/// than `maximum_check_details_bytes` is dropped. Past
	/// `maximum_check_failures` checks the rest are counted in `Omitted`.
	[[nodiscard]] auto bound_check_failures(std::vector<check_failure_input> aChecks, std::string aHead) -> std::optional<supplement_check_failure>;

	/// \brief Whether the material is within every bound
	/// `bound_check_failures` keeps.
	[[nodiscard]] auto valid(const supplement_check_failure& aMaterial) -> bool;

	/// \brief The chip's state as the pull request moves.
	enum class check_chip_state : std::uint8_t {
		/// The check is listed and ran on the head.
		current,
		/// The check is listed, but the head has moved past its commit.
		head_moved,
		/// The check is no longer in the current result set: no chip.
		gone,
	};
	[[nodiscard]] auto stable_name(check_chip_state aState) noexcept -> std::string_view;

	/// \brief Decides the chip of a check that ran on `aCommit`, with the
	/// pull request's head now `aHead` and the check `aListed` or not in the
	/// result set the window holds.
	///
	/// \details A check no longer listed is gone, whatever the head. A
	/// listed check whose commit is known and differs from a known head has
	/// been moved past; one whose commit or the head is unknown is current.
	[[nodiscard]] auto decide_check_chip(std::string_view aCommit, std::string_view aHead, bool aListed) noexcept -> check_chip_state;
} // namespace bpr::core

#endif
