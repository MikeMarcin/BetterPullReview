#include "bpr/core/prompt_macro.hpp"

#include <cstdint>
#include <optional>

/// \file
/// \brief RFC-BPR-0125. The shipped suggested prompts: the Agent tab's
/// ([[BPR-1872]], [[BPR-1773]]) and the tour chats' ([[BPR-1934]]), as
/// macros. With nothing stored each place offers what it offered before,
/// under the same facts, in the same order.
namespace bpr::core {
	namespace {
		/// A built-in whose name is its template.
		auto plain(std::string aId, const prompt_place aPlace, const std::string& aText, const prompt_subject aSubject, std::vector<prompt_condition> aConditions = { }, const std::optional<prompt_result> aResult = std::nullopt) -> prompt_builtin
		{
			// [[BPR-2179]]: a built-in's row does what its conditions did
			// before the choice was the prompt's (a reply where none can be
			// written, lines not selected: hidden).
			const auto when = migrated_when_unmet(aConditions, { });
			return {
				.Macro = {
					.Id      = std::move(aId),
					.BuiltIn = true,
					.Place   = aPlace,
					.Body    = { .Name = aText, .Template = aText, .Subject = aSubject, .Result = aResult.value_or(result_of_kind(prompt_ask::question, aPlace)), .Conditions = std::move(aConditions), .WhenUnmet = when },
				},
			};
		}

		/// A built-in shown as `aName`, sending `aTemplate`.
		auto named(prompt_builtin aBuiltin, std::string aName) -> prompt_builtin
		{
			aBuiltin.Macro.Body.Name = std::move(aName);
			return aBuiltin;
		}

		/// A built-in whose shipped text changed `aRevision - 1` times: a
		/// reviewer's copy written against an older text is Outdated.
		auto revised(prompt_builtin aBuiltin, const std::uint32_t aRevision) -> prompt_builtin
		{
			aBuiltin.Revision = aRevision;
			return aBuiltin;
		}

		/// RFC-BPR-0128. A built-in listed in the Ask menus at `aScopes`.
		auto quick(prompt_builtin aBuiltin, const prompt_scopes aScopes) -> prompt_builtin
		{
			aBuiltin.Macro.Body.QuickAsk = true;
			aBuiltin.Macro.Body.Scopes   = aScopes;
			return aBuiltin;
		}

		/// [[BPR-2222]], RFC-BPR-0129 ("Every prompt, by ID"). The Result an
		/// action row's flow answers with.
		auto action_result(const prompt_action aAction) -> std::optional<prompt_result>
		{
			switch (aAction) {
			case prompt_action::none:          return std::nullopt;
			case prompt_action::what_changed:
			case prompt_action::explain_file:  return prompt_result::report;
			case prompt_action::was_addressed: return prompt_result::thread_claims;
			case prompt_action::check_failure: return prompt_result::answer;
			}
			return std::nullopt;
		}

		/// RFC-BPR-0128 (Q13). One of the host's actions as a built-in row:
		/// what it sends stays in Built-in prompts.
		auto action(std::string aId, const prompt_place aPlace, const std::string& aName, const prompt_subject aSubject, const prompt_action aAction, const prompt_scopes aScopes)
			-> prompt_builtin
		{
			auto builtin         = quick(plain(std::move(aId), aPlace, aName, aSubject, { }, action_result(aAction)), aScopes);
			builtin.Macro.Action = aAction;
			return builtin;
		}

		constexpr auto at_thread = prompt_scopes{ .Thread = true };
		/// The review built-ins' shipped revision ([[BPR-2469]]); 3 adds their
		/// Feature references ([[BPR-2227]]).
		constexpr auto review_revision = std::uint32_t{ 4U };
		/// [[BPR-2227]], RFC-BPR-0129 ("Every prompt, by ID", AC08). A shipped
		/// prompt whose row names Features names them in its own text, so its
		/// answer's blocks are declared: its second revision.
		constexpr auto feature_revision = std::uint32_t{ 2U };
		constexpr auto at_file          = prompt_scopes{ .File = true };
		constexpr auto at_pull_request  = prompt_scopes{ .PullRequest = true };
		constexpr auto everywhere       = prompt_scopes{ .Thread = true, .File = true, .PullRequest = true };

		auto is(const prompt_fact aFact) -> prompt_condition { return { .Fact = aFact }; }

		/// RFC-BPR-0119. Greyed while no check on the head has failed.
		auto failing_checks(prompt_builtin aBuiltin) -> prompt_builtin
		{
			aBuiltin.Macro.Body.Conditions = { is(prompt_fact::checks_failing) };
			aBuiltin.Macro.Body.WhenUnmet  = prompt_when_unmet::disable;
			return aBuiltin;
		}
		auto is_not(const prompt_fact aFact) -> prompt_condition { return { .Fact = aFact, .Negated = true }; }
		auto lines(const prompt_lines_value aValue) -> prompt_condition { return { .Fact = prompt_fact::selected_lines, .Lines = aValue }; }
	} // namespace

	auto sample_prompt_facts(const prompt_place aPlace) -> prompt_facts
	{
		auto facts             = prompt_facts{ };
		facts.Place            = aPlace;
		facts.PullRequest      = prompt_pull_request{ .Number = 42U, .Title = "Render retained frames before presenting", .Url = "https://github.com/octo/render/pull/42", .Author = "octocat", .Base = "main", .Head = "retained-frames" };
		facts.Repository       = "octo/render";
		facts.OpenFile         = "src/render/renderer.cpp";
		facts.Lines            = prompt_line_range{ .First = 5U, .Last = 8U };
		facts.ConversationFile = "src/render/renderer.cpp";
		facts.TakesReplies     = true;
		facts.Draft            = false;
		facts.AuthorIsMe       = false;
		facts.ChecksFailing    = false;
		facts.ChatEmpty        = true;
		facts.Commits          = { "9fceb02d0ae598e95dc970b74767f19372d61af8", "e83c5163316f89bfbde7d9ab23ca2e25604af290" };
		if (aPlace == prompt_place::tour_stop || aPlace == prompt_place::tour_whole) {
			facts.Thread = prompt_tour_part{ .Place = aPlace, .Part = aPlace == prompt_place::tour_stop ? "Stop 3" : "", .StopNumber = 3U, .StopTitle = "The frame pool" };
		}
		return facts;
	}

	namespace {
		/// [[BPR-2219]] (owner, 2026-11-16: "How is 1 sentence useful to
		/// anyone trying to tweak the review request to their particular
		/// circumstances?"). A review prompt's body is its real instructions,
		/// visible and editable in Settings › Prompts: what to review, the
		/// focus, the sections, the severity scheme, the verdict and the
		/// tone. The form the application reads (the title, the verdict
		/// line, a finding's place) is not here: it is the application's,
		/// always added, and shown read-only under the editor.
		///
		/// [[BPR-2469]] (owner, 2026-12-02), revision 2: praise only for
		/// uncommon work, routine good work in the summary; a flag-off path
		/// is mentioned only when it differs from the base, and an unpinned
		/// flag in a test only when the test needs one value of it.
		auto review_body(const std::string& aSubject, const std::string& aWhat) -> std::string
		{
			return "Review " + aSubject + " as a careful colleague would, and answer with a review report.\n\n"
										  "What to review: "
				+ aWhat + " Follow what changed into its callers, the types it relies on and the tests that cover it, and check every finding against the code before you report it. "
						  "Say whether the pull request introduced a problem or only touches code that already had it.\n\n"
						  "Focus: correctness first, then security, then what will be hard to maintain or test. Leave formatting to the formatter unless it hides a defect.\n\n"
						  "Feature flags: new behaviour behind a flag set from outside the code (Roblox's fast flags, for example) must leave the flag-off path behaving as the base does. "
						  "That is expected: mention the flag-off path only when it differs from the base, and then as an issue. "
						  "Tests can run with flags on and off, so raise a test that leaves a flag unpinned only when it works with one value of that flag alone.\n\n"
						  "Sections, in this order, leaving out any that would be empty:\n"
						  "- Must fix: what has to change before this merges.\n"
						  "- Worth a look: everything else worth saying.\n"
						  "- Good: only what is uncommonly clear, efficient or clever. Work that meets expectations belongs in the summary.\n"
						  "- Questions for the author: what only they can answer.\n"
						  "- Not reviewed: each thing not read or not checked, named, then why. Write it about the thing, not about yourself.\n\n"
						  "Severity: head each finding with a Conventional Comments label: issue, suggestion, todo, chore, polish, typo, question, nitpick or praise. The label carries the weight: an issue "
						  "blocks the merge; a suggestion, todo, chore, polish, typo, nitpick or praise does not. Add (blocking) or (non-blocking) only when the weight differs from the label's: "
						  "suggestion (blocking) for a suggestion that must be taken before merging, issue (non-blocking) for a problem that can wait. "
						  "An issue, and anything marked (blocking), goes under Must fix. "
						  "Choose the label that names what the finding is: a defect is an issue however small its fix, a small change to make is a todo, a process step such as a changelog entry is a chore, a spelling or wording mistake is a typo, a small quality improvement is polish, and a larger change of approach to code that works is a suggestion.\n\n"
						  "Verdict: Needs changes when anything stands under Must fix, Ready with comments when only smaller things do, Ready to merge when nothing does.\n\n"
						  "Tone: plain and specific, as one engineer writes to another. No hedging.\n\n"
						  "Write each finding's comment as /bpr:suggested-comment, and a small exact fix as /bpr:suggested-change.\n\n"
						  R"BPR(<template>
# Review of #N

**Verdict:** The verdict

What the change does and whether it does it well, in a sentence. Then what must be fixed before it merges, named. Then anything open.

## A section the question names

### grade: The finding, in a few words

`path:first-last`

What is wrong and what it causes. What to do.

```language
the lines at fault
```

```language
the fix, as the lines should read
```

## The last section the question names

- `path` or the thing not checked, then why it was not.
</template>)BPR";
		}

	} // namespace

	auto shipped_prompt_macros() -> std::vector<prompt_builtin>
	{
		using enum prompt_subject;
		const auto empty = [] { return std::vector{ is(prompt_fact::empty_chat) }; };
		return std::vector<prompt_builtin>{
			// The Agent tab: owner decision (a), 2026-10-23, and looks v004
			// and v005 (a block says so, and names its file and lines).
			// [[BPR-2219]]. Shown by their names; what they send is their
			// body, the review's instructions.
			quick(revised(named(plain("agent-tab.review-pull-request", prompt_place::agent_tab, review_body("this pull request", "the change, then the code around it."), pull_request, { }, prompt_result::findings_report),
								"Review this pull request"),
						  review_revision),
				  at_pull_request),
			quick(revised(named(plain("agent-tab.review-open-file", prompt_place::agent_tab, review_body("{file}", "this file's change in the pull request, then the code around it; the rest of the pull request is context."), open_file,
									  { }, prompt_result::findings_report),
								"Review {file}"),
						  review_revision),
				  at_file),
			// [[BPR-2222]]. A Report (RFC-BPR-0129, "Every prompt, by ID").
			// [[BPR-2227]]: Suggested change.
			quick(revised(named(plain("agent-tab.what-could-break", prompt_place::agent_tab, "What could this change break? Show a small exact fix as /bpr:suggested-change.\n\nLook for what this change could break outside the lines it touches: callers, scripts, builds, tests that do not run, other platforms. Sort what you find by how likely it is, and say so only as Likely, Possible or Unlikely. Name each item by what would go wrong, as the person hitting it would describe it. End every item with a line that starts with Check in bold: the one thing the reviewer can do to find out. If nothing is likely, leave that section out and say so in the summary.\n\n<template>\n# What this change could break\n\nWhether the change is safe on the whole, then the most likely break, named, then how many others.\n\n## Likely\n\n### What goes wrong, as someone would report it\n\n`path:line`\n\nWhy this change causes it, and why nothing catches it.\n\n```language\nthe lines at fault\n```\n\n**Check:** The one thing to run or read to find out.\n\n## Possible\n\n### The same item shape\n\n## Unlikely\n\n### The same item shape\n\n## Not checked\n\n- `path` or the thing not checked, then why it was not.\n</template>", pull_request, { }, prompt_result::report),
								"What could this change break?"),
						  feature_revision + 1U),
				  at_pull_request),
			// [[BPR-2281]] (owner, 2026-11-19). The pull request's description
			// is drafted by Draft with agent beside it in Author, from the
			// Description writing system prompt; it is no prompt here.
			plain("agent-tab.explain-line", prompt_place::agent_tab, "Explain {file} {lines}", selected_lines, { lines(prompt_lines_value::one) }),
			plain("agent-tab.explain-block", prompt_place::agent_tab, "Explain the selected block ({file} {lines})", selected_lines, { lines(prompt_lines_value::several) }),
			// RFC-BPR-0128 (Q13): the actions as built-in rows. The Ask menus
			// list action rows first; an action row is never a chip, so the
			// chips are as before.
			action("agent-tab.what-changed", prompt_place::agent_tab, "What changed since my review", pull_request, prompt_action::what_changed, at_pull_request),
			action("agent-tab.explain-file", prompt_place::agent_tab, "Explain this file", open_file, prompt_action::explain_file, at_file),
			// RFC-BPR-0119 ([[BPR-2080]]), as RFC-BPR-0128 amended it: Why did
			// a check fail? on the pull request, greyed while no check on the
			// head has failed. It asks about the head's failed checks.
			failing_checks(action("agent-tab.check-failure", prompt_place::agent_tab, "Why did a check fail?", pull_request, prompt_action::check_failure, at_pull_request)),
			// RFC-BPR-0119, as RFC-BPR-0125 amended it: the check's own
			// suggestions while Ask why it failed has attached it.
			plain("check.why-failed", prompt_place::agent_tab, "Why did this fail?", check),
			plain("check.change-caused", prompt_place::agent_tab, "Did this change cause it?", check),
			// [[BPR-2248]]. The Commits tab's selection: what the selected
			// commits change and why, read against their messages, and a
			// review of their changes alone. The commits' own changes and
			// messages ride beside the question.
			named(plain("commits.explain", prompt_place::agent_tab,
						"Explain commits {commits}: what each one changes and why, one commit at a time, read against its commit message. "
						"Say plainly where a commit's change does not match its message: it does less than the message says, more, or something else. "
						"Merges of the base branch are named, not explained.",
						selected_commits),
				  "Explain these commits"),
			revised(named(plain("commits.review", prompt_place::agent_tab,
								review_body("commits {commits}", "only the changes these commits make, given commit by commit; the rest of the pull request is context, not under review. Merges of the base branch are left out."),
								selected_commits, { }, prompt_result::findings_report),
						  "Review these commits"),
					review_revision),
			// [[BPR-1773]]: a reply only where one can be written.
			quick(plain("conversation.summarize", prompt_place::conversation, "Summarize this conversation", prompt_subject::conversation), at_thread),
			quick(plain("conversation.concern-right", prompt_place::conversation, "Is the concern raised here right?", prompt_subject::conversation), at_thread),
			// [[BPR-2227]]: Suggested comment.
			quick(revised(named(plain("conversation.draft-reply", prompt_place::conversation, "Draft a reply to this conversation as /bpr:suggested-comment.", prompt_subject::conversation,
									  { is(prompt_fact::takes_replies) }),
								"Draft a reply to this conversation"),
						  feature_revision),
				  at_thread),
			quick(plain("conversation.explain-note-code", prompt_place::conversation, "Explain the code this comment is on", prompt_subject::conversation, { is_not(prompt_fact::takes_replies) }), at_thread),
			// RFC-BPR-0128: Was this addressed? on any thread, a file's threads
			// or every thread.
			action("conversation.was-addressed", prompt_place::conversation, "Was this addressed?", prompt_subject::conversation, prompt_action::was_addressed, everywhere),
			// [[BPR-1934]]: the selected block whatever the chat holds, the
			// rest while it is empty.
			plain("tour-stop.explain-selection", prompt_place::tour_stop, "Explain the selected block", selected_text),
			plain("tour-stop.what-does-this-do", prompt_place::tour_stop, "What does this code do?", stop, empty()),
			plain("tour-stop.why-it-matters", prompt_place::tour_stop, "Why does this change matter?", stop, empty()),
			plain("tour-stop.rewrite-simply", prompt_place::tour_stop, "Rewrite this explanation more simply", stop, empty()),
			plain("tour-stop.right-place", prompt_place::tour_stop, "Is this the right place for this stop?", stop, empty()),
			plain("tour.too-many-stops", prompt_place::tour_whole, "Too many stops?", tour, empty()),
			plain("tour.better-order", prompt_place::tour_whole, "Suggest a better order", tour, empty()),
			// Finished in the question field, so its name is not its text.
			named(plain("tour.focus-on", prompt_place::tour_whole, "Focus on {cursor}", tour, empty()), "Focus on \xE2\x80\xA6"),
			plain("tour.not-covered", prompt_place::tour_whole, "What's not covered?", tour, empty()),
		};
	}
} // namespace bpr::core
