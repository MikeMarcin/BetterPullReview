#ifndef BPR_SRC_CORE_INCLUDE_BPR_CORE_FEEDBACK_EVALUATION_RECORD_HPP
#define BPR_SRC_CORE_INCLUDE_BPR_CORE_FEEDBACK_EVALUATION_RECORD_HPP

/// \file
/// \brief RFC-BPR-0123 ([[BPR-2108]]). The agent's evaluation of a pull
/// request's feedback, as a local draft keeps it. The decisions over it are
/// in `feedback_evaluation.hpp`.

#include <compare>
#include <cstddef>
#include <cstdint>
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
} // namespace bpr::core

#endif // BPR_SRC_CORE_INCLUDE_BPR_CORE_FEEDBACK_EVALUATION_RECORD_HPP
