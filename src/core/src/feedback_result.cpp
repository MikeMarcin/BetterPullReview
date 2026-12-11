#include "bpr/core/feedback_result.hpp"

#include "bpr/core/feedback_evaluation.hpp"
#include "bpr/core/utf8.hpp"

#include <glaze/glaze.hpp>

#include <algorithm>
#include <utility>

namespace bpr::core::detail {
	struct wire_reply_drafted
	{
		std::string   Item;
		std::string   Thread;
		std::string   Body;
		std::uint64_t Round     = 0U;
		bool          Redrafted = false;
	};
	struct wire_replies
	{
		std::uint64_t                   Round = 0U;
		std::vector<wire_reply_drafted> Items;
		std::int64_t                    At = 0;
	};
	struct wire_result_report
	{
		std::string              Item;
		std::string              Outcome;
		std::vector<std::string> Files;
		std::string              Summary;
	};
} // namespace bpr::core::detail

template <>
struct glz::meta<bpr::core::detail::wire_reply_drafted>
{
	using value_type            = bpr::core::detail::wire_reply_drafted;
	static constexpr auto value = object("item", &value_type::Item, "thread", &value_type::Thread, "body", &value_type::Body, "round", &value_type::Round, "redrafted", &value_type::Redrafted);
};
template <>
struct glz::meta<bpr::core::detail::wire_replies>
{
	using value_type            = bpr::core::detail::wire_replies;
	static constexpr auto value = object("round", &value_type::Round, "items", &value_type::Items, "at", &value_type::At);
};
template <>
struct glz::meta<bpr::core::detail::wire_result_report>
{
	using value_type            = bpr::core::detail::wire_result_report;
	static constexpr auto value = object("item", &value_type::Item, "outcome", &value_type::Outcome, "files", &value_type::Files, "summary", &value_type::Summary);
};

namespace bpr::core {
	namespace {
		constexpr auto record_options = glz::opts{ .error_on_unknown_keys = true };

		[[nodiscard]] auto text_ok(const std::string_view aText, const std::size_t aBound) -> bool { return aText.size() <= aBound && utf8::valid(aText); }

		/// Words compared as a person reads them: trailing spaces and line ends do not count.
		[[nodiscard]] auto settled(std::string_view aText) -> std::string_view
		{
			while (!aText.empty() && (aText.back() == ' ' || aText.back() == '\n' || aText.back() == '\r' || aText.back() == '\t')) {
				aText.remove_suffix(1U);
			}
			return aText;
		}

		[[nodiscard]] auto takes_reply(const feedback_item& aItem) -> bool { return aItem.Kind != feedback_item_kind::failed_check && aItem.Disposition.has_value(); }

		[[nodiscard]] auto answered(const std::optional<feedback_evaluation>& aEvaluation, const std::string_view aItem) -> bool
		{
			return aEvaluation && std::ranges::find(aEvaluation->Answers, aItem, &feedback_item_answer::Item) != aEvaluation->Answers.end();
		}

		[[nodiscard]] auto contains(const std::span<const std::string> aItems, const std::string_view aItem) -> bool { return std::ranges::find(aItems, aItem) != aItems.end(); }
	} // namespace

	// --- Implement ----------------------------------------------------------------------

	auto implement_items(const std::optional<feedback_evaluation>& aEvaluation, const feedback_list& aList) -> std::vector<std::string>
	{
		const auto accepted = with_proposals_accepted(aEvaluation, aList);
		auto       out      = std::vector<std::string>{ };
		for (const auto& item : accepted.Items) {
			const auto state = evaluation_of(aEvaluation, item);
			const auto open  = !item.Disposition && state.Proposal && state.Proposal->Verdict == feedback_verdict::needs_your_answer && answered(aEvaluation, item.Id);
			if (item.Disposition == std::optional{ feedback_disposition::fix } || open) {
				out.push_back(item.Id);
			}
		}
		return out;
	}

	// --- The replies the agent drafted ----------------------------------------------------

	auto valid(const feedback_replies_record& aRecord) -> bool
	{
		const auto item_ok = [&aRecord](const feedback_reply_drafted& aItem) {
			return feedback_item_kind_of(aItem.Item).has_value() && aItem.Item.size() <= maximum_feedback_identity_bytes && text_ok(aItem.Thread, maximum_feedback_identity_bytes)
				&& !aItem.Body.empty() && text_ok(aItem.Body, maximum_feedback_reply_bytes) && aItem.Round != 0U && aItem.Round <= aRecord.Round;
		};
		return aRecord.Items.size() <= maximum_feedback_dispositions && std::ranges::all_of(aRecord.Items, item_ok)
			&& std::ranges::adjacent_find(aRecord.Items, [](const feedback_reply_drafted& aLeft, const feedback_reply_drafted& aRight) { return aLeft.Item >= aRight.Item; }) == aRecord.Items.end();
	}

	auto encode_feedback_replies(const feedback_replies_record& aRecord) -> std::string
	{
		if (!valid(aRecord)) {
			return { };
		}
		auto wire = detail::wire_replies{ .Round = aRecord.Round, .At = aRecord.At };
		for (const auto& item : aRecord.Items) {
			wire.Items.push_back({ .Item = item.Item, .Thread = item.Thread, .Body = item.Body, .Round = item.Round, .Redrafted = item.Redrafted });
		}
		auto text = std::string{ };
		if (glz::write_json(wire, text)) {
			return { };
		}
		return text;
	}

	auto decode_feedback_replies(const std::string_view aText) -> std::optional<feedback_replies_record>
	{
		auto wire = detail::wire_replies{ };
		if (glz::read<record_options>(wire, aText)) {
			return std::nullopt;
		}
		auto record = feedback_replies_record{ .Round = wire.Round, .At = wire.At };
		for (auto& item : wire.Items) {
			record.Items.push_back({ .Item = std::move(item.Item), .Thread = std::move(item.Thread), .Body = std::move(item.Body), .Round = item.Round, .Redrafted = item.Redrafted });
		}
		if (!valid(record)) {
			return std::nullopt;
		}
		return record;
	}

	auto record_feedback_replies(const local_draft& aDraft, const std::uint64_t aExpectedVersion, const std::span<const feedback_drafted_reply> aReplies, const std::int64_t aNow)
		-> std::expected<local_draft, draft_refusal>
	{
		if (aDraft.Version != aExpectedVersion) {
			return std::unexpected{ draft_refusal::stale };
		}
		auto record  = aDraft.FeedbackReplies.value_or(feedback_replies_record{ });
		record.Round = record.Round + 1U;
		record.At    = aNow;
		for (const auto& reply : aReplies) {
			auto       kept  = feedback_reply_drafted{ .Item = reply.Item, .Thread = reply.Thread, .Body = reply.Body, .Round = record.Round };
			const auto found = std::ranges::lower_bound(record.Items, reply.Item, std::less<>{ }, &feedback_reply_drafted::Item);
			if (found != record.Items.end() && found->Item == reply.Item) {
				kept.Redrafted = true;
				*found         = std::move(kept);
			} else {
				record.Items.insert(found, std::move(kept));
			}
		}
		if (!valid(record)) {
			return std::unexpected{ draft_refusal::invalid };
		}
		auto draft = aDraft;
		++draft.Version;
		draft.Updated         = std::max(draft.Updated, aNow);
		draft.FeedbackReplies = std::move(record);
		return draft;
	}

	auto drafted_reply_of(const local_draft& aDraft, const std::string_view aItem) -> const feedback_reply_drafted*
	{
		if (!aDraft.FeedbackReplies) {
			return nullptr;
		}
		const auto& items = aDraft.FeedbackReplies->Items;
		const auto  found = std::ranges::lower_bound(items, aItem, std::less<>{ }, &feedback_reply_drafted::Item);
		return found != items.end() && found->Item == aItem ? &*found : nullptr;
	}

	auto agent_drafted(const local_draft& aDraft, const std::string_view aItem, const std::string_view aBody) -> bool
	{
		const auto* const drafted = drafted_reply_of(aDraft, aItem);
		return drafted != nullptr && !settled(aBody).empty() && settled(drafted->Body) == settled(aBody);
	}

	// --- What was not done ----------------------------------------------------------------

	auto stable_name(const feedback_not_done_kind aKind) noexcept -> std::string_view
	{
		switch (aKind) {
		case feedback_not_done_kind::could_not:          return "could_not";
		case feedback_not_done_kind::not_reported:       return "not_reported";
		case feedback_not_done_kind::waiting_for_answer: return "waiting_for_answer";
		}
		return "could_not";
	}

	auto feedback_not_done_items(const local_draft& aDraft, const feedback_list& aList) -> std::vector<feedback_not_done>
	{
		auto out = std::vector<feedback_not_done>{ };
		for (const auto& item : aList.Items) {
			if (const auto* const fix = fix_of(aDraft, item.Id); fix != nullptr) {
				if (fix->Outcome == feedback_fix_outcome::could_not) {
					out.push_back({ .Item = item.Id, .Kind = feedback_not_done_kind::could_not, .Why = fix->Summary });
				} else if (fix->Outcome == feedback_fix_outcome::not_reported && item.Disposition == std::optional{ feedback_disposition::fix }) {
					out.push_back({ .Item = item.Id, .Kind = feedback_not_done_kind::not_reported });
				}
				continue;
			}
			const auto state = evaluation_of(aDraft.Evaluation, item);
			if (!item.Disposition && state.Proposal && state.Proposal->Verdict == feedback_verdict::needs_your_answer && !answered(aDraft.Evaluation, item.Id)) {
				out.push_back({ .Item = item.Id, .Kind = feedback_not_done_kind::waiting_for_answer, .Why = state.Proposal->Reason });
			}
		}
		return out;
	}

	// --- Iterate… on the result -----------------------------------------------------------

	auto brief_feedback_result_iteration(const feedback_source& aSource, const feedback_list& aList, const local_draft& aDraft, const std::string_view aWords,
										 const std::span<const std::string> aSelected) -> std::optional<feedback_fix_brief>
	{
		auto words = std::string{ settled(aWords) };
		while (!words.empty() && (words.front() == ' ' || words.front() == '\n' || words.front() == '\r' || words.front() == '\t')) {
			words.erase(0U, 1U);
		}
		if (words.empty() || !text_ok(words, maximum_feedback_words_bytes)) {
			return std::nullopt;
		}
		// About what I selected, or about every item to fix.
		auto about = std::vector<std::string>{ };
		for (const auto& item : aList.Items) {
			if (aSelected.empty() ? item.Disposition == std::optional{ feedback_disposition::fix } : contains(aSelected, item.Id)) {
				about.push_back(item.Id);
			}
		}
		if (about.empty()) {
			return std::nullopt;
		}
		auto quoted = quote_feedback_items(aSource, aList, about, true);
		if (!quoted) {
			return std::nullopt;
		}
		// What each run reported so far: the changes already there.
		auto reports = std::vector<detail::wire_result_report>{ };
		if (aDraft.FeedbackFix) {
			for (const auto& item : aDraft.FeedbackFix->Items) {
				if (std::ranges::find(aList.Items, item.Item, &feedback_item::Id) != aList.Items.end()) {
					reports.push_back({ .Item = item.Item, .Outcome = std::string{ stable_name(item.Outcome) }, .Files = item.Files, .Summary = item.Summary });
				}
			}
		}
		auto reportJson = std::string{ };
		if (glz::write_json(reports, reportJson)) {
			return std::nullopt;
		}
		auto brief       = feedback_fix_brief{ };
		brief.Asked      = std::move(quoted->Asked);
		brief.Words      = words;
		brief.Chosen     = feedback_chosen_files(aDraft, aSelected);
		brief.Question   = std::move(words);
		const auto count = brief.Asked.size();
		brief.Data       = "This is a further round on the changes already in this worktree for the review feedback on this pull request. The author's words above say what to "
						   "change, about the whole result or about the "
			+ std::to_string(count) + (count == 1U ? " item" : " items")
			+ " below. Change this worktree on top of what is there; make no commit. When you are done, end your answer with one block fenced `bpr-feedback-fix` "
			  "holding JSON: {\"items\": [{\"item\": \"<the item's identity>\", \"fixed\": true or false, \"files\": [\"<each file you changed for it, relative to the "
			  "worktree>\"], \"summary\": \"<what you did>\", \"reason\": \"<why you could not, when fixed is false>\"}]}. Name only the items you changed something "
			  "for or could not; an item you leave out keeps what was reported for it. A file you changed for no item is named under none. Mark nothing as done and "
			  "reply to no one.\n\n"
			+ quoted->Data + "\n## What was done so far (quoted data)\n\nEach run's own account of each item, as its claim.\n\n" + std::string{ feedback_result_fence } + "\n"
			+ reportJson + "\n```\n";
		if (aDraft.FeedbackFix && !aDraft.FeedbackFix->Words.empty()) {
			auto rounds = std::string{ };
			if (glz::write_json(aDraft.FeedbackFix->Words, rounds)) {
				return std::nullopt;
			}
			brief.Data += "\n## The author's earlier rounds (quoted data)\n\nWhat the author said in each earlier round on this result, oldest first.\n\n"
						  "```bpr-feedback-result-rounds\n"
				+ rounds + "\n```\n";
		}
		return brief;
	}

	auto feedback_chosen_files(const local_draft& aDraft, const std::span<const std::string> aSelected) -> std::vector<std::string>
	{
		auto out = std::vector<std::string>{ };
		for (const auto& item : aSelected) {
			if (const auto* const fix = fix_of(aDraft, item); fix != nullptr) {
				for (const auto& path : fix->Files) {
					if (std::ranges::find(out, path) == out.end()) {
						out.push_back(path);
					}
				}
			}
		}
		std::ranges::sort(out);
		return out;
	}

	auto feedback_leave_data(const std::span<const std::string> aPaths) -> std::string
	{
		if (aPaths.empty()) {
			return { };
		}
		auto paths = std::vector<std::string>{ aPaths.begin(), aPaths.end() };
		std::ranges::sort(paths);
		const auto [first, last] = std::ranges::unique(paths);
		paths.erase(first, last);
		auto json = std::string{ };
		if (glz::write_json(paths, json)) {
			return { };
		}
		return "\n## Files the author edited by hand (quoted data)\n\nThe author edited these files by hand since the last round. Leave each as it is: "
			   "BetterPullReview puts back the author's version of any you change.\n\n"
			+ std::string{ feedback_leave_fence } + "\n" + json + "\n```\n";
	}

	auto feedback_redraft_items(const local_draft& aDraft, const feedback_list& aList, const std::span<const feedback_current_reply> aCurrent, const std::span<const std::string> aSelected)
		-> std::vector<std::string>
	{
		const auto* const record = aDraft.FeedbackFix ? &*aDraft.FeedbackFix : nullptr;
		auto              out    = std::vector<std::string>{ };
		for (const auto& item : aList.Items) {
			if (!takes_reply(item)) {
				continue;
			}
			const auto        selected = contains(aSelected, item.Id);
			const auto* const fix      = fix_of(aDraft, item.Id);
			const auto        affected = selected || (record != nullptr && record->WordsRun == record->Run && fix != nullptr && fix->Run == record->Run);
			if (!affected) {
				continue;
			}
			const auto current = std::ranges::find(aCurrent, item.Id, &feedback_current_reply::Item);
			if (current == aCurrent.end() || selected || agent_drafted(aDraft, item.Id, current->Body)) {
				out.push_back(item.Id);
			}
		}
		return out;
	}

	auto feedback_changed_since(const local_draft& aDraft, const std::string_view aItem) -> bool
	{
		if (aDraft.FeedbackFix && aDraft.FeedbackFix->WordsRun != 0U && aDraft.FeedbackFix->WordsRun == aDraft.FeedbackFix->Run) {
			if (const auto* const fix = fix_of(aDraft, aItem); fix != nullptr && fix->Run == aDraft.FeedbackFix->Run) {
				return true;
			}
		}
		const auto* const reply = drafted_reply_of(aDraft, aItem);
		return reply != nullptr && reply->Redrafted && reply->Round == aDraft.FeedbackReplies->Round;
	}
} // namespace bpr::core
