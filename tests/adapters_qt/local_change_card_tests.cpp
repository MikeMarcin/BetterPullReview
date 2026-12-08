/// \file
/// \brief RFC-BPR-0115 ([[BPR-2068]]). A local draft's change run as the
/// whole-change conversation shows it.
///
/// \details The side chat offers Ask for a change… and Edits this worktree only
/// when it is given a change dispatch, which only a local draft's window does:
/// a pull request review's chat shows neither (AC01). Ask for a change… starts
/// a run, so it wears the agent accent; the grant toggle, Keep and Revert do
/// not (AC11). The changes card lists each file with Keep and Revert, says what
/// each press would do, gives a file that cannot be reverted its reason, shows
/// the report of moved refs and the agent's own account as its claim, and says
/// what was pressed by path (AC03, AC04). Presentation only: the host decides.

#include "../support/review_tour_fixture.hpp"
#include "../support/test_expectation.hpp"

#include "bpr/core/local_draft_change_run.hpp"
#include "bpr/qt/agent_feature.hpp"
#include "bpr/qt/local_change_card.hpp"
#include "bpr/qt/review_tour_editor.hpp"
#include "bpr/qt/tour_side_chat.hpp"

#include <QApplication>
#include <QCheckBox>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>

#include <cstdlib>
#include <iostream>
#include <memory>
#include <string>
#include <vector>

namespace {
	using namespace bpr;
	using bpr::tests::expect;

	void settle()
	{
		for (int pass = 0; pass < 4; ++pass) {
			QApplication::processEvents();
		}
	}

	[[nodiscard]] auto change(const std::string& aPath, const core::run_change_kind aKind, const bool aRevertible = true) -> core::run_change
	{
		auto value       = core::run_change{ };
		value.Path       = aPath;
		value.Kind       = aKind;
		value.Revertible = aRevertible;
		return value;
	}

	[[nodiscard]] auto ended() -> application::local_change_projection
	{
		auto value     = application::local_change_projection{ };
		value.Active   = true;
		value.Stage    = application::local_change_stage::idle;
		value.Kind     = core::change_run_kind::ask_for_change;
		value.Ended    = core::change_run_kind::ask_for_change;
		value.Question = "Rename the frame counter.";
		value.Answer   = "I renamed it in both files.";
		value.Report   = { "Branch other moved from aaaaaaa to bbbbbbb." };
		value.Changes  = { change("src/frame.cpp", core::run_change_kind::modified), change("src/new.cpp", core::run_change_kind::created),
						   change("src/old.cpp", core::run_change_kind::deleted), change("src/link", core::run_change_kind::modified, false) };
		return value;
	}

	[[nodiscard]] auto label(const QWidget& aParent, const QString& aName) -> QLabel* { return aParent.findChild<QLabel*>(aName); }

	void test_the_card_lists_each_change_with_keep_and_revert()
	{
		auto card    = qt::local_change_card{ };
		auto pressed = std::vector<std::string>{ };
		card.set_dispatch({ .Keep   = [&](const std::string& aPath) { pressed.push_back("keep " + aPath); },
							.Revert = [&](const std::string& aPath) { pressed.push_back("revert " + aPath); },
							.Show   = [&](const std::string& aPath) { pressed.push_back("show " + aPath); } });
		card.present({ });
		expect(card.isHidden(), "no run: the card is hidden");

		auto projection = ended();
		card.present(projection);
		card.show();
		settle();
		expect(card.isVisible() && card.title()->text() == QStringLiteral("The run changed 4 file(s)"), "the card counts the run's changes");
		expect(label(card, QStringLiteral("localChangeQuestion")) != nullptr && label(card, QStringLiteral("localChangeQuestion"))->text().contains(QStringLiteral("Rename the frame counter.")), "what was asked");
		const auto* const claim = label(card, QStringLiteral("localChangeClaim"));
		expect(claim != nullptr && claim->text().startsWith(QStringLiteral("The agent says: ")) && claim->toolTip().contains(QStringLiteral("agent's own account")), "the agent's account is its claim");
		const auto* const report = label(card, QStringLiteral("localChangeReport"));
		expect(report != nullptr && report->text() == QStringLiteral("Branch other moved from aaaaaaa to bbbbbbb."), "AC04: a moved branch is reported by name");
		for (const auto& each : projection.Changes) {
			auto* const keep   = card.button(each.Path, true);
			auto* const revert = card.button(each.Path, false);
			expect(keep != nullptr && keep->isEnabled() && !qt::agent_run_control(*keep), "AC03/AC11: Keep, ordinary, for " + each.Path);
			expect(revert != nullptr && !qt::agent_run_control(*revert), "AC03/AC11: Revert, ordinary, for " + each.Path);
			expect(revert->isEnabled() == each.Revertible, "Revert is available only with the recorded bytes: " + each.Path);
		}
		expect(card.button("src/new.cpp", false)->toolTip() == QStringLiteral("Remove the file the run created."), "a created file's Revert removes it");
		expect(card.button("src/old.cpp", false)->toolTip() == QStringLiteral("Restore the file the run deleted."), "a deleted file's Revert restores it");
		expect(card.button("src/frame.cpp", false)->toolTip() == QStringLiteral("Put back the bytes it had before the run."), "a changed file's Revert puts back its bytes");
		const auto refusal = core::revert_refusal_words(core::revert_refusal::not_recorded);
		expect(card.button("src/link", false)->toolTip() == QString::fromUtf8(refusal.data(), static_cast<qsizetype>(refusal.size())), "an uncaptured file says why it cannot be reverted");

		card.button("src/frame.cpp", true)->click();
		card.button("src/new.cpp", false)->click();
		card.findChild<QPushButton*>(QStringLiteral("localChangeFile:src/old.cpp"))->click();
		expect(pressed == std::vector<std::string>{ "keep src/frame.cpp", "revert src/new.cpp", "show src/old.cpp" }, "each press names its file");

		projection.Changes[0].State = core::run_change_state::kept;
		projection.Changes[1].State = core::run_change_state::reverted;
		projection.RevertPath       = "src/old.cpp";
		projection.RevertRefusal    = "The file changed after the run, so it was not reverted.";
		card.present(projection);
		settle();
		expect(card.button("src/frame.cpp", true) == nullptr && card.button("src/frame.cpp", false) != nullptr, "a kept file can still be reverted, not kept again");
		expect(card.button("src/new.cpp", true) == nullptr && card.button("src/new.cpp", false) == nullptr, "a reverted file offers neither");
		expect(label(card, QStringLiteral("localChangeState:src/frame.cpp"))->text() == QStringLiteral("Kept") && label(card, QStringLiteral("localChangeState:src/new.cpp"))->text() == QStringLiteral("Reverted"), "each settled file says so");
		expect(label(card, QStringLiteral("localChangeRefusal")) != nullptr && label(card, QStringLiteral("localChangeRefusal"))->text() == QString::fromStdString(projection.RevertRefusal), "a refused Revert gives its reason");

		auto running    = ended();
		running.Stage   = application::local_change_stage::running;
		running.Ended   = std::nullopt;
		running.Changes = { };
		card.present(running);
		settle();
		expect(card.title()->text() == QStringLiteral("The agent is changing this worktree…") && card.button("src/frame.cpp", true) == nullptr, "while it runs: what was asked, and no file yet");
	}

	void test_only_a_local_draft_offers_a_change_run()
	{
		auto editor = qt::review_tour_editor{ };
		editor.set_dispatch([](core::tour_command) { }, [](qt::tour_editor_action) { });
		editor.set_tour_ask_dispatch([](const qt::tour_ask&) { });
		editor.resize(420, 900);
		editor.show();
		editor.present({ .Draft = std::make_shared<const core::review_tour>(tests::review_tour_fixture()) });
		editor.set_agent_readiness(qt::agent_setup_readiness::ready);
		editor.set_tour_host_idle(true);
		settle();
		auto* const chat = editor.side_chat();
		chat->open(core::tour_thread{ });
		chat->show();
		settle();
		expect(chat->ask_change_button()->isHidden() && chat->edits_worktree_toggle()->isHidden(), "AC01: a pull request review's chat offers neither the control nor the grant");

		auto asked   = std::vector<std::string>{ };
		auto granted = std::vector<bool>{ };
		chat->set_change_dispatch({ .Ask = [&](const QString& aWords) { asked.push_back(aWords.toStdString()); }, .Grant = [&](const bool aOn) { granted.push_back(aOn); } });
		chat->set_change_state(false, true, { }, QStringLiteral("Lets the agent change files here."));
		settle();
		auto* const ask    = chat->ask_change_button();
		auto* const toggle = chat->edits_worktree_toggle();
		expect(ask->isVisible() && toggle->isVisible() && !toggle->isChecked(), "a local draft's chat offers Ask for a change… and the grant, not yet given");
		expect(toggle->text() == QStringLiteral("Edits this worktree"), "the grant's words");
		expect(qt::agent_run_control(*ask) && !qt::agent_run_control(*toggle), "AC11: Ask for a change… wears the accent; the grant toggle does not");
		expect(!ask->isEnabled(), "an empty composer asks for nothing");
		auto* const composer = chat->composer();
		expect(composer != nullptr, "the chat has a composer");
		composer->setPlainText(QStringLiteral("Rename the frame counter."));
		settle();
		expect(ask->isEnabled(), "written words can be asked");
		ask->click();
		settle();
		expect(asked == std::vector<std::string>{ "Rename the frame counter." } && composer->toPlainText().isEmpty(), "the composer's words are the run's question");
		toggle->click();
		expect(granted == std::vector<bool>{ true }, "checking the toggle asks for the grant");

		chat->set_change_state(true, false, QStringLiteral("Switch back to main to ask for a change."), { });
		composer->setPlainText(QStringLiteral("Another."));
		settle();
		expect(toggle->isChecked() && !ask->isEnabled() && ask->toolTip() == QStringLiteral("Switch back to main to ask for a change."), "an unavailable run says why");

		auto running  = ended();
		running.Stage = application::local_change_stage::running;
		chat->present_changes(running);
		settle();
		expect(!toggle->isEnabled(), "the grant is not withdrawn mid-run");
		chat->present_changes(ended());
		settle();
		expect(toggle->isEnabled() && chat->change_card()->isVisible(), "the run's changes show under the chat");

		chat->set_change_dispatch({ });
		settle();
		expect(ask->isHidden() && toggle->isHidden(), "without the dispatch the controls go");
	}
}

auto main(int argc, char** argv) -> int
try {
	QApplication application{ argc, argv };
	test_the_card_lists_each_change_with_keep_and_revert();
	test_only_a_local_draft_offers_a_change_run();
	std::cout << "local-change-card:pass\n";
	return EXIT_SUCCESS;
} catch (...) {
	return bpr::tests::failing_exit();
}
