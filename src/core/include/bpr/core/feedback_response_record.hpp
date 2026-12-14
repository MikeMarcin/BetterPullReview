#ifndef BPR_SRC_CORE_INCLUDE_BPR_CORE_FEEDBACK_RESPONSE_RECORD_HPP
#define BPR_SRC_CORE_INCLUDE_BPR_CORE_FEEDBACK_RESPONSE_RECORD_HPP

/// \file
/// \brief RFC-BPR-0124 as amended by A8 ([[BPR-2112]]). The record of one
/// press of Push and post replies, as a local draft keeps it: the plan the
/// press authorized, each step in order with what it sends, and where each
/// step stands.
///
/// \details Kept with the draft so a response stopped by a failure, a lost
/// answer or a restart resumes with only what remains, and so an item whose
/// reply was posted reads Done. The decisions over it are in
/// `feedback_response.hpp`.

#include <compare>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace bpr::core {
	/// \brief Bounds of one response.
	inline constexpr std::size_t maximum_response_steps       = 512U;
	inline constexpr std::size_t maximum_response_files       = 1024U;
	inline constexpr std::size_t maximum_response_why_bytes   = 2048U;
	inline constexpr std::size_t maximum_response_reply_bytes = 65536U;

	/// \brief What one step does, in the order the press runs them.
	enum class response_step_kind : std::uint8_t {
		/// One commit through the author's own Git, of the workflow's files.
		commit,
		/// The branch to GitHub, never forced (RFC-BPR-0114).
		push,
		/// GitHub's head for the pull request equals the local head.
		observe,
		/// One draft reply posted through the existing reply path.
		reply,
		/// One conversation the author ticked, resolved.
		resolve,
		/// One reviewer the author ticked, asked to review again.
		request_review,
	};

	/// \brief RFC-BPR-0099's reporting: each step reads as one of these.
	enum class response_step_state : std::uint8_t {
		waiting,
		running,
		done,
		failed,
		/// A step before it failed, so it was not run.
		not_run,
	};

	/// \brief The commit the press makes.
	struct response_commit
	{
		std::string Subject;
		std::string Description;
		/// The files the workflow's runs changed and the author did not
		/// revert, sorted: exactly what the commit takes.
		std::vector<std::string> Files;
		/// Every other uncommitted path, sorted: left as it is, and named.
		std::vector<std::string> LeftOut;
		auto                     operator<=>(const response_commit&) const = default;
	};

	/// \brief One step and what it sends.
	struct response_step
	{
		response_step_kind  Kind  = response_step_kind::commit;
		response_step_state State = response_step_state::waiting;
		/// A reply's item (`thread:<id>`), a resolution's conversation, a
		/// request's login; empty for commit, push and observe.
		std::string Subject;
		/// A reply's conversation, by the provider's thread identity.
		std::string Thread;
		/// A reply's draft and the revision the press authorized.
		std::uint64_t Draft    = 0U;
		std::uint64_t Revision = 0U;
		/// A reply's words as the draft held them at the press; the commit
		/// this press made is added when `Fixed`.
		std::string Text;
		bool        Fixed = false;
		/// A reply's item as it was when planned (`feedback_item::Latest`): a
		/// later comment makes the item return.
		std::string Seen;
		/// Why it failed, in Git's, the hook's or GitHub's words.
		std::string Why;
		/// The answer was lost: GitHub is read before anything is sent again.
		bool Unknown                                 = false;
		auto operator<=>(const response_step&) const = default;
	};

	/// \brief One press and where it stands.
	struct feedback_response_record
	{
		/// The plan's identity (`feedback_response_identity`).
		std::string Plan;
		/// The branch pushed.
		std::string                    Branch;
		std::optional<response_commit> Commit;
		std::vector<response_step>     Steps;
		/// The commit this press made, full hex; empty until it is made.
		std::string Made;
		/// The local tip when the plan was approved, before any response commit.
		std::string  Head;
		std::int64_t At                                                 = 0;
		auto         operator<=>(const feedback_response_record&) const = default;
	};
} // namespace bpr::core

#endif // BPR_SRC_CORE_INCLUDE_BPR_CORE_FEEDBACK_RESPONSE_RECORD_HPP
