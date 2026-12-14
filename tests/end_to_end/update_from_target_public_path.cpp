#include "../../src/app/src/github_application_fixture_access.hpp"
#include "../../src/app/src/review_submission_fixture.hpp"
#include "bpr/qt/agent_feature.hpp"
#include "bpr/qt/agent_launch_panel.hpp"
#include "bpr/qt/agent_setup_settings.hpp"
#include "bpr/qt/agent_setup_view.hpp"
#include "bpr/qt/agent_tab_view.hpp"
#include "bpr/qt/drawer_parts.hpp"
#include "bpr/qt/overview_status_drawer.hpp"
#include "bpr/qt/pull_request_overview_page.hpp"
#include "bpr/qt/workbench_landing.hpp"
#include "bpr/qt/workbench_window.hpp"
#include "bpr/qt/writing_hooks_panel.hpp"
#include "private_data_root.hpp"
#include "public_path_poll.hpp"

#include <QAction>
#include <QApplication>
#include <QLabel>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QTemporaryDir>
#include <QtGlobal>

#include <cstdlib>
#include <functional>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <utility>

namespace {
	using namespace bpr;
	using access = app::detail::github_application_fixture_access;

	void expect(const bool aCondition, const char* aMessage)
	{
		if (!aCondition) {
			throw std::runtime_error{ aMessage };
		}
	}

	void wait(const auto& aPredicate, const char* aMessage)
	{
		expect(e2e::wait_until_plain(aPredicate, e2e::extended_agent_budget), aMessage);
	}

	void exercise(const bool aViewerAuthors)
	{
		QTemporaryDir directory;
		const auto    root = e2e::private_data_root(directory);
		expect(root.has_value(), "private fixture root");
		auto server                 = std::make_shared<app::detail::review_submission_fixture_state>();
		server->MergeAssessment     = R"({"data":{"repository":{"id":"R_stacked-merge-base","pullRequest":{"id":"PR_1572","headRefOid":"d160ec81ebe09b21894732b84f4f7ce3aea82258","baseRefOid":"67b31e41c9867713d769174f7d631fbddfc05a6e","baseRefName":"feature-a","mergeStateStatus":"DIRTY","reviewDecision":null,"autoMergeRequest":null}}}})";
		auto options                = app::detail::github_public_path_fixture_options{ .ApplicationDataRoot = root };
		options.FixtureAgentSession = true;
		if (!aViewerAuthors) {
			options.PullRequestAuthor = application::github_actor_record{ .Actor = application::github_actor_id{ "U_fixture-fork" }, .Login = "fixture-fork" };
		}
		options.ForkHeadRepository     = core::repository_locator{ "fixture-fork", "stacked-merge-base" };
		options.ReviewSubmissionServer = std::move(server);
		auto application               = std::unique_ptr<app::github_application>{ };
		auto finished                  = false;
		auto startup                   = access::start(app::detail::github_public_path_fixture::stacked_merge_base_v1, std::move(options), [&](auto aResult) {
			finished = true;
			if (aResult) {
				application = std::move(*aResult);
			}
		});
		wait([&] { return finished && startup->is_quiescent(); }, "fixture startup settles");
		expect(application != nullptr, "fixture starts");
		application->show();
		auto& window = application->window();
		window.resize(1280, 900);
		window.github_connect_action()->trigger();
		wait([&] { return window.github_open_action()->isEnabled(); }, "fixture account connects");
		window.home_open_bar()->setText(QStringLiteral("bpr-fixtures/stacked-merge-base#1572"));
		window.home_open_action()->trigger();
		const auto* page = window.overview_page();
		wait([&] { return window.showing_overview() && page->projection() && page->projection()->MergeConflict; }, "fixture reports a merge-blocking conflict");
		// [[BPR-2602]], owner 2026-12-09: "let's remove it from overview, but
		// we can have status still have a shortcut that takes you to author
		// tab and does it". Overview has no update action; Status's shortcut
		// is offered only where Author's update is, in the author's own
		// worktree. This fixture has none, so neither the author nor a
		// reviewer is offered it, and no press reaches the Agent tab.
		auto* suggestion = page->findChild<QPushButton*>(QStringLiteral("overviewSuggestUpdateFromTarget"));
		expect(page->findChild<QPushButton*>(QStringLiteral("overviewUpdateFromTarget")) == nullptr, "Overview has no update action of its own");
		expect(suggestion != nullptr, "the product creates Status's shortcut");
		QApplication::processEvents();
		expect(suggestion->isHidden() && !page->projection()->UpdateFromTarget, "without the author's own worktree Status offers no update shortcut");
		if (aViewerAuthors) {
			auto* hooks = window.writing_hooks();
			hooks->select_hook(core::writing_hook::review_update_from_target);
			auto* instructions = hooks->findChild<QPlainTextEdit*>(QStringLiteral("writingHookInstructions"));
			expect(instructions->toPlainText().contains(QStringLiteral("Do not push")) && !instructions->toPlainText().contains(QStringLiteral("fast-forward push")),
				   "the shipped guidance merges in the author's worktree and pushes nothing");
		}
		const auto before = access::agent_chat_evidence(*application).Turns;
		suggestion->click();
		QApplication::processEvents();
		expect(access::agent_chat_evidence(*application).Turns == before && before == 0U, "even a programmatic press sends no Agent tab turn");
		application->begin_shutdown();
		wait([&] { return application->status().ShutdownComplete; }, "fixture shutdown completes");
	}
}

int main(int aArgc, char** aArgv)
{
	QApplication qtApplication{ aArgc, aArgv };
	std::cout << "qt-runtime:" << qVersion() << '\n';
	try {
		exercise(false);
		exercise(true);
		std::cout << "update-from-target:pass\n";
		return EXIT_SUCCESS;
	} catch (const std::exception& aError) {
		std::cerr << "update-from-target: " << aError.what() << '\n';
		return EXIT_FAILURE;
	}
}
