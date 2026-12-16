#include "bpr/core/feedback_report.hpp"

#include <algorithm>
#include <functional>
#include <iterator>
#include <utility>

namespace bpr::core {
	namespace {
		constexpr auto chat_prefix = std::string_view{ "feedback:" };

		/// The most a chat's title keeps of an item's first words.
		constexpr auto maximum_chat_title_bytes = std::size_t{ 160U };

		[[nodiscard]] auto listed(const feedback_list& aList, const std::string_view aItem) -> const feedback_item*
		{
			const auto found = std::ranges::find(aList.Items, aItem, &feedback_item::Id);
			return found == aList.Items.end() ? nullptr : &*found;
		}

		[[nodiscard]] auto asked_for(const std::vector<feedback_asked_item>& aAsked, const std::string_view aItem) -> const feedback_asked_item*
		{
			const auto found = std::ranges::lower_bound(aAsked, aItem, std::less<>{ }, &feedback_asked_item::Item);
			return found != aAsked.end() && found->Item == aItem ? &*found : nullptr;
		}

		[[nodiscard]] auto proposal_in(const std::vector<feedback_proposal>& aProposals, const std::string_view aItem) -> const feedback_proposal*
		{
			const auto found = std::ranges::lower_bound(aProposals, aItem, std::less<>{ }, &feedback_proposal::Item);
			return found != aProposals.end() && found->Item == aItem ? &*found : nullptr;
		}

		/// The first words of `aText` on one line, cut at a character's start.
		[[nodiscard]] auto first_words(const std::string_view aText) -> std::string
		{
			auto line = aText.substr(0U, aText.find('\n'));
			if (line.size() > maximum_chat_title_bytes) {
				auto cut = maximum_chat_title_bytes;
				while (cut > 0U && (static_cast<unsigned char>(line[cut]) & 0xC0U) == 0x80U) {
					--cut;
				}
				line = line.substr(0U, cut);
			}
			return std::string{ line };
		}

		/// The conversation, review or check an item names, when its place in
		/// the source is in range.
		[[nodiscard]] auto in_range(const feedback_source& aSource, const feedback_item& aItem) -> bool
		{
			switch (aItem.Kind) {
			case feedback_item_kind::conversation: return aItem.Source < aSource.Threads.size();
			case feedback_item_kind::review:       return aItem.Source < aSource.Reviews.size();
			case feedback_item_kind::failed_check: return aItem.Source < aSource.Checks.size();
			}
			return false;
		}
	} // namespace

	auto is_feedback_report(const std::string_view aKey) noexcept -> bool { return aKey == feedback_report_key; }

	auto stable_name(const feedback_report_tab_step aStep) noexcept -> std::string_view
	{
		switch (aStep) {
		case feedback_report_tab_step::none:  return "none";
		case feedback_report_tab_step::close: return "close";
		case feedback_report_tab_step::open:  return "open";
		}
		return "none";
	}

	auto decide_feedback_report_tab(const feedback_report_tab_facts& aFacts) noexcept -> feedback_report_tab_decision
	{
		// No draft on GitHub: no report, and nothing to bring back.
		if (!aFacts.Offered) {
			return { .Step = aFacts.Open ? feedback_report_tab_step::close : feedback_report_tab_step::none, .Kept = false };
		}
		// Outside Author the tab is not in the strip; that it was is kept,
		// and whether it stood behind the author's code.
		if (!aFacts.Author) {
			return aFacts.Open ? feedback_report_tab_decision{ .Step = feedback_report_tab_step::close, .Kept = true, .Behind = aFacts.Behind }
							   : feedback_report_tab_decision{ .Step = feedback_report_tab_step::none, .Kept = aFacts.Kept, .Behind = aFacts.Kept && aFacts.KeptBehind };
		}
		// In Author: back once if it was left open, where it stood, and then
		// the author's own.
		if (!aFacts.Open && aFacts.Kept) {
			return { .Step = feedback_report_tab_step::open, .Kept = false, .Behind = aFacts.KeptBehind };
		}
		return { };
	}

	auto undecided_feedback_items(const feedback_list& aList) -> std::vector<std::string>
	{
		auto undecided = std::vector<std::string>{ };
		for (const auto& item : aList.Items) {
			if (!item.Disposition) {
				undecided.push_back(item.Id);
			}
		}
		return undecided;
	}

	auto next_undecided_feedback_item(const feedback_list& aList, const std::string_view aAfter) -> feedback_undecided_step
	{
		const auto& items = aList.Items;
		const auto  from  = aAfter.empty() ? items.end() : std::ranges::find(items, aAfter, &feedback_item::Id);
		// After the item last gone to, then from the top up to and including it.
		const auto start = from == items.end() ? std::size_t{ 0U } : static_cast<std::size_t>(std::distance(items.begin(), from)) + 1U;
		for (auto offset = std::size_t{ 0U }; offset < items.size(); ++offset) {
			const auto index = (start + offset) % items.size();
			if (!items[index].Disposition) {
				return { .Item = items[index].Id, .Wrapped = from != items.end() && start + offset >= items.size() };
			}
		}
		return { };
	}

	auto undecided_feedback_words(const feedback_list& aList) -> std::string
	{
		if (aList.Items.empty()) {
			return { };
		}
		const auto count = undecided_feedback_items(aList).size();
		return count == 0U ? std::string{ "All decided" } : std::to_string(count) + " undecided";
	}

	auto step_report_find(const std::size_t aCount, const std::optional<std::size_t> aCurrent, const bool aForward) noexcept -> report_find_step
	{
		if (aCount == 0U) {
			return { };
		}
		if (!aCurrent || *aCurrent >= aCount) {
			return { .At = aForward ? std::size_t{ 0U } : aCount - 1U, .Wrapped = false };
		}
		if (aForward) {
			return *aCurrent + 1U < aCount ? report_find_step{ .At = *aCurrent + 1U, .Wrapped = false } : report_find_step{ .At = std::size_t{ 0U }, .Wrapped = true };
		}
		return *aCurrent > 0U ? report_find_step{ .At = *aCurrent - 1U, .Wrapped = false } : report_find_step{ .At = aCount - 1U, .Wrapped = true };
	}

	auto feedback_report_stands(const bool aAuthor, const bool aOffered, const bool aTabInFront) noexcept -> bool { return aAuthor && aOffered && aTabInFront; }

	auto stable_name(const feedback_suggestion_scope aScope) noexcept -> std::string_view
	{
		switch (aScope) {
		case feedback_suggestion_scope::item: return "item";
		case feedback_suggestion_scope::all:  return "all";
		}
		return "item";
	}

	auto stable_name(const feedback_suggestion_skip aSkip) noexcept -> std::string_view
	{
		switch (aSkip) {
		case feedback_suggestion_skip::resolved:  return "resolved";
		case feedback_suggestion_skip::suggested: return "suggested";
		}
		return "resolved";
	}

	auto stable_name(const feedback_suggestion_refusal aRefusal) noexcept -> std::string_view
	{
		switch (aRefusal) {
		case feedback_suggestion_refusal::none:           return "none";
		case feedback_suggestion_refusal::busy:           return "busy";
		case feedback_suggestion_refusal::unknown_item:   return "unknown_item";
		case feedback_suggestion_refusal::nothing_to_ask: return "nothing_to_ask";
		case feedback_suggestion_refusal::stale:          return "stale";
		}
		return "none";
	}

	auto stable_name(const feedback_suggestion_phase aPhase) noexcept -> std::string_view
	{
		switch (aPhase) {
		case feedback_suggestion_phase::none:          return "none";
		case feedback_suggestion_phase::asking:        return "asking";
		case feedback_suggestion_phase::suggested:     return "suggested";
		case feedback_suggestion_phase::outdated:      return "outdated";
		case feedback_suggestion_phase::not_suggested: return "not_suggested";
		}
		return "none";
	}

	auto plan_feedback_suggestion(const feedback_list& aList, const std::string_view aItem) -> std::expected<feedback_suggestion_plan, feedback_suggestion_refusal>
	{
		const auto* const item = listed(aList, aItem);
		if (item == nullptr) {
			return std::unexpected{ feedback_suggestion_refusal::unknown_item };
		}
		auto plan = feedback_suggestion_plan{ .Scope = feedback_suggestion_scope::item };
		plan.Items.push_back(item->Id);
		return plan;
	}

	auto plan_feedback_suggestions(const feedback_list& aList, const std::optional<feedback_evaluation>& aEvaluation)
		-> std::expected<feedback_suggestion_plan, feedback_suggestion_refusal>
	{
		auto plan = feedback_suggestion_plan{ .Scope = feedback_suggestion_scope::all };
		for (const auto& item : aList.Items) {
			if (item.Disposition) {
				plan.Skipped.push_back({ .Item = item.Id, .Why = feedback_suggestion_skip::resolved });
				continue;
			}
			const auto state = evaluation_of(aEvaluation, item);
			if (state.State == feedback_evaluation_state::proposed && state.Current) {
				plan.Skipped.push_back({ .Item = item.Id, .Why = feedback_suggestion_skip::suggested });
				continue;
			}
			plan.Items.push_back(item.Id);
		}
		if (plan.Items.empty()) {
			return std::unexpected{ feedback_suggestion_refusal::nothing_to_ask };
		}
		return plan;
	}

	auto begin_feedback_suggestions(feedback_suggestion_state& aState, const feedback_suggestion_scope aScope, std::vector<feedback_asked_item> aAsked)
		-> std::expected<feedback_suggestion_request, feedback_suggestion_refusal>
	{
		if (aState.Pending) {
			return std::unexpected{ feedback_suggestion_refusal::busy };
		}
		if (aAsked.empty()) {
			return std::unexpected{ feedback_suggestion_refusal::nothing_to_ask };
		}
		// In identity order, an item named once: what the evaluation keeps.
		std::ranges::sort(aAsked, std::less<>{ }, &feedback_asked_item::Item);
		const auto repeated = std::ranges::unique(aAsked, std::equal_to<>{ }, &feedback_asked_item::Item);
		aAsked.erase(repeated.begin(), repeated.end());
		++aState.Last;
		aState.Pending = feedback_suggestion_request{ .Id = aState.Last, .Scope = aScope, .Asked = std::move(aAsked) };
		return *aState.Pending;
	}

	auto end_feedback_suggestions(feedback_suggestion_state& aState, const std::uint64_t aRequest) -> std::expected<feedback_suggestion_request, feedback_suggestion_refusal>
	{
		if (!aState.Pending || aState.Pending->Id != aRequest || aRequest == 0U) {
			return std::unexpected{ feedback_suggestion_refusal::stale };
		}
		auto ended = std::move(*aState.Pending);
		aState.Pending.reset();
		return ended;
	}

	auto record_feedback_suggestions(const local_draft& aDraft, const std::uint64_t aExpectedVersion, const feedback_suggestion_request& aRequest, const std::span<const feedback_proposal> aProposals,
									 const std::uint64_t aCandidate, const std::string_view aAgent, const std::string_view aAgentName, const std::int64_t aNow) -> std::expected<local_draft, draft_refusal>
	{
		if (aDraft.Version != aExpectedVersion) {
			return std::unexpected{ draft_refusal::stale };
		}
		if (aRequest.Id == 0U || aRequest.Asked.empty()) {
			return std::unexpected{ draft_refusal::invalid };
		}
		auto merged = feedback_evaluation{ .Round = 1U, .Candidate = aCandidate, .Agent = std::string{ aAgent }, .AgentName = std::string{ aAgentName }, .At = aNow };
		// The proposals this request brought, an asked item's alone and one
		// each, in identity order.
		auto brought = std::vector<feedback_proposal>{ };
		for (const auto& proposal : aProposals) {
			if (asked_for(aRequest.Asked, proposal.Item) != nullptr && std::ranges::find(brought, proposal.Item, &feedback_proposal::Item) == brought.end()) {
				brought.push_back(proposal);
			}
		}
		std::ranges::sort(brought, std::less<>{ }, &feedback_proposal::Item);
		merged.Asked = aRequest.Asked;
		if (const auto& earlier = aDraft.Evaluation) {
			merged.Round = earlier->Round + 1U;
			merged.Words = earlier->Words;
			// Every other item keeps what was asked and proposed for it.
			for (const auto& asked : earlier->Asked) {
				if (asked_for(aRequest.Asked, asked.Item) == nullptr) {
					merged.Asked.push_back(asked);
				}
			}
			for (const auto& proposal : earlier->Proposals) {
				if (asked_for(aRequest.Asked, proposal.Item) == nullptr) {
					merged.Proposals.push_back(proposal);
				}
			}
			// What changed is measured against the round before. An item
			// suggested for the first time is measured against itself: it did
			// not change, it arrived.
			merged.Before = earlier->Proposals;
			for (const auto& proposal : brought) {
				if (proposal_in(earlier->Proposals, proposal.Item) == nullptr) {
					merged.Before.push_back(proposal);
				}
			}
			std::ranges::sort(merged.Before, std::less<>{ }, &feedback_proposal::Item);
			// An answer stays with an item that still asks for one.
			for (const auto& answer : earlier->Answers) {
				const auto* const now  = proposal_in(brought, answer.Item);
				const auto        kept = asked_for(aRequest.Asked, answer.Item) == nullptr || (now != nullptr && now->Verdict == feedback_verdict::needs_your_answer);
				if (kept) {
					merged.Answers.push_back(answer);
				}
			}
		}
		std::ranges::move(brought, std::back_inserter(merged.Proposals));
		std::ranges::sort(merged.Asked, std::less<>{ }, &feedback_asked_item::Item);
		std::ranges::sort(merged.Proposals, std::less<>{ }, &feedback_proposal::Item);
		if (!valid(merged)) {
			return std::unexpected{ draft_refusal::invalid };
		}
		auto draft = aDraft;
		++draft.Version;
		draft.Updated    = std::max(draft.Updated, aNow);
		draft.Evaluation = std::move(merged);
		return draft;
	}

	auto suggestion_phase_of(const std::optional<feedback_evaluation>& aEvaluation, const std::optional<feedback_suggestion_request>& aPending, const feedback_item& aItem)
		-> feedback_suggestion_phase
	{
		if (aPending && asked_for(aPending->Asked, aItem.Id) != nullptr) {
			return feedback_suggestion_phase::asking;
		}
		const auto state = evaluation_of(aEvaluation, aItem);
		switch (state.State) {
		case feedback_evaluation_state::not_asked:     return feedback_suggestion_phase::none;
		case feedback_evaluation_state::not_evaluated: return feedback_suggestion_phase::not_suggested;
		case feedback_evaluation_state::proposed:      return state.Current ? feedback_suggestion_phase::suggested : feedback_suggestion_phase::outdated;
		}
		return feedback_suggestion_phase::none;
	}

	auto suggestion_press_words(const feedback_suggestion_phase aPhase) noexcept -> std::string_view
	{
		return aPhase == feedback_suggestion_phase::none ? suggest_answer_words : suggest_again_words;
	}

	auto feedback_chat_key(const std::string_view aItem) -> std::string
	{
		auto key = std::string{ chat_prefix };
		key.append(aItem);
		return key;
	}

	auto feedback_chat_item(const std::string_view aKey) noexcept -> std::optional<std::string_view>
	{
		if (!aKey.starts_with(chat_prefix)) {
			return std::nullopt;
		}
		const auto item = aKey.substr(chat_prefix.size());
		return feedback_item_kind_of(item) ? std::optional{ item } : std::nullopt;
	}

	auto feedback_chat_subject(const feedback_source& aSource, const feedback_item& aItem) -> std::optional<follow_up_subject>
	{
		if (!in_range(aSource, aItem)) {
			return std::nullopt;
		}
		auto subject = follow_up_subject{ .Kind = follow_up_subject_kind::thread, .Key = feedback_chat_key(aItem.Id) };
		switch (aItem.Kind) {
		case feedback_item_kind::conversation: {
			const auto& thread = aSource.Threads[aItem.Source];
			subject.Path       = thread.Path;
			// The lines as GitHub places them on the head; an outdated
			// conversation names its file alone.
			if (thread.Line && !thread.LeftSide && !thread.FileLevel) {
				subject.First = *thread.Line;
				subject.Last  = *thread.Line;
			}
			for (const auto& post : thread.Posts) {
				if (!post.Deleted) {
					subject.Thread.push_back({ .Author = post.Author, .Body = post.Body });
				}
			}
			subject.Replies = true;
			break;
		}
		case feedback_item_kind::review: {
			const auto& review = aSource.Reviews[aItem.Source];
			subject.Thread.push_back({ .Author = review.Author, .Body = review.Body });
			subject.Replies = true;
			break;
		}
		case feedback_item_kind::failed_check: {
			const auto& check = aSource.Checks[aItem.Source];
			subject.Thread.push_back({ .Author = "Required check", .Body = "The required check `" + check.Name + "` failed on the pull request's head." });
			break;
		}
		}
		if (subject.Thread.empty()) {
			return std::nullopt;
		}
		subject.Title = first_words(subject.Thread.front().Body);
		return valid(subject) ? std::optional{ std::move(subject) } : std::nullopt;
	}

	auto feedback_chat_findings(const feedback_source& aSource, const feedback_list& aList) -> std::vector<report_chat_finding>
	{
		auto findings = std::vector<report_chat_finding>{ };
		for (const auto& item : aList.Items) {
			if (auto subject = feedback_chat_subject(aSource, item)) {
				findings.push_back({ .Key = std::move(subject->Key), .Title = std::move(subject->Title), .Path = std::move(subject->Path), .First = subject->First, .Last = subject->Last });
			}
		}
		return findings;
	}

	auto feedback_chat_reply_of(const feedback_source& aSource, const feedback_list& aList, const std::string_view aKey, const std::string_view aText) -> std::optional<feedback_chat_reply>
	{
		const auto named = feedback_chat_item(aKey);
		if (!named || aText.find_first_not_of(" \t\r\n") == std::string_view::npos) {
			return std::nullopt;
		}
		const auto* const item = listed(aList, *named);
		if (item == nullptr || !in_range(aSource, *item) || item->Kind == feedback_item_kind::failed_check) {
			return std::nullopt;
		}
		auto reply = feedback_chat_reply{ .Item = item->Id, .Body = std::string{ aText } };
		if (item->Kind == feedback_item_kind::conversation) {
			reply.Thread = aSource.Threads[item->Source].Id;
		}
		return reply;
	}
} // namespace bpr::core
