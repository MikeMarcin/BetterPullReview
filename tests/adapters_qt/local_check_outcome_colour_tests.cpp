/// \file
/// \brief [[BPR-2210]]. A local check report card's outcome word is drawn in
/// its outcome's colour.
///
/// \details RFC-BPR-0120's native renders drew "Passed" and "Failed" in the
/// ordinary text colour: the card set the colour on the label's palette, and
/// what a style draws a label with is not always that palette. This course
/// builds a passing, a failing and a stopped report card in the Light and
/// Dark profiles, under the default style and, where it exists, the macOS
/// style in both system appearances, and reads the colour of the word's
/// drawn pixels, not the label's palette. It switches the profile under an
/// open card and reads the word again. Run under `QT_QPA_PLATFORM=cocoa` to
/// see the native style; every card is drawn with `Qt::WA_DontShowOnScreen`.
/// With `BPR_LOCAL_CHECK_RENDER_DIR` set, each card is saved there.

#include "../support/qt_button_faces.hpp"
#include "../support/test_expectation.hpp"

#include "bpr/qt/appearance_profile.hpp"
#include "bpr/qt/local_check_card.hpp"

#include <QApplication>
#include <QDir>
#include <QGuiApplication>
#include <QImage>
#include <QLabel>
#include <QPixmap>
#include <QVBoxLayout>

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <memory>
#include <string>

namespace {
	using namespace bpr;
	using bpr::tests::expect;
	namespace faces = tests::button_faces;

	void settle()
	{
		for (int pass = 0; pass < 4; ++pass) {
			QApplication::processEvents();
		}
	}

	[[nodiscard]] auto distance(const QColor& aOne, const QColor& aOther) -> double
	{
		const auto red   = aOne.redF() - aOther.redF();
		const auto green = aOne.greenF() - aOther.greenF();
		const auto blue  = aOne.blueF() - aOther.blueF();
		return std::sqrt(red * red + green * green + blue * blue) * 255.0;
	}

	/// \brief What the word's drawn pixels came to: the one nearest the
	/// outcome's colour, and the one nearest the ordinary text colour.
	struct drawn_word
	{
		double ToOutcome = std::numeric_limits<double>::max();
		double ToText    = std::numeric_limits<double>::max();
	};

	[[nodiscard]] auto read_word(QWidget& aHost, const QLabel& aWord, const QColor& aOutcome, const QColor& aText) -> drawn_word
	{
		const auto picture = aHost.grab();
		const auto image   = picture.toImage().convertToFormat(QImage::Format_ARGB32);
		const auto scale   = picture.devicePixelRatio();
		const auto origin  = aWord.mapTo(&aHost, QPoint{ 0, 0 });
		const auto box     = QRect{ QPoint{ static_cast<int>(origin.x() * scale), static_cast<int>(origin.y() * scale) },
									QSize{ static_cast<int>(aWord.width() * scale), static_cast<int>(aWord.height() * scale) } }
								 .intersected(image.rect());
		auto       word    = drawn_word{ };
		for (auto y = box.top(); y <= box.bottom(); ++y) {
			for (auto x = box.left(); x <= box.right(); ++x) {
				const auto pixel = QColor::fromRgb(image.pixel(x, y));
				word.ToOutcome   = std::min(word.ToOutcome, distance(pixel, aOutcome));
				word.ToText      = std::min(word.ToText, distance(pixel, aText));
			}
		}
		return word;
	}

	[[nodiscard]] auto report_of(const core::local_check_outcome aOutcome) -> core::local_check
	{
		auto report      = core::local_check_report{ };
		report.Outcome   = aOutcome;
		report.Candidate = 2U;
		report.Summary   = "Built and ran the renderer tests.";
		report.Commands  = { core::local_check_command{ .Command = "ctest -R renderer", .Exit = aOutcome == core::local_check_outcome::failed ? 1 : 0 } };
		return core::local_check{ .Report = report };
	}

	/// \brief One card in one look and profile: its word is drawn in the
	/// outcome's colour, which is not the ordinary text colour; then the
	/// other profile is applied under it and the word is read again.
	void sweep(const faces::look& aLook, const core::appearance_mode aMode, const core::appearance_mode aOther, const core::local_check_outcome aOutcome, int& aChecked)
	{
		auto host = std::make_unique<QWidget>();
		host->setAttribute(Qt::WA_DontShowOnScreen, true);
		host->setAutoFillBackground(true);
		auto* const column = new QVBoxLayout{ host.get() };
		column->setContentsMargins(8, 8, 8, 8);
		auto* const card = new bpr::qt::local_check_card{ report_of(aOutcome), QString{ }, 2U, bpr::qt::local_check_toggles{ }, bpr::qt::local_check_card_dispatch{ }, host.get() };
		column->addWidget(card);
		host->resize(360, 220);
		auto profile = faces::profile_for(aMode);
		profile.apply_to(*host);
		host->show();
		settle();
		auto* const word = card->findChild<QLabel*>(QStringLiteral("localCheckOutcome"));
		expect(word != nullptr, "the report card shows its outcome word");
		const auto name = aLook.Key.toStdString() + " " + std::string{ core::outcome_words(aOutcome) };
		for (const auto mode : { aMode, aOther }) {
			if (mode != aMode) {
				profile = faces::profile_for(mode);
				profile.apply_to(*host);
				settle();
			}
			const auto outcome = bpr::qt::local_check_card::outcome_colour(aOutcome, card->palette());
			const auto text    = card->palette().color(QPalette::Text);
			const auto drawn   = read_word(*host, *word, outcome, text);
			const auto label   = name + (mode == core::appearance_mode::dark ? " dark" : " light") + (mode != aMode ? " (switched)" : "");
			std::cout << "LOCAL_CHECK_OUTCOME " << label << " to-outcome=" << drawn.ToOutcome << " to-text=" << drawn.ToText << '\n';
			if (const auto directory = qEnvironmentVariable("BPR_LOCAL_CHECK_RENDER_DIR"); !directory.isEmpty()) {
				QDir{ }.mkpath(directory);
				host->grab().save(QDir{ directory }.filePath(QString::fromStdString(label).replace(QLatin1Char{ ' ' }, QLatin1Char{ '-' }) + QStringLiteral(".png")));
			}
			expect(distance(outcome, text) > 60.0, label + ": the outcome's colour is not the text colour");
			// Antialiasing blends the edges; the strokes' cores are the ink.
			expect(drawn.ToOutcome < 24.0, label + ": the word is drawn in its outcome's colour");
			expect(drawn.ToText > 40.0, label + ": no stroke of the word is in the ordinary text colour");
			++aChecked;
		}
	}
} // namespace

auto main(int argc, char** argv) -> int
try {
	QApplication application{ argc, argv };
	auto         checked = 0;
	// Offscreen cannot draw Cocoa: the macOS style is read only under cocoa.
	const auto offscreen = QGuiApplication::platformName() == QStringLiteral("offscreen");
	for (const auto& look : faces::looks()) {
		if (offscreen && look.Style.compare(QStringLiteral("macOS"), Qt::CaseInsensitive) == 0) {
			continue;
		}
		expect(faces::use(look), "the style " + look.Style.toStdString() + " is in use");
		for (const auto outcome : { core::local_check_outcome::passed, core::local_check_outcome::failed, core::local_check_outcome::stopped }) {
			sweep(look, core::appearance_mode::light, core::appearance_mode::dark, outcome, checked);
			sweep(look, core::appearance_mode::dark, core::appearance_mode::light, outcome, checked);
		}
	}
	std::cout << "checked " << checked << " drawn words\n";
	std::cout << "local-check-outcome-colour:pass\n";
	return EXIT_SUCCESS;
} catch (...) {
	return bpr::tests::failing_exit();
}
