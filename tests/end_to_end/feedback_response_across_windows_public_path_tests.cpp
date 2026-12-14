// RFC-BPR-0124 AC08 as amended by A8 ([[BPR-2112]]). A review submission for
// another pull request completes while a response is being published, across
// two windows of one profile in the composed desktop.
//
// The second window opens #18 and offers Approve. The first window opens #17
// and compares review.cpp; its reply on review.cpp's conversation is drafted
// as Feedback drafts one, and Push and post replies' reply step is sent
// through the window's own bound `feedback_response_github` dispatch, the one
// its press calls. GitHub writes
// the reply, and its answer is held on #17's window before it is settled. While
// #17's reply step is still running, Approve on #18 is sent and confirmed.
// Released, #17's reply step answers done, its draft is no longer unsent, and
// GitHub received exactly one reply and one review.
#include "../../src/app/src/github_application_fixture_access.hpp"
#include "../../src/app/src/review_submission_fixture.hpp"
#include "../support/test_expectation.hpp"
#include "../support/wait_for_state.hpp"
#include "bpr/app/profile_desktop.hpp"
#include "bpr/core/feedback_replies.hpp"
#include "bpr/core/feedback_response.hpp"
#include "bpr/qt/diff_workbench.hpp"
#include "bpr/qt/github_session_panel.hpp"
#include "bpr/qt/review_submission_editor.hpp"
#include "bpr/qt/workbench_drawer.hpp"
#include "bpr/qt/workbench_landing.hpp"
#include "bpr/qt/workbench_window.hpp"
#include "private_data_root.hpp"

#include <QAction>
#include <QApplication>
#include <QItemSelectionModel>
#include <QLineEdit>
#include <QListView>
#include <QPushButton>
#include <QStatusBar>
#include <QStringList>
#include <QTemporaryDir>
#include <QToolButton>

#include <algorithm>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <utility>

namespace {
	using namespace bpr;
	using bpr::tests::expect;
	using bpr::tests::wait_for_state;
	using access = app::detail::github_application_fixture_access;

	auto action(qt::workbench_window& aWindow, const char* aName) -> QAction*
	{
		auto* const found = aWindow.findChild<QAction*>(QString::fromUtf8(aName));
		expect(found != nullptr, "the window's action exists");
		wait_for_state([&] { return found->isEnabled(); }, "the window's action is enabled");
		return found;
	}

	void open(qt::workbench_window& aWindow, const int aNumber)
	{
		if (!aWindow.showing_home()) {
			aWindow.home_action()->trigger();
		}
		aWindow.home_open_bar()->setText(QStringLiteral("https://github.com/octo-org/review-repository/pull/%1").arg(aNumber));
		aWindow.home_open_action()->trigger();
		wait_for_state([&] { return aWindow.session_panel()->status() == core::github_status::pull_request_ready; }, "the pull request opens", 120'000);
	}

	// Review modality with review.cpp compared: the window's private drafts
	// open on the accepted comparison, as Feedback's are.
	void select_file(app::github_application& aOwner, qt::workbench_window& aWindow)
	{
		wait_for_state([&] {
			for (const auto context : aOwner.windows()) {
				if (aOwner.window(context) == &aWindow) {
					const auto status = aOwner.status(context);
					return status && status->EpochStatus == core::epoch_status::ready;
				}
			}
			return false;
		},
					   "the window's comparison epoch is ready", 60'000);
		aWindow.modality()->action(qt::review_modality::review)->trigger();
		auto* const files = aWindow.files_drawer()->contents_view();
		auto* const model = aWindow.files_drawer()->contents();
		wait_for_state([&] { return model->index_for_file(core::file_identity_of("review.cpp")).isValid(); }, "the review lists review.cpp");
		files->selectionModel()->clearCurrentIndex();
		files->selectionModel()->setCurrentIndex(model->index_for_file(core::file_identity_of("review.cpp")), QItemSelectionModel::ClearAndSelect | QItemSelectionModel::Rows);
		wait_for_state([&] {
			auto* const surface = aWindow.comparison_surface();
			return surface->current_result() && surface->current_result()->Alignment.Key.File == core::file_identity_of("review.cpp") && surface->current_semantic_index() && !surface->geometry_pending();
		},
					   "review.cpp is compared", 60'000);
	}

	auto approve_button(qt::workbench_window& aWindow) -> QToolButton*
	{
		return aWindow.review_submission_editor_view()->findChild<QToolButton*>(QStringLiteral("wholeReviewApprove"));
	}

	auto unsent_reply(const qt::workbench_window& aWindow, const std::string& aThread) -> std::optional<core::draft_roster_entry>
	{
		const auto& entries = aWindow.draft_roster().Entries;
		const auto  found   = std::ranges::find_if(entries, [&](const core::draft_roster_entry& aEntry) { return aEntry.ReplyToThread == std::optional{ aThread }; });
		return found == entries.end() ? std::nullopt : std::optional{ *found };
	}
} // namespace

auto main(int aArgc, char** aArgv) -> int
try {
	QApplication application{ aArgc, aArgv };
	QApplication::setQuitOnLastWindowClosed(false);
	QTemporaryDir temporary;
	expect(temporary.isValid(), "private course root");
	const auto root = e2e::private_data_root(temporary).value_or(std::filesystem::path{ });
	expect(!root.empty(), "private desktop root under the canonical storage policy");
	auto server                       = std::make_shared<app::detail::review_submission_fixture_state>();
	auto options                      = app::detail::github_public_path_fixture_options{ };
	options.ApplicationDataRoot       = root;
	options.RegisteredDeviceCourse    = true;
	options.IndependentWindowReads    = true;
	options.RepeatReadSessions        = true;
	options.ThreadOriginalCommits     = true;
	options.SharedDeviceVault         = app::detail::make_shared_github_fixture_vault();
	options.ReviewSubmissionServer    = server;
	app::github_application* owner    = nullptr;
	auto                     terminal = false;
	auto                     desktop  = access::start_desktop(app::detail::github_public_path_fixture::profile_window_restoration_v1, options, [&](auto aResult) {
		terminal = true;
		if (aResult) {
			owner = *aResult;
		}
	});
	wait_for_state([&] { return terminal; }, "profile owner startup completes");
	expect(owner != nullptr, "profile owner admitted");
	owner->show();
	wait_for_state([&] { return owner->windows().size() == 1U; }, "the first window is admitted");
	const auto first     = owner->windows().front();
	auto*      responder = owner->window(first);
	responder->resize(1280, 800);
	responder->home_landing()->primary_button()->click();
	wait_for_state([&] { return responder->session_panel()->status() == core::github_status::session_ready; }, "Home sign-in reaches an account session");

	// The second window opens #18 first and offers Approve.
	action(*responder, "newBprWindowAction")->trigger();
	wait_for_state([&] { return owner->windows().size() == 2U; }, "New Window admits a second window");
	const auto contexts = owner->windows();
	const auto second   = contexts.front() == first ? contexts.back() : contexts.front();
	auto*      approver = owner->window(second);
	expect(approver != nullptr && approver != responder, "a second window of the same profile");
	approver->resize(1280, 800);
	open(*approver, 18);
	approver->choose_modality(qt::review_modality::review);
	approver->open_review_composition();
	wait_for_state([&] { return approve_button(*approver) != nullptr && approve_button(*approver)->isEnabled(); }, "#18 offers Approve");

	// The first window opens #17, and its reply is drafted as Feedback drafts it.
	open(*responder, 17);
	select_file(*owner, *responder);
	const auto thread = std::string{ "PRRT_fixture_reading_review.cpp" };
	const auto words  = std::string{ "Snapshot identity is kept across refreshes now." };
	auto       said   = QStringList{ };
	QObject::connect(responder->statusBar(), &QStatusBar::messageChanged, responder, [&said](const QString& aMessage) {
		if (!aMessage.isEmpty()) {
			said.push_back(aMessage);
		}
	});
	// Until #17's private drafts are open the window says it could not keep
	// them and keeps nothing; it is asked again then, as Feedback would be.
	const auto refused = QStringLiteral("The replies could not be kept as drafts. Nothing was sent.");
	const auto ask     = [&] { responder->feedback_replies_drafted({ core::feedback_drafted_reply{ .Item = "thread:" + thread, .Thread = thread, .Body = words } }); };
	auto       asked   = qsizetype{ 0 };
	ask();
	wait_for_state([&] {
		if (unsent_reply(*responder, thread).has_value()) {
			return true;
		}
		if (const auto refusals = said.count(refused); refusals > asked) {
			asked = refusals;
			ask();
		}
		return false; }, "#17's reply is an unsent draft", [&] { std::cerr << "said=" << said.join(QStringLiteral(" / ")).toStdString() << " roster=" << responder->draft_roster().Entries.size() << '\n'; });
	const auto draft  = *unsent_reply(*responder, thread);
	const auto before = access::review_mutation_evidence(*owner);

	// Push and post replies' reply step, through the window's own dispatch;
	// GitHub's answer is held on #17's window.
	access::hold_review_mutation_terminals(*owner, true);
	auto answered = std::optional<std::pair<core::response_outcome, std::string>>{ };
	responder->feedback_response_github_bound().Reply(core::response_step{ .Kind     = core::response_step_kind::reply,
																		   .State    = core::response_step_state::running,
																		   .Subject  = "thread:" + thread,
																		   .Thread   = thread,
																		   .Draft    = draft.Id.value(),
																		   .Revision = draft.Revision,
																		   .Text     = words,
																		   .Seen     = "PRRC_fixture_reading_review.cpp" },
													  words, [&answered](const core::response_outcome aOutcome, std::string aWhy) { answered = std::pair{ aOutcome, std::move(aWhy) }; });
	wait_for_state([&] { return access::review_mutation_evidence(*owner).Replies == before.Replies + 1U && access::held_review_mutation_terminals(*owner) > 0U; },
				   "GitHub has #17's reply and its answer is held", [&] { std::cerr << "replies=" << access::review_mutation_evidence(*owner).Replies << " held=" << access::held_review_mutation_terminals(*owner)
																					<< " answered=" << (answered ? answered->second : std::string{ "no" }) << '\n'; });
	expect(!answered.has_value(), "#17's reply step is still running");

	// Approve on #18 is sent and confirmed while #17's reply step runs.
	auto* const editor    = approver->review_submission_editor_view();
	const auto  submitted = [&] {
		const auto lock = std::scoped_lock{ server->Mutex };
		return server->Submissions;
	};
	const auto sentBefore      = submitted();
	const auto confirmedBefore = editor->confirmed_submissions();
	approve_button(*approver)->click();
	wait_for_state([&] { return editor->confirmed_submissions() > confirmedBefore; }, "#18's review is confirmed");
	const auto stillRunning = !answered.has_value() && access::held_review_mutation_terminals(*owner) > 0U;
	expect(submitted() == sentBefore + 1U, "#18's review was sent once");
	expect(stillRunning, "#18's review completed while #17's reply step was still running");
	std::cout << "feedback-response-across-windows:review-completed-while-publishing=" << (stillRunning ? 1 : 0) << '\n';

	// Released, #17's reply step answers done and its draft is sent.
	access::hold_review_mutation_terminals(*owner, false);
	wait_for_state([&] { return answered.has_value(); }, "#17's reply step answers");
	expect(answered->first == core::response_outcome::done, "#17's reply step is done: " + answered->second);
	wait_for_state([&] { return !unsent_reply(*responder, thread).has_value(); }, "#17's reply is no longer an unsent draft");
	expect(access::review_mutation_evidence(*owner).Replies == before.Replies + 1U, "GitHub received #17's reply once");
	expect(submitted() == sentBefore + 1U, "and #18's review once");

	owner->begin_shutdown();
	wait_for_state([&] { return owner->status().ShutdownComplete; }, "shutdown completes");
	std::cout << "feedback-response-across-windows-public-path:pass\n";
	return EXIT_SUCCESS;
} catch (const std::exception& aError) {
	std::cerr << "feedback-response-across-windows-public-path:fail " << aError.what() << '\n';
	return EXIT_FAILURE;
}
