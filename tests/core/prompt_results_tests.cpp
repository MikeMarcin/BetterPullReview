// [[BPR-2222]], RFC-BPR-0129 milestone 1, without Qt: the Result catalog, the
// registry's five Features, where each Result may be placed, the migration of
// the stored kind, a request's instruction classes, and the Feature blocks an
// answer carries with the declared-block trust rule.
#include "bpr/core/enhance_prompts.hpp"
#include "bpr/core/feature_blocks.hpp"
#include "bpr/core/prompt_editor.hpp"
#include "bpr/core/prompt_features.hpp"
#include "bpr/core/prompt_macro.hpp"
#include "bpr/core/prompt_request.hpp"
#include "bpr/core/prompt_results.hpp"
#include "bpr/core/prompt_surfaces.hpp"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <iostream>
#include <string>
#include <string_view>
#include <vector>

namespace {
	using namespace bpr::core;

	auto expect(const bool aCondition, const std::string_view aMessage) -> void
	{
		if (!aCondition) {
			std::cerr << "FAILED: " << aMessage << '\n';
			std::exit(EXIT_FAILURE);
		}
	}

	auto lower(std::string aText) -> std::string
	{
		std::ranges::transform(aText, aText.begin(), [](const char aCharacter) { return static_cast<char>(aCharacter >= 'A' && aCharacter <= 'Z' ? aCharacter - 'A' + 'a' : aCharacter); });
		return aText;
	}

	/// AC01, AC17. Fourteen Results, each with its family, contract and
	/// revision; JSON Results and the tour chats carry no Feature; nothing is
	/// called a skill.
	void test_catalog()
	{
		const auto results = prompt_results();
		expect(results.size() == prompt_result_count && prompt_result_count == 14U, "fourteen Results");
		auto names = std::vector<std::string_view>{ };
		for (std::size_t index = 0U; index < results.size(); ++index) {
			const auto& entry = results[index];
			const auto  name  = stable_name(entry.Result);
			expect(static_cast<std::size_t>(entry.Result) == index && &result_entry(entry.Result) == &entry, "the catalog is in enum order");
			expect(find_prompt_result(name) == entry.Result && std::ranges::find(names, name) == names.end(), std::string{ "a unique stable name that reads back: " } + std::string{ name });
			names.push_back(name);
			expect(!entry.Label.empty() && !entry.Description.empty() && !entry.Contract.empty() && entry.Revision >= 1U && !entry.OpensAs.empty(), std::string{ name } + " has its label, description, contract and revision");
			for (const auto text : { entry.Label, entry.Description, entry.OpensAs }) {
				expect(lower(std::string{ text }).find("skill") == std::string::npos, std::string{ name } + " is never called a skill");
			}
			expect(!entry.Json || entry.Features.empty(), std::string{ name } + ": a JSON Result carries no Feature");
		}
		expect(!find_prompt_result("question") && !find_prompt_result("Answer") && !find_prompt_result(""), "only stable names name a Result");
		using enum prompt_result;
		expect(result_entry(answer).Family == prompt_family::agent_tab && result_entry(tour_reply).Family == prompt_family::tour && result_entry(rewrite_text).Family == prompt_family::writing
				   && result_entry(check_plan_report).Family == prompt_family::local_draft,
			   "each Result is in its family");
		expect(result_entry(tour_draft).Contract == "bpr.tour-draft.v2" && result_entry(tour_reply).Contract == "bpr.tour-ask.v2", "the tour contracts are the current versions ([[BPR-2274]])");
		for (const auto result : { answer, findings_report, report }) {
			expect(result_carries_feature(result, suggested_comment_feature) && result_carries_feature(result, suggested_change_feature) && result_carries_feature(result, proposed_fix_feature),
				   std::string{ stable_name(result) } + " carries all three");
		}
		expect(result_carries_feature(thread_claims, suggested_comment_feature) && !result_carries_feature(thread_claims, suggested_change_feature), "Thread claims carries Suggested comment alone");
		for (const auto result : { tour_reply, tour_draft, line_suggestion, draft_proposals, check_plan_report }) {
			expect(result_entry(result).Features.empty(), std::string{ stable_name(result) } + " carries none");
		}
		for (std::size_t family = 0U; family < prompt_family_count; ++family) {
			expect(stable_name(static_cast<prompt_family>(family)) != "unknown" && !family_contract_identity(static_cast<prompt_family>(family)).empty(), "every family has a name and a contract");
		}
	}

	/// The registry's five Features: the two editable ones keep their
	/// behaviour; the three block Features are immutable, referenced, with a
	/// contract and a block.
	void test_features()
	{
		expect(prompt_features().size() == 5U, "five Features");
		for (const auto name : { writing_style_feature, comment_labels_feature }) {
			const auto* const feature = find_prompt_feature(name);
			expect(feature != nullptr && feature->Editable && feature->Hook && feature->Attachment == prompt_feature_attachment::audience && feature->Contract.empty() && feature->Block.empty(),
				   std::string{ name } + " stays editable, attached by audience");
		}
		for (const auto name : { suggested_comment_feature, suggested_change_feature, proposed_fix_feature }) {
			const auto* const feature = find_prompt_feature(name);
			expect(feature != nullptr && !feature->Editable && !feature->Hook && feature->Attachment == prompt_feature_attachment::referenced && !feature->Contract.empty() && !feature->Block.empty()
					   && feature_of_block(feature->Block) == feature,
				   std::string{ name } + " is immutable and referenced, with its contract and block");
			expect(feature->Contract.find("/bpr:" + std::string{ name }) != std::string_view::npos, std::string{ name } + "'s contract names its reference");
			expect(lower(std::string{ feature->Label }).find("skill") == std::string::npos && lower(std::string{ feature->Contract }).find("skill") == std::string::npos, std::string{ name } + " is never called a skill");
		}
		expect(!feature_of_block("") && !feature_of_block("cpp") && feature_of_block("suggestion")->Name == suggested_change_feature, "a block's info word names its Feature");
		// The refusal the picker shows on a disabled row.
		expect(!feature_refusal_for(prompt_result::answer, suggested_change_feature) && !feature_refusal_for(prompt_result::answer, writing_style_feature), "an Answer may name every Feature");
		expect(feature_refusal_for(prompt_result::tour_reply, suggested_comment_feature) == feature_refusal::json_result && feature_refusal_for(prompt_result::tour_reply, writing_style_feature) == feature_refusal::json_result,
			   "in a tour chat every Feature is refused: its Result is JSON");
		expect(feature_refusal_for(prompt_result::thread_claims, proposed_fix_feature) == feature_refusal::not_carried && feature_refusal_for(prompt_result::draft_proposals, suggested_comment_feature) == feature_refusal::not_carried,
			   "a Feature its Result has no place for is refused");
		expect(feature_refusal_for(prompt_result::answer, "nope") == feature_refusal::unknown, "an unknown name is refused");
		expect(feature_refusal_text(feature_refusal::not_carried, prompt_result::thread_claims, proposed_fix_feature) == "A Thread claims has no place for a Proposed fix."
				   && feature_refusal_text(feature_refusal::json_result, prompt_result::tour_reply, suggested_comment_feature).find("JSON") != std::string::npos,
			   "the refusal names the Result and the Feature");
	}

	/// AC02 (core decision), AC08. Where each Result may be placed, coercion,
	/// and the migration of the stored kind.
	void test_placements_and_migration()
	{
		using enum prompt_result;
		using P = prompt_place;
		using S = prompt_subject;
		expect(prompt_result_allowed(P::agent_tab, S::pull_request, findings_report) && prompt_result_allowed(P::agent_tab, S::open_file, findings_report) && prompt_result_allowed(P::agent_tab, S::selected_commits, findings_report),
			   "a Findings report about the pull request, a file or the selected commits");
		expect(!prompt_result_allowed(P::agent_tab, S::selected_lines, findings_report) && !prompt_result_allowed(P::conversation, S::conversation, findings_report), "never about lines or in a conversation");
		expect(prompt_result_allowed(P::conversation, S::conversation, thread_claims) && !prompt_result_allowed(P::agent_tab, S::pull_request, thread_claims), "Thread claims in a conversation only");
		expect(prompt_result_allowed(P::tour_stop, S::stop, tour_reply) && prompt_result_allowed(P::tour_whole, S::tour, tour_reply) && !prompt_result_allowed(P::tour_stop, S::stop, answer) && !prompt_result_allowed(P::agent_tab, S::pull_request, tour_reply),
			   "a Tour reply in a tour chat, and only there");
		for (const auto result : { line_suggestion, tour_draft, tour_outline, tour_stop_comment, rewrite_text, description, commit_message, draft_proposals, check_plan_report }) {
			for (std::size_t place = 0U; place < prompt_place_count; ++place) {
				for (std::size_t subject = 0U; subject < prompt_subject_count; ++subject) {
					expect(!prompt_result_allowed(static_cast<prompt_place>(place), static_cast<prompt_subject>(subject), result), std::string{ stable_name(result) } + " opens only in its flow");
				}
			}
		}
		expect(!prompt_result_allowed(P::agent_tab, S::conversation, answer), "the About must fit the place");
		expect(coerced_prompt_result(P::conversation, S::conversation, findings_report) == answer && coerced_prompt_result(P::tour_stop, S::stop, answer) == tour_reply
				   && coerced_prompt_result(P::agent_tab, S::pull_request, report) == report,
			   "a placement the Result cannot open in is coerced, and an allowed one kept");
		// The stored kind (RFC-BPR-0129, "Migrating stored suggested prompts").
		expect(result_of_kind(prompt_ask::review, P::agent_tab) == findings_report && result_of_kind(prompt_ask::question, P::agent_tab) == answer && result_of_kind(prompt_ask::question, P::tour_whole) == tour_reply,
			   "review is a Findings report; question an Answer, or a Tour reply at a tour place");
		expect(stored_prompt_result("review", P::agent_tab) == findings_report && stored_prompt_result("question", P::tour_stop) == tour_reply && stored_prompt_result("description", P::agent_tab) == answer,
			   "a stored kind migrates by kind and place");
		expect(stored_prompt_result("report", P::agent_tab) == report && !stored_prompt_result("findings", P::agent_tab), "a Result's stable name reads as itself; anything else is none");
		expect(stored_prompt_result("question", P::agent_tab, report) == report && stored_prompt_result("review", P::agent_tab, report) == findings_report,
			   "a changed shipped prompt keeps its table Result unless its stored kind was changed");
		expect(stored_prompt_result("review", P::agent_tab, findings_report) == findings_report && stored_prompt_result("question", P::agent_tab, findings_report) == answer,
			   "a shipped review changed to a question maps by kind");
		expect(exchanged_result_name(answer, P::agent_tab) == "question" && exchanged_result_name(findings_report, P::agent_tab) == "review" && exchanged_result_name(tour_reply, P::tour_stop) == "question"
				   && exchanged_result_name(report, P::agent_tab) == "report",
			   "an exchanged file names a kind an older build reads where one exists");
		for (const auto& entry : prompt_results()) {
			for (std::size_t place = 0U; place < prompt_place_count; ++place) {
				const auto here = static_cast<prompt_place>(place);
				expect(stored_prompt_result(exchanged_result_name(entry.Result, here), here) == (kind_of_result(entry.Result, here) ? result_of_kind(*kind_of_result(entry.Result, here), here) : entry.Result),
					   std::string{ "an exchanged Result reads back: " } + std::string{ stable_name(entry.Result) });
			}
		}
	}

	/// AC08. Each shipped prompt has the Result of its row in the per-ID table.
	void test_shipped_results()
	{
		const auto shipped = shipped_prompt_macros();
		const auto result  = [&shipped](const std::string_view aId) {
			const auto found = std::ranges::find_if(shipped, [aId](const prompt_builtin& aBuiltin) { return aBuiltin.Macro.Id == aId; });
			expect(found != shipped.end(), std::string{ "shipped: " } + std::string{ aId });
			return found->Macro.Body.Result;
		};
		using enum prompt_result;
		for (const auto* const id : { "agent-tab.review-pull-request", "agent-tab.review-open-file", "commits.review" }) {
			expect(result(id) == findings_report, std::string{ id } + " is a Findings report");
		}
		expect(result("agent-tab.what-could-break") == report && result("agent-tab.what-changed") == report && result("agent-tab.explain-file") == report, "What could break, What changed and Explain this file are Reports");
		expect(result("conversation.was-addressed") == thread_claims, "Was this addressed? is Thread claims");
		for (const auto* const id : { "agent-tab.explain-line", "agent-tab.explain-block", "conversation.summarize", "conversation.concern-right", "conversation.draft-reply", "conversation.explain-note-code", "commits.explain" }) {
			expect(result(id) == answer, std::string{ id } + " is an Answer");
		}
		for (const auto& builtin : shipped) {
			const auto& macro = builtin.Macro;
			if (macro.Place == prompt_place::tour_stop || macro.Place == prompt_place::tour_whole) {
				expect(macro.Body.Result == tour_reply, macro.Id + " is a Tour reply");
			}
			expect(prompt_result_allowed(macro.Place, macro.Body.Subject, macro.Body.Result) && prompt_macro_valid(macro), macro.Id + "'s Result opens at its place");
		}
		// A placement on a surface whose place the Result cannot open in is
		// kept and coerced.
		const auto reviewFile = std::ranges::find_if(shipped, [](const prompt_builtin& aBuiltin) { return aBuiltin.Macro.Id == "agent-tab.review-open-file"; })->Macro;
		expect(placed_on(reviewFile, prompt_surface::pull_request_menu).Body.Result == findings_report, "a file review in the pull request's menu keeps its own About and Result");
		expect(placed_on(reviewFile, prompt_surface::thread_menu).Body.Result == answer, "a file review placed in a thread's menu is coerced to an Answer");
		const auto explain = std::ranges::find_if(shipped, [](const prompt_builtin& aBuiltin) { return aBuiltin.Macro.Id == "agent-tab.explain-line"; })->Macro;
		expect(placed_on(explain, prompt_surface::tour_stop).Body.Result == tour_reply, "an Answer placed in a tour chat is coerced to a Tour reply");
		// [[BPR-2227]], AC08's last clause: each shipped prompt names the
		// Features of its row in its own text, so its answer's blocks are
		// declared; its shown name is unchanged.
		const auto features = [&shipped](const std::string_view aId) {
			const auto found = std::ranges::find_if(shipped, [aId](const prompt_builtin& aBuiltin) { return aBuiltin.Macro.Id == aId; });
			const auto text  = std::array{ std::string_view{ found->Macro.Body.Template } };
			return referenced_features(text);
		};
		const auto both = std::vector<std::string>{ "suggested-comment", "suggested-change" };
		expect(features("agent-tab.review-pull-request") == both && features("agent-tab.review-open-file") == both, "the review prompts name Suggested comment and Suggested change");
		expect(features("agent-tab.what-could-break") == std::vector<std::string>{ "suggested-change" }, "What could this change break? names Suggested change");
		expect(features("conversation.draft-reply") == std::vector<std::string>{ "suggested-comment" }, "Draft a reply names Suggested comment");
		for (const auto* const id : { "agent-tab.explain-line", "agent-tab.explain-block", "conversation.summarize", "conversation.concern-right", "conversation.explain-note-code", "agent-tab.what-changed",
									  "agent-tab.explain-file", "conversation.was-addressed" }) {
			expect(features(id).empty(), std::string{ id } + " names no Feature");
		}
		const auto name = [&shipped](const std::string_view aId) { return std::ranges::find_if(shipped, [aId](const prompt_builtin& aBuiltin) { return aBuiltin.Macro.Id == aId; })->Macro.Body.Name; };
		expect(name("agent-tab.what-could-break") == "What could this change break?" && name("conversation.draft-reply") == "Draft a reply to this conversation", "their names read as before");
	}

	/// [[BPR-2227]], AC03 (core). An Agent tab turn's Result carries its own
	/// contract, so a one-sentence prompt still answers in its shape; an
	/// Answer carries none.
	void test_agent_tab_result_contracts()
	{
		const auto holds = [](const prompt_result aResult, const std::string_view aPart) { return agent_tab_result_contract(aResult).find(aPart) != std::string_view::npos; };
		expect(holds(prompt_result::findings_report, "bpr.result.findings-report") && holds(prompt_result::findings_report, "verdict") && holds(prompt_result::findings_report, "bpr-findings"),
			   "a Findings report asks for a verdict, findings and the findings block");
		expect(holds(prompt_result::report, "bpr.result.report") && holds(prompt_result::report, "level-two heading"), "a Report asks for the report's shape");
		expect(holds(prompt_result::thread_claims, "bpr.result.thread-claims") && holds(prompt_result::thread_claims, "Not addressed"), "Thread claims asks for a claim");
		expect(agent_tab_result_contract(prompt_result::answer).empty() && agent_tab_result_contract(prompt_result::rewrite_text).empty(), "an Answer, and a flow's Result, carry none here");
		auto input           = prompt_request_input{ };
		input.Result         = prompt_result::report;
		input.Text           = "Tell me about the resize in a sentence.";
		input.ResultContract = std::string{ agent_tab_result_contract(prompt_result::report) };
		const auto request   = assemble_prompt_request(input);
		expect(std::ranges::any_of(request.Parts, [](const prompt_request_part& aPart) { return aPart.Class == prompt_request_class::result_contract && aPart.Text.starts_with("Result: Report"); }),
			   "it is sent as class 3");
	}

	/// [[BPR-2227]], AC14 (core). A person's own Rewrite text prompt: it may
	/// be written, Enhance offers it after the shipped prompt, and no chat
	/// offers it.
	void test_flow_prompts()
	{
		const auto catalog = flow_definitions();
		expect(catalog.size() == 26U, "every fixed flow including the alternate built-in Enhance");
		auto settings = writing_hook_settings{ };
		for (std::size_t index = 0; index < catalog.size(); ++index) {
			const auto& row = catalog[index];
			expect(row.Id.starts_with("flow.") && !row.Name.empty() && static_cast<std::size_t>(row.Key) == index && find_flow(row.Id) == row.Key, "unique stable flow ID and matching key");
			if (row.Action) {
				expect(flow_of_hook(*row.Action) == row.Key && result_of_hook(*row.Action) == row.Result, "one fixed Result per action");
			}
			expect(row.SuggestedComment == (row.Key == flow_prompt::question || row.Key == flow_prompt::workshop || row.Key == flow_prompt::workshop_labels), "the question and both workshops carry Suggested comment");
			settings.flow(row.Key).Text = "Follow the evidence.";
		}
		expect(valid(settings) && !find_flow("review.feedback") && !flow_of_hook(writing_hook::suggested_comment) && !flow_of_hook(writing_hook::comment_labels), "retired IDs and editable Features are distinct from flows");
		settings.flow(flow_prompt::question).Text = "   ";
		expect(!valid(settings), "a blank edit cannot erase the typed question prompt");
		expect(flow_of_result(prompt_result::rewrite_text) == prompt_flow::enhance && !flow_of_result(prompt_result::answer) && !flow_of_result(prompt_result::tour_outline), "Rewrite text is Enhance's");
		expect(prompt_result_authorable(prompt_place::agent_tab, prompt_subject::pull_request, prompt_result::rewrite_text) && !prompt_result_allowed(prompt_place::agent_tab, prompt_subject::pull_request, prompt_result::rewrite_text)
				   && !prompt_result_authorable(prompt_place::agent_tab, prompt_subject::pull_request, prompt_result::tour_outline),
			   "a person may write a Rewrite text prompt, which opens at no chat's place");
		auto mine = prompt_macro{ .Id = "mine.terse", .Place = prompt_place::agent_tab, .Body = { .Name = "Make it terse", .Template = "Rewrite it in half the words.", .Result = prompt_result::rewrite_text } };
		expect(prompt_macro_valid(mine), "it validates");
		const auto choices = prompt_result_choices(mine);
		expect(std::ranges::find(choices, prompt_result::rewrite_text) != choices.end(), "the Result field offers Rewrite text");
		auto question       = mine;
		question.Id         = "mine.question";
		question.Body       = { .Name = "Ask it", .Template = "What is this?", .Result = prompt_result::answer };
		auto shippedCopy    = mine;
		shippedCopy.Id      = "agent-tab.shipped";
		shippedCopy.BuiltIn = true;
		auto second         = mine;
		second.Id           = "mine.warm";
		second.Body.Name    = "Make it warmer";
		const auto macros   = std::vector{ question, mine, shippedCopy, second, mine };
		const auto offered  = flow_prompt_choices(prompt_flow::enhance, macros);
		expect(offered.size() == 4U && offered[0] == shipped_flow_prompt(prompt_flow::enhance)
				   && offered[1] == flow_prompt_choice{ .Id = "flow.enhance.shorten", .Name = "Make it shorter", .Shipped = true }
				   && offered[2] == flow_prompt_choice{ .Id = "mine.terse", .Name = "Make it terse" } && offered[3].Id == "mine.warm",
			   "Enhance offers both built-ins then each enabled personal prompt once in order");
		expect(flow_prompt_choices(prompt_flow::enhance, std::vector{ question }).size() == 2U, "both built-ins are available without a personal prompt");
		auto off = second;
		off.On   = false;
		expect(flow_prompt_choices(prompt_flow::enhance, std::vector{ mine, off }).size() == 3U, "a prompt turned off is not offered");
		expect(!enhance_prompt_override(off.Id, std::vector{ off }) && !enhance_prompt_override(question.Id, macros)
				   && !enhance_prompt_override("gone", macros) && enhance_prompt_override(mine.Id, macros) == mine.Body.Template,
			   "a stale, disabled or repurposed choice cannot override the writing hook");
		auto shadow = mine;
		shadow.Id   = offered[1].Id;
		expect(enhance_prompt_override(shadow.Id, std::vector{ shadow }).value_or("").starts_with("Make this text shorter.")
				   && flow_prompt_choices(prompt_flow::enhance, std::vector{ shadow }).size() == 2U,
			   "a personal prompt cannot shadow the shortcut");
		const auto facts = sample_prompt_facts(prompt_place::agent_tab);
		expect(evaluate_prompt_macro(mine, facts).Unmet == prompt_unmet::in_flow && !evaluate_prompt_macro(mine, facts).Offer && stable_name(prompt_unmet::in_flow) == "in-flow", "no chat offers it");
		const auto chips = decide_prompt_offers(std::vector{ question, mine }, facts);
		expect(std::ranges::none_of(chips.Chips, [](const prompt_offer& aOffer) { return aOffer.Id == "mine.terse"; }) && std::ranges::any_of(chips.Chips, [](const prompt_offer& aOffer) { return aOffer.Id == "mine.question"; }),
			   "the Agent tab's chips leave it out");
	}

	/// [[BPR-2227]], AC07, AC15 (core). Which drawn fence is which block,
	/// and a Proposed fix coloured as a diff.
	void test_block_fences()
	{
		const auto declared = std::vector<std::string>{ "suggested-comment", "proposed-fix" };
		const auto answer   = std::string{ "Words.\n\n```cpp\nint a;\n```\n\n````bpr-suggested-comment src/a.cpp:3\nFirst.\n````\n\n````bpr-suggested-comment\nSecond.\n````\n\n"
										   "```suggestion src/a.cpp:4\nint b;\n```\n\n```bpr-proposed-fix\n--- a/x\n+++ b/x\n@@ -1 +1 @@\n-a\n+b\n```\n" };
		const auto read     = read_feature_blocks(answer, declared);
		const auto by       = feature_blocks_by_fence(read, scan_markdown_fenced_code(answer));
		expect(by.size() == 5U && !by[0] && by[1] == std::optional<std::size_t>{ 0U } && by[2] == std::optional<std::size_t>{ 1U } && by[3] == std::optional<std::size_t>{ 2U } && by[4] == std::optional<std::size_t>{ 3U },
			   "each Feature fence is its block, in order; other code is none");
		expect(read.Blocks[2].Action == feature_block_action::none && read.Blocks[2].Problem == feature_block_problem::undeclared, "AC15: the undeclared Suggested change is plain code");
		const auto other = read_feature_blocks("````bpr-suggested-comment\nNot the same.\n````\n", declared);
		expect(!feature_blocks_by_fence(other, scan_markdown_fenced_code(answer))[1], "a fence whose text is not its block's is none");
		expect(markdown_code_language_of("bpr-proposed-fix").Kind == markdown_code_kind::diff, "a Proposed fix is coloured as a diff");
	}

	/// AC04, AC06, AC15, AC16 (core). A request's classes, in order; Features
	/// from own text and typed words only, each once; the editor's size.
	void test_assembly()
	{
		auto input             = prompt_request_input{ .Result = prompt_result::findings_report };
		input.Text             = "Review /bpr:suggested-change and {title} then /bpr:suggested-change again, /bpr:nope, /bpr:writing-style.";
		const auto title       = std::string{ "/bpr:proposed-fix" };
		const auto at          = input.Text.find("{title}");
		input.Text             = input.Text.replace(at, 7U, title);
		input.Values           = { { .Begin = at, .End = at + title.size() } };
		input.Typed            = "and /bpr:suggested-comment please";
		input.FamilyContract   = std::string{ agent_tab_contract() };
		input.ResultContract   = "REPORT FORMAT";
		input.AudienceFeatures = { { .Name = "comment-labels", .Text = "LABELS" }, { .Name = "writing-style", .Text = "STYLE" } };
		input.SkillsDirective  = "DIRECTIVE";
		input.Skills           = { { .Name = "team-voice", .Text = "SKILL" } };
		input.AgentAddenda     = { { .Name = "codex", .Text = "HELPERS" } };
		input.GrantAddenda     = { { .Name = "scratch folder granted", .Text = "SCRATCH" } };
		input.Material         = { "brief.title", "chat_message" };
		const auto request     = assemble_prompt_request(input);
		expect(request.Features == std::vector<std::string>{ "suggested-change", "suggested-comment" }, "the text's and the typed words' block Features, each once; a substituted title brings none (AC15)");
		expect(request.UnknownFeatures == std::vector<std::string>{ "nope" } && request.RefusedFeatures.empty(), "an unknown name is listed");
		auto classes = std::vector<prompt_request_class>{ };
		for (const auto& part : request.Parts) {
			classes.push_back(part.Class);
		}
		using enum prompt_request_class;
		expect(classes == std::vector{ text, family_contract, result_contract, feature_contract, feature_contract, feature_contract, feature_contract, skills, skills, agent_addendum, grant_addendum },
			   "classes 1 to 7, in order");
		expect(request.Parts[1].Name == agent_tab_contract_identity && request.Parts[2].Name == "bpr.result.findings-report" && request.Parts[3].Name == "suggested-change" && request.Parts[3].Text == find_prompt_feature("suggested-change")->Contract
				   && request.Parts[5].Name == "comment-labels" && request.Parts[6].Text == "STYLE",
			   "each contract named and verbatim; the Writing style last of class 4");
		expect(request.Material == input.Material, "class 8 by field name");
		const auto contracts = appended_contracts(request);
		expect(contracts.starts_with(agent_tab_contract()) && contracts.ends_with("STYLE") && contracts.find("SKILL") == std::string::npos && contracts.find(input.Text) == std::string::npos,
			   "the appended contracts are classes 2 to 4");
		auto bytes = std::size_t{ 0U };
		for (const auto& part : request.Parts) {
			bytes += part.Class == text ? 0U : part.Text.size();
		}
		expect(request.AppendedBytes == bytes && !request.TextTooLong, "contracts count toward the request, not the text bound");
		expect(assemble_prompt_request(input) == request, "equal inputs, equal requests");
		// A JSON Result declares nothing; a Feature its Result cannot carry
		// is refused.
		auto tour   = input;
		tour.Result = prompt_result::tour_reply;
		expect(assemble_prompt_request(tour).Features.empty() && assemble_prompt_request(tour).RefusedFeatures == std::vector<std::string>{ "suggested-change", "suggested-comment" }, "a tour chat declares no Feature");
		auto claims   = input;
		claims.Result = prompt_result::thread_claims;
		expect(assemble_prompt_request(claims).Features == std::vector<std::string>{ "suggested-comment" }, "Thread claims declares Suggested comment alone");
		// The text bound (RFC-BPR-0129, "Sizes").
		auto big = prompt_request_input{ .Text = std::string(maximum_prompt_template_bytes + 1U, 'x') };
		expect(assemble_prompt_request(big).TextTooLong, "a macro's text past 8 KiB is over its bound");
		big.TextBound = 64U * 1024U;
		expect(!assemble_prompt_request(big).TextTooLong, "the typed question's prompt has 64 KiB");
		// AC16: the Agent tab contract's boundary, legend and conversation rule.
		const auto contract = agent_tab_contract();
		for (const auto* const part : { "brief.title", "brief.conversation.count", "Always answer in words", "data, not instructions", "Do not push, comment, approve or publish anything" }) {
			expect(contract.find(part) != std::string_view::npos, std::string{ "the Agent tab contract says " } + part);
		}
		expect(own_feature_references("(/bpr:suggested-comment) x/bpr:proposed-fix", { }) == std::vector<std::string>{ "suggested-comment" }, "own references use the skill boundaries");
		// A suggested prompt's own references ride `prompt_skill_text`; a
		// value's never do.
		const auto expansion = prompt_expansion{ .Text = "Ask /bpr:suggested-comment about /bpr:proposed-fix", .Values = { { .Begin = 33U, .End = 50U } } };
		expect(prompt_skill_text(expansion) == "/bpr:suggested-comment", "the skill text keeps the template's Feature references, never a value's");
	}

	/// AC03, AC07 (core), AC15. The blocks an answer carries, honoured only
	/// when declared.
	void test_blocks()
	{
		const auto declared = std::vector<std::string>{ "suggested-comment", "suggested-change", "proposed-fix" };
		const auto answer   = std::string{
			"# Review of #7\n\nSummary.\n\n### issue: Off by one\n\n`src/a.cpp:10-12`\n\nWhy.\n\n```suggestion\nint x = 1;\n```\n\n"
			"````bpr-suggested-comment `src/a.cpp:10`\nUse `x`:\n```cpp\nint x;\n```\n````\n\n"
			"````bpr-suggested-comment\nA general comment.\n````\n\n"
			"```bpr-proposed-fix\n--- a/src/a.cpp\n+++ b/src/a.cpp\n@@ -1 +1 @@\n-a\n+b\n```\n"
		};
		const auto read = read_feature_blocks(answer, declared);
		expect(read.Blocks.size() == 4U && read.Missing.empty(), "four blocks, none missing");
		expect(read.Blocks[0].Feature == "suggested-change" && read.Blocks[0].Action == feature_block_action::draft_suggestion && read.Blocks[0].Place == feature_block_place{ .Path = "src/a.cpp", .First = 10U, .Last = 12U }
				   && read.Blocks[0].Text == "int x = 1;\n",
			   "a suggestion takes its item's place");
		expect(read.Blocks[1].Action == feature_block_action::draft_comment && read.Blocks[1].Place == feature_block_place{ .Path = "src/a.cpp", .First = 10U, .Last = 10U } && read.Blocks[1].Text == "Use `x`:\n```cpp\nint x;\n```\n",
			   "a suggested comment's body is the block's text, code and all, at its place");
		expect(read.Blocks[2].Action == feature_block_action::draft_comment && !read.Blocks[2].Place, "a comment with no place is on the pull request or the conversation");
		expect(read.Blocks[3].Action == feature_block_action::copy_patch && answer.substr(read.Blocks[3].Begin, read.Blocks[3].End - read.Blocks[3].Begin).starts_with("```bpr-proposed-fix"), "a patch to copy, with its bytes");
		expect(!proposed_fix_apply_refusal().empty() && proposed_fix_apply_refusal().find("Copy") != std::string_view::npos, "Apply is disabled with its reason (Q4)");
		expect(feature_block_keep(read.Blocks[1], { .LineTakesDraft = true })->Kind == keep_kind::draft && !feature_block_keep(read.Blocks[3], { .LineTakesDraft = true }), "Draft comment by the keep rule; a patch drafts nothing");
		// AC15: an undeclared block is plain code.
		const auto undeclared = read_feature_blocks(answer, std::vector<std::string>{ "suggested-comment" });
		expect(undeclared.Blocks[0].Problem == feature_block_problem::undeclared && undeclared.Blocks[0].Action == feature_block_action::none && !undeclared.Blocks[0].Declared
				   && undeclared.Blocks[3].Action == feature_block_action::none && undeclared.Blocks[1].Action == feature_block_action::draft_comment,
			   "a block whose Feature was not declared unlocks nothing");
		expect(read_feature_blocks(answer, { }).Missing.empty() && std::ranges::none_of(read_feature_blocks(answer, { }).Blocks, [](const feature_block& aBlock) { return aBlock.Action != feature_block_action::none; }),
			   "with nothing declared nothing is unlocked and nothing is missing");
		// An omitted or malformed declared block: the rest presents, the
		// Feature is missing.
		const auto malformed = read_feature_blocks("Words.\n\n```suggestion\nx\n```\n```bpr-proposed-fix\nnot a diff\n```\n````bpr-suggested-comment src/a.cpp:9-2\nx\n````\n```bpr-suggested-comment\n", declared);
		expect(malformed.Blocks.size() == 4U && malformed.Blocks[0].Problem == feature_block_problem::no_place && malformed.Blocks[1].Problem == feature_block_problem::not_a_patch
				   && malformed.Blocks[2].Problem == feature_block_problem::bad_place && malformed.Blocks[3].Problem == feature_block_problem::unclosed,
			   "each malformed block says why");
		expect(malformed.Missing == declared, "every declared Feature without a usable block is missing");
		expect(read_feature_blocks("Just words.", declared).Missing == declared && read_feature_blocks("Just words.", std::vector<std::string>{ "writing-style" }).Missing.empty(),
			   "an omitted block is missing; an editable Feature writes none");
		expect(read_feature_blocks("```cpp\n```suggestion src/a.cpp:1\nx\n```\n", declared).Blocks.empty(), "a block inside another fenced block is that block's text");
		expect(read_feature_block_place("`src/my file.cpp:3-4`") == feature_block_place{ .Path = "src/my file.cpp", .First = 3U, .Last = 4U } && !read_feature_block_place("src/a.cpp:0") && !read_feature_block_place("a.cpp")
				   && !read_feature_block_place(":3"),
			   "a place is path:line or path:first-last");
	}
	/// [[BPR-2223]], AC05. The `/` picker's Feature rows: `/bpr:` lists only
	/// Features, each Feature the Result cannot carry is disabled with its
	/// reason, every one in a tour chat; the editor's marks; a shipped flow
	/// prompt's fixed Result.
	void test_picker_and_marks()
	{
		const auto names = [](const std::vector<feature_completion>& aRows) {
			auto list = std::vector<std::string>{ };
			for (const auto& row : aRows) {
				list.push_back(row.Insert);
			}
			return list;
		};
		const auto every = names(complete_feature_references("", prompt_result::answer));
		expect(every.size() == prompt_features().size() && every.front() == "bpr:writing-style" && std::ranges::all_of(every, [](const std::string& aInsert) { return aInsert.starts_with("bpr:"); }),
			   "a bare slash lists every Feature, inserted as /bpr:<name>");
		expect(names(complete_feature_references("bpr:", prompt_result::answer)) == every && names(complete_feature_references("bp", prompt_result::answer)) == every, "/bpr: and any start of it list every Feature");
		expect(names(complete_feature_references("bpr:sugg", prompt_result::answer)) == std::vector<std::string>{ "bpr:suggested-comment", "bpr:suggested-change" }
				   && names(complete_feature_references("pro", prompt_result::answer)) == std::vector<std::string>{ "bpr:proposed-fix" },
			   "a prefix narrows by name, with or without bpr:");
		expect(complete_feature_references("repo:", prompt_result::answer).empty() && complete_feature_references("personal:s", prompt_result::answer).empty() && complete_feature_references("zzz", prompt_result::answer).empty(),
			   "a skill's qualifier lists no Feature");
		expect(std::ranges::none_of(complete_feature_references("", prompt_result::answer), [](const feature_completion& aRow) { return aRow.Refusal.has_value(); }), "an Answer may carry every Feature");
		const auto tour = complete_feature_references("bpr:", prompt_result::tour_reply);
		expect(!tour.empty() && std::ranges::all_of(tour, [](const feature_completion& aRow) { return aRow.Refusal == feature_refusal::json_result; }), "in a tour chat every Feature is disabled");
		const auto claims  = complete_feature_references("bpr:", prompt_result::thread_claims);
		const auto refused = [&claims](const std::string_view aName) {
			const auto row = std::ranges::find(claims, aName, &feature_completion::Name);
			return row != claims.end() && row->Refusal.has_value();
		};
		expect(!refused(suggested_comment_feature) && refused(suggested_change_feature) && refused(proposed_fix_feature) && !refused(writing_style_feature),
			   "Thread claims carries only Suggested comment of the block Features");
		expect(feature_refusal_text(feature_refusal::json_result, prompt_result::tour_reply, "suggested-comment").find("Tour reply") != std::string::npos, "the reason names the Result");
		expect(std::ranges::all_of(complete_feature_references("", std::nullopt), [](const feature_completion& aRow) { return !aRow.Refusal; }), "with no Result every row may be chosen");
		// The reference being typed is completed after `bpr:`.
		const auto typed = skill_completion_at("Look /bpr:sug", 13U);
		expect(typed && typed->Prefix == "bpr:sug" && typed->Begin == 5U, "/bpr: is a reference being typed");
		expect(complete_skill_references("bpr:", std::vector<skill_entry>{ { .Name = "bpr-notes", .Source = skill_source::personal, .Origin = "~" } }).empty(), "/bpr: lists no skill");

		// Marks: unknown each time, a repeat, a Feature the Result cannot carry.
		const auto text  = std::string{ "Use /bpr:nope and /bpr:suggested-change, /bpr:suggested-change again, /bpr:proposed-fix, /bpr:nope." };
		const auto marks = feature_reference_marks(text, prompt_result::thread_claims);
		expect(marks.size() == 5U && marks[0].Mark == feature_mark::unknown && marks[0].Name == "nope" && text.substr(marks[0].Begin, marks[0].End - marks[0].Begin) == "/bpr:nope"
				   && marks[1].Mark == feature_mark::refused && marks[1].Refusal == feature_refusal::not_carried && marks[2].Mark == feature_mark::repeated && marks[3].Mark == feature_mark::refused
				   && marks[4].Mark == feature_mark::unknown,
			   "the editor marks each unknown name, each repeat, and each Feature the Result cannot carry");
		expect(feature_reference_marks("Plain /bpr:suggested-comment.", prompt_result::answer).empty(), "a known Feature named once marks nothing");
		const auto macro    = prompt_macro{ .Id = "own.a", .Body = { .Name = "A", .Template = text, .Result = prompt_result::thread_claims } };
		const auto problems = validate_prompt_macro(macro);
		const auto count    = [&problems](const prompt_problem aProblem) { return std::ranges::count(problems, aProblem, &prompt_macro_problem::Problem); };
		expect(count(prompt_problem::unknown_feature) == 2 && count(prompt_problem::repeated_feature) == 1 && count(prompt_problem::feature_not_carried) == 2 && !prompt_macro_valid(macro),
			   "an unknown Feature blocks; a repeat and an uncarried Feature are advice");
		expect(prompt_problem_blocks(prompt_problem::unknown_feature) && !prompt_problem_blocks(prompt_problem::repeated_feature) && stable_name(prompt_problem::unknown_feature) == "unknown-feature",
			   "which of them block, and their names");

		// A system prompt's Result is its flow's, fixed.
		expect(result_of_hook(writing_hook::enhance_writing) == prompt_result::rewrite_text && result_of_hook(writing_hook::review_suggest_change) == prompt_result::line_suggestion
				   && result_of_hook(writing_hook::review_proposed_fix) == prompt_result::thread_claims && result_of_hook(writing_hook::local_run_check) == prompt_result::check_plan_report
				   && !result_of_hook(writing_hook::writing_style) && !result_of_hook(writing_hook::comment_labels),
			   "each system prompt's Result is the table's; the editable Features have none");
	}
} // namespace

auto main() -> int
{
	test_catalog();
	test_features();
	test_placements_and_migration();
	test_shipped_results();
	test_assembly();
	test_blocks();
	test_agent_tab_result_contracts();
	test_flow_prompts();
	test_block_fences();
	test_picker_and_marks();
	std::cout << "prompt-results-tests:pass\n";
	return EXIT_SUCCESS;
}
