#include "bpr/core/prompt_results.hpp"

#include "bpr/core/enhance_prompts.hpp"
#include "bpr/core/prompt_features.hpp"
#include "bpr/core/prompt_macro.hpp"
#include "bpr/core/skill_references.hpp"

#include <algorithm>
#include <array>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

/// \file
/// \brief [[BPR-2222]], RFC-BPR-0129. The Result catalog, where each Result
/// may be placed, and the migration of the stored *Ask as*.
namespace bpr::core {
	namespace {
		constexpr auto AllThree = std::array{ suggested_comment_feature, suggested_change_feature, proposed_fix_feature };
		constexpr auto Comment  = std::array{ suggested_comment_feature };

		/// The catalog, in `prompt_result` order (RFC-BPR-0129, "The catalog").
		/// The contract identities of the JSON Results are their schemas; the
		/// others name the rules the application reads.
		constexpr auto Results = std::array{
			prompt_result_entry{ .Result      = prompt_result::answer,
								 .Label       = "Answer",
								 .Description = "A reply in words where it was asked; a long answer becomes a report card and tab by its shape.",
								 .Family      = prompt_family::agent_tab,
								 .Contract    = "bpr.result.answer",
								 .Features    = AllThree,
								 .OpensAs     = "A reply where it was asked" },
			prompt_result_entry{ .Result      = prompt_result::findings_report,
								 .Label       = "Findings report",
								 .Description = "A report with an optional verdict and findings, each at its place, each with its own keep action.",
								 .Family      = prompt_family::agent_tab,
								 .Contract    = "bpr.result.findings-report",
								 .Revision    = 3U,
								 .Features    = AllThree,
								 .OpensAs     = "A report card and tab; Keep summary; each finding's keep action" },
			prompt_result_entry{ .Result      = prompt_result::report,
								 .Label       = "Report",
								 .Description = "A report: a title, a summary, sections and items at their places.",
								 .Family      = prompt_family::agent_tab,
								 .Contract    = "bpr.result.report",
								 .Revision    = 3U,
								 .Features    = AllThree,
								 .OpensAs     = "A report card and tab" },
			prompt_result_entry{ .Result      = prompt_result::thread_claims,
								 .Label       = "Thread claims",
								 .Description = "Whether each review thread was addressed, as a claim for one thread or several.",
								 .Family      = prompt_family::agent_tab,
								 .Contract    = "bpr.result.thread-claims",
								 .Features    = Comment,
								 .OpensAs     = "A claim chip on each thread" },
			prompt_result_entry{ .Result      = prompt_result::line_suggestion,
								 .Label       = "Line suggestion",
								 .Description = "The lines a draft comment is on, as they should read.",
								 .Family      = prompt_family::agent_tab,
								 .Contract    = "bpr.result.line-suggestion",
								 .Json        = true,
								 .OpensAs     = "A suggestion block at the comment's lines" },
			prompt_result_entry{ .Result      = prompt_result::tour_reply,
								 .Label       = "Tour reply",
								 .Description = "A tour chat's reply, and the changes to the tour it proposes.",
								 .Family      = prompt_family::tour,
								 .Contract    = "bpr.tour-ask.v2",
								 .Revision    = 2U,
								 .Json        = true,
								 .OpensAs     = "The tour chat's reply and proposals" },
			prompt_result_entry{ .Result      = prompt_result::tour_draft,
								 .Label       = "Tour draft",
								 .Description = "A drafted tour's stops.",
								 .Family      = prompt_family::tour,
								 .Contract    = "bpr.tour-draft.v2",
								 .Revision    = 2U,
								 .Json        = true,
								 .OpensAs     = "Draft tour's stops" },
			prompt_result_entry{ .Result      = prompt_result::tour_outline,
								 .Label       = "Tour outline",
								 .Description = "A tour's outline: its stops, each with its source.",
								 .Family      = prompt_family::writing,
								 .Contract    = "bpr.review-preparation.result.v1#outline",
								 .Json        = true,
								 .OpensAs     = "The tour's outline" },
			prompt_result_entry{ .Result      = prompt_result::tour_stop_comment,
								 .Label       = "Tour stop comment",
								 .Description = "One tour stop's text.",
								 .Family      = prompt_family::writing,
								 .Contract    = "bpr.review-preparation.result.v1#rewrite",
								 .Json        = true,
								 .OpensAs     = "One stop's text" },
			prompt_result_entry{ .Result      = prompt_result::rewrite_text,
								 .Label       = "Rewrite text",
								 .Description = "Replaces the text being written.",
								 .Family      = prompt_family::writing,
								 .Contract    = "bpr.review-preparation.result.v1#rewrite",
								 .Json        = true,
								 .OpensAs     = "Replaces the text being written" },
			prompt_result_entry{ .Result      = prompt_result::description,
								 .Label       = "Description",
								 .Description = "A local draft's title and description.",
								 .Family      = prompt_family::writing,
								 .Contract    = "bpr.review-preparation.result.v1#rewrite",
								 .Json        = true,
								 .OpensAs     = "A local draft's title and description" },
			prompt_result_entry{ .Result      = prompt_result::commit_message,
								 .Label       = "Commit message",
								 .Description = "A local draft's commit message.",
								 .Family      = prompt_family::writing,
								 .Contract    = "bpr.review-preparation.result.v1#rewrite",
								 .Json        = true,
								 .OpensAs     = "A local draft's commit message" },
			prompt_result_entry{ .Result      = prompt_result::draft_proposals,
								 .Label       = "Draft proposals",
								 .Description = "The local discussion's reply in words, then the proposals to accept.",
								 .Family      = prompt_family::local_draft,
								 .Contract    = "bpr.result.draft-proposals",
								 .OpensAs     = "The local discussion's reply and proposals to accept" },
			prompt_result_entry{ .Result      = prompt_result::check_plan_report,
								 .Label       = "Check plan & report",
								 .Description = "A local draft's planned check, then its report.",
								 .Family      = prompt_family::local_draft,
								 .Contract    = "bpr.result.check-plan-report",
								 .OpensAs     = "A local draft's planned check and its report" },
		};
		static_assert(Results.size() == prompt_result_count, "the catalog has every Result");

		constexpr auto ResultNames = std::array<std::string_view, prompt_result_count>{
			"answer",
			"findings-report",
			"report",
			"thread-claims",
			"line-suggestion",
			"tour-reply",
			"tour-draft",
			"tour-outline",
			"tour-stop-comment",
			"rewrite-text",
			"local-description",
			"commit-message",
			"draft-proposals",
			"check-plan-report",
		};

		[[nodiscard]] auto tour_place(const prompt_place aPlace) noexcept -> bool { return aPlace == prompt_place::tour_stop || aPlace == prompt_place::tour_whole; }
	} // namespace

	auto stable_name(const prompt_family aFamily) noexcept -> std::string_view
	{
		switch (aFamily) {
		case prompt_family::agent_tab:   return "agent-tab";
		case prompt_family::writing:     return "writing";
		case prompt_family::tour:        return "tour";
		case prompt_family::local_draft: return "local-draft";
		}
		return "unknown";
	}

	auto stable_name(const prompt_result aResult) noexcept -> std::string_view
	{
		const auto index = static_cast<std::size_t>(aResult);
		return index < ResultNames.size() ? ResultNames.at(index) : std::string_view{ "unknown" };
	}

	auto find_prompt_result(const std::string_view aName) noexcept -> std::optional<prompt_result>
	{
		const auto found = std::ranges::find(ResultNames, aName);
		if (found == ResultNames.end()) {
			return std::nullopt;
		}
		return static_cast<prompt_result>(std::distance(ResultNames.begin(), found));
	}

	auto prompt_results() noexcept -> std::span<const prompt_result_entry> { return Results; }

	auto result_entry(const prompt_result aResult) noexcept -> const prompt_result_entry&
	{
		const auto index = static_cast<std::size_t>(aResult);
		return Results.at(index < Results.size() ? index : 0U);
	}

	auto result_carries_feature(const prompt_result aResult, const std::string_view aFeature) noexcept -> bool
	{
		return std::ranges::find(result_entry(aResult).Features, aFeature) != result_entry(aResult).Features.end();
	}

	auto stable_name(const feature_refusal aRefusal) noexcept -> std::string_view
	{
		switch (aRefusal) {
		case feature_refusal::unknown:     return "unknown";
		case feature_refusal::json_result: return "json-result";
		case feature_refusal::not_carried: return "not-carried";
		}
		return "unknown";
	}

	auto feature_refusal_for(const prompt_result aResult, const std::string_view aFeature) noexcept -> std::optional<feature_refusal>
	{
		const auto* const feature = find_prompt_feature(aFeature);
		if (feature == nullptr) {
			return feature_refusal::unknown;
		}
		if (result_entry(aResult).Json) {
			return feature_refusal::json_result;
		}
		if (feature->Attachment == prompt_feature_attachment::referenced && !result_carries_feature(aResult, aFeature)) {
			return feature_refusal::not_carried;
		}
		return std::nullopt;
	}

	auto feature_refusal_text(const feature_refusal aRefusal, const prompt_result aResult, const std::string_view aFeature) -> std::string
	{
		const auto result = std::string{ result_entry(aResult).Label };
		switch (aRefusal) {
		case feature_refusal::unknown: return "No Feature is named " + std::string{ aFeature } + ".";
		case feature_refusal::json_result:
			return "A " + result + " answers one JSON object, which carries no Feature.";
		case feature_refusal::not_carried: {
			const auto* const feature = find_prompt_feature(aFeature);
			return "A " + result + " has no place for a " + std::string{ feature != nullptr ? feature->Label : aFeature } + ".";
		}
		}
		return { };
	}

	auto complete_feature_references(std::string_view aPrefix, const std::optional<prompt_result> aResult) -> std::vector<feature_completion>
	{
		auto bare = std::string_view{ };
		if (aPrefix.starts_with(feature_qualifier)) {
			bare = aPrefix.substr(feature_qualifier.size());
		} else if (feature_qualifier.starts_with(aPrefix)) {
			bare = { };
		} else if (aPrefix.find(':') != std::string_view::npos) {
			return { };
		} else {
			bare = aPrefix;
		}
		auto rows = std::vector<feature_completion>{ };
		for (const auto& feature : prompt_features()) {
			if (!feature.Name.starts_with(bare)) {
				continue;
			}
			rows.push_back({ .Insert  = std::string{ feature_qualifier } + std::string{ feature.Name },
							 .Name    = feature.Name,
							 .Refusal = aResult ? feature_refusal_for(*aResult, feature.Name) : std::nullopt });
		}
		return rows;
	}

	auto result_of_hook(const writing_hook aHook) noexcept -> std::optional<prompt_result>
	{
		switch (aHook) {
		case writing_hook::outline:              return prompt_result::tour_outline;
		case writing_hook::comment:              return prompt_result::tour_stop_comment;
		case writing_hook::enhance_stop:
		case writing_hook::enhance_writing:      return prompt_result::rewrite_text;
		case writing_hook::local_description:    return prompt_result::description;
		case writing_hook::local_discussion:     return prompt_result::draft_proposals;
		case writing_hook::local_commit_message: return prompt_result::commit_message;
		case writing_hook::review_latest_upload:
		case writing_hook::review_explain_file:  return prompt_result::report;
		// The old ID's "proposed fix" is Was this addressed?, not the Feature.
		case writing_hook::review_proposed_fix:   return prompt_result::thread_claims;
		case writing_hook::review_suggest_change: return prompt_result::line_suggestion;
		case writing_hook::local_run_check:       return prompt_result::check_plan_report;
		// RFC-BPR-0115 ([[BPR-2069]]). Review my change: prose, then the
		// bpr-findings block its cards are made from.
		case writing_hook::local_self_review: return prompt_result::findings_report;
		// The comment workshop, the typed question's comment style, and the
		// two update runs answer in words. RFC-BPR-0123 ([[BPR-2108]],
		// [[BPR-2110]]): Evaluate feedback and Draft replies answer in prose,
		// then the block their own prompts define.
		case writing_hook::local_feedback_evaluate:
		case writing_hook::local_feedback_reply:
		case writing_hook::feedback:
		case writing_hook::suggested_comment:
		case writing_hook::review_update_from_target:
		case writing_hook::reconcile_move:
		case writing_hook::review_check_failure:      return prompt_result::answer;
		case writing_hook::writing_style:
		case writing_hook::comment_labels:            return std::nullopt;
		}
		return std::nullopt;
	}

	auto prompt_result_allowed(const prompt_place aPlace, const prompt_subject aSubject, const prompt_result aResult) noexcept -> bool
	{
		if (!prompt_subject_allowed(aPlace, aSubject)) {
			return false;
		}
		switch (aResult) {
		case prompt_result::answer:
		case prompt_result::report: return aPlace == prompt_place::agent_tab || aPlace == prompt_place::conversation;
		case prompt_result::findings_report:
			return aPlace == prompt_place::agent_tab && (aSubject == prompt_subject::pull_request || aSubject == prompt_subject::open_file || aSubject == prompt_subject::selected_commits);
		case prompt_result::thread_claims: return aPlace == prompt_place::conversation;
		case prompt_result::tour_reply:    return tour_place(aPlace);
		// A flow Result opens only in its flow, never at a chip's place.
		case prompt_result::line_suggestion:
		case prompt_result::tour_draft:
		case prompt_result::tour_outline:
		case prompt_result::tour_stop_comment:
		case prompt_result::rewrite_text:
		case prompt_result::description:
		case prompt_result::commit_message:
		case prompt_result::draft_proposals:
		case prompt_result::check_plan_report: return false;
		}
		return false;
	}

	auto flow_of_result(const prompt_result aResult) noexcept -> std::optional<prompt_flow>
	{
		// RFC-BPR-0129 (Q5): "the Enhance menu first". Every other flow
		// Result stays its shipped prompt's alone until its control offers
		// more than one.
		if (aResult == prompt_result::rewrite_text) {
			return prompt_flow::enhance;
		}
		return std::nullopt;
	}

	auto prompt_result_authorable(const prompt_place aPlace, const prompt_subject aSubject, const prompt_result aResult) noexcept -> bool
	{
		return prompt_result_allowed(aPlace, aSubject, aResult) || (prompt_subject_allowed(aPlace, aSubject) && flow_of_result(aResult).has_value());
	}

	auto shipped_flow_prompt(const prompt_flow aFlow) -> flow_prompt_choice
	{
		switch (aFlow) {
		case prompt_flow::enhance: return { .Id = "flow.enhance.writing", .Name = "Enhance", .Shipped = true };
		}
		return { };
	}

	namespace {
		constexpr auto shorten_id = std::string_view{ "flow.enhance.shorten" };

		[[nodiscard]] auto offered_in(const prompt_macro& aMacro, const prompt_flow aFlow) -> bool
		{
			return !aMacro.BuiltIn && aMacro.On && flow_of_result(aMacro.Body.Result) == std::optional{ aFlow };
		}
	}

	auto enhance_prompt_override(const std::string_view aId, const std::span<const prompt_macro> aMacros) -> std::optional<std::string>
	{
		if (aId == shorten_id) {
			return "Make this text shorter. Remove repetition and filler. Keep the author's meaning, tone, technical details, code and links intact. Return the original if it is already concise.";
		}
		const auto chosen = std::ranges::find_if(aMacros, [aId](const prompt_macro& aMacro) { return offered_in(aMacro, prompt_flow::enhance) && aMacro.Id == aId; });
		if (chosen == aMacros.end() || aId == shipped_flow_prompt(prompt_flow::enhance).Id) {
			return std::nullopt;
		}
		return chosen->Body.Template;
	}

	auto flow_prompt_choices(const prompt_flow aFlow, const std::span<const prompt_macro> aMacros) -> std::vector<flow_prompt_choice>
	{
		auto choices = std::vector{ shipped_flow_prompt(aFlow) };
		if (aFlow == prompt_flow::enhance) {
			choices.push_back({ .Id = std::string{ shorten_id }, .Name = "Make it shorter", .Shipped = true });
		}
		for (const auto& macro : aMacros) {
			if (!offered_in(macro, aFlow) || std::ranges::contains(choices, macro.Id, &flow_prompt_choice::Id)) {
				continue;
			}
			choices.push_back({ .Id = macro.Id, .Name = macro.Body.Name, .Shipped = false });
		}
		return choices;
	}

	auto coerced_prompt_result(const prompt_place aPlace, const prompt_subject aSubject, const prompt_result aResult) noexcept -> prompt_result
	{
		if (prompt_result_allowed(aPlace, aSubject, aResult)) {
			return aResult;
		}
		return tour_place(aPlace) ? prompt_result::tour_reply : prompt_result::answer;
	}

	auto result_of_kind(const prompt_ask aKind, const prompt_place aPlace) noexcept -> prompt_result
	{
		if (aKind == prompt_ask::review) {
			return prompt_result::findings_report;
		}
		return tour_place(aPlace) ? prompt_result::tour_reply : prompt_result::answer;
	}

	auto kind_of_result(const prompt_result aResult, const prompt_place aPlace) noexcept -> std::optional<prompt_ask>
	{
		if (aResult == prompt_result::findings_report) {
			return prompt_ask::review;
		}
		if (aResult == (tour_place(aPlace) ? prompt_result::tour_reply : prompt_result::answer)) {
			return prompt_ask::question;
		}
		return std::nullopt;
	}

	auto stored_prompt_result(const std::string_view aName, const prompt_place aPlace, const std::optional<prompt_result> aShipped) noexcept -> std::optional<prompt_result>
	{
		if (const auto result = find_prompt_result(aName)) {
			return result;
		}
		// [[BPR-2281]]. `description` was a kind for a few hours of 0.5.0's
		// development ([[BPR-2280]]): a question. The Description Result is
		// named `local-description`, so the two never meet.
		auto kind = std::optional<prompt_ask>{ };
		if (aName == "question" || aName == "description") {
			kind = prompt_ask::question;
		} else if (aName == "review") {
			kind = prompt_ask::review;
		}
		if (!kind) {
			return std::nullopt;
		}
		// A changed shipped prompt takes its Result from the table, unless
		// the person changed the kind from the shipped one.
		if (aShipped && kind_of_result(*aShipped, aPlace).value_or(prompt_ask::question) == *kind) {
			return aShipped;
		}
		return result_of_kind(*kind, aPlace);
	}

	auto exchanged_result_name(const prompt_result aResult, const prompt_place aPlace) noexcept -> std::string_view
	{
		if (const auto kind = kind_of_result(aResult, aPlace)) {
			return stable_name(*kind);
		}
		return stable_name(aResult);
	}
} // namespace bpr::core
