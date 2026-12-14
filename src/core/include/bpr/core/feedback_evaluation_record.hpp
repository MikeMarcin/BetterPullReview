#ifndef BPR_SRC_CORE_INCLUDE_BPR_CORE_FEEDBACK_EVALUATION_RECORD_HPP
#define BPR_SRC_CORE_INCLUDE_BPR_CORE_FEEDBACK_EVALUATION_RECORD_HPP

/// \file
/// \brief RFC-BPR-0123 ([[BPR-2108]]). The agent's evaluation of a pull
/// request's feedback, as a local draft keeps it. The decisions over it are
/// in `feedback_evaluation.hpp`.

#include <compare>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace bpr::core {
	/// \brief Bounds of one evaluation.
	inline constexpr std::size_t maximum_feedback_reason_bytes     = 4096U;
	inline constexpr std::size_t maximum_feedback_plan_bytes       = 4096U;
	inline constexpr std::size_t maximum_feedback_references       = 8U;
	inline constexpr std::size_t maximum_feedback_reference_path   = 1024U;
	inline constexpr std::size_t maximum_feedback_agent_name_bytes = 256U;
	/// RFC-BPR-0145 ([[BPR-2571]]). The author's words for one Iterate…
	/// round, an answer to one Needs your answer, and how many rounds' words
	/// are kept (the latest).
	inline constexpr std::size_t maximum_feedback_words_bytes  = 2048U;
	inline constexpr std::size_t maximum_feedback_answer_bytes = 2048U;
	inline constexpr std::size_t maximum_feedback_rounds       = 32U;

	/// \brief What the agent proposes for one item: a disposition, or that
	/// only the author can answer it.
	enum class feedback_verdict : std::uint8_t {
		fix,
		reply_only,
		wont_change,
		already_addressed,
		not_from_this_change,
		needs_your_answer,
	};
	/// \brief Lines of the candidate a reason cites: one-based, inclusive.
	struct feedback_code_reference
	{
		std::string   Path;
		std::uint32_t First                                             = 0U;
		std::uint32_t Last                                              = 0U;
		auto          operator<=>(const feedback_code_reference&) const = default;
	};

	/// \brief The agent's proposal for one item.
	struct feedback_proposal
	{
		std::string      Item;
		feedback_verdict Verdict = feedback_verdict::fix;
		std::string      Reason;
		/// For Fix: a short plan. Empty otherwise.
		std::string                          Plan;
		std::vector<feedback_code_reference> References;
		auto                                 operator<=>(const feedback_proposal&) const = default;
	};

	/// \brief One item the evaluation was asked about, with what was latest
	/// on it then: a later comment makes the item's evaluation not current.
	struct feedback_asked_item
	{
		std::string Item;
		std::string Seen;
		auto        operator<=>(const feedback_asked_item&) const = default;
	};

	/// \brief RFC-BPR-0145 ([[BPR-2571]]). The author's answer to an item
	/// the agent said only they can decide.
	struct feedback_item_answer
	{
		std::string Item;
		std::string Text;
		auto        operator<=>(const feedback_item_answer&) const = default;
	};

	/// \brief The draft's latest evaluation. A new one replaces it.
	struct feedback_evaluation
	{
		/// 1 for the first evaluation, one more for each further turn.
		std::uint64_t Round = 1U;
		/// The candidate it read, by ordinal.
		std::uint64_t Candidate = 0U;
		/// The agent that proposed, by identity and name.
		std::string Agent;
		std::string AgentName;
		/// What was asked, and what came back, each in identity order.
		std::vector<feedback_asked_item> Asked;
		std::vector<feedback_proposal>   Proposals;
		std::int64_t                     At = 0;
		/// RFC-BPR-0145 ([[BPR-2571]]). The author's words for each Iterate…
		/// round that led here, oldest first (the latest
		/// `maximum_feedback_rounds`); none for a first evaluation.
		std::vector<std::string> Words;
		/// The round before this one's proposals, in identity order, so what
		/// changed since is marked.
		std::vector<feedback_proposal> Before;
		/// The author's answers to items proposed Needs your answer, in
		/// identity order; carried into the next round.
		std::vector<feedback_item_answer> Answers;
		auto                              operator<=>(const feedback_evaluation&) const = default;
	};

	// --- RFC-BPR-0123 ([[BPR-2109]]): Fix accepted items ----------------------------------

	/// \brief Bounds of the fix run's report.
	inline constexpr std::size_t maximum_feedback_fix_text_bytes  = 4096U;
	inline constexpr std::size_t maximum_feedback_fix_files       = 64U;
	inline constexpr std::size_t maximum_feedback_fix_claim_bytes = 4096U;

	/// \brief What the run reported for one item it was asked to fix.
	enum class feedback_fix_outcome : std::uint8_t {
		/// It changed files for the item.
		changed,
		/// It could not, and said why.
		could_not,
		/// The answer said nothing of it.
		not_reported,
	};

	/// \brief Check the fix's claim for one item, as the agent's.
	enum class feedback_check_claim : std::uint8_t {
		addressed,
		partly,
		not_addressed,
	};

	/// \brief One item of the fix report: the agent's account, kept as its claim.
	struct feedback_fix_item
	{
		std::string          Item;
		feedback_fix_outcome Outcome = feedback_fix_outcome::not_reported;
		/// The run that last reported on it.
		std::uint64_t Run = 0U;
		/// The files the agent says it changed for the item, as it named them.
		std::vector<std::string> Files;
		/// What it did, or why it could not.
		std::string Summary;
		/// The last Check the fix: its claim, what it said, and the candidate it read.
		std::optional<feedback_check_claim> Claim;
		std::string                         Evidence;
		std::uint64_t                       Checked                                     = 0U;
		auto                                operator<=>(const feedback_fix_item&) const = default;
	};

	/// \brief [[BPR-2574]] The host's comparison against what was there
	/// before a feedback run. Reported item attribution never supplies paths.
	struct feedback_observed_files
	{
		std::string              Head;
		std::vector<std::string> Paths;
		auto                     operator<=>(const feedback_observed_files&) const = default;
	};

	/// \brief The draft's fix report: every item a fix run was asked to fix,
	/// the last report on each kept until another run reports on it.
	struct feedback_fix_record
	{
		/// How many fix runs reported, the latest being this number.
		std::uint64_t Run = 0U;
		/// The draft's latest candidate when the latest run ended: a later
		/// candidate holds the fix, and Check the fix reads it.
		std::uint64_t After = 0U;
		std::string   Agent;
		std::string   AgentName;
		/// Every item reported on, in identity order.
		std::vector<feedback_fix_item> Items;
		std::int64_t                   At = 0;
		/// RFC-BPR-0145 ([[BPR-2572]]). The author's words for each Iterate…
		/// on the result, oldest first (the latest `maximum_feedback_rounds`),
		/// and the run that took the latest of them: a report from that run
		/// is what changed since the round before.
		std::vector<std::string> Words;
		std::uint64_t            WordsRun = 0U;
		feedback_observed_files  Observed;
		auto                     operator<=>(const feedback_fix_record&) const = default;
	};

	// --- RFC-BPR-0145 ([[BPR-2572]]): the replies the agent drafted ------------------------

	/// \brief One reply as the agent drafted it, kept so the draft that holds
	/// it can be told apart from one the author has since edited.
	struct feedback_reply_drafted
	{
		std::string Item;
		/// The conversation it answers, or empty for a review's reply (a pull
		/// request comment).
		std::string Thread;
		std::string Body;
		/// The round that drafted it, and whether it replaced an earlier
		/// reply the agent drafted for the item (a redraft).
		std::uint64_t Round                                            = 0U;
		bool          Redrafted                                        = false;
		auto          operator<=>(const feedback_reply_drafted&) const = default;
	};

	/// \brief Every reply the agent drafted, the latest per item, in identity
	/// order, and how many rounds drafted.
	struct feedback_replies_record
	{
		std::uint64_t                       Round = 0U;
		std::vector<feedback_reply_drafted> Items;
		std::int64_t                        At                                                = 0;
		auto                                operator<=>(const feedback_replies_record&) const = default;
	};
} // namespace bpr::core

#endif // BPR_SRC_CORE_INCLUDE_BPR_CORE_FEEDBACK_EVALUATION_RECORD_HPP
