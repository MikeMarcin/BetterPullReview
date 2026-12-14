#include "bpr/application/writing_hooks.hpp"
#include "bpr/application/agent_launch.hpp"
#include "bpr/application/launch_options.hpp"
#include "bpr/application/skill_guidance.hpp"
#include "bpr/application/tour_agent_context.hpp"
#include "bpr/application/tour_writing_style.hpp"
#include "bpr/application/workbench_runtime_ports.hpp"
#include "bpr/core/agent_grant.hpp"
#include "bpr/core/prompt_features.hpp"
#include "bpr/core/prompt_request.hpp"
#include "writing_hooks_data.hpp"
#include <algorithm>
namespace bpr::application {
	static_assert(detail::WritingDefaults.size() == core::writing_hook_count, "every hook ships a default");
	auto default_writing_hook(core::writing_hook aHook) -> std::string_view
	{
		const auto index = static_cast<std::size_t>(aHook);
		return index < detail::WritingDefaults.size() ? detail::WritingDefaults[index] : std::string_view{ };
	}
	auto flow_version(const core::flow_prompt aKey) -> std::string_view
	{
		const auto rows = core::flow_definitions();
		const auto row  = std::ranges::find(rows, aKey, &core::flow_definition::Key);
		if (row == rows.end()) {
			return { };
		}
		if (aKey == core::flow_prompt::workshop) {
			return "workshop-v1";
		}
		if (aKey == core::flow_prompt::workshop_labels) {
			return "workshop-labels-v1";
		}
		return row->Action ? writing_hook_version_of(*row->Action) : std::string_view{ "flow-v1" };
	}
	auto default_flow_prompt(const core::flow_prompt aKey) -> std::string_view
	{
		using key              = core::flow_prompt;
		constexpr auto comment = std::string_view{ "Use /bpr:suggested-comment for a comment the reviewer can post as it stands. Address the author directly. Explain the problem, its consequence and a concrete fix in plain words. Keep a genuine uncertainty as a question. Avoid praise, apologies and sign-offs." };
		switch (aKey) {
		case key::question: {
			static const auto question = std::string{ "Answer the reviewer’s question about this change. Read the brief and the diff first. Trace changed code through its callers and tests where the workspace permits. Verify a finding at the head before reporting it. Explain what goes wrong and how you know. Focus on material changes in behaviour, including the path with a new flag switched off. Identify what you could not check.\n\nWhen asked for a comment, " } + std::string{ comment };
			return question;
		}
		case key::comment:
		case key::enhance_stop:
		case key::enhance_writing: {
			const auto        styled      = [](core::writing_hook aHook) { return std::string{ default_writing_hook(aHook) } + "\n\n" + std::string{ tour_writing_style() }; };
			static const auto stop        = styled(core::writing_hook::comment);
			static const auto enhanceStop = styled(core::writing_hook::enhance_stop);
			static const auto enhance     = styled(core::writing_hook::enhance_writing);
			return aKey == key::comment ? stop : aKey == key::enhance_stop ? enhanceStop
																		   : enhance;
		}
		case key::tour_draft:
		case key::tour_stop:
		case key::tour_part:
		case key::tour_whole:      return tour_writing_style();
		case key::workshop:        return comment;
		case key::workshop_labels: {
			static const auto labels = std::string{ comment } + "\n\n" + std::string{ default_writing_hook(core::writing_hook::feedback) };
			return labels;
		}
		case key::enhance_shorten: return core::shorten_instructions;
		default:                   {
			const auto rows = core::flow_definitions();
			const auto row  = std::ranges::find(rows, aKey, &core::flow_definition::Key);
			return row != rows.end() && row->Action ? default_writing_hook(*row->Action) : std::string_view{ };
		}
		}
	}
	auto flow_output_contract(const core::flow_prompt aKey) noexcept -> std::string_view
	{
		switch (aKey) {
		case core::flow_prompt::local_description:       return detail::ResultLocalDescription;
		case core::flow_prompt::local_commit_message:    return detail::ResultLocalCommitMessage;
		case core::flow_prompt::local_feedback_evaluate: return detail::ResultLocalFeedbackEvaluate;
		case core::flow_prompt::local_self_review:       return detail::ResultLocalSelfReview;
		case core::flow_prompt::review_suggest_change:   return detail::ResultReviewSuggestChange;
		case core::flow_prompt::review_proposed_fix:     return detail::ResultReviewProposedFix;
		default:                                         return { };
		}
	}
	auto with_flow_contract(const core::flow_prompt aKey, std::string aGuidance) -> std::string
	{
		if (const auto shape = flow_output_contract(aKey); !shape.empty()) {
			aGuidance += "\n\n";
			aGuidance += shape;
		}
		return aGuidance;
	}
	auto flow_run_instructions(const core::writing_hook_settings& aSettings, const core::flow_prompt aKey) -> std::string
	{
		return with_flow_contract(aKey, std::string{ effective_flow_prompt(aSettings, aKey) });
	}
	auto effective_flow_prompt(const core::writing_hook_settings& aSettings, const core::flow_prompt aKey) -> std::string_view
	{
		if (static_cast<std::size_t>(aKey) >= core::flow_prompt_count) {
			return { };
		}
		const auto& edit = aSettings.flow(aKey);
		return edit.Text.empty() ? default_flow_prompt(aKey) : std::string_view{ edit.Text };
	}
	auto writing_hook_version_of(core::writing_hook aHook) noexcept -> std::string_view
	{
		switch (aHook) {
		case core::writing_hook::feedback:                  return review_feedback_hook_version;
		case core::writing_hook::enhance_stop:              return enhance_stop_hook_version;
		case core::writing_hook::enhance_writing:           return enhance_writing_hook_version;
		case core::writing_hook::suggested_comment:         return suggested_comment_hook_version;
		case core::writing_hook::local_description:         return local_description_hook_version;
		case core::writing_hook::local_discussion:          return local_discussion_hook_version;
		case core::writing_hook::local_commit_message:      return local_commit_message_hook_version;
		case core::writing_hook::review_latest_upload:      return review_latest_upload_hook_version;
		case core::writing_hook::review_proposed_fix:       return review_proposed_fix_hook_version;
		case core::writing_hook::review_explain_file:       return review_explain_file_hook_version;
		case core::writing_hook::review_suggest_change:     return review_suggest_change_hook_version;
		case core::writing_hook::local_run_check:           return local_run_check_hook_version;
		case core::writing_hook::writing_style:             return writing_style_hook_version;
		case core::writing_hook::review_update_from_target: return review_update_from_target_hook_version;
		case core::writing_hook::reconcile_move:            return reconcile_move_version;
		case core::writing_hook::review_check_failure:      return review_check_failure_hook_version;
		case core::writing_hook::local_self_review:         return local_self_review_hook_version;
		case core::writing_hook::local_feedback_evaluate:   return local_feedback_evaluate_hook_version;
		case core::writing_hook::local_feedback_reply:      return local_feedback_reply_hook_version;
		case core::writing_hook::comment_labels:            return comment_labels_hook_version;
		case core::writing_hook::comment:                   return tour_stop_comment_hook_version;
		case core::writing_hook::outline:                   return writing_hook_version;
		}
		return writing_hook_version;
	}
	namespace {
		/// [[BPR-2051]] Indexed by `core::writing_hook`. Written out, never
		/// derived from names or order: an ID once shipped is kept.
		constexpr auto Purposes = std::array<std::string_view, core::writing_hook_count>{
			// [[BPR-2274]] "tour.problem" and "tour.solution" are retired.
			"tour.outline",
			"tour.stop-comment",
			"review.feedback",
			"enhance.tour-stop",
			"enhance.writing",
			"review.suggested-comment",
			"local.description",
			"local.discussion",
			"local.commit-message",
			"review.latest-upload",
			"review.proposed-fix",
			"review.explain-file",
			"review.suggest-change",
			"local-draft.run-check",
			// [[BPR-2264]] A Feature's text, by the Feature's name.
			"feature.writing-style",
			// [[BPR-2270]]
			"feature.comment-labels",
			"review.update-from-target",
			// RFC-BPR-0096, owner continue-at-latest amendment.
			"agent.reconcile-move",
			// RFC-BPR-0119 (P02, owner 2026-11-12).
			"review.check-failure",
			// RFC-BPR-0115 ([[BPR-2069]]), owner note 6.
			"local-draft.self-review",
			// RFC-BPR-0123 ([[BPR-2108]]).
			"local-draft.feedback-evaluate",
			// RFC-BPR-0123 ([[BPR-2110]]).
			"local-draft.feedback-reply",
		};
	}
	auto writing_hook_purpose(const core::writing_hook aHook) noexcept -> std::string_view
	{
		const auto index = static_cast<std::size_t>(aHook);
		return index < Purposes.size() ? Purposes[index] : std::string_view{ };
	}
	auto writing_hook_of_purpose(const std::string_view aPurpose) noexcept -> std::optional<core::writing_hook>
	{
		for (std::size_t index = 0; index < Purposes.size(); ++index) {
			if (Purposes[index] == aPurpose) {
				return static_cast<core::writing_hook>(index);
			}
		}
		// Owner look, 2026-11-10: one Enhance writing prompt took the place
		// of the comment's and the note's, so their IDs name it.
		if (aPurpose == "enhance.comment" || aPurpose == "enhance.note") {
			return core::writing_hook::enhance_writing;
		}
		return std::nullopt;
	}
	auto default_writing_hook_digest(const core::writing_hook aHook) -> std::array<std::uint8_t, 32> { return core::writing_digest(default_writing_hook(aHook)); }
	auto writing_application_contract(const core::writing_hook aHook) -> std::string
	{
		auto shared = std::string_view{ detail::WritingContract };
		while (!shared.empty() && (shared.back() == '\n' || shared.back() == ' ')) {
			shared.remove_suffix(1U);
		}
		return std::string{ shared } + "\n\n" + std::string{ aHook == core::writing_hook::outline ? detail::WritingContractOutline : detail::WritingContractRewrite };
	}
	auto default_reconcile_prompt() -> std::string_view { return default_writing_hook(core::writing_hook::reconcile_move); }
	auto effective_reconcile_prompt(const core::writing_hook_settings& aSettings) -> std::string_view
	{
		const auto text = effective_writing_hook(aSettings, core::writing_hook::reconcile_move);
		return text.empty() ? default_reconcile_prompt() : text;
	}
	auto effective_writing_hook(const core::writing_hook_settings& aSettings, core::writing_hook aHook) -> std::string_view
	{
		const auto index = static_cast<std::size_t>(aHook);
		if (index >= aSettings.Overrides.size() || !core::valid(aSettings)) {
			return { };
		}
		if (core::feature_hook(aHook)) {
			return aSettings.Overrides[index].empty() ? default_writing_hook(aHook) : aSettings.Overrides[index];
		}
		const auto flow = core::flow_of_hook(aHook);
		return flow ? effective_flow_prompt(aSettings, *flow) : default_writing_hook(aHook);
	}
	auto workshop_feedback_guidance(const core::writing_hook_settings& aSettings, review_label_helper aHelper) -> std::string_view
	{
		return effective_flow_prompt(aSettings, aHelper == review_label_helper::on ? core::flow_prompt::workshop_labels : core::flow_prompt::workshop);
	}
	static_assert(core::maximum_writing_instruction_bytes <= core::maximum_feedback_guidance_bytes, "every valid feedback override fits a workshop request");
	static_assert(review_feedback_hook_version.size() <= core::maximum_feedback_guidance_version_bytes);
	auto result_instructions(const core::prompt_result aResult) -> std::string
	{
		auto text = std::string{ core::agent_tab_result_contract(aResult) };
		if (aResult == core::prompt_result::report || aResult == core::prompt_result::findings_report) {
			text += "\n\n";
			text += detail::ReportTemplates;
			if (aResult == core::prompt_result::findings_report) {
				text += "\n";
				text += detail::FindingsReport;
			}
		}
		return text;
	}
	auto report_templates_guidance() -> core::supplement_feedback_guidance
	{
		return core::supplement_feedback_guidance{ .Source = core::feedback_guidance_source::shipped, .Version = std::string{ report_templates_version }, .Text = result_instructions(core::prompt_result::findings_report) };
	}
	auto writing_style_preamble() noexcept -> std::string_view
	{
		return "Writing style (the /bpr:writing-style Feature). It governs the wording of the prose a person reads in your answer. The request's own instructions, "
			   "and any output format, schema, template or block they give, win over it on any conflict. In a JSON answer it governs only the text inside string values, "
			   "never keys, structure or other fields.\n\n";
	}
	auto writing_style_instructions(const core::writing_hook_settings& aSettings) -> std::string
	{
		auto text = effective_writing_hook(aSettings, core::writing_hook::writing_style);
		if (text.empty()) {
			text = default_writing_hook(core::writing_hook::writing_style);
		}
		return std::string{ writing_style_preamble() } + std::string{ text };
	}
	auto writing_style_for(const core::writing_hook_settings& aSettings, const bool aHumanAudience, const std::span<const std::string_view> aOwnTexts) -> std::string
	{
		return prompt_features_for(aSettings, { .HumanAudience = aHumanAudience }, aOwnTexts);
	}
	auto comment_labels_preamble() noexcept -> std::string_view
	{
		return "Comment labels (the /bpr:comment-labels Feature). It governs how each comment you write for the reviewer to post begins: a finding's suggested comment, "
			   "a reply written to be posted, a comment you draft or edit. It does not apply to the rest of your answer.\n\n";
	}
	auto comment_labels_instructions(const core::writing_hook_settings& aSettings) -> std::string
	{
		const auto index = static_cast<std::size_t>(core::writing_hook::comment_labels);
		// [[BPR-2270]], owner 2026-11-18: a blanked convention is plain comments.
		if (!core::valid(aSettings) || (!aSettings.Overrides[index].empty() && core::writing_blank(aSettings.Overrides[index]))) {
			return { };
		}
		return std::string{ comment_labels_preamble() } + std::string{ effective_writing_hook(aSettings, core::writing_hook::comment_labels) };
	}
	auto prompt_features_for(const core::writing_hook_settings& aSettings, const prompt_feature_audience aAudience, const std::span<const std::string_view> aOwnTexts) -> std::string
	{
		const auto named  = core::referenced_features(aOwnTexts);
		const auto names  = [&named](const std::string_view aFeature) { return std::ranges::find(named, aFeature) != named.end(); };
		auto       text   = std::string{ };
		const auto labels = aAudience.PostedComments || names(core::comment_labels_feature) ? comment_labels_instructions(aSettings) : std::string{ };
		const auto style  = aAudience.HumanAudience || names(core::writing_style_feature) ? writing_style_instructions(aSettings) : std::string{ };
		for (const auto* const part : { &labels, &style }) {
			if (!part->empty()) {
				text += text.empty() ? *part : "\n\n" + *part;
			}
		}
		return text;
	}
	namespace {
		/// [[BPR-2222]]. One request's classes 2 to 4 for an Agent tab turn.
		auto agent_tab_request(const core::writing_hook_settings& aSettings, const prompt_feature_audience aAudience, const core::prompt_result aResult, const std::span<const std::string_view> aOwnTexts)
			-> core::prompt_request
		{
			auto input           = core::prompt_request_input{ .Result = aResult };
			input.FamilyContract = std::string{ core::agent_tab_contract() };
			// [[BPR-2227]] (AC03). Class 3: the Result's own contract, so a
			// prompt whose text says nothing of its form still answers in it.
			input.ResultContract = result_instructions(aResult);
			for (const auto text : aOwnTexts) {
				input.Typed += input.Typed.empty() ? std::string{ text } : "\n" + std::string{ text };
			}
			// The editable Features as `prompt_features_for` attaches them:
			// Comment labels, then the Writing style, each once.
			const auto named = core::referenced_features(aOwnTexts);
			const auto names = [&named](const std::string_view aFeature) { return std::ranges::find(named, aFeature) != named.end(); };
			if (aAudience.PostedComments || names(core::comment_labels_feature)) {
				input.AudienceFeatures.push_back({ .Name = std::string{ core::comment_labels_feature }, .Text = comment_labels_instructions(aSettings) });
			}
			if (aAudience.HumanAudience || names(core::writing_style_feature)) {
				input.AudienceFeatures.push_back({ .Name = std::string{ core::writing_style_feature }, .Text = writing_style_instructions(aSettings) });
			}
			return core::assemble_prompt_request(input);
		}
	} // namespace

	auto agent_tab_instructions(const core::writing_hook_settings& aSettings, const prompt_feature_audience aAudience, const core::prompt_result aResult, const std::span<const std::string_view> aOwnTexts)
		-> std::string
	{
		return core::appended_contracts(agent_tab_request(aSettings, aAudience, aResult, aOwnTexts));
	}

	auto declared_block_features(const core::prompt_result aResult, const std::span<const std::string_view> aOwnTexts) -> std::vector<std::string>
	{
		return agent_tab_request(core::writing_hook_settings{ }, { }, aResult, aOwnTexts).Features;
	}

	auto agent_tab_turn_declaration_of(const core::agent_entry_point aEntry, const std::optional<core::workshop_operation> aOperation, const std::optional<core::prompt_result> aAsked) noexcept
		-> agent_tab_turn_declaration
	{
		if (aEntry == core::agent_entry_point::analyze_latest_upload || aEntry == core::agent_entry_point::analyze_current_file) {
			return { .Result = core::prompt_result::report, .OwnWords = false };
		}
		if (aEntry == core::agent_entry_point::evaluate_proposed_fix) {
			return { .Result = core::prompt_result::thread_claims, .OwnWords = false };
		}
		const auto suggest = aEntry == core::agent_entry_point::workshop_comment && aOperation == std::optional{ core::workshop_operation::suggest_change };
		const auto asked   = aEntry == core::agent_entry_point::ask_about_selection || aEntry == core::agent_entry_point::ask_about_conversation || aEntry == core::agent_entry_point::open_full_agent_session;
		// A question's own Result where it is one a question answers with.
		const auto own = asked && aAsked && (*aAsked == core::prompt_result::report || *aAsked == core::prompt_result::thread_claims) ? aAsked : std::nullopt;
		return {
			.Result   = suggest                                    ? core::prompt_result::line_suggestion
				: aEntry == core::agent_entry_point::run_ai_review ? core::prompt_result::findings_report
				: own                                              ? *own
																   : core::prompt_result::answer,
			.OwnWords = aEntry == core::agent_entry_point::ask_about_selection || aEntry == core::agent_entry_point::ask_about_conversation
				|| aEntry == core::agent_entry_point::run_ai_review || aEntry == core::agent_entry_point::open_full_agent_session,
		};
	}

	auto preview_prompt_request(const core::writing_hook_settings& aSettings, const prompt_request_preview_input& aInput, const skill_library& aLibrary) -> core::prompt_request
	{
		const auto& entry = core::result_entry(aInput.Result);
		auto        input = core::prompt_request_input{ .Result = aInput.Result, .Text = aInput.Text };
		// [[BPR-2227]]. As a turn carries it: a Report's or Thread claims' own.
		input.ResultContract = aInput.ResultContract.empty() ? result_instructions(aInput.Result) : aInput.ResultContract;
		const auto own       = std::array{ std::string_view{ aInput.Text } };
		if (entry.Family == core::prompt_family::tour) {
			input.FamilyContract = std::string{ tour_agent_guide() };
			input.Material       = { "the tour, its parts and stops", "the stop or part asked about", "the typed words" };
		} else {
			input.FamilyContract = std::string{ core::agent_tab_contract() };
			// As `agent_tab_request` attaches them for an Agent tab turn: a
			// person reads the answer, and it may hold a comment to post.
			input.AudienceFeatures.push_back({ .Name = std::string{ core::comment_labels_feature }, .Text = comment_labels_instructions(aSettings) });
			input.AudienceFeatures.push_back({ .Name = std::string{ core::writing_style_feature }, .Text = writing_style_instructions(aSettings) });
			input.AgentAddenda.push_back({ .Name = "Codex", .Text = std::string{ codex_foreground_helpers_instruction } });
			input.GrantAddenda.push_back(
				{ .Name = "While Use scratch folder is on", .Text = core::agent_scratch_instruction(launch_preview_words(launch_preview_value::scratch_folder), false, core::default_agent_scratch_limit_mib) });
			input.GrantAddenda.push_back({ .Name = "While Building and testing is on", .Text = core::agent_builds_instruction(launch_preview_words(launch_preview_value::workspace)) });
			input.Material = aInput.Place == core::prompt_place::conversation
				? std::vector<std::string>{ "brief.* (the pull request: title, description, branches, changed files)", "the thread and its comments", "the diff it asks about", "the typed words" }
				: std::vector<std::string>{ "brief.* (the pull request: title, description, branches, changed files)", "the diff it asks about", "the open file or selected lines", "the typed words" };
		}
		// Class 5: the skills the text names, each whole, after the line
		// that tells the run what they are.
		const auto guidance = resolve_skill_guidance(aLibrary, own);
		if (!guidance.empty()) {
			input.SkillsDirective = std::string{ inline_skill_directive() };
			for (const auto index : guidance.Skills) {
				if (index < aLibrary.Documents.size()) {
					input.Skills.push_back({ .Name = aLibrary.Documents[index].Entry.Name, .Text = aLibrary.Documents[index].Text });
				}
			}
		}
		return core::assemble_prompt_request(input);
	}

	auto workshop_feedback_supplement(const core::writing_hook_settings& aSettings, review_label_helper aHelper) -> std::optional<core::supplement_feedback_guidance>
	{
		const auto text = workshop_feedback_guidance(aSettings, aHelper);
		if (text.empty()) {
			return std::nullopt;
		}
		auto guidance    = core::supplement_feedback_guidance{ };
		guidance.Source  = aSettings.flow(aHelper == review_label_helper::on ? core::flow_prompt::workshop_labels : core::flow_prompt::workshop).Text.empty() ? core::feedback_guidance_source::shipped : core::feedback_guidance_source::profile_override;
		guidance.Version = flow_version(aHelper == review_label_helper::on ? core::flow_prompt::workshop_labels : core::flow_prompt::workshop);
		guidance.Text    = std::string{ text };
		return guidance;
	}
}
