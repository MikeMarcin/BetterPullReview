#ifndef BPR_TESTS_SUPPORT_TEST_FONT_STRETCH_HPP
#define BPR_TESTS_SUPPORT_TEST_FONT_STRETCH_HPP

/// \file
/// \brief The wide test font (RFC-BPR-0136, [[BPR-2540]]).
///
/// \details A layout row's `_wide` variant sets `BPR_TEST_FONT_STRETCH` (a
/// `QFont::setStretch` percentage, 101 to 200), and the application font is
/// the platform's own stretched that much: wider than any platform default,
/// with no font binary in the tree (owner decision 2, 2026-12-07). A layout
/// budget that holds at the platform font and fails here is a layout defect,
/// not a font to tune around. Unset or out of range, the font is left alone.

#include <QCoreApplication>
#include <QFont>
#include <QGuiApplication>
#include <QtGlobal>

namespace bpr::tests {
	/// \brief `BPR_TEST_FONT_STRETCH`, or 0 when no stretch is asked for.
	[[nodiscard]] inline auto requested_font_stretch() -> int
	{
		auto       parsed  = false;
		const auto stretch = qEnvironmentVariableIntValue("BPR_TEST_FONT_STRETCH", &parsed);
		return parsed && stretch > 100 && stretch <= 200 ? stretch : 0;
	}

	/// \brief Stretches the application font when a `_wide` row asks for it.
	inline void apply_test_font_stretch()
	{
		const auto stretch = requested_font_stretch();
		if (stretch == 0 || qobject_cast<QGuiApplication*>(QCoreApplication::instance()) == nullptr) {
			return;
		}
		auto font = QGuiApplication::font();
		font.setStretch(stretch);
		QGuiApplication::setFont(font);
	}
} // namespace bpr::tests

#endif // BPR_TESTS_SUPPORT_TEST_FONT_STRETCH_HPP
