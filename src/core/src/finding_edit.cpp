#include "bpr/core/finding_edit.hpp"

#include "bpr/core/review_cycle_json.hpp"
#include "bpr/core/unattachable_comment.hpp"

#include <algorithm>
#include <limits>

namespace bpr::core {
	namespace {
		[[nodiscard]] auto trimmed(const std::string_view aText) -> std::string_view
		{
			constexpr auto blank = std::string_view{ " \t\r\n" };
			const auto     first = aText.find_first_not_of(blank);
			if (first == std::string_view::npos) {
				return { };
			}
			return aText.substr(first, aText.find_last_not_of(blank) - first + 1U);
		}

		struct answer_line
		{
			std::size_t Begin = 0U;
			std::size_t End   = 0U;
			std::size_t Next  = 0U;
		};

		[[nodiscard]] auto line_at(const std::string_view aText, const std::size_t aAt) -> answer_line
		{
			const auto end = aText.find('\n', aAt);
			return end == std::string_view::npos ? answer_line{ .Begin = aAt, .End = aText.size(), .Next = aText.size() } : answer_line{ .Begin = aAt, .End = end, .Next = end + 1U };
		}

		/// A fence line: at most three spaces, then the fence and only blanks.
		[[nodiscard]] auto fence_line(const std::string_view aLine, const std::string_view aFence) -> bool
		{
			const auto indent = aLine.find_first_not_of(' ');
			return indent != std::string_view::npos && indent <= 3U && trimmed(aLine) == aFence;
		}

		[[nodiscard]] auto joined(const std::string_view aBefore, const std::string_view aAfter) -> std::string
		{
			auto result = std::string{ aBefore };
			if (!aBefore.empty() && !aAfter.empty()) {
				result += "\n\n";
			}
			result += aAfter;
			return result;
		}

		/// A string member within its bound; none when it is absent. `aBad`
		/// is set for a member of another kind or beyond the bound.
		[[nodiscard]] auto text_member(const cycle_json_value::object& aObject, const std::string_view aKey, const std::size_t aLimit, bool& aBad) -> std::optional<std::string>
		{
			const auto* const member = find_member(aObject, aKey);
			if (member == nullptr) {
				return std::nullopt;
			}
			const auto* const text = std::get_if<std::string>(&member->Value);
			if (text == nullptr || text->size() > aLimit) {
				aBad = true;
				return std::nullopt;
			}
			return std::string{ trimmed(*text) };
		}

		/// A line number member: one or more, within 32 bits.
		[[nodiscard]] auto line_member(const cycle_json_value::object& aObject, const std::string_view aKey, bool& aBad) -> std::optional<std::uint32_t>
		{
			const auto* const member = find_member(aObject, aKey);
			if (member == nullptr) {
				return std::nullopt;
			}
			const auto* const number = std::get_if<std::int64_t>(&member->Value);
			if (number == nullptr || *number < 1 || *number > static_cast<std::int64_t>(std::numeric_limits<std::uint32_t>::max())) {
				aBad = true;
				return std::nullopt;
			}
			return static_cast<std::uint32_t>(*number);
		}

		[[nodiscard]] auto read_request(const std::string_view aPayload) -> std::optional<finding_edit_request>
		{
			const auto parsed = parse_cycle_json(aPayload, maximum_finding_edit_block_bytes);
			if (!parsed) {
				return std::nullopt;
			}
			const auto* const object = std::get_if<cycle_json_value::object>(&parsed->Value);
			if (object == nullptr) {
				return std::nullopt;
			}
			auto bad = false;
			if (text_member(*object, "schema", 64U, bad) != std::optional{ std::string{ finding_edit_schema } }) {
				return std::nullopt;
			}
			auto request     = finding_edit_request{ };
			request.Label    = text_member(*object, "label", maximum_finding_edit_label_bytes, bad);
			request.Title    = text_member(*object, "title", maximum_finding_edit_title_bytes, bad);
			request.Body     = text_member(*object, "explanation", maximum_finding_edit_body_bytes, bad);
			request.Comment  = text_member(*object, "comment", maximum_finding_edit_comment_bytes, bad);
			const auto path  = text_member(*object, "path", maximum_finding_edit_path_bytes, bad);
			const auto first = line_member(*object, "first_line", bad);
			const auto last  = line_member(*object, "last_line", bad);
			if (const auto scope = text_member(*object, "applies_to", 32U, bad)) {
				if (*scope == "both") {
					request.Scope = finding_edit_scope::finding_and_comment;
				} else if (*scope == "finding") {
					request.Scope = finding_edit_scope::finding;
				} else if (*scope == "comment") {
					request.Scope = finding_edit_scope::comment;
				} else {
					bad = true;
				}
			}
			// A last line needs a first; a first alone is one line.
			if (bad || (last && !first)) {
				return std::nullopt;
			}
			if (path || first) {
				request.Place = finding_place{ .Path = path.value_or(std::string{ }), .First = first.value_or(0U), .Last = first ? last.value_or(*first) : 0U };
			}
			return request;
		}

		/// The label's word as a tally counts it: lower case, without its
		/// decoration.
		[[nodiscard]] auto tally_word(const std::string_view aLabel) -> std::string
		{
			auto word = std::string{ aLabel };
			std::ranges::transform(word, word.begin(), [](const char aChar) { return aChar >= 'A' && aChar <= 'Z' ? static_cast<char>(aChar - 'A' + 'a') : aChar; });
			if (const auto open = word.find(" ("); open != std::string::npos) {
				word.resize(open);
			}
			return word;
		}

		/// The tally by label, as `dress_report` counts it.
		[[nodiscard]] auto label_tally(const dressed_report& aReport) -> std::vector<dressed_count>
		{
			auto labels = std::vector<dressed_count>{ };
			for (const auto& section : aReport.Sections) {
				for (const auto& item : section.Items) {
					if (item.Label.empty()) {
						continue;
					}
					auto word = tally_word(item.Label);
					if (auto found = std::ranges::find(labels, word, &dressed_count::Word); found != labels.end()) {
						++found->Count;
					} else {
						labels.push_back({ .Word = std::move(word), .Count = 1U, .Tone = item.Tone, .First = item.Outline });
					}
				}
			}
			return labels;
		}

		[[nodiscard]] auto labelled(const dressed_report& aReport) -> bool
		{
			return std::ranges::any_of(aReport.Sections, [](const dressed_section& aSection) { return std::ranges::any_of(aSection.Items, [](const dressed_item& aItem) { return !aItem.Label.empty(); }); });
		}

		/// The item's paragraphs as one explanation.
		[[nodiscard]] auto paragraphs_of(const dressed_item& aItem) -> std::string
		{
			auto text = std::string{ };
			for (const auto& block : aItem.Body) {
				if (block.Kind == dressed_block_kind::paragraph && !block.Text.empty()) {
					text += (text.empty() ? "" : "\n\n") + block.Text;
				}
			}
			return text;
		}

		/// `aBody` in place of the item's paragraphs: where its first one
		/// stood, the item's code and suggested change kept around it.
		void replace_paragraphs(dressed_item& aItem, const std::string& aBody)
		{
			const auto first = std::ranges::find(aItem.Body, dressed_block_kind::paragraph, &dressed_block::Kind);
			const auto at    = static_cast<std::size_t>(std::distance(aItem.Body.begin(), first));
			std::erase_if(aItem.Body, [](const dressed_block& aBlock) { return aBlock.Kind == dressed_block_kind::paragraph; });
			if (!aBody.empty()) {
				auto block = dressed_block{ };
				block.Kind = dressed_block_kind::paragraph;
				block.Text = aBody;
				aItem.Body.insert(aItem.Body.begin() + static_cast<std::ptrdiff_t>(std::min(at, aItem.Body.size())), std::move(block));
			}
		}

		[[nodiscard]] auto refusal_of(const finding_target_refusal aRefusal) -> finding_edit_refusal
		{
			switch (aRefusal) {
			case finding_target_refusal::none:                return finding_edit_refusal::none;
			case finding_target_refusal::bad_place:           return finding_edit_refusal::bad_place;
			case finding_target_refusal::not_in_pull_request: return finding_edit_refusal::not_in_pull_request;
			case finding_target_refusal::no_such_line:        return finding_edit_refusal::no_such_line;
			}
			return finding_edit_refusal::bad_place;
		}

		[[nodiscard]] auto lines_words(const finding_place& aPlace) -> std::string
		{
			if (aPlace.First == 0U) {
				return "the file";
			}
			if (aPlace.Last <= aPlace.First) {
				return "line " + std::to_string(aPlace.First);
			}
			return "lines " + std::to_string(aPlace.First) + "-" + std::to_string(aPlace.Last);
		}

		/// Where something was or is, as seen from `aBeside`: its lines in
		/// the same file, its whole place in another.
		[[nodiscard]] auto place_beside(const finding_place& aPlace, const finding_place& aBeside) -> std::string
		{
			if (aPlace.Path.empty()) {
				return "the pull request";
			}
			return aPlace.Path == aBeside.Path ? lines_words(aPlace) : "`" + finding_place_text(aPlace) + "`";
		}
	} // namespace

	auto valid(const finding_place& aPlace) noexcept -> bool
	{
		if (aPlace.Path.size() > maximum_finding_edit_path_bytes || aPlace.Path.find('\n') != std::string::npos) {
			return false;
		}
		if (aPlace.First == 0U) {
			return aPlace.Last == 0U;
		}
		return !aPlace.Path.empty() && aPlace.Last >= aPlace.First;
	}

	auto finding_place_text(const finding_place& aPlace) -> std::string
	{
		if (aPlace.Path.empty() || aPlace.First == 0U) {
			return aPlace.Path;
		}
		if (aPlace.Last <= aPlace.First) {
			return aPlace.Path + ":" + std::to_string(aPlace.First);
		}
		return aPlace.Path + ":" + std::to_string(aPlace.First) + "-" + std::to_string(aPlace.Last);
	}

	auto stable_name(const finding_edit_scope aScope) noexcept -> std::string_view
	{
		switch (aScope) {
		case finding_edit_scope::finding_and_comment: return "finding-and-comment";
		case finding_edit_scope::finding:             return "finding";
		case finding_edit_scope::comment:             return "comment";
		}
		return "unknown";
	}

	auto stable_name(const finding_edit_block aBlock) noexcept -> std::string_view
	{
		switch (aBlock) {
		case finding_edit_block::absent:     return "absent";
		case finding_edit_block::complete:   return "complete";
		case finding_edit_block::unreadable: return "unreadable";
		}
		return "unknown";
	}

	auto stable_name(const finding_target_standing aStanding) noexcept -> std::string_view
	{
		switch (aStanding) {
		case finding_target_standing::attachable:   return "attachable";
		case finding_target_standing::unattachable: return "unattachable";
		case finding_target_standing::file:         return "file";
		case finding_target_standing::unverified:   return "unverified";
		case finding_target_standing::reading:      return "reading";
		case finding_target_standing::refused:      return "refused";
		}
		return "unknown";
	}

	auto stable_name(const finding_target_refusal aRefusal) noexcept -> std::string_view
	{
		switch (aRefusal) {
		case finding_target_refusal::none:                return "none";
		case finding_target_refusal::bad_place:           return "bad-place";
		case finding_target_refusal::not_in_pull_request: return "not-in-pull-request";
		case finding_target_refusal::no_such_line:        return "no-such-line";
		}
		return "unknown";
	}

	auto stable_name(const finding_edit_refusal aRefusal) noexcept -> std::string_view
	{
		switch (aRefusal) {
		case finding_edit_refusal::none:                return "none";
		case finding_edit_refusal::unreadable:          return "unreadable";
		case finding_edit_refusal::nothing_changes:     return "nothing-changes";
		case finding_edit_refusal::too_long:            return "too-long";
		case finding_edit_refusal::bad_place:           return "bad-place";
		case finding_edit_refusal::stale:               return "stale";
		case finding_edit_refusal::no_proposal:         return "no-proposal";
		case finding_edit_refusal::nothing_chosen:      return "nothing-chosen";
		case finding_edit_refusal::target_changed:      return "target-changed";
		case finding_edit_refusal::not_in_pull_request: return "not-in-pull-request";
		case finding_edit_refusal::no_such_line:        return "no-such-line";
		case finding_edit_refusal::reading:             return "reading";
		}
		return "unknown";
	}

	auto read_finding_edit_answer(const std::string_view aAnswer) -> finding_edit_answer
	{
		auto opener = std::optional<answer_line>{ };
		for (auto at = std::size_t{ 0U }; at < aAnswer.size();) {
			const auto line = line_at(aAnswer, at);
			if (fence_line(aAnswer.substr(line.Begin, line.End - line.Begin), finding_edit_fence)) {
				opener = line;
			}
			at = line.Next;
		}
		if (!opener) {
			return { .Block = finding_edit_block::absent, .Prose = std::string{ trimmed(aAnswer) }, .Request = std::nullopt };
		}
		// A JSON string holds no raw line break: the first fence line after
		// the opening is the block's end, whatever its strings hold.
		auto closing = answer_line{ .Begin = aAnswer.size(), .End = aAnswer.size(), .Next = aAnswer.size() };
		for (auto at = opener->Next; at < aAnswer.size();) {
			const auto line = line_at(aAnswer, at);
			if (fence_line(aAnswer.substr(line.Begin, line.End - line.Begin), "```")) {
				closing = line;
				break;
			}
			at = line.Next;
		}
		auto answer    = finding_edit_answer{ };
		answer.Prose   = joined(trimmed(aAnswer.substr(0U, opener->Begin)), trimmed(aAnswer.substr(closing.Next)));
		answer.Request = read_request(trimmed(aAnswer.substr(opener->Next, closing.Begin - opener->Next)));
		answer.Block   = answer.Request ? finding_edit_block::complete : finding_edit_block::unreadable;
		return answer;
	}

	auto judge_finding_target(const finding_place& aPlace, const finding_target_facts& aFacts) -> finding_target_verdict
	{
		auto verdict = finding_target_verdict{ };
		if (!valid(aPlace) || aPlace.Path.empty()) {
			verdict.Standing = finding_target_standing::refused;
			verdict.Refusal  = finding_target_refusal::bad_place;
			return verdict;
		}
		if (!aFacts.FileInPullRequest) {
			verdict.Standing = finding_target_standing::refused;
			verdict.Refusal  = finding_target_refusal::not_in_pull_request;
			return verdict;
		}
		if (aPlace.First == 0U) {
			verdict.Standing = finding_target_standing::file;
			return verdict;
		}
		if (!aFacts.BaseToHead || !valid(*aFacts.BaseToHead)) {
			verdict.Standing = aFacts.Reading ? finding_target_standing::reading : finding_target_standing::unverified;
			return verdict;
		}
		verdict.HeadLines = aFacts.BaseToHead->RightLines;
		if (aPlace.Last > verdict.HeadLines) {
			verdict.Standing = finding_target_standing::refused;
			verdict.Refusal  = finding_target_refusal::no_such_line;
			return verdict;
		}
		// The comment is GitHub's on the range's last line, from its first.
		const auto line   = aPlace.Last - 1U;
		const auto start  = aPlace.Last > aPlace.First ? std::optional{ aPlace.First - 1U } : std::nullopt;
		verdict.Placement = place_on_github_diff(aFacts.BaseToHead, diff_side::right, line, start);
		if (verdict.Placement == github_diff_placement::in_diff) {
			verdict.Standing = finding_target_standing::attachable;
			return verdict;
		}
		verdict.Standing = finding_target_standing::unattachable;
		if (const auto near = nearest_commentable_line(*aFacts.BaseToHead, diff_side::right, aPlace.First - 1U, line)) {
			verdict.Nearest = *near + 1U;
		}
		return verdict;
	}

	auto plan_finding_edit(const finding_content& aCurrent, const finding_edit_request& aRequest, const std::uint64_t aId, const finding_target_facts& aFacts) -> finding_edit_plan
	{
		const auto within = [](const std::optional<std::string>& aText, const std::size_t aLimit) { return !aText || aText->size() <= aLimit; };
		if (!within(aRequest.Label, maximum_finding_edit_label_bytes) || !within(aRequest.Title, maximum_finding_edit_title_bytes) || !within(aRequest.Body, maximum_finding_edit_body_bytes)
			|| !within(aRequest.Comment, maximum_finding_edit_comment_bytes)) {
			return { .Refusal = finding_edit_refusal::too_long, .Proposal = std::nullopt };
		}
		auto proposal   = finding_edit_proposal{ };
		proposal.Id     = aId;
		proposal.Before = aCurrent;
		proposal.After  = aCurrent;
		// A blank label, title or comment is no change: a finding keeps them.
		const auto take = [](std::string& aPart, const std::optional<std::string>& aText, const bool aMayBeBlank) {
			if (!aText) {
				return false;
			}
			const auto text = trimmed(*aText);
			if ((text.empty() && !aMayBeBlank) || text == trimmed(aPart)) {
				return false;
			}
			aPart = std::string{ text };
			return true;
		};
		proposal.Changes.Label   = take(proposal.After.Label, aRequest.Label, false);
		proposal.Changes.Title   = take(proposal.After.Title, aRequest.Title, false);
		proposal.Changes.Body    = take(proposal.After.Body, aRequest.Body, true);
		proposal.Changes.Comment = take(proposal.After.Comment, aRequest.Comment, false);
		if (aRequest.Place) {
			auto place = *aRequest.Place;
			if (place.Path.empty()) {
				place.Path = aCurrent.Place.Path;
			}
			if (!valid(place) || place.Path.empty()) {
				return { .Refusal = finding_edit_refusal::bad_place, .Proposal = std::nullopt };
			}
			if (place != aCurrent.Place || place != aCurrent.CommentPlace) {
				proposal.Changes.Place      = true;
				proposal.After.Place        = place;
				proposal.After.CommentPlace = place;
				proposal.Target             = judge_finding_target(place, aFacts);
			}
		}
		if (!proposal.Changes.any()) {
			return { .Refusal = finding_edit_refusal::nothing_changes, .Proposal = std::nullopt };
		}
		const auto offered = finding_edit_scopes(proposal.Changes);
		proposal.Suggested = aRequest.Scope && std::ranges::find(offered, *aRequest.Scope) != offered.end() ? *aRequest.Scope : offered.front();
		// A suggested change replaces the lines its comment is on: one moved
		// with its comment, unrewritten, would replace other lines.
		proposal.SuggestionMoves = proposal.Changes.Place && !proposal.Changes.Comment && comment_suggestion_lines(proposal.After.Comment).has_value();
		return { .Refusal = finding_edit_refusal::none, .Proposal = std::move(proposal) };
	}

	auto finding_edit_scopes(const finding_edit_changes& aChanges) -> std::vector<finding_edit_scope>
	{
		auto scopes = std::vector<finding_edit_scope>{ };
		if (aChanges.finding() && aChanges.comment()) {
			scopes.push_back(finding_edit_scope::finding_and_comment);
		}
		if (aChanges.finding()) {
			scopes.push_back(finding_edit_scope::finding);
		}
		if (aChanges.comment()) {
			scopes.push_back(finding_edit_scope::comment);
		}
		return scopes;
	}

	auto apply_finding_edit(const finding_edit_proposal& aProposal, const finding_edit_scope aScope, const finding_content& aCurrent, const finding_target_facts& aFacts) -> finding_edit_application
	{
		auto decided       = finding_edit_application{ };
		decided.Scope      = aScope;
		decided.Result     = aCurrent;
		const auto offered = finding_edit_scopes(aProposal.Changes);
		if (std::ranges::find(offered, aScope) == offered.end()) {
			decided.Refusal = finding_edit_refusal::nothing_chosen;
			return decided;
		}
		if (aCurrent != aProposal.Before) {
			decided.Refusal = finding_edit_refusal::target_changed;
			return decided;
		}
		const auto finding = aScope != finding_edit_scope::comment;
		const auto comment = aScope != finding_edit_scope::finding;
		if (aProposal.Changes.Place) {
			decided.Target = judge_finding_target(aProposal.After.Place, aFacts);
			if (decided.Target.Standing == finding_target_standing::reading) {
				decided.Refusal = finding_edit_refusal::reading;
				return decided;
			}
			if (decided.Target.Standing == finding_target_standing::refused) {
				decided.Refusal = refusal_of(decided.Target.Refusal);
				return decided;
			}
		}
		if (finding) {
			decided.Result.Label   = aProposal.After.Label;
			decided.Result.Title   = aProposal.After.Title;
			decided.Result.Body    = aProposal.After.Body;
			decided.Result.Place   = aProposal.After.Place;
			decided.FindingChanged = aProposal.Changes.finding();
		}
		if (comment) {
			decided.Result.Comment      = aProposal.After.Comment;
			decided.Result.CommentPlace = aProposal.After.CommentPlace;
			decided.CommentMoved        = decided.Result.CommentPlace != aCurrent.CommentPlace;
			decided.CommentReworded     = aProposal.Changes.Comment;
		}
		return decided;
	}

	auto valid(const finding_edit_record& aRecord) noexcept -> bool
	{
		const auto within = [](const std::optional<std::string>& aText, const std::size_t aLimit) { return !aText || aText->size() <= aLimit; };
		const auto placed = [](const std::optional<finding_place>& aPlace) { return !aPlace || valid(*aPlace); };
		return within(aRecord.Label, maximum_finding_edit_label_bytes) && within(aRecord.Title, maximum_finding_edit_title_bytes) && within(aRecord.Body, maximum_finding_edit_body_bytes)
			&& within(aRecord.Comment, maximum_finding_edit_comment_bytes) && placed(aRecord.Place) && placed(aRecord.CommentPlace);
	}

	auto finding_edit_record_of(const agent_findings_digest& aFindings, const std::uint32_t aOrdinal, const finding_content& aOriginal, const finding_content& aNow) -> finding_edit_record
	{
		auto record     = finding_edit_record{ };
		record.Findings = aFindings;
		record.Ordinal  = aOrdinal;
		if (aNow.Label != aOriginal.Label) {
			record.Label = aNow.Label;
		}
		if (aNow.Title != aOriginal.Title) {
			record.Title = aNow.Title;
		}
		if (aNow.Body != aOriginal.Body) {
			record.Body = aNow.Body;
		}
		if (aNow.Place != aOriginal.Place) {
			record.Place = aNow.Place;
		}
		if (aNow.Comment != aOriginal.Comment) {
			record.Comment = aNow.Comment;
		}
		if (aNow.CommentPlace != aOriginal.CommentPlace) {
			record.CommentPlace = aNow.CommentPlace;
		}
		return record;
	}

	auto edited_finding(const finding_content& aOriginal, const finding_edit_record& aRecord) -> finding_content
	{
		auto now = aOriginal;
		if (aRecord.Label) {
			now.Label = *aRecord.Label;
		}
		if (aRecord.Title) {
			now.Title = *aRecord.Title;
		}
		if (aRecord.Body) {
			now.Body = *aRecord.Body;
		}
		if (aRecord.Place) {
			now.Place = *aRecord.Place;
		}
		if (aRecord.Comment) {
			now.Comment = *aRecord.Comment;
		}
		if (aRecord.CommentPlace) {
			now.CommentPlace = *aRecord.CommentPlace;
		}
		return now;
	}

	auto finding_history_of(const finding_content& aOriginal, const finding_edit_record& aRecord) -> finding_history
	{
		const auto now          = edited_finding(aOriginal, aRecord);
		auto       history      = finding_history{ };
		history.Moved           = now.Place != aOriginal.Place;
		history.From            = history.Moved ? aOriginal.Place : finding_place{ };
		history.Edited          = now.Label != aOriginal.Label || now.Title != aOriginal.Title || now.Body != aOriginal.Body;
		history.CommentApart    = now.CommentPlace != now.Place;
		history.CommentAt       = history.CommentApart ? now.CommentPlace : finding_place{ };
		history.CommentReworded = now.Comment != aOriginal.Comment;
		return history;
	}

	auto finding_history_words(const finding_history& aHistory, const finding_place& aNow) -> std::string
	{
		auto words = std::string{ };
		if (aHistory.Moved) {
			words = "Moved from " + place_beside(aHistory.From, aNow) + (aHistory.Edited ? " and edited by you." : " by you.");
		} else if (aHistory.Edited) {
			words = "Edited by you.";
		}
		if (aHistory.CommentApart) {
			words += words.empty() ? "" : " ";
			words += std::string{ aHistory.CommentReworded ? "Its comment, changed by you, goes on " : "Its comment goes on " } + place_beside(aHistory.CommentAt, aNow) + ".";
		} else if (aHistory.CommentReworded) {
			words += words.empty() ? "" : " ";
			words += "Its comment was changed by you.";
		}
		return words;
	}

	auto finding_edit_memory::remember(finding_edit_record aRecord) -> bool
	{
		if (!valid(aRecord)) {
			return false;
		}
		const auto at = key{ aRecord.Findings, aRecord.Ordinal };
		if (!Adopted) {
			Touched.insert(at);
		}
		const auto found = Records.find(at);
		if (aRecord.empty()) {
			if (found == Records.end()) {
				return false;
			}
			Records.erase(found);
			return true;
		}
		if (found != Records.end() && found->second.Record == aRecord) {
			return false;
		}
		Records.insert_or_assign(at, entry{ .Record = std::move(aRecord), .Changed = NextChange++ });
		trim();
		return true;
	}

	void finding_edit_memory::adopt(const std::vector<finding_edit_record>& aRecords)
	{
		// What was remembered before the store answered is newer than all of
		// it: the stored records take the oldest places, in their order.
		const auto stored = static_cast<std::uint64_t>(aRecords.size());
		for (auto& [at, kept] : Records) {
			static_cast<void>(at);
			kept.Changed += stored;
		}
		auto place = std::uint64_t{ 0U };
		for (const auto& read : aRecords) {
			const auto at    = key{ read.Findings, read.Ordinal };
			const auto order = place++;
			if (read.empty() || !valid(read) || Touched.contains(at)) {
				continue;
			}
			Records.insert_or_assign(at, entry{ .Record = read, .Changed = order });
		}
		NextChange += stored;
		Touched.clear();
		Adopted = true;
		trim();
	}

	auto finding_edit_memory::recall(const agent_findings_digest& aFindings, const std::uint32_t aOrdinal) const -> finding_edit_record
	{
		const auto found = Records.find(key{ aFindings, aOrdinal });
		if (found != Records.end()) {
			return found->second.Record;
		}
		auto none     = finding_edit_record{ };
		none.Findings = aFindings;
		none.Ordinal  = aOrdinal;
		return none;
	}

	auto finding_edit_memory::records() const -> std::vector<finding_edit_record>
	{
		auto ordered = std::vector<const entry*>{ };
		ordered.reserve(Records.size());
		for (const auto& [at, kept] : Records) {
			static_cast<void>(at);
			ordered.push_back(&kept);
		}
		std::ranges::sort(ordered, { }, &entry::Changed);
		auto result = std::vector<finding_edit_record>{ };
		result.reserve(ordered.size());
		for (const auto* const kept : ordered) {
			result.push_back(kept->Record);
		}
		return result;
	}

	void finding_edit_memory::trim()
	{
		while (Records.size() > maximum_remembered_finding_edits) {
			const auto oldest = std::ranges::min_element(Records, { }, [](const auto& aKept) { return aKept.second.Changed; });
			Records.erase(oldest);
		}
	}

	auto finding_content_of(const dressed_item& aItem, const report_finding& aFinding) -> finding_content
	{
		auto content         = finding_content{ };
		content.Label        = aItem.Label;
		content.Title        = aItem.Heading;
		content.Body         = paragraphs_of(aItem);
		content.Place        = finding_place{ .Path = aFinding.Path, .First = aFinding.First, .Last = aFinding.Last };
		content.Comment      = aFinding.Comment;
		content.CommentPlace = content.Place;
		return content;
	}

	auto edit_report(dressed_report aReport, const std::vector<report_item_edit>& aEdits) -> dressed_report
	{
		if (aEdits.empty()) {
			return aReport;
		}
		// The tally is by label only where the report's own was.
		const auto byLabel = labelled(aReport);
		for (auto& section : aReport.Sections) {
			for (auto& item : section.Items) {
				const auto edit = std::ranges::find(aEdits, item.Outline, &report_item_edit::Outline);
				if (edit == aEdits.end()) {
					continue;
				}
				if (item.Label != edit->Now.Label) {
					item.Label = edit->Now.Label;
					item.Tone  = report_tone_of(item.Label);
				}
				item.Heading = edit->Now.Title;
				if (edit->History.Moved) {
					item.Place = finding_place_text(edit->Now.Place);
					// The answer's link went to the agent's place.
					item.PlaceLink.clear();
				}
				if (paragraphs_of(item) != edit->Now.Body) {
					replace_paragraphs(item, edit->Now.Body);
				}
			}
		}
		if (byLabel) {
			aReport.Tally = label_tally(aReport);
		}
		return aReport;
	}
} // namespace bpr::core
