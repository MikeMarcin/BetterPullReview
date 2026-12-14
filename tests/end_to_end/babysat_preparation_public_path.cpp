/// \file
/// \brief RFC-BPR-0141 ([[BPR-2562]]). Prepared answers for a pull request I
/// reviewed, through the composed application, on returning-review-v1 served
/// at its next push, with the scoped writing stub as the installed Claude.
///
/// The window opens the pull request and its agent setup finds the stub, as
/// a person's does; nothing is asked. Babysitting the pull request as
/// reviewed, my returning point on the first head, the update is read and
/// decided with no press, and babysitting has the agent prepare:
///
/// - What changed, once: the pressed question's own prompt as the system
///   prompt and the change since my review in the request (the stub echoes
///   what it was sent), a fresh tool-free first answer;
/// - Was this addressed, for each unresolved conversation I commented in on
///   a file the update changed, at most five, with the conversation and its
///   lines then and now;
/// - each run is recorded as started by babysitting, on the stub, answered,
///   with its answer kept where it waits; Insights does not count it as a
///   run I started;
/// - nothing reaches GitHub, and the row's Seen and unseen comments are as
///   they were (AC03).

#include "../../src/app/src/github_application_fixture_access.hpp"
#include "bpr/application/babysitting_host.hpp"
#include "bpr/core/babysitting.hpp"
#include "bpr/core/babysitting_preparation.hpp"
#include "bpr/qt/agent_launch_panel.hpp"
#include "bpr/qt/agent_report_view.hpp"
#include "bpr/qt/agent_tab_view.hpp"
#include "bpr/qt/conversation_cards_view.hpp"
#include "bpr/qt/github_conversation_panel.hpp"
#include "bpr/qt/home_babysitting_section.hpp"
#include "bpr/qt/workbench_window.hpp"
#include "private_data_root.hpp"
#include "public_path_poll.hpp"
#include "stub_claude_search.hpp"

#include <QApplication>
#include <QComboBox>
#include <QDir>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QTabWidget>
#include <QTemporaryDir>
#include <QTextBlock>
#include <QTextEdit>
#include <QTextLayout>
#include <QToolButton>

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include <string_view>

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

	/// The Agent tab's setup finds the stub claude and its Check passes, as
	/// a person's does; nothing is asked about the pull request.
	void agent_ready(qt::workbench_window& aWindow)
	{
		aWindow.open_agent_question();
		auto*      tab   = aWindow.agent_tab();
		const auto ready = [tab] { return tab->setup_readiness() == qt::agent_setup_readiness::ready; };
		wait([tab] { return tab->setup_readiness() != qt::agent_setup_readiness::checking; }, "the agent setup looks for agents");
		if (!ready()) {
			aWindow.open_agent_setup();
			const auto check = [&aWindow] {
				auto* const button = aWindow.agent_setup()->findChild<QPushButton*>(QStringLiteral("agentSetupCheck"));
				return button != nullptr && button->isVisible() && button->isEnabled() ? button : nullptr;
			};
			wait([&] { return check() != nullptr; }, "the setup offers Check it works on the stub claude");
			check()->click();
			wait(ready, "Check it works passes on the stub claude");
			aWindow.open_agent_question();
		}
	}

	[[nodiscard]] auto contains(const std::string& aText, const std::string_view aPart) -> bool { return aText.find(aPart) != std::string::npos; }
}

auto main(int argc, char** argv) -> int
{
	const auto sample = argc >= 7 && std::string_view{ argv[5] } == "--attended-preparation" ? std::string_view{ argv[6] } : std::string_view{ };
	const auto look   = sample == "report" || sample == "thread";
	if (!look && !qEnvironmentVariableIsSet("QT_QPA_PLATFORM")) {
		qputenv("QT_QPA_PLATFORM", QByteArray{ "offscreen" });
	}
	QApplication qtApplication{ argc, argv };
	if ((!look && argc != 2) || (look && argc != 7 && !(argc == 8 && std::string_view{ argv[7] } == "--check"))) {
		std::cerr << "usage: babysat_preparation_public_path STUB\n";
		return EXIT_FAILURE;
	}

	QTemporaryDir data;
	auto          dataRoot = e2e::private_data_root(data);
	if (!dataRoot) {
		std::cerr << "private data root refused\n";
		return EXIT_FAILURE;
	}
	std::unique_ptr<app::github_application> application;
	application::babysitting_host*           babysitting = nullptr;
	try {
		auto options       = app::detail::github_public_path_fixture_options{ .ApplicationDataRoot = dataRoot };
		options.EpochPhase = app::detail::github_epoch_fixture_phase::reuse;
		if (look) {
			options.FixtureAgentSession         = true;
			options.CaptureBabysatNotifications = true;
		} else {
			const auto stub   = std::filesystem::path{ argv[1] };
			auto       search = e2e::stub_claude_search(std::filesystem::path{ data.path().toStdString() } / "stub-claude-search", stub);
			if (!search) {
				std::cerr << "stub claude search refused\n";
				return EXIT_FAILURE;
			}
			options.ClaudeAgentExecutable = stub;
			options.ClaudeSearch          = search;
		}
		// The reader and the preparation runs read the pull request again.
		options.RepeatReadSessions = true;
		options.PersonalDiscovery  = app::detail::github_personal_discovery_fixture{ };
		options.PersonalDiscovery->OpenPullRequests.push_back({ .Number = 21U, .Author = "octo-author", .BabysatHead = "cd24836cfb58a9c14f4d3464d68a57ff8aa2a186" });
		auto terminal = false;
		auto startup  = access::start(app::detail::github_public_path_fixture::returning_review_v1,
									  std::move(options), [&](auto aResult) { terminal = true; if (aResult) { application = std::move(*aResult); } });
		wait([&] { return terminal && startup && startup->is_quiescent(); }, "startup terminal");
		expect(application != nullptr, "startup succeeds");
		auto& window = application->window();
		// [[BPR-2564]]. A press during setup used to trip the assertion that
		// no interactive run began during preparation. Only hand over the
		// window once its sample has passed that check.
		if (look) {
			window.setAttribute(Qt::WA_DontShowOnScreen);
		}
		application->show();
		window.resize(1440, 960);
		window.github_connect_action()->trigger();
		wait([&] { return window.github_open_action()->isEnabled(); }, "connected");
		window.home_open_bar()->setText(QStringLiteral("bpr-fixtures/nested-folders#21"));
		window.home_open_action()->trigger();
		wait([&] { return window.go_to_file_line(QStringLiteral("src/engine/renderer.cpp"), 12U, false); }, "the window opens the pull request: a file's diff opens");
		wait([&] { return access::window_epoch_authority(*application).has_value() && !access::window_accepted_base(*application).empty(); }, "the window's epoch host accepted the pull request");
		const auto base = access::window_accepted_base(*application);
		const auto ref  = access::open_pull_request_ref(*application);
		expect(ref.has_value(), "the window names the pull request");

		const auto launchesAt = [&] { return access::agent_invocation_evidence(*application).AgentProcessLauncherInvocations; };
		expect(launchesAt() == 0U, "opening the pull request launches no agent");
		if (look) {
			window.open_agent_question();
			wait([&] { return window.agent_tab()->setup_readiness() == qt::agent_setup_readiness::ready; }, "the fixture agent is ready");
		} else {
			agent_ready(window);
		}
		babysitting = access::babysitting(*application);
		expect(babysitting != nullptr, "the profile babysits");
		wait([&] { return babysitting->projection().Agent.has_value(); }, "babysitting is told the agent set up");
		const auto mutation = access::review_mutation_evidence(*application);
		const auto row      = [&]() -> std::optional<core::queue_item> {
			const auto items = access::queue_items(*application);
			const auto found = std::ranges::find(items, *ref, &core::queue_item::Ref);
			return found == items.end() ? std::nullopt : std::optional{ *found };
		};
		const auto before = row();

		// Babysit it as reviewed, my returning point on the first head.
		const auto reviewedHead = std::string{ "b20cb443428212543f5911e091a0ffeb407d23cf" };
		babysitting->set_babysit_reviewed(true);
		babysitting->reviewed(*ref);
		babysitting->returning(*ref, reviewedHead, base);
		const auto runs = [&] {
			auto found = std::vector<core::babysat_preparation_run>{ };
			for (const auto& run : babysitting->state().Preparations) {
				if (run.Ref == *ref) {
					found.push_back(run);
				}
			}
			return found;
		};
		const auto settled = [&] {
			const auto all = runs();
			return !all.empty() && std::ranges::none_of(all, [](const auto& aRun) { return aRun.Outcome == core::babysat_preparation_outcome::running; }) && babysitting->waiting_preparations().empty()
				&& access::agent_invocation_evidence(*application).Quiescent;
		};
		if (!e2e::wait_until_plain(settled, e2e::extended_agent_budget)) {
			for (const auto& run : runs()) {
				std::cout << "babysat-preparation: run " << core::name(run.Kind) << ' ' << run.Subject << ' ' << core::name(run.Outcome) << '\n';
			}
			throw std::runtime_error{ "the update's runs start and end with no press (stopped: " + access::babysat_preparation_stopped(*application) + ")" };
		}
		const auto all = runs();
		for (const auto& run : all) {
			std::cout << "babysat-preparation: " << core::name(run.Kind) << " (" << run.Subject << ") " << core::name(run.Outcome) << " agent=" << run.Agent
					  << " answer=" << run.Answer.substr(0U, run.Answer.find('\n')) << '\n';
		}
		const auto changed = std::ranges::count(all, core::babysat_preparation_kind::what_changed, &core::babysat_preparation_run::Kind);
		const auto asked   = std::ranges::count(all, core::babysat_preparation_kind::was_addressed, &core::babysat_preparation_run::Kind);
		expect(changed == 1, "AC04: the update has a file new to me, so What changed is asked once");
		expect(asked >= 1 && asked <= static_cast<std::ptrdiff_t>(core::maximum_babysat_addressed_per_update), "AC04: Was this addressed for at most five changed conversations I commented in");
		expect(std::ranges::all_of(all, [](const auto& aRun) { return aRun.Outcome == core::babysat_preparation_outcome::answered && aRun.Head == "cd24836cfb58a9c14f4d3464d68a57ff8aa2a186"; }),
			   "every run answered, about the head the update was decided for (stopped: " + access::babysat_preparation_stopped(*application) + ")");
		expect(launchesAt() == 0U, "no run was launched through the window: each ran on babysitting's own stack");
		for (const auto& run : all) {
			if (look) {
				expect(!run.Answer.empty() && !contains(run.Answer, "RETURNING_ECHO"), "the fixture supplies the actual sample answer");
				continue;
			}
			expect(contains(run.Answer, "RETURNING_ECHO"), "AC02: the run is the pressed question's fresh first answer:\n" + run.Answer);
			if (run.Kind == core::babysat_preparation_kind::what_changed) {
				expect(contains(run.Answer, "system=1") && contains(run.Answer, "changes=1"), "AC02: What changed's own prompt and the change since my review were sent:\n" + run.Answer);
			} else {
				expect(contains(run.Answer, "system=2") && contains(run.Answer, "conversation=1"), "AC02: Was this addressed's own prompt and the conversation were sent:\n" + run.Answer);
				expect(run.Subject.starts_with("review-thread:"), "it is asked about one conversation");
			}
		}
		expect(core::babysat_prepared_answers(babysitting->state(), *ref).size() == all.size(), "every answer waits in the pull request");

		// AC09. Where they wait: in the Agent tab, each marked as prepared by
		// babysitting with its commit; Was this addressed's claim on its
		// conversation; one press discards one.
		auto* const prepared = window.agent_tab()->prepared_answers();
		wait([&] { return prepared != nullptr && prepared->count() == all.size(); }, "the answers wait in the Agent tab");
		for (std::size_t index = 0U; index < prepared->count(); ++index) {
			const auto words = prepared->mark(index)->mark()->text().toStdString();
			expect(words.starts_with("Prepared by babysitting about cd24836"), "each is marked as prepared, with its commit: " + words);
			expect(prepared->ask_more_button(index) != nullptr, "each offers Ask more");
		}
		const auto& claims = window.conversation_panel()->cards()->thread_claims();
		for (const auto& run : all) {
			if (run.Kind == core::babysat_preparation_kind::was_addressed) {
				expect(claims.contains(run.Subject), "Was this addressed's claim is on its conversation: " + run.Subject);
			}
		}
		auto reportIndex = prepared->count();
		for (auto index = std::size_t{ }; index < prepared->count(); ++index) {
			if (prepared->report_button(index)) {
				reportIndex = index;
			}
		}
		expect(reportIndex < prepared->count(), "What changed has a report attachment");
		const auto openReport = [&] {
			prepared->report_button(reportIndex)->click();
			wait([&] { return window.report_view() && window.report_view()->isVisible() && window.report_view()->document().Answer == prepared->answer(reportIndex); }, "the prepared answer opens in a report tab");
			const auto& document = window.report_view()->document();
			expect(document.Byline.Ending.contains(QStringLiteral("Prepared by babysitting")) && document.Byline.Head == QStringLiteral("cd24836") && !document.Byline.When.isEmpty(), "the file retains the preparation mark, head and time");
			expect(window.report_view()->outline()->findItems(QStringLiteral("Show in conversation"), Qt::MatchExactly).empty(), "a prepared report has no link to a nonexistent conversation");
			return document.Turn;
		};
		if (look) {
			if (sample == "thread") {
				auto* const cards = window.conversation_panel()->cards();
				const auto  found = std::ranges::find(all, core::babysat_preparation_kind::was_addressed, &core::babysat_preparation_run::Kind);
				expect(found != all.end(), "a prepared thread");
				wait([&] { return window.go_to_file_line(QStringLiteral("src/engine/renderer.cpp"), 12U, false) && std::ranges::any_of(cards->cards(), [&](const auto& aCard) { return aCard.Id == found->Subject; }); }, "the conversation's file is open");
				window.tray_tabs()->setCurrentIndex(0);
				cards->open_thread(found->Subject);
				wait([&] { return cards->isVisible() && cards->thread_claims().contains(found->Subject); }, "the thread shows its claim");
			} else {
				window.open_agent_question();
				wait([&] { return prepared->isVisible(); }, "Agent shows the prepared report");
				const auto identity = openReport();
				expect(identity != 0U && openReport() == identity && launchesAt() == 0U, "reopening a prepared report preserves identity and launches nothing");
				wait([&] {
					for (const auto* code : window.report_view()->findChildren<QTextEdit*>(QStringLiteral("markdownCodeBlockText"))) {
						if (!code->isVisible()) {
							continue;
						}
						const auto formats = code->document()->firstBlock().layout()->formats();
						if (std::ranges::any_of(formats, [](const QTextLayout::FormatRange& aSpan) { return aSpan.length > 0 && aSpan.format.foreground().style() != Qt::NoBrush; })) {
							return true;
						}
					}
					return false;
				},
					 "the prepared report's C++ block has syntax colours");
				prepared->report_button(reportIndex)->setFocus(Qt::OtherFocusReason);
			}
			expect(window.testAttribute(Qt::WA_DontShowOnScreen), "sample setup stays off screen until ready");
			window.hide();
			window.setAttribute(Qt::WA_DontShowOnScreen, false);
			window.show();
			QApplication::processEvents();
			const auto directory = qEnvironmentVariable("BPR_LOCAL_DRAFT_RENDER_DIR");
			if (!directory.isEmpty()) {
				QDir{ }.mkpath(directory);
				expect(window.grab().save(QDir{ directory }.filePath(QString::fromLatin1(sample.data(), static_cast<qsizetype>(sample.size())) + QStringLiteral(".png"))), "the fixture window rendered");
			}
			std::cout << "ATTENDED_REVIEWED_" << sample << std::endl;
			if (argc == 7) {
				return QApplication::exec();
			}
			if (sample == "report") {
				auto* const tab      = window.agent_tab();
				const auto  first    = tab->turn_count();
				const auto  question = QStringLiteral("What changed since my review");
				wait([&] { return tab->suggestions().contains(question); }, "What changed is offered beside the prepared report");
				std::cout << "ATTENDED_ASK_CHANGE" << std::endl;
				tab->choose_prompt(question, false);
				wait([&] { return tab->turn_count() > first && !tab->turn_answer(first).isEmpty() && access::agent_invocation_evidence(*application).Quiescent; }, "What changed answers after the preparation");
				expect(window.isVisible() && !application->status().ShutdownComplete, "the answer leaves the review open");
				std::cout << "ATTENDED_ASK_ANSWERED" << std::endl;
			}
			application->begin_shutdown();
			wait([&] { return application->status().ShutdownComplete; }, "shutdown");
			return EXIT_SUCCESS;
		}
		window.open_agent_question();
		const auto opened    = openReport();
		const auto discarded = prepared->run(reportIndex);
		prepared->mark(reportIndex)->discard_button()->click();
		wait([&] { return prepared->count() + 1U == all.size(); }, "Discard takes the answer away with one press");
		wait([&] { return !window.report_view()->isVisible() || window.report_view()->document().Turn != opened; }, "discard also closes the open report");
		expect(std::ranges::any_of(babysitting->state().Preparations, [&](const auto& aRun) { return aRun.Id == discarded && aRun.Discarded; }), "and babysitting keeps it discarded");
		std::cout << "babysat-preparation: waiting=" << prepared->count() << " claims=" << claims.size() << '\n';

		// AC03. Nothing reached GitHub, and nothing was marked Seen or read.
		const auto after = access::review_mutation_evidence(*application);
		expect(after.Submissions == mutation.Submissions && after.TargetObservations == mutation.TargetObservations && after.StoredComments == mutation.StoredComments, "AC03: nothing reached GitHub");
		const auto now = row();
		expect(before.has_value() == now.has_value() && (!now || (now->Facts.SeenHead == before->Facts.SeenHead && now->Facts.UnseenComments == before->Facts.UnseenComments)),
			   "AC03: nothing was marked Seen or read");

		application->begin_shutdown();
		wait([&] { return application->status().ShutdownComplete; }, "shutdown");
		std::cout << "babysat-preparation:pass\n";
		return EXIT_SUCCESS;
	} catch (const std::exception& aFailure) {
		std::cerr << "babysat-preparation: " << aFailure.what() << '\n';
		if (application) {
			application->begin_shutdown();
			static_cast<void>(e2e::wait_until_plain([&] { return application->status().ShutdownComplete; }, e2e::extended_agent_budget));
		}
		return EXIT_FAILURE;
	}
}
