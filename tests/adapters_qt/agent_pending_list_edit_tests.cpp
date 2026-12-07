#include "../support/present_while_editing.hpp"
#include "bpr/qt/agent_pending_list.hpp"

#include <QApplication>
#include <QLineEdit>
#include <QPushButton>

#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <optional>
#include <string>
#include <vector>

// RFC-BPR-0126 AC04. A queued message edited in place keeps what was typed
// when the list is presented again. Another window showing the same session
// publishes while the message is edited; the rebuilt editor must not fall back
// to the stored text, or Save sends the old message (the Ubuntu Debug failure
// of `application_agent_queue_windows_public_path`, "the edit shows in both").

namespace {
	using namespace bpr;

	auto Failures = 0;

	void expect(const bool aCondition, const std::string& aMessage)
	{
		if (!aCondition) {
			++Failures;
			std::cerr << "FAIL: " << aMessage << '\n';
		}
	}

	[[nodiscard]] auto shown(qt::agent_pending_list& aList, const QString& aName) -> QWidget*
	{
		for (auto* const widget : aList.findChildren<QWidget*>(aName)) {
			if (widget->isVisibleTo(&aList)) {
				return widget;
			}
		}
		return nullptr;
	}

	[[nodiscard]] auto rows(const bool aHeld) -> std::vector<qt::agent_pending_row>
	{
		return {
			qt::agent_pending_row{ .Id = 1U, .Label = QStringLiteral("First follow-up"), .Text = QStringLiteral("First follow-up"), .Held = aHeld },
			qt::agent_pending_row{ .Id = 2U, .Label = QStringLiteral("Second follow-up"), .Text = QStringLiteral("Second follow-up") },
		};
	}
} // namespace

auto main(int aCount, char** aArguments) -> int
{
	QApplication application{ aCount, aArguments };
	auto         list  = qt::agent_pending_list{ };
	auto         saved = std::optional<std::pair<std::uint64_t, QString>>{ };
	list.set_dispatch(qt::agent_pending_dispatch{
		.Save = [&saved](const std::uint64_t aId, const QString& aText) { saved = std::pair{ aId, aText }; },
	});
	list.present(rows(false), QString{ }, true);
	list.show();
	QApplication::processEvents();

	auto* const edit = list.findChildren<QPushButton*>(QStringLiteral("agentQueueEdit")).value(0);
	expect(edit != nullptr, "the first queued message offers Edit");
	if (edit != nullptr) {
		edit->click();
	}
	// The session holds it: the list is presented with the row held.
	list.present(rows(true), QString{ }, true);
	QApplication::processEvents();
	auto* field = qobject_cast<QLineEdit*>(shown(list, QStringLiteral("agentQueueEditField")));
	expect(field != nullptr && field->text() == QStringLiteral("First follow-up"), "the held message is edited in place");
	if (field != nullptr) {
		field->setText(QStringLiteral("First follow-up, edited"));
		field->setCursorPosition(5);
	}

	// Another window's publication presents the same rows again.
	list.present(rows(true), QStringLiteral("paused"), true);
	QApplication::processEvents();
	field = qobject_cast<QLineEdit*>(shown(list, QStringLiteral("agentQueueEditField")));
	expect(field != nullptr && field->text() == QStringLiteral("First follow-up, edited"), "a second presentation keeps the typed text");
	expect(field != nullptr && field->cursorPosition() == 5, "and where the cursor was");

	auto* const save = qobject_cast<QPushButton*>(shown(list, QStringLiteral("agentQueueSave")));
	expect(save != nullptr, "the rebuilt editor offers Save");
	if (save != nullptr) {
		save->click();
	}
	expect(saved == std::pair{ std::uint64_t{ 1U }, QStringLiteral("First follow-up, edited") }, "Save sends the typed text");

	// A later edit of the same message starts from the stored text again.
	list.present(rows(false), QString{ }, true);
	QApplication::processEvents();
	if (auto* const again = list.findChildren<QPushButton*>(QStringLiteral("agentQueueEdit")).value(0); again != nullptr) {
		again->click();
	}
	list.present(rows(true), QString{ }, true);
	QApplication::processEvents();
	field = qobject_cast<QLineEdit*>(shown(list, QStringLiteral("agentQueueEditField")));
	expect(field != nullptr && field->text() == QStringLiteral("First follow-up"), "a new edit starts from the stored text");

	// RFC-BPR-0136 ([[BPR-2539]]). The present-while-editing pattern: text,
	// cursor and selection survive an unrelated presentation, and Save sends
	// what was typed.
	{
		auto patternList  = qt::agent_pending_list{ };
		auto patternSaved = std::optional<QString>{ };
		patternList.set_dispatch(qt::agent_pending_dispatch{
			.Save = [&patternSaved](const std::uint64_t /*aId*/, const QString& aText) { patternSaved = aText; },
		});
		patternList.present(rows(false), QString{ }, true);
		patternList.show();
		QApplication::processEvents();
		if (auto* const start = patternList.findChildren<QPushButton*>(QStringLiteral("agentQueueEdit")).value(0); start != nullptr) {
			start->click();
		}
		patternList.present(rows(true), QString{ }, true);
		QApplication::processEvents();
		auto pattern         = bpr::tests::present_while_editing_case{ };
		pattern.View         = "agent_pending_list";
		pattern.Editor       = [&patternList] { return shown(patternList, QStringLiteral("agentQueueEditField")); };
		pattern.PresentAgain = [&patternList] { patternList.present(rows(true), QStringLiteral("paused"), true); };
		pattern.Commit       = [&patternList] {
			if (auto* const press = qobject_cast<QPushButton*>(shown(patternList, QStringLiteral("agentQueueSave"))); press != nullptr) {
				press->click();
			}
		};
		pattern.Committed = [&patternSaved] { return patternSaved; };
		for (const auto& failure : bpr::tests::check_present_while_editing(pattern)) {
			expect(false, failure);
		}
	}

	if (Failures != 0) {
		return EXIT_FAILURE;
	}
	std::cout << "agent-pending-list-edit:pass\n";
	return EXIT_SUCCESS;
}
