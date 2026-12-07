// RFC-BPR-0136 ([[BPR-2540]]). Linked into every Qt test executable of this
// directory. When a `_wide` row sets BPR_TEST_FONT_STRETCH, the application
// font is the platform's own font stretched that much, before any widget
// exists. On Windows windows_fonts_startup.cpp first gives the desktop font
// and stretches it there, so this file builds nothing on Windows.
#if !defined(_WIN32)
	#include "../support/test_font_stretch.hpp"

	#include <QCoreApplication>

namespace {
	void stretch_application_font()
	{
		bpr::tests::apply_test_font_stretch();
	}
} // namespace

Q_COREAPP_STARTUP_FUNCTION(stretch_application_font)
#endif
