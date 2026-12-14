#ifndef BPR_CORE_REVIEWER_TEAM_HPP
#define BPR_CORE_REVIEWER_TEAM_HPP

#include <optional>
#include <string_view>

namespace bpr::core {
	/// [[BPR-2543]]. A team occupies a different namespace from any login.
	/// Views borrow the qualified name held by the caller.
	struct reviewer_team
	{
		std::string_view Organization;
		std::string_view Slug;
	};

	/// A complete organization/slug, never a bare person or a search prefix.
	[[nodiscard]] auto parse_reviewer_team(std::string_view aIdentity) noexcept -> std::optional<reviewer_team>;

	/// Only a query explicitly qualified by the repository owner asks to
	/// list its teams. An empty suffix means the first page.
	[[nodiscard]] auto reviewer_team_query(std::string_view aQuery, std::string_view aOwner) noexcept -> std::optional<std::string_view>;
} // namespace bpr::core

#endif
