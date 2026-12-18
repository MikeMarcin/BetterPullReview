#ifndef BPR_TESTS_END_TO_END_ATTENDED_LOOK_QUIT_PROBE_HPP
#define BPR_TESTS_END_TO_END_ATTENDED_LOOK_QUIT_PROBE_HPP

#include "../support/test_expectation.hpp"
#include "../support/wait_for_state.hpp"
#include "attended_look_quit.hpp"
#include "bpr/qt/workbench_window.hpp"

#include <QAction>
#include <QApplication>
#include <QKeySequence>
#include <QLineEdit>
#include <QPlainTextEdit>
#include <QTextEdit>
#include <QTimer>
#include <QWidget>
#include <qpa/qwindowsysteminterface.h>

#include <cstdlib>
#include <functional>
#include <iostream>
#include <vector>

/// \file
/// \brief [[BPR-2688]]. A look's `--check` presses Quit's key from the page
/// the person judges and from each of its fields, and leaves through it. A
/// course that includes this needs QtGui's versioned private headers.

namespace bpr::e2e {
	/// One key pressed and let go as a platform plugin delivers it: offered to
	/// the shortcut map first, then to the window's focus. Qt's own key
	/// delivery offers it on Linux and Windows; on macOS the Cocoa plugin
	/// makes the offer itself before it hands the key on.
	inline void platform_key(QWidget& aWindow, const QKeyCombination aKey)
	{
		auto* const target = aWindow.windowHandle();
		tests::expect(target != nullptr, "a key has a window to go to");
#if defined(__APPLE__)
		if (QWindowSystemInterface::handleShortcutEvent(target, 0UL, static_cast<int>(aKey.key()), aKey.keyboardModifiers(), 0U, 0U, 0U)) {
			QApplication::processEvents();
			return;
		}
#endif
		for (const auto type : { QEvent::KeyPress, QEvent::KeyRelease }) {
			QWindowSystemInterface::handleKeyEvent<QWindowSystemInterface::SynchronousDelivery>(target, type, static_cast<int>(aKey.key()), aKey.keyboardModifiers());
			QApplication::processEvents();
		}
	}

	/// Quit's key on `aPage` and in each of its visible fields, with the
	/// window the active one: the key reaches Quit every time, and a last
	/// press inside the event loop leaves the look. Prints
	/// `QUIT_FROM_FIELDS N`. `aSettle` drains the course's lanes.
	inline void quit_from_every_field(qt::workbench_window& aWindow, QWidget& aPage, const std::function<void()>& aSettle)
	{
		auto* const quit = aWindow.findChild<QAction*>(QStringLiteral("quitProfilesAction"));
		tests::expect(quit != nullptr && quit->isEnabled(), "the look's Quit can be chosen");
		tests::expect(quit->shortcuts() == QKeySequence::keyBindings(QKeySequence::Quit), "the look's Quit has the platform's own key");
		// Cocoa binds Command-Q and Linux Ctrl+Q. The offscreen platform the
		// check runs on binds none, so the check gives Quit the key a person
		// presses and proves the page lets it through.
		if (quit->shortcuts().isEmpty()) {
			quit->setShortcut(QKeySequence{ Qt::CTRL | Qt::Key_Q });
		}
		const auto key     = quit->shortcuts().front()[0];
		auto       pressed = 0;
		QObject::connect(quit, &QAction::triggered, quit, [&pressed] { ++pressed; });
		aWindow.activateWindow();
		aWindow.raise();
		aSettle();
		tests::expect(aWindow.isActiveWindow(), "the look is the active window when Quit's key is pressed");

		auto fields = std::vector<QWidget*>{ };
		for (auto* const field : aPage.findChildren<QWidget*>()) {
			const auto editable = qobject_cast<QLineEdit*>(field) != nullptr || qobject_cast<QPlainTextEdit*>(field) != nullptr || qobject_cast<QTextEdit*>(field) != nullptr;
			if (editable && field->isVisible() && field->isEnabled() && field->focusPolicy() != Qt::NoFocus) {
				fields.push_back(field);
			}
		}
		aPage.setFocus(Qt::OtherFocusReason);
		aSettle();
		platform_key(aWindow, key);
		tests::expect(pressed == 1, "Quit's key on the page reaches Quit");
		for (auto* const field : fields) {
			field->setFocus(Qt::OtherFocusReason);
			aSettle();
			tests::expect(field->hasFocus(), "the keyboard is in the page's field");
			const auto before = pressed;
			platform_key(aWindow, key);
			tests::expect(pressed == before + 1, "Quit's key in a field of the page reaches Quit: " + field->objectName().toStdString());
		}
		std::cout << "QUIT_FROM_FIELDS " << fields.size() << '\n';

		// And it leaves: pressed once more inside the event loop, as a person
		// presses it, from the first field.
		if (!fields.empty()) {
			fields.front()->setFocus(Qt::OtherFocusReason);
			aSettle();
		}
		auto watchdog = QTimer{ };
		watchdog.setSingleShot(true);
		QObject::connect(&watchdog, &QTimer::timeout, &aWindow, [] { QApplication::exit(EXIT_FAILURE); });
		watchdog.start(tests::scaled_ms(10000));
		QTimer::singleShot(0, &aWindow, [&aWindow, key] { platform_key(aWindow, key); });
		const auto before = pressed;
		tests::expect(QApplication::exec() == EXIT_SUCCESS && watchdog.isActive() && pressed == before + 1, "Quit's key leaves the look");
	}

	/// The look's quit and, when only checking, the probe.
	inline void let_the_look_quit_and_check(qt::workbench_window& aWindow, QWidget& aPage, const bool aCheck, const std::function<void()>& aSettle)
	{
		let_the_look_quit(aWindow);
		if (aCheck) {
			quit_from_every_field(aWindow, aPage, aSettle);
		}
	}
}

#endif
