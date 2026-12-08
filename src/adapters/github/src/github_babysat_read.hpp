#ifndef BPR_SRC_ADAPTERS_GITHUB_SRC_GITHUB_BABYSAT_READ_HPP
#define BPR_SRC_ADAPTERS_GITHUB_SRC_GITHUB_BABYSAT_READ_HPP

#include "github_read_contract.hpp"

#include "bpr/application/babysitting_host.hpp"

#include <cstddef>
#include <string_view>
#include <vector>

/// \file
/// \brief RFC-BPR-0138 ([[BPR-2552]]). Reads one `ListBabysatPullRequests`
/// answer into what the core decides from.
/// \details Of each pull request only its state, head, base, merge state,
/// review decision, auto-merge, checks (name, conclusion, whether required,
/// and the same-named check on the base branch's head), and the identity,
/// author and time of its reviews and comments are kept. No body, title or
/// comment text is read into anything: nothing a notification or the log
/// could show comes from here.
namespace bpr::adapters::github::detail {
	/// \brief The largest answer read.
	inline constexpr std::size_t maximum_babysat_body_bytes = 8U * 1024U * 1024U;

	struct babysat_wire_read
	{
		application::babysat_read_answer Answer;
		/// GitHub refused a field the query asked for (an older server):
		/// asking again without whether a check is required and the base
		/// head's checks reads them as unknown.
		bool Refused = false;

		auto operator==(const babysat_wire_read&) const -> bool = default;
	};

	/// \brief Interprets one answer for \p aPullRequests, in the order the
	/// query named them, read by \p aViewer.
	/// \details A 200 with data reads each alias: a null one could not be read
	/// by this account. A 403 or 429 rate limit says how long to wait, a 401
	/// or 404 is lost access to everything, and anything else, or a 200 that
	/// does not parse, is a failure to reach GitHub. Every answer reports its
	/// `X-RateLimit-Remaining` and `X-RateLimit-Reset`.
	[[nodiscard]] auto read_babysat_response(const wire_response& aResponse, const std::vector<core::pull_request_ref>& aPullRequests, std::string_view aViewer)
		-> babysat_wire_read;
} // namespace bpr::adapters::github::detail

#endif
