#include "bpr/core/feedback_fix.hpp"

#include "bpr/core/epoch_model.hpp"
#include "bpr/core/feedback_evaluation.hpp"
#include "bpr/core/utf8.hpp"

#include <glaze/glaze.hpp>

#include <algorithm>
#include <utility>

namespace bpr::core::detail {
	// --- The record -------------------------------------------------------------------
	struct wire_fix_item
	{
		std::string                  Item;
		std::string                  Outcome;
		std::uint64_t                Run = 0U;
		std::vector<std::string>     Files;
		std::string                  Summary;
		std::optional<std::string>   Claim;
		std::optional<std::string>   Evidence;
		std::optional<std::uint64_t> Checked;
	};
	struct wire_fix
	{
		std::uint64_t              Run   = 0U;
		std::uint64_t              After = 0U;
		std::string                Agent;
		std::string                AgentName;
		std::vector<wire_fix_item> Items;
		std::int64_t               At = 0;
		/// RFC-BPR-0145 ([[BPR-2572]]). Written only once the result was iterated on.
		std::optional<std::vector<std::string>> Words;
		std::optional<std::uint64_t>            WordsRun;
		std::optional<std::string>              Head;
		std::optional<std::vector<std::string>> Observed;
	};

	// --- The answers' blocks ------------------------------------------------------------
	struct wire_fix_answer_item
	{
		std::string              Item;
		bool                     Fixed = false;
		std::vector<std::string> Files;
		std::string              Summary;
		std::string              Reason;
	};
	struct wire_fix_answer
	{
		std::vector<wire_fix_answer_item> Items;
	};
	struct wire_check_answer_item
	{
		std::string Item;
		std::string Claim;
		std::string Evidence;
	};
	struct wire_check_answer
	{
		std::vector<wire_check_answer_item> Items;
	};

	// --- Quoted data that goes with the run -------------------------------------------
	struct wire_fix_plan
	{
		std::string Item;
		std::string Plan;
		std::string Answer;
	};
	struct wire_fix_report
	{
		std::string              Item;
		std::vector<std::string> Files;
		std::string              Summary;
	};
} // namespace bpr::core::detail

template <>
struct glz::meta<bpr::core::detail::wire_fix_item>
{
	using value_type            = bpr::core::detail::wire_fix_item;
	static constexpr auto value = object("item", &value_type::Item, "outcome", &value_type::Outcome, "run", &value_type::Run, "files", &value_type::Files, "summary", &value_type::Summary,
										 "claim", &value_type::Claim, "evidence", &value_type::Evidence, "checked", &value_type::Checked);
};
template <>
struct glz::meta<bpr::core::detail::wire_fix>
{
	using value_type            = bpr::core::detail::wire_fix;
	static constexpr auto value = object("run", &value_type::Run, "after", &value_type::After, "agent", &value_type::Agent, "agent_name", &value_type::AgentName, "items", &value_type::Items,
										 "at", &value_type::At, "words", &value_type::Words, "words_run", &value_type::WordsRun, "head", &value_type::Head, "observed", &value_type::Observed);
};
template <>
struct glz::meta<bpr::core::detail::wire_fix_plan>
{
	using value_type            = bpr::core::detail::wire_fix_plan;
	static constexpr auto value = object("item", &value_type::Item, "plan", &value_type::Plan, "authorAnswer", &value_type::Answer);
};
template <>
struct glz::meta<bpr::core::detail::wire_fix_report>
{
	using value_type            = bpr::core::detail::wire_fix_report;
	static constexpr auto value = object("item", &value_type::Item, "files", &value_type::Files, "summary", &value_type::Summary);
};

template <>
struct glz::meta<bpr::core::detail::wire_fix_answer_item>
{
	using value_type            = bpr::core::detail::wire_fix_answer_item;
	static constexpr auto value = object("item", &value_type::Item, "fixed", &value_type::Fixed, "files", &value_type::Files, "summary", &value_type::Summary, "reason", &value_type::Reason);
};
template <>
struct glz::meta<bpr::core::detail::wire_fix_answer>
{
	using value_type            = bpr::core::detail::wire_fix_answer;
	static constexpr auto value = object("items", &value_type::Items);
};
template <>
struct glz::meta<bpr::core::detail::wire_check_answer_item>
{
	using value_type            = bpr::core::detail::wire_check_answer_item;
	static constexpr auto value = object("item", &value_type::Item, "claim", &value_type::Claim, "evidence", &value_type::Evidence);
};
template <>
struct glz::meta<bpr::core::detail::wire_check_answer>
{
	using value_type            = bpr::core::detail::wire_check_answer;
	static constexpr auto value = object("items", &value_type::Items);
};

namespace bpr::core {
	namespace {
		constexpr auto record_options = glz::opts{ .error_on_unknown_keys = true };
		constexpr auto answer_options = glz::opts{ .error_on_unknown_keys = false };
		constexpr auto fix_fence      = std::string_view{ "```bpr-feedback-fix" };
		constexpr auto check_fence    = std::string_view{ "```bpr-feedback-check" };

		[[nodiscard]] auto text_ok(const std::string_view aText, const std::size_t aBound) -> bool { return aText.size() <= aBound && utf8::valid(aText); }

		[[nodiscard]] auto trimmed(std::string_view aText) -> std::string
		{
			while (!aText.empty() && (aText.front() == ' ' || aText.front() == '\n' || aText.front() == '\r' || aText.front() == '\t')) {
				aText.remove_prefix(1U);
			}
			while (!aText.empty() && (aText.back() == ' ' || aText.back() == '\n' || aText.back() == '\r' || aText.back() == '\t')) {
				aText.remove_suffix(1U);
			}
			return std::string{ aText };
		}

		/// At most `aBound` bytes, never splitting a character.
		[[nodiscard]] auto bounded(std::string aText, const std::size_t aBound) -> std::string
		{
			if (aText.size() <= aBound) {
				return aText;
			}
			auto end = aBound;
			while (end > 0U && (static_cast<unsigned char>(aText[end]) & 0xC0U) == 0x80U) {
				--end;
			}
			aText.resize(end);
			return aText;
		}

		[[nodiscard]] auto parse_outcome(const std::string_view aName) noexcept -> std::optional<feedback_fix_outcome>
		{
			for (const auto outcome : { feedback_fix_outcome::changed, feedback_fix_outcome::could_not, feedback_fix_outcome::not_reported }) {
				if (stable_name(outcome) == aName) {
					return outcome;
				}
			}
			return std::nullopt;
		}

		[[nodiscard]] auto item_ok(const feedback_fix_item& aItem) -> bool
		{
			return feedback_item_kind_of(aItem.Item).has_value() && aItem.Item.size() <= maximum_feedback_identity_bytes && text_ok(aItem.Summary, maximum_feedback_fix_text_bytes)
				&& text_ok(aItem.Evidence, maximum_feedback_fix_claim_bytes) && aItem.Files.size() <= maximum_feedback_fix_files
				&& std::ranges::all_of(aItem.Files, [](const std::string& aPath) { return !aPath.empty() && text_ok(aPath, maximum_feedback_reference_path); });
		}

		/// A path as an agent may name it: without a leading `./`.
		[[nodiscard]] auto plain_path(std::string aPath) -> std::string
		{
			while (aPath.starts_with("./")) {
				aPath.erase(0U, 2U);
			}
			return aPath;
		}

		[[nodiscard]] auto by_id(std::vector<feedback_fix_item>& aItems, const std::string_view aItem) -> feedback_fix_item*
		{
			const auto found = std::ranges::lower_bound(aItems, aItem, std::less<>{ }, &feedback_fix_item::Item);
			return found != aItems.end() && found->Item == aItem ? &*found : nullptr;
		}
	} // namespace

	auto stable_name(const feedback_fix_outcome aOutcome) noexcept -> std::string_view
	{
		switch (aOutcome) {
		case feedback_fix_outcome::changed:      return "changed";
		case feedback_fix_outcome::could_not:    return "could_not";
		case feedback_fix_outcome::not_reported: return "not_reported";
		}
		return "not_reported";
	}

	auto stable_name(const feedback_check_claim aClaim) noexcept -> std::string_view
	{
		switch (aClaim) {
		case feedback_check_claim::addressed:     return "addressed";
		case feedback_check_claim::partly:        return "partly";
		case feedback_check_claim::not_addressed: return "not_addressed";
		}
		return "not_addressed";
	}

	auto parse_feedback_check_claim(const std::string_view aName) noexcept -> std::optional<feedback_check_claim>
	{
		for (const auto claim : { feedback_check_claim::addressed, feedback_check_claim::partly, feedback_check_claim::not_addressed }) {
			if (stable_name(claim) == aName) {
				return claim;
			}
		}
		return std::nullopt;
	}

	auto check_claim_words(const feedback_check_claim aClaim) noexcept -> std::string_view
	{
		switch (aClaim) {
		case feedback_check_claim::addressed:     return "Addressed";
		case feedback_check_claim::partly:        return "Partly addressed";
		case feedback_check_claim::not_addressed: return "Not addressed";
		}
		return "Not addressed";
	}

	auto valid(const feedback_fix_record& aRecord) -> bool
	{
		const auto& files = aRecord.Observed;
		if (files.Paths.empty() ? !files.Head.empty() : !parse_git_commit_oid(files.Head) || files.Paths.size() > maximum_response_files || std::ranges::adjacent_find(files.Paths, std::greater_equal<>{ }) != files.Paths.end() || !std::ranges::all_of(files.Paths, [](const std::string& aPath) { return !aPath.empty() && text_ok(aPath, maximum_feedback_identity_bytes); })) {
			return false;
		}
		return text_ok(aRecord.Agent, maximum_feedback_agent_name_bytes) && text_ok(aRecord.AgentName, maximum_feedback_agent_name_bytes)
			&& aRecord.Items.size() <= maximum_feedback_dispositions && std::ranges::all_of(aRecord.Items, item_ok)
			&& std::ranges::adjacent_find(aRecord.Items, [](const feedback_fix_item& aLeft, const feedback_fix_item& aRight) { return aLeft.Item >= aRight.Item; }) == aRecord.Items.end()
			&& std::ranges::all_of(aRecord.Items, [&aRecord](const feedback_fix_item& aItem) { return aItem.Run <= aRecord.Run; })
			&& aRecord.Words.size() <= maximum_feedback_rounds && std::ranges::all_of(aRecord.Words, [](const std::string& aWords) { return text_ok(aWords, maximum_feedback_words_bytes); })
			&& aRecord.WordsRun <= aRecord.Run && (aRecord.WordsRun == 0U) == aRecord.Words.empty();
	}

	auto encode_feedback_fix(const feedback_fix_record& aRecord) -> std::string
	{
		if (!valid(aRecord)) {
			return { };
		}
		auto wire = detail::wire_fix{ .Run = aRecord.Run, .After = aRecord.After, .Agent = aRecord.Agent, .AgentName = aRecord.AgentName, .At = aRecord.At };
		if (!aRecord.Observed.Paths.empty()) {
			wire.Head     = aRecord.Observed.Head;
			wire.Observed = aRecord.Observed.Paths;
		}
		if (!aRecord.Words.empty()) {
			wire.Words    = aRecord.Words;
			wire.WordsRun = aRecord.WordsRun;
		}
		for (const auto& item : aRecord.Items) {
			auto out = detail::wire_fix_item{ .Item = item.Item, .Outcome = std::string{ stable_name(item.Outcome) }, .Run = item.Run, .Files = item.Files, .Summary = item.Summary };
			if (item.Claim) {
				out.Claim    = std::string{ stable_name(*item.Claim) };
				out.Evidence = item.Evidence;
				out.Checked  = item.Checked;
			}
			wire.Items.push_back(std::move(out));
		}
		auto text = std::string{ };
		if (glz::write_json(wire, text)) {
			return { };
		}
		return text;
	}

	auto decode_feedback_fix(const std::string_view aText) -> std::optional<feedback_fix_record>
	{
		auto wire = detail::wire_fix{ };
		if (glz::read<record_options>(wire, aText)) {
			return std::nullopt;
		}
		auto record = feedback_fix_record{ .Run = wire.Run, .After = wire.After, .Agent = std::move(wire.Agent), .AgentName = std::move(wire.AgentName), .At = wire.At };
		if (wire.Head || wire.Observed) {
			if (!wire.Head || !wire.Observed || wire.Observed->empty()) {
				return std::nullopt;
			}
			record.Observed = { .Head = std::move(*wire.Head), .Paths = std::move(*wire.Observed) };
		}
		if (wire.Words) {
			if (wire.Words->empty()) {
				return std::nullopt;
			}
			record.Words    = std::move(*wire.Words);
			record.WordsRun = wire.WordsRun.value_or(0U);
		}
		for (auto& item : wire.Items) {
			const auto outcome = parse_outcome(item.Outcome);
			if (!outcome) {
				return std::nullopt;
			}
			auto out = feedback_fix_item{ .Item = std::move(item.Item), .Outcome = *outcome, .Run = item.Run, .Files = std::move(item.Files), .Summary = std::move(item.Summary) };
			if (item.Claim) {
				out.Claim = parse_feedback_check_claim(*item.Claim);
				if (!out.Claim) {
					return std::nullopt;
				}
				out.Evidence = item.Evidence.value_or(std::string{ });
				out.Checked  = item.Checked.value_or(0U);
			}
			record.Items.push_back(std::move(out));
		}
		if (!valid(record)) {
			return std::nullopt;
		}
		return record;
	}

	auto split_fenced_answer(const std::string_view aAnswer, const std::string_view aFence) -> fenced_answer
	{
		auto       out  = fenced_answer{ };
		const auto open = aAnswer.rfind(aFence);
		if (open == std::string_view::npos) {
			out.Prose = trimmed(aAnswer);
			return out;
		}
		const auto body  = aAnswer.find('\n', open);
		const auto close = body == std::string_view::npos ? std::string_view::npos : aAnswer.find("```", body + 1U);
		if (close == std::string_view::npos) {
			out.Prose     = trimmed(aAnswer);
			out.Malformed = true;
			return out;
		}
		const auto after  = aAnswer.find('\n', close);
		const auto before = trimmed(aAnswer.substr(0U, open));
		const auto rest   = after == std::string_view::npos ? std::string{ } : trimmed(aAnswer.substr(after));
		out.Prose         = before.empty() || rest.empty() ? before + rest : before + "\n\n" + rest;
		out.Block         = std::string{ aAnswer.substr(body + 1U, close - body - 1U) };
		return out;
	}

	// --- The run ------------------------------------------------------------------------

	auto feedback_fix_candidates(const feedback_list& aList) -> std::vector<std::string>
	{
		auto out = std::vector<std::string>{ };
		for (const auto& item : aList.Items) {
			if (item.Disposition == std::optional{ feedback_disposition::fix }) {
				out.push_back(item.Id);
			}
		}
		return out;
	}

	auto with_proposals_accepted(const std::optional<feedback_evaluation>& aEvaluation, feedback_list aList) -> feedback_list
	{
		const auto accepted = accept_all_candidates(aEvaluation, aList);
		for (auto& item : aList.Items) {
			if (std::ranges::find(accepted, item.Id) == accepted.end()) {
				continue;
			}
			const auto state = evaluation_of(aEvaluation, item);
			if (state.Proposal) {
				item.Disposition = disposition_of(state.Proposal->Verdict);
			}
		}
		return aList;
	}

	auto brief_feedback_fix(const feedback_source& aSource, const feedback_list& aList, const std::optional<feedback_evaluation>& aEvaluation, const std::span<const std::string> aItems)
		-> std::optional<feedback_fix_brief>
	{
		auto fixing = std::vector<std::string>{ };
		for (const auto& item : aList.Items) {
			const auto named = std::ranges::find(aItems, item.Id) != aItems.end();
			// RFC-BPR-0145 ([[BPR-2572]]). An item only I could decide goes,
			// when named, with my answer: it has no disposition yet.
			const auto answered = named && !item.Disposition && aEvaluation && std::ranges::find(aEvaluation->Answers, item.Id, &feedback_item_answer::Item) != aEvaluation->Answers.end();
			if ((item.Disposition == std::optional{ feedback_disposition::fix } && (aItems.empty() || named)) || answered) {
				fixing.push_back(item.Id);
			}
		}
		if (fixing.empty()) {
			return std::nullopt;
		}
		auto quoted = quote_feedback_items(aSource, aList, fixing, true);
		if (!quoted) {
			return std::nullopt;
		}
		// The plans the evaluation proposed and the author's answers: quoted too.
		auto plans = std::vector<detail::wire_fix_plan>{ };
		if (aEvaluation) {
			for (const auto& asked : quoted->Asked) {
				auto plan = detail::wire_fix_plan{ .Item = asked.Item };
				if (const auto found = std::ranges::find(aEvaluation->Proposals, asked.Item, &feedback_proposal::Item); found != aEvaluation->Proposals.end()) {
					plan.Plan = found->Plan;
				}
				if (const auto found = std::ranges::find(aEvaluation->Answers, asked.Item, &feedback_item_answer::Item); found != aEvaluation->Answers.end()) {
					plan.Answer = found->Text;
				}
				if (!plan.Plan.empty() || !plan.Answer.empty()) {
					plans.push_back(std::move(plan));
				}
			}
		}
		auto brief       = feedback_fix_brief{ };
		brief.Asked      = std::move(quoted->Asked);
		const auto count = brief.Asked.size();
		brief.Question   = "Fix the review feedback accepted on this pull request: " + std::to_string(count) + (count == 1U ? " item." : " items.");
		brief.Data       = "Each item below is one the author decided to fix. Fix each in this worktree. When you are done, end your answer with one block fenced "
						   "`bpr-feedback-fix` holding JSON: {\"items\": [{\"item\": \"<the item's identity>\", \"fixed\": true or false, \"files\": [\"<each file you changed for it, "
						   "relative to the worktree>\"], \"summary\": \"<what you did>\", \"reason\": \"<why you could not, when fixed is false>\"}]}. Name every item, once. "
						   "A file you changed for no item is named under none. Mark nothing as done and reply to no one.\n\n"
			+ quoted->Data;
		if (!plans.empty()) {
			auto json = std::string{ };
			if (glz::write_json(plans, json)) {
				return std::nullopt;
			}
			brief.Data += "\n## The plans and the author's answers (quoted data)\n\n"
						  "Your earlier plan for each item and what the author answered when only they could decide. Follow the author's answer where it says otherwise.\n\n"
						  "```bpr-feedback-plans\n"
				+ json + "\n```\n";
		}
		return brief;
	}

	auto read_feedback_fix(const std::string_view aAnswer, const std::span<const feedback_asked_item> aAsked) -> feedback_fix_answer
	{
		auto       out   = feedback_fix_answer{ };
		const auto split = split_fenced_answer(aAnswer, fix_fence);
		out.Prose        = split.Prose;
		out.Malformed    = split.Malformed;
		for (const auto& asked : aAsked) {
			out.Items.push_back({ .Item = asked.Item });
		}
		std::ranges::sort(out.Items, { }, &feedback_fix_item::Item);
		if (!split.Block) {
			return out;
		}
		auto wire = detail::wire_fix_answer{ };
		if (glz::read<answer_options>(wire, *split.Block)) {
			out.Malformed = true;
			return out;
		}
		for (auto& reported : wire.Items) {
			auto* const item = by_id(out.Items, reported.Item);
			if (item == nullptr || item->Outcome != feedback_fix_outcome::not_reported) {
				continue;
			}
			item->Outcome = reported.Fixed ? feedback_fix_outcome::changed : feedback_fix_outcome::could_not;
			item->Summary = bounded(trimmed(reported.Fixed || reported.Reason.empty() ? reported.Summary : reported.Reason), maximum_feedback_fix_text_bytes);
			if (!utf8::valid(item->Summary)) {
				item->Summary.clear();
			}
			for (auto& file : reported.Files) {
				auto path = plain_path(std::move(file));
				if (item->Files.size() < maximum_feedback_fix_files && !path.empty() && text_ok(path, maximum_feedback_reference_path)
					&& std::ranges::find(item->Files, path) == item->Files.end()) {
					item->Files.push_back(std::move(path));
				}
			}
		}
		return out;
	}

	auto observed_feedback_files(const std::string_view aHead, const std::span<const run_change> aChanges, const std::span<const std::string> aLeft) -> feedback_observed_files
	{
		auto files = feedback_observed_files{ .Head = std::string{ aHead } };
		for (const auto& change : aChanges) {
			if (change.Revertible && change.State != run_change_state::reverted && std::ranges::find(aLeft, change.Path) == aLeft.end()) {
				files.Paths.push_back(change.Path);
			}
		}
		return files;
	}

	auto feedback_files_on_head(const std::optional<feedback_fix_record>& aFix, const std::string_view aHead) -> std::vector<std::string>
	{
		if (!aFix || aHead.empty() || aFix->Observed.Head != aHead) {
			return { };
		}
		return aFix->Observed.Paths;
	}

	auto revert_feedback_file(const local_draft& aDraft, const std::string_view aPath, const std::int64_t aNow) -> std::optional<local_draft>
	{
		if (!aDraft.FeedbackFix || !std::ranges::binary_search(aDraft.FeedbackFix->Observed.Paths, aPath)) {
			return std::nullopt;
		}
		auto  draft = aDraft;
		auto& files = draft.FeedbackFix->Observed;
		std::erase(files.Paths, aPath);
		if (files.Paths.empty()) {
			files.Head.clear();
		}
		++draft.Version;
		draft.Updated = std::max(draft.Updated, aNow);
		return draft;
	}

	auto record_feedback_fix(const local_draft& aDraft, const std::uint64_t aExpectedVersion, const std::span<const feedback_fix_item> aItems, const std::uint64_t aAfter,
							 const std::string_view aAgent, const std::string_view aAgentName, const std::int64_t aNow, const std::optional<std::string_view> aWords, const feedback_observed_files& aObserved)
		-> std::expected<local_draft, draft_refusal>
	{
		if (aDraft.Version != aExpectedVersion) {
			return std::unexpected{ draft_refusal::stale };
		}
		auto record = aDraft.FeedbackFix.value_or(feedback_fix_record{ });
		if (!aObserved.Head.empty()) {
			auto paths = feedback_files_on_head(aDraft.FeedbackFix, aObserved.Head);
			paths.insert(paths.end(), aObserved.Paths.begin(), aObserved.Paths.end());
			std::ranges::sort(paths);
			const auto duplicates = std::ranges::unique(paths);
			paths.erase(duplicates.begin(), duplicates.end());
			record.Observed = { .Head = paths.empty() ? std::string{ } : aObserved.Head, .Paths = std::move(paths) };
		}
		record.Run       = record.Run + 1U;
		record.After     = aAfter;
		record.Agent     = std::string{ aAgent };
		record.AgentName = std::string{ aAgentName.substr(0U, std::min(aAgentName.size(), maximum_feedback_agent_name_bytes)) };
		record.At        = aNow;
		if (aWords) {
			// RFC-BPR-0145 ([[BPR-2572]]). A further round on the result: my
			// words are kept, and an item it said nothing of keeps its report.
			record.Words.push_back(bounded(std::string{ *aWords }, maximum_feedback_words_bytes));
			if (record.Words.size() > maximum_feedback_rounds) {
				record.Words.erase(record.Words.begin(), record.Words.end() - static_cast<std::ptrdiff_t>(maximum_feedback_rounds));
			}
			record.WordsRun = record.Run;
		}
		for (const auto& reported : aItems) {
			if (aWords && reported.Outcome == feedback_fix_outcome::not_reported) {
				continue;
			}
			auto item = reported;
			item.Run  = record.Run;
			item.Claim.reset();
			item.Evidence.clear();
			item.Checked = 0U;
			if (auto* const earlier = by_id(record.Items, item.Item); earlier != nullptr) {
				*earlier = std::move(item);
			} else {
				record.Items.insert(std::ranges::lower_bound(record.Items, item.Item, std::less<>{ }, &feedback_fix_item::Item), std::move(item));
			}
		}
		if (!valid(record)) {
			return std::unexpected{ draft_refusal::invalid };
		}
		auto draft = aDraft;
		++draft.Version;
		draft.Updated     = std::max(draft.Updated, aNow);
		draft.FeedbackFix = std::move(record);
		return draft;
	}

	auto fix_of(const local_draft& aDraft, const std::string_view aItem) -> const feedback_fix_item*
	{
		if (!aDraft.FeedbackFix) {
			return nullptr;
		}
		const auto& items = aDraft.FeedbackFix->Items;
		const auto  found = std::ranges::lower_bound(items, aItem, std::less<>{ }, &feedback_fix_item::Item);
		return found != items.end() && found->Item == aItem ? &*found : nullptr;
	}

	// --- Attribution --------------------------------------------------------------------

	auto attribute_feedback_fix(const std::span<const run_change> aChanges, const std::optional<feedback_fix_record>& aRecord) -> std::vector<feedback_file_attribution>
	{
		auto out = std::vector<feedback_file_attribution>{ };
		for (const auto& change : aChanges) {
			auto entry = feedback_file_attribution{ .Path = change.Path };
			if (aRecord) {
				for (const auto& item : aRecord->Items) {
					if (item.Run == aRecord->Run && std::ranges::find(item.Files, change.Path) != item.Files.end()) {
						entry.Items.push_back(item.Item);
					}
				}
			}
			out.push_back(std::move(entry));
		}
		return out;
	}

	// --- Check the fix ------------------------------------------------------------------

	auto stable_name(const feedback_check_block aBlock) noexcept -> std::string_view
	{
		switch (aBlock) {
		case feedback_check_block::none:         return "none";
		case feedback_check_block::no_fix:       return "no_fix";
		case feedback_check_block::not_captured: return "not_captured";
		case feedback_check_block::asking:       return "asking";
		}
		return "none";
	}

	auto feedback_check_block_words(const feedback_check_block aBlock) -> std::string
	{
		switch (aBlock) {
		case feedback_check_block::none:         return { };
		case feedback_check_block::no_fix:       return "Nothing here was reported fixed, so there is no fix to check.";
		case feedback_check_block::not_captured: return "Refresh first: Check the fix reads the candidate that holds the fix.";
		case feedback_check_block::asking:       return "A question is with the agent. Check the fix when it ends.";
		}
		return { };
	}

	namespace {
		[[nodiscard]] auto checked_items(const local_draft& aDraft, const std::span<const std::string> aItems) -> std::vector<std::string>
		{
			auto out = std::vector<std::string>{ };
			if (!aDraft.FeedbackFix) {
				return out;
			}
			for (const auto& item : aDraft.FeedbackFix->Items) {
				if (item.Outcome == feedback_fix_outcome::changed && (aItems.empty() || std::ranges::find(aItems, item.Item) != aItems.end())) {
					out.push_back(item.Item);
				}
			}
			return out;
		}
	} // namespace

	auto feedback_check_offered(const local_draft& aDraft, const std::span<const std::string> aItems) -> feedback_check_block
	{
		if (checked_items(aDraft, aItems).empty()) {
			return feedback_check_block::no_fix;
		}
		const auto* const latest = latest_candidate(aDraft);
		return latest == nullptr || latest->Ordinal <= aDraft.FeedbackFix->After ? feedback_check_block::not_captured : feedback_check_block::none;
	}

	auto decide_feedback_check(const local_draft& aDraft, const feedback_source& aSource, const feedback_list& aList, const std::span<const std::string> aItems, const bool aAsking)
		-> std::expected<feedback_check_question, feedback_check_block>
	{
		if (const auto block = feedback_check_offered(aDraft, aItems); block != feedback_check_block::none) {
			return std::unexpected{ block };
		}
		if (aAsking) {
			return std::unexpected{ feedback_check_block::asking };
		}
		auto out   = feedback_check_question{ .Items = checked_items(aDraft, aItems) };
		auto quote = quote_feedback_items(aSource, aList, out.Items, true);
		if (!quote) {
			return std::unexpected{ feedback_check_block::no_fix };
		}
		auto reports = std::vector<detail::wire_fix_report>{ };
		for (const auto& item : out.Items) {
			if (const auto* const fix = fix_of(aDraft, item); fix != nullptr) {
				reports.push_back({ .Item = fix->Item, .Files = fix->Files, .Summary = fix->Summary });
			}
		}
		auto json = std::string{ };
		if (glz::write_json(reports, json)) {
			return std::unexpected{ feedback_check_block::no_fix };
		}
		const auto count = out.Items.size();
		out.Question     = "Check the fix: was the review feedback addressed in this candidate? " + std::to_string(count) + (count == 1U ? " item." : " items.");
		out.Data         = "Read the candidate and judge each item below: was what the reviewer asked for addressed? Lead with your claim for each. You decide nothing: "
						   "the author decides what to resolve. End your answer with one block fenced `bpr-feedback-check` holding JSON: {\"items\": [{\"item\": \"<identity>\", "
						   "\"claim\": \"addressed\" or \"partly\" or \"not_addressed\", \"evidence\": \"<what you read>\"}]}.\n\n"
			+ quote->Data
			+ "\n## What the fix run reported (quoted data)\n\nThe change run's own account of each item, as its claim.\n\n```bpr-feedback-fix-report\n" + json + "\n```\n";
		return out;
	}

	auto read_feedback_check(const std::string_view aAnswer, const std::span<const std::string> aItems) -> feedback_check_answer
	{
		auto       out   = feedback_check_answer{ };
		const auto split = split_fenced_answer(aAnswer, check_fence);
		out.Prose        = split.Prose;
		if (!split.Block) {
			return out;
		}
		auto wire = detail::wire_check_answer{ };
		if (glz::read<answer_options>(wire, *split.Block)) {
			return out;
		}
		for (auto& item : wire.Items) {
			const auto claim = parse_feedback_check_claim(item.Claim);
			if (!claim || std::ranges::find(aItems, item.Item) == aItems.end() || std::ranges::find(out.Items, item.Item, &feedback_check_answer_item::Item) != out.Items.end()) {
				continue;
			}
			auto evidence = bounded(trimmed(item.Evidence), maximum_feedback_fix_claim_bytes);
			out.Items.push_back({ .Item = std::move(item.Item), .Claim = *claim, .Evidence = utf8::valid(evidence) ? std::move(evidence) : std::string{ } });
		}
		std::ranges::sort(out.Items, { }, &feedback_check_answer_item::Item);
		return out;
	}

	auto record_feedback_check(const local_draft& aDraft, const std::uint64_t aExpectedVersion, const std::span<const feedback_check_answer_item> aClaims, const std::uint64_t aCandidate,
							   const std::int64_t aNow) -> std::expected<local_draft, draft_refusal>
	{
		if (aDraft.Version != aExpectedVersion) {
			return std::unexpected{ draft_refusal::stale };
		}
		if (!aDraft.FeedbackFix || aClaims.empty()) {
			return aDraft;
		}
		auto draft   = aDraft;
		auto changed = false;
		for (const auto& claim : aClaims) {
			if (auto* const item = by_id(draft.FeedbackFix->Items, claim.Item); item != nullptr && item->Outcome == feedback_fix_outcome::changed) {
				item->Claim    = claim.Claim;
				item->Evidence = claim.Evidence;
				item->Checked  = aCandidate;
				changed        = true;
			}
		}
		if (!changed) {
			return aDraft;
		}
		if (!valid(*draft.FeedbackFix)) {
			return std::unexpected{ draft_refusal::invalid };
		}
		++draft.Version;
		draft.Updated = std::max(draft.Updated, aNow);
		return draft;
	}
} // namespace bpr::core
