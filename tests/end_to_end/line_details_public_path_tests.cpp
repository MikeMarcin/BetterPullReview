// [[BPR-1334]]. Line details through the real composition, the workbench host
// and the Git/cache actor, on the constructed line-details pull request served
// by the fake GitHub server.
//
// The owner, 2026-10-08: "Can we add something akin to the beyond compare text
// details view as an optional on by default view page below the side by side
// which shows just the current cursor's line as a full width single pane
// diff". The course clicks a long changed line in the head pane and reads the
// strip under the comparison: the base version above the head version, whole,
// with the changed characters emphasised. The owner rejected v001's wrapping
// ("Turn off word wrap, let it have a horizontal scroll if the line is too
// long"), so each row is one line under one shared horizontal bar, and the
// strip opens on the first changed character. A change step moves it, a
// twelve-thousand-character line is cut with its marker, and View > Line
// Details hides and shows it. `--attended` stops on the long SQL line for the
// owner's look.
//
// An attended launch never ends on a check of what the window shows. v002's
// frozen build failed one natively (the gutter against macOS's overlay bar)
// and aborted before any window, so the owner saw only STARTUP_FAILED. Such a
// check now prints `LINE_DETAILS_ATTENDED_CHECK_FAILED: ...` and the window
// still opens. A step the window cannot open without (startup, sign-in,
// Review, the line's comparison) still ends the launch, with its `FAILED:`
// line and `LINE_DETAILS_ATTENDED_FAILED`, never an uncaught exception.
#include "../../src/app/src/github_application_fixture_access.hpp"
#include "../support/test_expectation.hpp"
#include "../support/window_system_mouse.hpp"
#include "attended_look_quit.hpp"
#include "bpr/qt/diff_workbench.hpp"
#include "bpr/qt/line_details_pane.hpp"
#include "bpr/qt/pull_request_overview_page.hpp"
#include "bpr/qt/workbench_window.hpp"
#include "private_data_root.hpp"

#include <QAction>
#include <QApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QLineEdit>
#include <QLocale>
#include <QMenu>
#include <QScrollBar>
#include <QTemporaryDir>
#include <QTextBlock>
#include <QTextLayout>
#include <QThread>

#include <algorithm>
#include <functional>
#include <iostream>
#include <memory>
#include <optional>
#include <string>
#include <string_view>

namespace {
	using namespace bpr;
	using tests::expect;
	using access = app::detail::github_application_fixture_access;

	/// \brief Settles until `aCondition` holds or 20 s pass; whether it held.
	[[nodiscard]] auto settles(const std::function<bool()>& aCondition) -> bool
	{
		auto elapsed = QElapsedTimer{ };
		elapsed.start();
		while (!aCondition() && elapsed.elapsed() < 20000) {
			QApplication::processEvents();
			QThread::msleep(1);
		}
		return aCondition();
	}

	void wait_for(const std::function<bool()>& aCondition, const char* aMessage)
	{
		expect(settles(aCondition), aMessage);
	}

	/// \brief One block's syntax colours: its layout's format ranges.
	[[nodiscard]] auto token_colours(const QPlainTextEdit& aView, const int aBlock) -> QList<QTextLayout::FormatRange>
	{
		const auto block = aView.document()->findBlockByNumber(aBlock);
		return block.isValid() && block.layout() != nullptr ? block.layout()->formats() : QList<QTextLayout::FormatRange>{ };
	}

	/// \brief One side's line text, as the comparison decoded it.
	[[nodiscard]] auto source_line(const qt::diff_workbench& aSurface, const core::diff_side aSide, const std::uint32_t aLine) -> QString
	{
		const auto& document = aSide == core::diff_side::left ? aSurface.current_result()->LeftDocument : aSurface.current_result()->RightDocument;
		expect(document.has_value() && aLine < document->Lines.size(), "the comparison holds the line");
		const auto span = document->Lines[aLine].Content;
		return QString::fromUtf8(reinterpret_cast<const char*>(document->Bytes.data() + span.Begin), static_cast<qsizetype>(span.End - span.Begin));
	}

	/// \brief Opens one file of the pull request and waits for its comparison.
	void open_file(app::github_application& aApplication, const std::string_view aPath)
	{
		auto result = app::detail::fixture_file_reveal_result::pending;
		wait_for([&] {
			result = access::reveal_fixture_file(aApplication, aPath);
			return result != app::detail::fixture_file_reveal_result::pending;
		},
				 "the file's comparison is revealed");
		expect(result == app::detail::fixture_file_reveal_result::shown, "the file is shown");
		auto* const surface = aApplication.window().comparison_surface();
		wait_for([&] { return surface->current_result() != nullptr && !surface->geometry_pending(); }, "the comparison is measured");
	}

	/// \brief Clicks one head line in its pane, as a hand does.
	void click_head_line(qt::diff_workbench& aSurface, const std::uint32_t aLine)
	{
		auto* const pane = aSurface.right_pane();
		const auto  row  = aSurface.line_rect(core::diff_side::right, aLine);
		expect(!row.isEmpty(), "the head line is on screen");
		const auto at = pane->viewport()->mapFrom(&aSurface, row.center());
		tests::window_system_clicks(*pane->viewport(), QPointF{ at }, 1);
	}

	/// \brief Whether the strip shows one line's base row over its head row.
	[[nodiscard]] auto shows_pair(const qt::diff_workbench& aSurface, const std::uint32_t aBase, const std::uint32_t aHead) -> bool
	{
		const auto* strip = aSurface.line_details();
		const auto& rows  = strip->projection().Rows;
		return rows.size() == 2U && rows[0].Line == std::optional{ aBase } && rows[1].Line == std::optional{ aHead }
		&& strip->document()->findBlockByNumber(0).text() == source_line(aSurface, core::diff_side::left, aBase)
			&& strip->document()->findBlockByNumber(1).text() == source_line(aSurface, core::diff_side::right, aHead);
	}

	/// \brief A check of what the window shows. A course fails on it; an
	/// attended launch reports it and carries on, so the owner gets the window.
	void check(const bool aAttended, const bool aCondition, const std::string_view aMessage)
	{
		if (aCondition) {
			return;
		}
		if (aAttended) {
			std::cout << "LINE_DETAILS_ATTENDED_CHECK_FAILED: " << aMessage << '\n'
					  << std::flush;
			return;
		}
		tests::fail(aMessage);
	}

	void render(qt::workbench_window& aWindow, const QString& aName)
	{
		const auto root = qEnvironmentVariable("BPR_LINE_DETAILS_RENDER_ROOT");
		if (root.isEmpty()) {
			return;
		}
		expect(QDir{ }.mkpath(root), "render directory created");
		expect(aWindow.grab().save(root + QLatin1Char{ '/' } + aName + QStringLiteral(".png")), "composed window render saved");
	}
}

namespace {
	auto run(int aArgc, char** aArgv, const bool aAttended) -> int
	{
		const auto    attended = aAttended;
		QApplication  qtApplication{ aArgc, aArgv };
		QTemporaryDir temporary{ QDir::tempPath() + QStringLiteral("/bpr-line-details-XXXXXX") };
		const auto    dataRoot = e2e::private_data_root(temporary);
		expect(dataRoot.has_value(), "private composed course root");
		auto options                = app::detail::github_public_path_fixture_options{ };
		options.ApplicationDataRoot = dataRoot;
		std::unique_ptr<app::github_application> application;
		bool                                     terminal = false;
		auto                                     startup  = access::start(app::detail::github_public_path_fixture::line_details_v1, options, [&](auto aResult) {
			terminal = true;
			if (aResult) {
				application = std::move(*aResult);
			}
		});
		wait_for([&] { return terminal && startup->is_quiescent(); }, "composed startup terminal");
		expect(application != nullptr, "composed startup succeeds");
		application->show();
		auto& window = application->window();
		window.resize(attended ? 1440 : 1280, attended ? 900 : 860);
		window.github_connect_action()->trigger();
		wait_for([&] { return window.github_open_action()->isEnabled(); }, "fixture account connects");
		window.home_open_bar()->setText(QStringLiteral("bpr-fixtures/line-details#34"));
		window.home_open_action()->trigger();
		wait_for([&] { return window.showing_overview() && window.overview_page()->projection().has_value(); }, "the pull request opens on Overview");

		auto step  = app::detail::course_modality_step{ };
		step.Needs = app::detail::course_surfaces{ .Comparison = true, .FilesDrawer = true };
		wait_for([&] { return access::enter_course_modality(*application, step) != app::detail::course_modality_result::pending; }, "the course enters Review");
		expect(step.Result == app::detail::course_modality_result::entered, "Review shows the comparison and the Files drawer");

		auto* const surface = window.comparison_surface();
		auto* const strip   = surface->line_details();
		auto* const toggle  = window.line_details_action();
		expect(strip != nullptr && toggle != nullptr && toggle->isChecked() && window.view_menu()->actions().contains(toggle),
			   "View carries Line Details, checked: the strip is on by default");

		// The long SQL literal on line 6 of the query: a click on its head line.
		open_file(*application, "src/report/query.cpp");
		click_head_line(*surface, 5U);
		wait_for([&] { return strip->isVisible() && shows_pair(*surface, 5U, 5U); },
				 "a click on a long changed line shows its base version above its head version, whole");
		const auto& rows = strip->projection().Rows;
		// The head line only gains text here (a column, a condition and an
		// ORDER BY key), so the emphasis is all on the head row.
		check(attended, rows[0].Kind == core::line_details_row_kind::changed && rows[1].Kind == core::line_details_row_kind::changed && rows[0].Emphasis.empty() && rows[1].Emphasis.size() >= 3U,
			  "the core marks the inserted characters on the head row");
		check(attended, strip->gutter_text(0) == QStringLiteral("6 −") && strip->gutter_text(1) == QStringLiteral("6 +"),
			  "each row carries its line number and its side's mark");
		auto* const bar = strip->horizontalScrollBar();
		check(attended, strip->document()->findBlockByNumber(0).layout()->lineCount() == 1 && strip->document()->findBlockByNumber(1).layout()->lineCount() == 1 && bar->isVisible() && bar->maximum() > 0,
			  "each long row stays one line, under the strip's horizontal bar");
		const auto firstChange = strip->first_change_x();
		check(attended, firstChange.has_value() && *firstChange - bar->value() >= 0 && *firstChange - bar->value() < strip->viewport()->width(),
			  "the strip opens with the first changed character in view");
		// In the platform's own bar style: macOS's overlay bar floats over the
		// viewport, and the strip keeps its band free (v002 failed here natively).
		const auto barTop = bar->mapTo(strip, QPoint{ 0, 0 }).y();
		check(attended, strip->gutter_widget()->geometry().right() < strip->viewport()->geometry().left() && strip->gutter_widget()->geometry().bottom() < barTop && strip->viewport()->geometry().bottom() < barTop,
			  "the gutter sits beside the rows and above the bar, outside what scrolls");
		check(attended, strip->width() > surface->right_pane()->width() && strip->width() > surface->left_pane()->width(),
			  "the strip is wider than either pane: it spans the comparison");
		// v004: each row is coloured as its side's pane colours the line. The
		// owner rejected v003: "there's no syntax highlighting." The
		// classification lands after the click, so the check waits for it.
		const auto coloured = settles([&] {
			const auto base = token_colours(*strip, 0);
			const auto head = token_colours(*strip, 1);
			return !base.isEmpty() && !head.isEmpty() && base == token_colours(*surface->left_pane(), 5)
				&& head == token_colours(*surface->right_pane(), 5);
		});
		std::cout << "bpr-1334 sql token ranges base=" << token_colours(*strip, 0).size() << " head=" << token_colours(*strip, 1).size()
				  << " pane-head=" << token_colours(*surface->right_pane(), 5).size() << '\n';
		check(attended, coloured, "the SQL line's rows carry the panes' syntax colours for that line, base and head");
		render(window, QStringLiteral("01-sql-line"));

		if (attended) {
			std::cout << "LINE_DETAILS_ATTENDED_READY source=synthetic fixture=line-details-v1 file=src/report/query.cpp line=6\n"
					  << std::flush;
			e2e::let_the_look_quit(window);
			const auto result = QApplication::exec();
			application->begin_shutdown();
			wait_for([&] { return application->status().ShutdownComplete; }, "attended shutdown drains");
			application.reset();
			expect(e2e::remove_course_root(temporary), "attended private root cleaned");
			return result;
		}

		// A change step moves the current line, and the strip follows it.
		const auto before = strip->projection();
		window.next_change_action()->trigger();
		wait_for([&] { return strip->projection() != before && !strip->projection().Rows.empty(); }, "Next change moves Line details");
		const auto& preferred = surface->selection()->PreferredLine;
		expect(std::ranges::any_of(strip->projection().Rows, [&](const core::line_details_row& aRow) {
				   return aRow.Side == preferred.Side && aRow.Line == std::optional{ preferred.Line };
			   }),
			   "Line details shows the line the change step selected");

		// A twelve-thousand-character line is cut at 4,096 bytes with its marker.
		open_file(*application, "web/static/app.min.js");
		click_head_line(*surface, 0U);
		wait_for([&] { return strip->projection().Rows.size() == 2U && strip->projection().Rows[1].OmittedBytes > 0U; },
				 "the minified line is cut");
		const auto  omitted = strip->projection().Rows[1].OmittedBytes;
		const auto& head    = strip->document()->findBlockByNumber(1).text();
		expect(head.startsWith(source_line(*surface, core::diff_side::right, 0U).left(4'096))
				   && head.endsWith(QStringLiteral(" … %1 more bytes").arg(QLocale{ }.toString(static_cast<qulonglong>(omitted))))
				   && strip->projection().Rows[1].Content.End - strip->projection().Rows[1].Content.Begin == 4'096U,
			   "a line past the bound shows its first 4,096 bytes and says how many more there are");
		// Coloured only as far as it is shown. The line is ASCII, so a
		// character is a byte: no range reaches past the cut, and each one
		// short of it is the pane's.
		const auto cutColoured = settles([&] {
			return !token_colours(*strip, 1).isEmpty() && !token_colours(*surface->right_pane(), 0).isEmpty();
		});
		const auto shownRanges = token_colours(*strip, 1);
		const auto paneRanges  = token_colours(*surface->right_pane(), 0);
		std::cout << "bpr-1334 minified token ranges strip=" << shownRanges.size() << " pane=" << paneRanges.size() << '\n';
		expect(cutColoured && std::ranges::all_of(shownRanges, [](const QTextLayout::FormatRange& aRange) { return aRange.start + aRange.length <= 4'096; })
				   && std::ranges::any_of(paneRanges, [](const QTextLayout::FormatRange& aRange) { return aRange.start + aRange.length > 4'096; })
				   && shownRanges.size() <= paneRanges.size(),
			   "the cut line is coloured up to its cut and no further, though the pane colours the whole line");
		for (qsizetype index = 0; index < shownRanges.size(); ++index) {
			if (shownRanges[index].start + shownRanges[index].length < 4'096) {
				expect(shownRanges[index] == paneRanges[index], "each shown token of the cut line reads as in the pane");
			}
		}
		render(window, QStringLiteral("02-minified-line"));

		// View > Line Details hides and shows it, through the profile's preference.
		toggle->trigger();
		wait_for([&] { return !toggle->isChecked() && !strip->isVisible(); }, "View > Line Details hides the strip");
		toggle->trigger();
		wait_for([&] { return toggle->isChecked() && strip->isVisible() && !strip->projection().Rows.empty(); }, "and shows it again on the current line");

		application->begin_shutdown();
		wait_for([&] { return application->status().ShutdownComplete; }, "shutdown drains");
		application.reset();
		expect(e2e::remove_course_root(temporary), "private root cleaned");
		std::cout << "LINE_DETAILS_PUBLIC_PATH_OK\n";
		return 0;
	}
} // namespace

int main(int aArgc, char** aArgv)
{
	const auto attended = aArgc > 1 && std::string_view{ aArgv[1] } == "--attended";
	try {
		return run(aArgc, aArgv, attended);
	} catch (...) {
		const auto code = bpr::tests::failing_exit();
		if (attended) {
			std::cout << "LINE_DETAILS_ATTENDED_FAILED: the launch stopped before its window was ready; the FAILED line says where\n"
					  << std::flush;
		}
		return code;
	}
}
