#ifndef BPR_SRC_CORE_INCLUDE_BPR_CORE_LOCAL_DRAFT_SELF_REVIEW_HPP
#define BPR_SRC_CORE_INCLUDE_BPR_CORE_LOCAL_DRAFT_SELF_REVIEW_HPP

#include "bpr/core/agent_chat_scope.hpp"
#include "bpr/core/agent_draft_all.hpp"
#include "bpr/core/local_draft.hpp"

#include <cstddef>
#include <cstdint>
#include <expected>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

/// \file
/// \brief RFC-BPR-0115 ([[BPR-2069]]). A local draft's self-review and what
/// follows from it: Review my change's question and run details, finding
/// cards kept as Local comments (Keep local, Keep all local), the subject a
/// Fix is briefed with, and Check the fix.
/// \details Pure decisions over the draft and the findings the host
/// decoded. Nothing here runs an agent or writes the draft: the host asks
/// the read-only question, keeps the comments through `keep_local_comments`
/// and starts a Fix through the change runs.
namespace bpr::core {
	// --- Review my change -------------------------------------------------------------

	/// \brief The control's name. It starts a run, so it wears the agent accent.
	inline constexpr std::string_view self_review_words = "Review my change";
	/// \brief What Review my change asks, as the author's turn shows it.
	inline constexpr std::string_view self_review_question = "Review my change before anyone else sees it.";
	/// \brief The run's details: the Self-review prompt's source (built-in or
	/// the author's own) and version, as an Agent tab brief names its
	/// comment format.
	[[nodiscard]] auto self_review_details(bool aBuiltIn, std::string_view aVersion) -> std::string;

	// --- Finding cards ----------------------------------------------------------------

	/// \brief One finding of a local draft's reply, as the host decoded it.
	struct local_finding
	{
		std::string Path;
		/// One-based, inclusive, in the candidate's version; zero for none.
		std::uint32_t              FirstLine = 0;
		std::uint32_t              LastLine  = 0;
		std::string                Claim;
		std::string                Evidence;
		std::optional<std::string> Suggested;
		/// The stable names the block gave: `major`, `correctness`.
		std::string Severity;
		std::string Category;

		auto operator<=>(const local_finding&) const = default;
	};

	/// \brief The Local comment Keep local makes: the finding's own words
	/// (what to change, else the claim) at its file and lines, marked with
	/// the finding it came from.
	[[nodiscard]] auto local_comment_of(const local_finding& aFinding, local_note_source aSource) -> local_comment_input;

	/// \brief Keep local on a local draft's finding card, and Keep all local
	/// (N) over a reply's cards: the reply offers it, and plans and counts a
	/// press, exactly as Draft all does (`agent_draft_all.hpp`). Every finding
	/// can be kept; one kept already, or being kept, is passed over.
	[[nodiscard]] auto keep_all_candidate(bool aKept, bool aWorking) noexcept -> draft_all_candidate;
	/// \brief What the last Keep all local press did: "Kept 3 as local
	/// comments. Skipped 1: 1 already kept."
	[[nodiscard]] auto keep_all_local_words(const draft_all_outcome& aOutcome) -> std::string;
	/// \brief What its Undo did: "Removed 3 local comments."
	[[nodiscard]] auto unkeep_local_words(std::size_t aRemoved) -> std::string;

	// --- Fix --------------------------------------------------------------------------

	/// \brief What a Fix on a finding card tells the change run it is fixing:
	/// the finding verbatim.
	[[nodiscard]] auto fix_subject_of(const local_finding& aFinding) -> std::string;

	// --- Check the fix ----------------------------------------------------------------

	/// \brief Why Check the fix is unavailable on a Local comment.
	enum class check_fix_block : std::uint8_t {
		none,
		unknown_note,
		/// No Fix ran on it.
		not_fixed,
		/// A Fix ran, and no successor candidate holds its result yet.
		no_successor,
		/// A question, check or change run is with the agent.
		asking,
	};
	[[nodiscard]] auto stable_name(check_fix_block aBlock) noexcept -> std::string_view;
	[[nodiscard]] auto check_fix_block_words(check_fix_block aBlock) -> std::string;

	/// \brief Check the fix: a read-only question about the Local comment on
	/// the candidate that holds the Fix's result, through the existing
	/// `evaluate_proposed_fix` entry point. Its answer leads with the claim
	/// `read_addressed_claim` reads, shown as the agent's claim.
	struct check_fix_request
	{
		agent_action_intent Intent{ agent_entry_point::evaluate_proposed_fix };
		std::uint64_t       Note      = 0;
		std::uint64_t       Candidate = 0;
		/// The comment's file and lines, which the question attaches; empty
		/// and zero for the whole change.
		std::string   Path;
		std::uint32_t FirstLine = 0;
		std::uint32_t LastLine  = 0;
		/// The question, as the author's turn shows it.
		std::string Text;

		auto operator<=>(const check_fix_request&) const = default;
	};
	/// \brief Pure. Asks on the latest candidate, which holds the Fix's
	/// result once a successor was captured after it.
	[[nodiscard]] auto decide_check_fix(const local_draft& aDraft, std::uint64_t aNote, bool aAsking) -> std::expected<check_fix_request, check_fix_block>;

	/// \brief What a Local comment's row says of its Fix, its last Check the
	/// fix and whether the author resolved it; empty when none of them.
	[[nodiscard]] auto local_comment_state_words(const local_draft_note& aNote) -> std::string;
} // namespace bpr::core

#endif // BPR_SRC_CORE_INCLUDE_BPR_CORE_LOCAL_DRAFT_SELF_REVIEW_HPP
