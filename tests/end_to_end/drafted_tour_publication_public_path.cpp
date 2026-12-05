/// \file
/// \brief [[BPR-2462]]. A tour Draft Tour has just made publishes, on
/// github.com and on GitHub Enterprise Server.
///
/// \details The owner, 2026-12-01, after Draft Tour on their own pull request:
/// "Why can't I publish a tour that was just drafted by the agent". Every stop
/// was refused as needing "a source GitHub can show": a drafted stop is a head
/// path and lines with no blob, and publication asked for a blob only a
/// confirmed selection in a local comparison ever gave. The course drafts
/// with the Fixture agent through the window, applies the proposal, accepts
/// each stop, previews, and publishes through the window's own Publish to
/// the fixture's GitHub. It checks the stops it published are the drafted
/// head lines, with no blob, in one COMMENT review, and that no refusal
/// banner showed on the way.

#include "../../src/app/src/github_application_fixture_access.hpp"
#include "../../src/app/src/review_submission_fixture.hpp"
#include "bpr/core/review_tour_destination.hpp"
#include "bpr/core/tour_stop_acceptance.hpp"
#include "bpr/qt/agent_launch_panel.hpp"
#include "bpr/qt/agent_setup_view.hpp"
#include "bpr/qt/agent_tab_view.hpp"
#include "bpr/qt/review_tour_editor.hpp"
#include "bpr/qt/tour_agent_panel.hpp"
#include "bpr/qt/workbench_window.hpp"
#include "private_data_root.hpp"
#include "public_path_poll.hpp"
#include "stub_claude_search.hpp"

#include <QApplication>
#include <QComboBox>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QTemporaryDir>

#include <algorithm>
#include <iostream>
#include <stdexcept>
#include <string>

namespace {
	using namespace bpr;
	using access = app::detail::github_application_fixture_access;

	template <typename Predicate>
	void wait(Predicate aPredicate, const std::string& aMessage, const std::chrono::milliseconds aBudget = e2e::default_queue_budget)
	{
		if (!e2e::wait_until_plain(aPredicate, aBudget)) {
			throw std::runtime_error{ aMessage };
		}
	}
	void expect(const bool aCondition, const std::string& aMessage)
	{
		if (!aCondition) {
			throw std::runtime_error{ aMessage };
		}
	}
	void saved(qt::review_tour_editor& aEditor)
	{
		wait([&] { const auto& p = aEditor.shown(); return p.Draft && !p.Saving && p.SavedRevision == p.Draft->Revision; }, "the tour is saved");
	}
	/// As the publication course does: each stop accepted as its Accept does.
	void accept_every_stop(qt::review_tour_editor& aEditor)
	{
		const auto draft = aEditor.shown().Draft;
		for (const auto& stop : draft->Stops) {
			const auto now   = aEditor.shown().Draft;
			const auto found = std::ranges::find(now->Stops, stop.Id, &core::tour_stop::Id);
			if (found == now->Stops.end() || core::tour_stop_accepted(*now, *found)) {
				continue;
			}
			expect(core::tour_stop_accept_need(*now, *found) == core::tour_accept_need::nothing, "a drafted stop can be accepted as it is");
			aEditor.accept_stop(stop.Id);
			saved(aEditor);
		}
	}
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
			wait([&] { return check() != nullptr; }, "the setup offers Check it works on the fixture agent");
			check()->click();
			wait(ready, "Check it works passes on the fixture agent");
			aWindow.open_agent_question();
		}
		auto* const selector = aWindow.agent_panel()->profile_selector();
		if (const auto index = selector->findText(QStringLiteral("Fixture agent"), Qt::MatchStartsWith); index >= 0) {
			selector->setCurrentIndex(index);
		}
	}
}

auto main(int argc, char** argv) -> int
{
	QApplication qtApplication{ argc, argv };
	QApplication::setQuitOnLastWindowClosed(false);
	if (argc < 3) {
		std::cerr << "usage: drafted_tour_publication_public_path github-com|ghes FIXTURE_AGENT\n";
		return EXIT_FAILURE;
	}
	const std::string mode = argv[1];
	if (mode != "github-com" && mode != "ghes") {
		std::cerr << "unknown mode " << mode << '\n';
		return EXIT_FAILURE;
	}
	const auto    agent = std::filesystem::path{ argv[2] };
	QTemporaryDir data;
	const auto    dataRoot = e2e::private_data_root(data);
	if (!dataRoot) {
		std::cerr << "private data root refused\n";
		return EXIT_FAILURE;
	}
	const auto search = e2e::stub_claude_search(std::filesystem::path{ data.path().toStdString() } / "fixture-agent-search", agent);
	if (!search) {
		std::cerr << "fixture agent search refused\n";
		return EXIT_FAILURE;
	}
	auto server             = std::make_shared<app::detail::review_submission_fixture_state>();
	server->StagedQualified = true;
	std::unique_ptr<app::github_application> application;
	try {
		auto options                  = app::detail::github_public_path_fixture_options{ .ApplicationDataRoot = dataRoot, .ReviewSubmissionServer = server, .RepeatReadSessions = true };
		options.ViewerAuthors         = true;
		options.ClaudeAgentExecutable = std::filesystem::path{ data.path().toStdString() } / "fixture-agent-search" / ("claude" + agent.extension().string());
		options.ClaudeSearch          = search;
		options.FixtureAgentSession   = true;
		// The GHES contract served over the two-file reading graph: the same
		// pull request's files and commits, on an Enterprise host.
		options.GhesCliSourceUpdateCourse = mode == "ghes";
		const auto fixture                = mode == "ghes" ? app::detail::github_public_path_fixture::ghes_3_18 : app::detail::github_public_path_fixture::profile_window_restoration_v1;
		auto       terminal               = false;
		auto       startup                = access::start(fixture, options, [&](auto aResult) {
			terminal = true;
			if (aResult) {
				application = std::move(*aResult);
			}
		});
		wait([&] { return terminal && startup && startup->is_quiescent(); }, "the application starts");
		expect(application != nullptr, "the application is admitted");
		application->show();
		auto& window = application->window();
		window.github_connect_action()->trigger();
		wait([&] { return window.github_status_text() == "GitHub account connected." && window.github_open_action()->isEnabled(); }, "connected");
		window.home_open_bar()->setText(QStringLiteral("octo-org/review-repository#17"));
		window.home_open_action()->trigger();
		wait([&] { return window.prepare_tour_action()->isEnabled() && !window.tour_editor()->shown().Loading; }, "the pull request opens with its tour");
		auto& editor = *window.tour_editor();
		window.prepare_tour_action()->trigger();
		QApplication::processEvents();
		expect(window.tour_tab_shown(), "Prepare review tour opens the tour's tab");
		agent_ready(window);
		window.prepare_tour_action()->trigger();
		auto* const tour = editor.tour_agent();
		wait([&] { return tour->draft_button()->isVisible() && tour->draft_button()->isEnabled(); }, "Draft Tour is offered");
		tour->draft_button()->click();
		// [[BPR-2509]]. The click alone says, under it in the tour's tab,
		// that the tour is being drafted, before the agent has answered.
		expect(editor.draft_tour_progress().Phase == core::draft_tour_phase::drafting && tour->draft_button()->text() == QStringLiteral("Stop drafting"), "the click turns Draft Tour into Stop drafting at once");
		expect(editor.draft_progress_row()->isVisible() && editor.draft_status_line()->isVisible() && editor.draft_conversation_button()->isVisible(), "the tab says it drafts, with the live line and Open the conversation");
		wait([&] {
			const auto& runs = tour->session().Runs;
			return !runs.empty() && runs.back().Request == core::tour_agent_request::draft_tour && runs.back().State != core::tour_agent_run_state::running;
		},
			 "the draft ends", std::chrono::milliseconds{ 120000 });
		expect(tour->session().Runs.back().State == core::tour_agent_run_state::answered, "the fixture agent drafts the tour: " + tour->transcript_text().toStdString());
		wait([&] { return tour->accept_all_button() != nullptr && tour->accept_all_button()->isVisible() && tour->accept_all_button()->isEnabled(); }, "the draft's stops are proposed under Apply all");
		expect(editor.draft_tour_progress().Phase == core::draft_tour_phase::proposed && editor.draft_tour_progress().Proposed == 2U && editor.draft_progress_row()->isVisible(),
			   "the line under Draft Tour says its two proposed parts wait in the tour");
		tour->accept_all_button()->click();
		wait([&] { return editor.shown().Draft && editor.shown().Draft->Stops.size() == 2U; }, "Apply all puts the two drafted stops in the tour");
		wait([&] { return editor.draft_tour_progress().Phase == core::draft_tour_phase::idle && !editor.draft_progress_row()->isVisible(); }, "the proposal decided puts the line away");
		saved(editor);
		// The stops as Draft Tour makes them: head lines and no blob, the
		// stops the owner's tour was refused for.
		const auto draft = *editor.shown().Draft;
		const auto head  = draft.ObservedHead.value_or(draft.Head);
		for (const auto& stop : draft.Stops) {
			const auto source = core::publication_source(stop);
			expect(source && !source->Blob && source->Commit == head && source->Side == core::diff_side::right, "a drafted stop is its head lines, with no blob");
		}
		accept_every_stop(editor);
		window.open_tour_tab();
		editor.show_publication(true);
		const auto button = [&](const char* aName) {auto* value=editor.findChild<QPushButton*>(QString::fromUtf8(aName));expect(value!=nullptr,std::string{"publication control "}+aName);return value; };
		auto*      banner = editor.findChild<QWidget*>(QStringLiteral("tourPublicationBanner"));
		button("tourPreparePublication")->click();
		try {
			wait([&] { return button("tourPublish")->isEnabled(); }, "the drafted tour previews ready to publish");
		} catch (...) {
			const auto* why = editor.findChild<QLabel*>(QStringLiteral("tourPublicationBannerWhy"));
			std::cerr << "banner: " << (banner != nullptr && banner->isVisible() ? "shown" : "hidden") << " why=" << (why ? why->text().toStdString() : std::string{ "none" }) << '\n';
			throw;
		}
		expect(banner == nullptr || !banner->isVisible(), "no refusal banner shows for a freshly drafted tour");
		const auto form = editor.findChild<QLabel*>(QStringLiteral("tourPublicationForm"))->text();
		expect(form.contains(QStringLiteral("All two stops go in one review.")), "both drafted stops go in one review: " + form.toStdString());
		button("tourPublish")->click();
		auto* status = editor.findChild<QLabel*>(QStringLiteral("tourPublicationStatus"));
		wait([&] { return status->text().startsWith(QStringLiteral("Published:")); }, "Publish reaches verified success");
		{
			const auto lock = std::scoped_lock{ server->Mutex };
			expect(server->StagedCreates == 1U && server->StagedSubmits == 1U && server->StagedComments.size() == 2U && server->CompatibilityComments.empty(), "one COMMENT review carries both drafted stops");
			for (std::size_t i = 0U; i < 2U; ++i) {
				const auto& sent = server->StagedComments[i].Source;
				const auto  path = i == 0U ? std::string{ "review.cpp" } : std::string{ "secondary.cpp" };
				expect(sent && sent->Path == path && sent->Commit == head && sent->Side == core::diff_side::right && sent->FirstLine == (i == 0U ? 2U : 1U) && sent->LastLine == (i == 0U ? 4U : 3U),
					   "each stop is published on its drafted head lines: " + path);
			}
		}
		application->begin_shutdown();
		wait([&] { return application->status().ShutdownComplete; }, "the application shuts down");
		std::cout << "drafted-tour-publication:" << mode << ":pass\n";
		return EXIT_SUCCESS;
	} catch (const std::exception& aError) {
		std::cerr << "drafted-tour-publication:" << mode << ":fail: " << aError.what() << '\n';
		if (application) {
			application->begin_shutdown();
			static_cast<void>(e2e::wait_until_plain([&] { return application->status().ShutdownComplete; }, e2e::default_queue_budget));
		}
		return EXIT_FAILURE;
	}
}
