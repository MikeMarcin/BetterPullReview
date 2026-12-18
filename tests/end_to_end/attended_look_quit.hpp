#ifndef BPR_TESTS_END_TO_END_ATTENDED_LOOK_QUIT_HPP
#define BPR_TESTS_END_TO_END_ATTENDED_LOOK_QUIT_HPP

#include "bpr/qt/workbench_window.hpp"

#include <QApplication>

namespace bpr::e2e {
	/// [[BPR-2688]]. The owner, on a frozen look: "cmd+q wasnt closing the app
	/// anymore." A workbench window's Quit (File > Quit, the macOS
	/// application menu's Quit, Command-Q) is enabled only when its host hands
	/// it something to do. The application does; a look that holds the window
	/// itself did not, so Quit was grey and its key did nothing. A look held
	/// for a person quits as the application does: Quit, or closing the
	/// window, ends the event loop.
	inline void let_the_look_quit(qt::workbench_window& aWindow)
	{
		QApplication::setQuitOnLastWindowClosed(true);
		aWindow.set_profile_management_dispatch({ }, { }, [] { QApplication::quit(); });
	}
}

#endif
