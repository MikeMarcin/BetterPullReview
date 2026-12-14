/// \file
/// \brief RFC-BPR-0129 ([[BPR-2227]]). The Result and Feature surfaces of the
/// Agent tab, through the shipped window on nested-folders-v1 with the
/// Fixture agent as the only `claude`.
///
/// - AC07: an answer whose question declares a Suggested comment, a Suggested
///   change and a Proposed fix presents each block as its own box, named for
///   what it is and where. The Suggested comment drafts a comment at its
///   lines, the Suggested change drafts a suggestion, and the Proposed fix
///   offers Apply disabled with its reason.
/// - AC07: a declared block the agent left out is noted under the answer; a
///   malformed one is noted, offers no action, and the rest of the answer
///   presents.
/// - AC15 (presented): a block the question did not declare is plain code
///   with no action.
/// - AC03: a typed question answers as an Answer; a person's own prompt
///   whose Result is Findings report, or Report, answers in that shape
///   whatever its text says. Thread claims rides the shipped Was this
///   addressed?, which the returning courses press.
/// - Nothing reaches GitHub until a draft is kept, and a draft is the
///   reviewer's own pending comment.

#include "../../src/app/src/github_application_fixture_access.hpp"
#include "../support/render_prompt_sample.hpp"
#include "bpr/core/feature_blocks.hpp"
#include "bpr/core/prompt_macro.hpp"
#include "bpr/qt/agent_launch_panel.hpp"
#include "bpr/qt/agent_tab_view.hpp"
#include "bpr/qt/diff_workbench.hpp"
#include "bpr/qt/markdown_body_view.hpp"
#include "bpr/qt/prompts_page.hpp"
#include "bpr/qt/review_draft_editor.hpp"
#include "bpr/qt/workbench_window.hpp"
#include "private_data_root.hpp"
#include "public_path_poll.hpp"
#include "stub_claude_search.hpp"

#include <QAbstractButton>
#include <QAccessible>
#include <QApplication>
#include <QComboBox>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QTemporaryDir>
#include <QTextBlock>
#include <QTextEdit>
#include <QTextLayout>
#include <QToolButton>

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

namespace {
	using namespace bpr;
	using access = app::detail::github_application_fixture_access;

	template <typename Predicate>
	void wait(Predicate aPredicate, const std::string& aMessage)
	{
		if (!e2e::wait_until_plain(aPredicate, e2e::extended_agent_budget)) {
			throw std::runtime_error{ aMessage };
		}
	}

	void expect(const bool aCondition, const std::string& aMessage)
	{
		if (!aCondition) {
			throw std::runtime_error{ aMessage };
		}
	}

	void shutdown(app::github_application& aApplication)
	{
		aApplication.begin_shutdown();
		wait([&] { return aApplication.status().ShutdownComplete; }, "shutdown");
	}

	/// The Agent tab's setup finds the course's `claude` and its Check
	/// passes, as a person's does.
	void agent_ready(qt::workbench_window& aWindow)
	{
		aWindow.open_agent_question();
		auto*      tab   = aWindow.agent_tab();
		const auto ready = [tab] { return tab->setup_readiness() == qt::agent_setup_readiness::ready; };
		wait([tab] { return tab->setup_readiness() != qt::agent_setup_readiness::checking; }, "the agent setup looks for agents");
		static_cast<void>(e2e::wait_until_plain(ready, std::chrono::milliseconds{ 15000 }));
		if (!ready()) {
			aWindow.open_agent_setup();
			const auto check = [&aWindow] {
				auto* const button = aWindow.agent_setup()->findChild<QPushButton*>(QStringLiteral("agentSetupCheck"));
				return button != nullptr && button->isVisible() && button->isEnabled() ? button : nullptr;
			};
			wait([&] { return check() != nullptr; }, "the setup offers Check it works on the Fixture agent");
			check()->click();
			wait(ready, "Check it works passes on the Fixture agent");
			aWindow.open_agent_question();
		}
		auto* const selector = aWindow.agent_panel()->profile_selector();
		if (const auto index = selector->findText(QStringLiteral("Fixture agent"), Qt::MatchStartsWith); index >= 0) {
			selector->setCurrentIndex(index);
		}
	}

	/// A turn's Feature block actions, by their box's accessible name.
	struct block_actions
	{
		std::vector<QToolButton*> Keeps;
		std::vector<QToolButton*> Applies;
	};

	[[nodiscard]] auto actions_of(const qt::agent_tab_view& aTab, const std::size_t aTurn) -> block_actions
	{
		auto* const reader = aTab.turn_answer_view(aTurn);
		if (reader == nullptr) {
			return { };
		}
		auto       found   = block_actions{ };
		const auto visible = [](QToolButton* aButton) { return !aButton->isHidden(); };
		for (auto* const button : reader->findChildren<QToolButton*>(QStringLiteral("agentFeatureBlockKeep"))) {
			if (visible(button)) {
				found.Keeps.push_back(button);
			}
		}
		for (auto* const button : reader->findChildren<QToolButton*>(QStringLiteral("agentFeatureBlockApply"))) {
			if (visible(button)) {
				found.Applies.push_back(button);
			}
		}
		return found;
	}

	[[nodiscard]] auto box_name(const QToolButton* aButton) -> QString { return aButton->parentWidget() != nullptr ? aButton->parentWidget()->accessibleName() : QString{ }; }

	[[nodiscard]] auto keep_for(const block_actions& aActions, const QString& aFeature) -> QToolButton*
	{
		const auto found = std::ranges::find_if(aActions.Keeps, [&aFeature](const QToolButton* aButton) { return box_name(aButton).startsWith(aFeature); });
		return found == aActions.Keeps.end() ? nullptr : *found;
	}
}

auto main(int argc, char** argv) -> int
{
	qputenv("QT_QPA_PLATFORM", qEnvironmentVariableIsSet("QT_QPA_PLATFORM") ? qgetenv("QT_QPA_PLATFORM") : QByteArray{ "offscreen" });
	QApplication qtApplication{ argc, argv };
	if (argc < 2) {
		std::cerr << "usage: feature_block_surfaces_public_path FIXTURE_AGENT\n";
		return EXIT_FAILURE;
	}
	const auto    agent = std::filesystem::path{ argv[1] };
	QTemporaryDir data;
	auto          dataRoot = e2e::private_data_root(data);
	if (!dataRoot) {
		std::cerr << "private data root refused\n";
		return EXIT_FAILURE;
	}
	auto search = e2e::stub_claude_search(std::filesystem::path{ data.path().toStdString() } / "fixture-agent-search", agent);
	if (!search) {
		std::cerr << "fixture agent search refused\n";
		return EXIT_FAILURE;
	}
	std::unique_ptr<app::github_application> application;
	try {
		auto options                  = app::detail::github_public_path_fixture_options{ .ApplicationDataRoot = dataRoot };
		options.ClaudeAgentExecutable = std::filesystem::path{ data.path().toStdString() } / "fixture-agent-search" / ("claude" + agent.extension().string());
		options.ClaudeSearch          = search;
		options.FixtureAgentSession   = true;
		auto terminal                 = false;
		auto startup                  = access::start(app::detail::github_public_path_fixture::nested_folders_v1, std::move(options), [&](auto aResult) {
			terminal = true;
			if (aResult) {
				application = std::move(*aResult);
			}
		});
		wait([&] { return terminal && startup && startup->is_quiescent(); }, "startup terminal");
		expect(application != nullptr, "startup succeeds");
		application->show();
		auto& window = application->window();
		window.resize(1440, 960);
		window.github_connect_action()->trigger();
		wait([&] { return window.github_open_action()->isEnabled(); }, "connected");
		window.home_open_bar()->setText(QStringLiteral("bpr-fixtures/nested-folders#21"));
		window.home_open_action()->trigger();
		const auto path = QStringLiteral("src/engine/renderer.cpp");
		wait([&] { return !window.showing_home() && window.showing_overview() && access::agent_invocation_evidence(*application).Quiescent; }, "the pull request opens on Overview");
		agent_ready(window);
		wait([&] { return window.open_file_in_review(path) && window.active_document_path() == path && window.comparison_surface() != nullptr && window.comparison_surface()->current_result() != nullptr; },
			 "the file opens in Review");
		auto* const tab      = window.agent_tab();
		const auto  mutation = access::review_mutation_evidence(*application);
		const auto  answered = [&](const std::size_t aTurn) {
			return tab->turn_count() > aTurn && tab->state() != qt::agent_tab_state::working && access::agent_invocation_evidence(*application).Quiescent && !tab->turn_answer(aTurn).isEmpty();
		};
		const auto ask = [&](const QString& aQuestion, const std::string& aStep) {
			window.open_agent_question();
			const auto before = tab->turn_count();
			wait([&] {
				if (tab->turn_count() == before && tab->state() != qt::agent_tab_state::working) {
					tab->question_editor()->setPlainText(aQuestion);
					tab->ask_button()->click();
				}
				return tab->turn_count() == before + 1U;
			},
				 aStep + ": sent");
			const auto declaredAtSend = tab->turn_declared_features(before);
			wait([&] { return answered(before); }, aStep + ": answered");
			expect(tab->turn_declared_features(before) == declaredAtSend, aStep + ": presentation retained its declaration from send to answer");
			return before;
		};
		const auto note = [&](const std::size_t aTurn) {
			auto* const label = tab->turn_feature_note(aTurn);
			return label != nullptr ? label->text() : QString{ };
		};

		// AC07 and AC03 (Answer): each declared block is a box of its own.
		const auto every    = ask(QStringLiteral("Where should the resize clamp the height? /bpr:suggested-comment /bpr:suggested-change /bpr:proposed-fix"), "every block");
		const auto declared = tab->turn_declared_features(every);
		expect(declared.size() == 3U, "a typed question declares the three Features it names: " + std::to_string(declared.size()));
		wait([&] { return keep_for(actions_of(*tab, every), QStringLiteral("Suggested comment")) != nullptr; }, "the Suggested comment is a box with its action: " + tab->turn_answer(every).left(200).toStdString());
		auto        actions = actions_of(*tab, every);
		auto* const comment = keep_for(actions, QStringLiteral("Suggested comment"));
		auto* const change  = keep_for(actions, QStringLiteral("Suggested change"));
		std::cout << "feature-blocks: boxes keep=" << actions.Keeps.size() << " apply=" << actions.Applies.size() << " comment=\"" << box_name(comment).toStdString() << "\"\n";
		expect(comment->text() == QStringLiteral("Draft comment") && comment->isEnabled() && box_name(comment) == QStringLiteral("Suggested comment at src/engine/renderer.cpp:12–13"),
			   "the Suggested comment offers Draft comment, at its place: " + box_name(comment).toStdString());
		expect(change != nullptr && change->text() == QStringLiteral("Draft suggestion") && change->isEnabled(), "the Suggested change offers Draft suggestion");
		expect(actions.Applies.size() == 1U && !actions.Applies.front()->isEnabled() && actions.Applies.front()->toolTip() == QString::fromUtf8(core::proposed_fix_apply_refusal().data(), static_cast<qsizetype>(core::proposed_fix_apply_refusal().size()))
				   && box_name(actions.Applies.front()).startsWith(QStringLiteral("Proposed fix")),
			   "the Proposed fix offers Apply disabled, naming its reason");
		auto* const reason = actions.Applies.front()->parentWidget()->findChild<QToolButton*>(QStringLiteral("agentFeatureBlockApplyReason"));
		expect(reason && reason->isEnabled() && !reason->icon().isNull() && reason->focusPolicy() == Qt::StrongFocus
				   && reason->accessibleName().contains(QStringLiteral("Apply")) && reason->accessibleDescription() == actions.Applies.front()->toolTip(),
			   "a separate warning glyph explains the unavailable Apply by mouse and keyboard");
		// Read what Qt exposes to assistive technology, including the
		// focusable explanation next to an unavailable action.
		const auto named = [](QAbstractButton* aButton, const QString& aName, const QString& aDescription = { }) {
			const auto* object = QAccessible::queryAccessibleInterface(aButton);
			expect(object && object->isValid() && !object->state().disabled && object->text(QAccessible::Name).contains(aName)
					   && (aDescription.isEmpty() || object->text(QAccessible::Description) == aDescription),
				   "the accessible control exposes its name and explanation: " + aName.toStdString());
		};
		named(comment, QStringLiteral("Draft comment"));
		named(change, QStringLiteral("Draft suggestion"));
		named(reason, QStringLiteral("Apply"), actions.Applies.front()->toolTip());
		reason->click();
		auto* const code = change->parentWidget()->findChild<QTextEdit*>(QStringLiteral("markdownCodeBlockText"));
		wait([&] {
			if (code == nullptr) {
				return false;
			}
			const auto formats = code->document()->firstBlock().layout()->formats();
			return std::ranges::any_of(formats, [](const QTextLayout::FormatRange& aSpan) { return aSpan.length > 0 && aSpan.format.foreground().style() != Qt::NoBrush; });
		},
			 "the declared change uses its C++ file's syntax colours");
		expect(note(every).isEmpty(), "nothing is noted when every declared block came");
		expect(tab->turn_draft_button(every) != nullptr && !tab->turn_draft_button(every)->isHidden(), "the answer's own keep action is still offered beside the blocks");
		bpr::tests::render_prompt_sample(*comment->parentWidget(), QStringLiteral("suggested-comment"));
		bpr::tests::render_prompt_sample(*change->parentWidget(), QStringLiteral("suggested-change"));
		bpr::tests::render_prompt_sample(*actions.Applies.front()->parentWidget(), QStringLiteral("proposed-fix"));
		std::cout << "feature-blocks: boxes=pass\n";

		// The Suggested comment drafts at its lines.
		comment->click();
		wait([&] {
			auto* const now = keep_for(actions_of(*tab, every), QStringLiteral("Suggested comment"));
			return now != nullptr && now->text() == QStringLiteral("Drafted") && !now->isEnabled();
		},
			 "Draft comment drafts the Suggested comment: " + note(every).toStdString());
		const auto& drafted = window.review_editor()->shown_draft();
		expect(drafted && drafted->Anchor.Line == 12U && drafted->StartLine == std::optional<std::uint32_t>{ 11U } && drafted->Body.find("clamp the height as well as the width") != std::string::npos,
			   "the draft is at the block's lines 12 to 13, with its text: last line=" + (drafted ? std::to_string(drafted->Anchor.Line + 1U) + " first=" + std::to_string(drafted->StartLine.value_or(drafted->Anchor.Line) + 1U) : std::string{ "none" }));
		std::cout << "feature-blocks: draft-comment=pass\n";
		// The Suggested change drafts a suggestion.
		keep_for(actions_of(*tab, every), QStringLiteral("Suggested change"))->click();
		wait([&] {
			auto* const now = keep_for(actions_of(*tab, every), QStringLiteral("Suggested change"));
			return now != nullptr && (now->text() == QStringLiteral("Drafted") || !note(every).isEmpty());
		},
			 "Draft suggestion settles");
		expect(keep_for(actions_of(*tab, every), QStringLiteral("Suggested change"))->text() == QStringLiteral("Drafted"), "Draft suggestion drafts the change: " + note(every).toStdString());
		std::cout << "feature-blocks: draft-suggestion=pass\n";

		// AC07: a declared block left out is noted.
		const auto missing = ask(QStringLiteral("Answer briefly and leave out the blocks. /bpr:suggested-comment"), "missing");
		wait([&] { return !note(missing).isEmpty(); }, "a declared block left out is noted");
		auto* const shortNote     = tab->turn_feature_note(missing);
		auto* const missingToggle = shortNote->parentWidget()->findChild<QToolButton*>(QStringLiteral("agentTurnFeatureDetails"));
		expect(missingToggle && missingToggle->text() == QStringLiteral("Missing Suggested comment") && shortNote->isHidden() && missingToggle->accessibleDescription() == note(missing), "one short warning names the missing Feature");
		named(missingToggle, missingToggle->text(), shortNote->text());
		expect(note(missing).contains(QStringLiteral("requested Suggested comment")) && actions_of(*tab, missing).Keeps.empty(), "the note names the Feature: " + note(missing).toStdString());
		bpr::tests::render_prompt_sample(*shortNote->parentWidget(), QStringLiteral("missing"));
		std::cout << "feature-blocks: missing=pass\n";

		// AC07: a malformed block is noted and offers nothing; the rest shows.
		const auto malformed = ask(QStringLiteral("Answer with malformed blocks. /bpr:suggested-comment /bpr:suggested-change /bpr:proposed-fix"), "malformed");
		wait([&] { return !note(malformed).isEmpty(); }, "a malformed block is noted");
		const auto bad = actions_of(*tab, malformed);
		expect(bad.Keeps.empty() && bad.Applies.empty() && note(malformed).contains(QStringLiteral("Suggested change")) && note(malformed).contains(QStringLiteral("Proposed fix")) && tab->turn_answer(malformed).contains(QStringLiteral("Fixture answer")),
			   "a malformed block offers no action, the rest of the answer presents: " + note(malformed).toStdString());
		auto* const details = tab->turn_feature_note(malformed);
		auto* const toggle  = details->parentWidget()->findChild<QToolButton*>(QStringLiteral("agentTurnFeatureDetails"));
		expect(toggle && toggle->text() == QStringLiteral("3 blocks unavailable") && details->isHidden() && toggle->focusPolicy() != Qt::NoFocus, "three reasons are folded into one keyboard disclosure");
		bpr::tests::render_prompt_sample(*details->parentWidget(), QStringLiteral("malformed"));
		named(toggle, toggle->text());
		toggle->click();
		wait([&] { return !details->isHidden() && details->height() >= details->heightForWidth(details->width()); }, "all three reasons can be disclosed");
		bpr::tests::render_prompt_sample(*details->parentWidget(), QStringLiteral("malformed-details"));
		toggle->click();
		expect(details->isHidden(), "the reasons fold away again");
		std::cout << "feature-blocks: malformed=pass\n";

		// The shipped question supplies Suggested comment even when the
		// reviewer did not type a Feature name.
		const auto typed = ask(QStringLiteral("What should the author check?"), "typed flow");
		expect(tab->turn_declared_features(typed).size() == 1U, "a typed turn retains its shipped declaration, got " + std::to_string(tab->turn_declared_features(typed).size()));
		wait([&] { return keep_for(actions_of(*tab, typed), QStringLiteral("Suggested comment")) != nullptr || !note(typed).isEmpty(); }, "the shipped question's block settles");
		expect(keep_for(actions_of(*tab, typed), QStringLiteral("Suggested comment")) != nullptr, "the shipped question contributes its own action: " + note(typed).toStdString());

		// AC03: a person's own prompts answer in their Result's shape.
		const auto saved = [&](const std::string& aId) {
			wait([&] { return std::ranges::contains(window.prompts()->library(), aId, &core::prompt_macro::Id); }, aId + " is saved");
		};
		access::add_own_prompt(*application, core::prompt_macro{ .Id = "own.look-over", .Place = core::prompt_place::agent_tab, .Body = { .Name = "Look it over", .Template = "Look this pull request over.", .Result = core::prompt_result::findings_report } }, { core::prompt_surface::pull_request_chips });
		saved("own.look-over");
		access::add_own_prompt(*application, core::prompt_macro{ .Id = "own.resize", .Place = core::prompt_place::agent_tab, .Body = { .Name = "Tell me about the resize", .Template = "Tell me about the resize in a sentence.", .Result = core::prompt_result::report } }, { core::prompt_surface::pull_request_chips });
		saved("own.resize");
		const auto press = [&](const QString& aName, const std::string& aStep) {
			window.open_agent_question();
			const auto before = tab->turn_count();
			const auto chip   = [&]() -> QPushButton* {
				for (auto* const each : tab->suggestion_buttons()) {
					if (each->isVisibleTo(tab) && each->isEnabled() && each->text() == aName) {
						return each;
					}
				}
				return nullptr;
			};
			wait([&] { return chip() != nullptr; }, aStep + ": offered as a chip");
			chip()->click();
			wait([&] { return tab->turn_count() == before + 1U; }, aStep + ": sent");
			wait([&] { return answered(before); }, aStep + ": answered");
			return before;
		};
		access::add_own_prompt(*application, core::prompt_macro{ .Id = "own.undeclared", .Place = core::prompt_place::agent_tab, .Body = { .Name = "Undeclared example", .Template = "Answer with an undeclared block.", .Result = core::prompt_result::answer } }, { core::prompt_surface::pull_request_chips });
		saved("own.undeclared");
		// AC15 (presented): an undeclared block is plain code.
		const auto stray = press(QStringLiteral("Undeclared example"), "undeclared");
		const auto plain = actions_of(*tab, stray);
		expect(tab->turn_declared_features(stray).empty() && tab->turn_answer(stray).contains(QStringLiteral("bpr-proposed-fix")) && plain.Keeps.empty() && plain.Applies.empty() && note(stray).isEmpty(),
			   "an undeclared block is plain code with no action and no note");
		bpr::tests::render_prompt_sample(*tab->turn_answer_view(stray), QStringLiteral("plain"));
		std::cout << "feature-blocks: undeclared=pass\n";

		const auto  findings = press(QStringLiteral("Look it over"), "own Findings report");
		auto* const verdict  = tab->turn_verdict(findings);
		expect(tab->turn_report_card(findings) != nullptr && verdict != nullptr && !verdict->isHidden() && !verdict->text().isEmpty(),
			   "a Findings report prompt whose text is one sentence answers as a review, with its verdict: " + tab->turn_answer(findings).left(120).toStdString());
		const auto report = press(QStringLiteral("Tell me about the resize"), "own Report");
		expect(tab->turn_report_card(report) != nullptr, "a Report prompt whose text asks a sentence answers as a report: " + tab->turn_answer(report).left(160).toStdString());
		std::cout << "feature-blocks: results=pass\n";

		const auto after = access::review_mutation_evidence(*application);
		expect(after.Submissions == mutation.Submissions && after.Replies == mutation.Replies && after.Resolutions == mutation.Resolutions, "nothing is submitted to GitHub");
		shutdown(*application);
		std::cout << "feature-blocks:pass\n";
		return EXIT_SUCCESS;
	} catch (const std::exception& aError) {
		std::cerr << "feature-blocks: " << aError.what() << '\n';
		if (application) {
			shutdown(*application);
		}
		return EXIT_FAILURE;
	}
}
