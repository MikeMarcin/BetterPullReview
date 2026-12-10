#ifndef BPR_SRC_CORE_INCLUDE_BPR_CORE_FEEDBACK_DISPOSITION_HPP
#define BPR_SRC_CORE_INCLUDE_BPR_CORE_FEEDBACK_DISPOSITION_HPP

/// \file
/// \brief RFC-BPR-0122 ([[BPR-2106]]). The author's private disposition of
/// one feedback item, as a local draft keeps it.
///
/// \details A disposition is preparation, like a note: choosing one writes
/// nothing to GitHub. It names its item by identity (`thread:`, `review:` or
/// `check:` and the provider's own name for it), never by position, and
/// remembers what the author had seen when choosing it, so a later comment
/// shows as a new reply.

#include <compare>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace bpr::core {
	/// \brief What the author means to do about one item.
	enum class feedback_disposition : std::uint8_t {
		fix,
		reply_only,
		wont_change,
		already_addressed,
		/// RFC-BPR-0122 AC04 as amended (P27): a failed required check the
		/// change did not cause.
		not_from_this_change,
	};
	[[nodiscard]] auto stable_name(feedback_disposition aDisposition) noexcept -> std::string_view;
	[[nodiscard]] auto parse_feedback_disposition(std::string_view aName) noexcept -> std::optional<feedback_disposition>;

	/// \brief Most dispositions one draft keeps, and the bound of an
	/// identity or a seen marker.
	inline constexpr std::size_t maximum_feedback_dispositions   = 1024U;
	inline constexpr std::size_t maximum_feedback_identity_bytes = 512U;

	/// \brief One item's disposition.
	struct feedback_disposition_record
	{
		/// The item's identity (`feedback_item::Id`).
		std::string          Item;
		feedback_disposition Disposition = feedback_disposition::fix;
		/// The item's latest comment, review or check run when the author
		/// chose: a later one is a new reply.
		std::string Seen;
		auto        operator<=>(const feedback_disposition_record&) const = default;
	};
} // namespace bpr::core

#endif // BPR_SRC_CORE_INCLUDE_BPR_CORE_FEEDBACK_DISPOSITION_HPP
