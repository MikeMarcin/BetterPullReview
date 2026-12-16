/// \file
/// \brief [[BPR-2211]]. A report's tab wears the theme as the file tabs
/// beside it do.
///
/// \details RFC-BPR-0120's native renders showed the tab a report opens in
/// with a light face while the rest of the window was Dark. This course
/// opens a strip with two file tabs and a report's tab in the Light and Dark
/// profiles, under the default style and, where it exists, the macOS style
/// in both system appearances, with the report in front and then a file in
/// front, and reads each tab's drawn face and words from its pixels: a
/// report's tab has the face and the words of a file's tab in the same
/// place, and in Dark its face is dark and its words light. It switches the
/// profile under the open strip and reads them again. Run under
/// `QT_QPA_PLATFORM=cocoa` to see the native style; every strip is drawn
/// with `Qt::WA_DontShowOnScreen`. With `BPR_DOCUMENT_TAB_RENDER_DIR` set,
/// each strip is saved there.

#include "../support/qt_button_faces.hpp"
#include "../support/test_expectation.hpp"

#include "bpr/qt/appearance_profile.hpp"
#include "bpr/qt/document_tab_strip.hpp"

#include <QApplication>
#include <QDir>
#include <QFont>
#include <QGuiApplication>
#include <QImage>
#include <QPixmap>
#include <QTabBar>
#include <QVBoxLayout>

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <map>
#include <memory>
#include <string>
#include <utility>
#include <vector>

namespace {
	using namespace bpr;
	using bpr::tests::expect;
	namespace faces = tests::button_faces;

	/// \brief Every state is read and drawn before the course fails, so one
	/// run names each state that is wrong.
	std::vector<std::string> Failures;

	void check(const bool aHolds, const std::string& aWhat)
	{
		if (!aHolds) {
			std::cerr << "FAILED: " << aWhat << '\n';
			Failures.push_back(aWhat);
		}
	}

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

	/// \brief A tab as drawn: its face (the colour most of it is) and its
	/// words (the drawn colour furthest from the face).
	struct drawn_tab
	{
		QColor Face;
		QColor Words;
	};

	[[nodiscard]] auto read_tab(const QImage& aImage, const qreal aScale, const QRect& aTab) -> drawn_tab
	{
		const auto box    = QRect{ QPoint{ static_cast<int>(aTab.left() * aScale), static_cast<int>(aTab.top() * aScale) },
								   QSize{ static_cast<int>(aTab.width() * aScale), static_cast<int>(aTab.height() * aScale) } }
								.adjusted(2, 2, -2, -2)
								.intersected(aImage.rect());
		auto       counts = std::map<QRgb, int>{ };
		for (auto y = box.top(); y <= box.bottom(); ++y) {
			for (auto x = box.left(); x <= box.right(); ++x) {
				++counts[aImage.pixel(x, y) | 0xff000000U];
			}
		}
		auto face = QRgb{ };
		auto most = 0;
		for (const auto& [colour, count] : counts) {
			if (count > most) {
				most = count;
				face = colour;
			}
		}
		auto words    = QColor::fromRgb(face);
		auto furthest = 0.0;
		for (const auto& [colour, count] : counts) {
			if (const auto away = distance(QColor::fromRgb(colour), QColor::fromRgb(face)); away > furthest && count >= 3) {
				furthest = away;
				words    = QColor::fromRgb(colour);
			}
		}
		return drawn_tab{ .Face = QColor::fromRgb(face), .Words = words };
	}

	[[nodiscard]] auto words_of(const QColor& aColour) -> std::string
	{
		return aColour.name().toStdString();
	}

	/// \brief One strip in one look and profile, the report in front and
	/// then a file; then the other profile under it.
	void sweep(const faces::look& aLook, const core::appearance_mode aMode, const core::appearance_mode aOther, int& aChecked)
	{
		auto host = std::make_unique<QWidget>();
		host->setAttribute(Qt::WA_DontShowOnScreen, true);
		host->setAutoFillBackground(true);
		// The words are read from their pixels. Antialiased, a thin stem in a
		// small font never covers a whole pixel and its darkest pixel is part
		// face: DejaVu Sans on Ubuntu read a Light tab's dark ink as a middle
		// grey. Drawn without antialiasing, every pixel of a letter is its ink.
		auto words = host->font();
		words.setStyleStrategy(QFont::NoAntialias);
		host->setFont(words);
		auto* const column = new QVBoxLayout{ host.get() };
		column->setContentsMargins(0, 0, 0, 0);
		auto* const strip = new bpr::qt::document_tab_strip{ host.get() };
		column->addWidget(strip);
		column->addStretch(1);
		host->resize(900, bpr::qt::document_tab_strip::height_pixels + 8);
		auto profile = faces::profile_for(aMode);
		profile.apply_to(*host);
		host->show();
		const auto present = [strip](const bool aReportInFront) {
			strip->present({ { .Id = core::document_tab_id{ 1U }, .Name = QStringLiteral("renderer.cpp"), .Path = QStringLiteral("src/engine/renderer.cpp"), .Active = false },
							 { .Id = core::document_tab_id{ 2U }, .Name = QStringLiteral("Check report"), .Active = aReportInFront, .Report = true },
							 { .Id = core::document_tab_id{ 3U }, .Name = QStringLiteral("frame.cpp"), .Path = QStringLiteral("src/engine/frame.cpp"), .Active = !aReportInFront } });
		};
		for (const auto mode : { aMode, aOther }) {
			if (mode != aMode) {
				profile = faces::profile_for(mode);
				profile.apply_to(*host);
			}
			// The tab in front, read once with the report there and once with
			// a file there: the two are held against each other.
			auto       inFront = std::map<bool, drawn_tab>{ };
			const auto shade   = std::string{ mode == core::appearance_mode::dark ? " dark" : " light" } + (mode != aMode ? " (switched)" : "");
			for (const auto reportInFront : { true, false }) {
				present(reportInFront);
				settle();
				auto* const bar = strip->tab_bar();
				expect(bar->count() == 3, "two file tabs and a report's");
				const auto picture     = host->grab();
				const auto image       = picture.toImage().convertToFormat(QImage::Format_ARGB32);
				const auto scale       = picture.devicePixelRatio();
				const auto tab         = [&](const int aIndex) { return read_tab(image, scale, bar->tabRect(aIndex).translated(bar->mapTo(host.get(), QPoint{ 0, 0 }))); };
				const auto report      = tab(1);
				const auto behind      = tab(0);
				inFront[reportInFront] = reportInFront ? report : tab(2);
				const auto label       = aLook.Key.toStdString() + shade + (reportInFront ? " report in front" : " file in front");
				std::cout << "DOCUMENT_TAB_FACE " << label << " report face=" << words_of(report.Face) << " words=" << words_of(report.Words) << " | file behind face=" << words_of(behind.Face)
						  << " words=" << words_of(behind.Words) << '\n';
				if (const auto directory = qEnvironmentVariable("BPR_DOCUMENT_TAB_RENDER_DIR"); !directory.isEmpty()) {
					QDir{ }.mkpath(directory);
					picture.save(QDir{ directory }.filePath(QString::fromStdString(label).replace(QLatin1Char{ ' ' }, QLatin1Char{ '-' }) + QStringLiteral(".png")));
				}
				if (!reportInFront) {
					check(distance(report.Face, behind.Face) < 12.0, label + ": the report's tab behind has the face of a file tab behind");
					check(distance(report.Words, behind.Words) < 48.0, label + ": and its words in the same ink");
				}
				for (const auto& [name, drawn] : { std::pair{ std::string{ "report's tab" }, report }, std::pair{ std::string{ "file tab behind" }, behind } }) {
					if (mode == core::appearance_mode::dark) {
						check(drawn.Face.lightnessF() < 0.5, label + ": in Dark the " + name + " face is dark (" + words_of(drawn.Face) + ")");
						check(drawn.Words.lightnessF() > 0.5, label + ": and its words light (" + words_of(drawn.Words) + ")");
					} else {
						check(drawn.Face.lightnessF() > 0.5, label + ": in Light the " + name + " face is light (" + words_of(drawn.Face) + ")");
						check(drawn.Words.lightnessF() < 0.5, label + ": and its words dark (" + words_of(drawn.Words) + ")");
					}
				}
				++aChecked;
			}
			const auto label = aLook.Key.toStdString() + shade;
			std::cout << "DOCUMENT_TAB_FRONT " << label << " report face=" << words_of(inFront[true].Face) << " | file face=" << words_of(inFront[false].Face) << '\n';
			check(distance(inFront[true].Face, inFront[false].Face) < 12.0, label + ": the report's tab in front has the face of a file tab in front");
			check(distance(inFront[true].Words, inFront[false].Words) < 48.0, label + ": and its words in the same ink");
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
		sweep(look, core::appearance_mode::light, core::appearance_mode::dark, checked);
		sweep(look, core::appearance_mode::dark, core::appearance_mode::light, checked);
	}
	std::cout << "checked " << checked << " strips\n";
	expect(Failures.empty(), std::to_string(Failures.size()) + " state(s) drawn wrong");
	std::cout << "document-tab-face:pass\n";
	return EXIT_SUCCESS;
} catch (...) {
	return bpr::tests::failing_exit();
}
