// RFC-BPR-0146 ([[BPR-2576]]). Discuss is one page with two layouts, through
// the composed window on bot-threads-v1: List and Cards share the page's
// ground, the bar's place and height, the switch's place and the column the
// threads are read in. Owner, rejecting the first look on 2026-12-08: "it
// doesn't feel like a clean unified thing it feels like 2 things smashed
// together"; "Even the colors dont match between modes". Renders each layout
// in every theme into BPR_DISCUSS_ONE_PAGE_RENDER_ROOT (native with
// BPR_NATIVE_LOOK=1; a file's name carries the scale it was drawn at).
#include "../../src/app/src/github_application_fixture_access.hpp"
#include "../support/test_expectation.hpp"
#include "../support/wait_for_state.hpp"
#include "bpr/core/appearance_model.hpp"
#include "bpr/core/discuss_layout.hpp"
#include "bpr/qt/conversation_cards_view.hpp"
#include "bpr/qt/conversation_finder.hpp"
#include "bpr/qt/discuss_layout_switch.hpp"
#include "bpr/qt/github_conversation_panel.hpp"
#include "bpr/qt/pull_request_overview_page.hpp"
#include "bpr/qt/text_zoom.hpp"
#include "bpr/qt/workbench_strip.hpp"
#include "bpr/qt/workbench_window.hpp"
#include "private_data_root.hpp"

#include <QAbstractButton>
#include <QAction>
#include <QApplication>
#include <QColor>
#include <QDir>
#include <QImage>
#include <QLineEdit>
#include <QListView>
#include <QPalette>
#include <QRect>
#include <QScrollBar>
#include <QTemporaryDir>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <string>
#include <utility>

namespace {
	using namespace bpr;
	using tests::expect;
	using access = app::detail::github_application_fixture_access;

	using bpr::tests::wait_for_state;

	/// Delivers what the last gesture posted: layout requests, deferred
	/// deletes and queued projections. No wait on time.
	void settle()
	{
		for (auto round = 0; round < 8; ++round) {
			QApplication::sendPostedEvents();
			QApplication::processEvents();
		}
	}

	/// The window a person looks at is the active one. The platform never
	/// makes a window active that is kept off screen, so Qt is told it is.
	void make_active(QWidget& aWindow)
	{
		if (!aWindow.isActiveWindow()) {
			QT_WARNING_PUSH
			QT_WARNING_DISABLE_DEPRECATED
			QApplication::setActiveWindow(&aWindow);
			QT_WARNING_POP
		}
	}
} // namespace

int main(int aArgc, char** aArgv)
try {
	QApplication  qtApplication{ aArgc, aArgv };
	QTemporaryDir temporary{ QDir::tempPath() + QStringLiteral("/bpr-discuss-one-page-XXXXXX") };
	const auto    dataRoot = e2e::private_data_root(temporary);
	expect(dataRoot.has_value(), "private composed course root");
	auto options                = app::detail::github_public_path_fixture_options{ };
	options.ApplicationDataRoot = dataRoot;
	std::unique_ptr<app::github_application> application;
	bool                                     terminal = false;
	auto                                     startup  = access::start(app::detail::github_public_path_fixture::bot_threads_v1, options, [&](auto aResult) {
		terminal = true;
		if (aResult) {
			application = std::move(*aResult);
		}
	});
	wait_for_state([&] { return terminal && startup->is_quiescent(); }, "composition starts");
	expect(application != nullptr, "startup succeeds");
	application->show();
	auto& window = application->window();
	window.resize(1440, 900);
	window.github_connect_action()->trigger();
	wait_for_state([&] { return window.github_open_action()->isEnabled(); }, "fixture account connects");
	window.home_open_bar()->setText(QStringLiteral("bpr-fixtures/conversations#418"));
	window.home_open_action()->trigger();
	wait_for_state([&] { return window.overview_page()->projection().has_value(); }, "the pull request opens");
	wait_for_state([&] { return access::reveal_fixture_file(*application, "src/adapters/qt/src/conversation_cards_view.cpp") == app::detail::fixture_file_reveal_result::shown; }, "a file is shown in Review");
	const auto marked = access::apply_fixture_read_state(*application, "bot-threads-v1");
	expect(marked.has_value() && *marked > 0U, "the fixture's read state is recorded through the ledger");
	settle();
	window.choose_modality(qt::review_modality::discuss);
	auto* const panel  = window.conversation_panel();
	auto* const cards  = panel->cards();
	auto* const finder = window.finder();
	wait_for_state([&] { return cards->feed() && cards->cards().size() > 10U && !cards->timeline_lines().empty(); }, "Discuss lists the pull request's threads as cards");
	settle();
	// The window a person looks at is the active one.
	make_active(window);
	settle();

	const auto root   = qEnvironmentVariable("BPR_DISCUSS_ONE_PAGE_RENDER_ROOT");
	const auto scale  = QString::number(std::lround(window.devicePixelRatioF() * 100.0));
	const auto look   = qEnvironmentVariable("BPR_NATIVE_LOOK") == QStringLiteral("1") ? QStringLiteral("native") : QStringLiteral("offscreen");
	const auto render = [&](const QString& aName) {
		settle();
		if (!root.isEmpty()) {
			expect(QDir{ }.mkpath(root), "render directory");
			expect(window.grab().save(root + QLatin1Char{ '/' } + aName + QLatin1Char{ '-' } + look + QLatin1Char{ '-' } + scale + QStringLiteral(".png")), "rendered");
		}
	};
	const auto show = [&](const core::discuss_layout aLayout) {
		auto* const layoutSwitch = window.discuss_layout_switch_in(window.discuss_layout_shown());
		expect(layoutSwitch != nullptr && layoutSwitch->isVisible(), "the layout shown has the switch in its bar");
		(aLayout == core::discuss_layout::list ? layoutSwitch->list_button() : layoutSwitch->cards_button())->click();
		wait_for_state([&] { return window.discuss_layout_shown() == aLayout; }, "the switch changes the layout");
		settle();
	};
	// The branched thread the owner opened in the first look: line 667.
	const auto branched = [&]() -> std::string {
		for (const auto& conversation : finder->conversations()) {
			if (conversation.Line == 667U && conversation.Rows.size() > 1U && !conversation.Draft) {
				return conversation.Id;
			}
		}
		return { };
	};
	const auto rowKey = [&](const std::string& aThread) -> std::string {
		for (const auto& key : finder->shown_keys()) {
			if (key.starts_with("row:" + aThread + "/")) {
				return key;
			}
		}
		return { };
	};

	// What both layouts are measured by, in the window's coordinates.
	struct page_frame
	{
		QRect  Bar;
		QRect  Page;
		QRect  Switch;
		QRect  ListSegment;
		QRect  CardsSegment;
		int    ColumnLeft  = 0;
		int    ColumnWidth = 0;
		QColor BarGround;
		QColor BarRule;
		QColor PageGround;
	};
	const auto in_window = [&](const QWidget* aWidget) { return QRect{ aWidget->mapTo(&window, QPoint{ 0, 0 }), aWidget->size() }; };
	const auto frame_of  = [&](const core::discuss_layout aLayout) {
		const auto        list         = aLayout == core::discuss_layout::list;
		const auto* const bar          = list ? finder->bar() : panel->discuss_controls();
		const auto* const layoutSwitch = window.discuss_layout_switch_in(aLayout);
		const auto* const viewport     = list ? finder->list()->viewport() : cards->viewport();
		const auto [left, width]       = list ? finder->column() : cards->column();
		const auto image               = window.grab().toImage();
		const auto ratio               = image.devicePixelRatio();
		const auto pixel               = [&](const QPoint aPoint) { return image.pixelColor(QPoint{ static_cast<int>(std::lround(aPoint.x() * ratio)), static_cast<int>(std::lround(aPoint.y() * ratio)) }); };
		const auto barBox              = in_window(bar);
		const auto pageBox             = in_window(viewport);
		return page_frame{
			.Bar          = barBox,
			.Page         = pageBox,
			.Switch       = in_window(layoutSwitch),
			.ListSegment  = in_window(layoutSwitch->list_button()),
			.CardsSegment = in_window(layoutSwitch->cards_button()),
			.ColumnLeft   = pageBox.left() + left,
			.ColumnWidth  = width,
			// Clear of every control: the bar's left margin, its last row,
			// and the page's left margin at its foot.
			.BarGround  = pixel(QPoint{ barBox.left() + 3, barBox.top() + 3 }),
			.BarRule    = pixel(QPoint{ barBox.left() + 3, barBox.bottom() }),
			.PageGround = pixel(QPoint{ pageBox.left() + 3, pageBox.bottom() - 3 }),
		};
	};
	const auto same_frame = [&](const page_frame& aList, const page_frame& aCards, const QString& aWhere, const bool aOneRow = true) {
		const auto box = [](const QRect& aBox) { return std::to_string(aBox.left()) + "," + std::to_string(aBox.top()) + " " + std::to_string(aBox.width()) + "x" + std::to_string(aBox.height()); };
		std::cout << "DISCUSS_ONE_PAGE " << aWhere.toStdString() << " bar list=" << box(aList.Bar) << " cards=" << box(aCards.Bar) << " switch list=" << box(aList.Switch)
				  << " cards=" << box(aCards.Switch) << " column list=" << aList.ColumnLeft << "+" << aList.ColumnWidth << " cards=" << aCards.ColumnLeft << "+" << aCards.ColumnWidth
				  << " ground list=" << aList.PageGround.name().toStdString() << " cards=" << aCards.PageGround.name().toStdString() << " bar ground list="
				  << aList.BarGround.name().toStdString() << " cards=" << aCards.BarGround.name().toStdString() << " rule list=" << aList.BarRule.name().toStdString()
				  << " cards=" << aCards.BarRule.name().toStdString() << '\n';
		// No control on either bar is taller than the bar's 30, whatever the
		// platform's style makes of it: one taller would push its row down
		// and the switch with it.
		for (const auto* const bar : { static_cast<const QWidget*>(finder->bar()), static_cast<const QWidget*>(panel->discuss_controls()) }) {
			for (const auto* const control : bar->findChildren<QWidget*>(Qt::FindDirectChildrenOnly)) {
				if (control->isVisibleTo(bar) && control->height() > 30) {
					std::cout << "DISCUSS_ONE_PAGE tall control " << control->objectName().toStdString() << " (" << control->metaObject()->className() << ") "
							  << control->height() << '\n';
				}
				expect(!control->isVisibleTo(bar) || control->height() <= 30, "a control on the bar is no taller than the bar's row");
			}
		}
		// One row of controls is 9 + 30 + 9. Cards' bar holds more until
		// Stage 2 and wraps them at the narrowest window; it still starts
		// where List's does and its first row is List's row.
		expect(aList.Bar.topLeft() == aCards.Bar.topLeft() && aList.Bar.width() == aCards.Bar.width() && aList.Bar.height() == 48, "List's bar and Cards' bar are in one place");
		expect(aOneRow ? aCards.Bar.height() == 48 : aCards.Bar.height() >= 48, "and one size while Cards' controls fit one row");
		expect(aList.Switch == aCards.Switch && aList.ListSegment == aCards.ListSegment && aList.CardsSegment == aCards.CardsSegment,
			   "the List | Cards switch does not move when it is pressed");
		// The design's band: 14 beside its controls, 9 over and under them.
		expect(aList.Bar.right() - aList.Switch.right() == 14 && aList.Switch.top() - aList.Bar.top() == 9, "the switch is at the bar's right end, on the bar's frame");
		expect(aList.Bar.left() == aList.Page.left() && aList.Bar.width() >= aList.Page.width() && aCards.Bar.width() >= aCards.Page.width(),
			   "the bar spans the page, whatever the column is");
		expect(aList.ColumnLeft == aCards.ColumnLeft && aList.ColumnWidth == aCards.ColumnWidth, "List's rows and Cards' cards share the page's column");
		expect(aList.PageGround == aCards.PageGround, "both layouts are on one ground");
		expect(aList.BarGround == aCards.BarGround && aList.BarGround == aList.PageGround, "the bar is on the page's ground in both layouts");
		expect(aList.BarRule == aCards.BarRule && aList.BarRule != aList.BarGround, "one hairline closes the bar in both layouts");
	};

	const auto themes = std::array{
		std::pair{ core::appearance_mode::light, "light" },
		std::pair{ core::appearance_mode::dark, "dark" },
		std::pair{ core::appearance_mode::high_contrast_light, "hc-light" },
		std::pair{ core::appearance_mode::high_contrast_dark, "hc-dark" },
	};
	for (const auto& [mode, theme] : themes) {
		expect(access::apply_appearance_gesture(*application, mode, 4U), "Settings applies each theme");
		window.resize(1440, 900);
		settle();
		const auto name = [&](const char* aState) { return QStringLiteral("%1-%2").arg(QString::fromLatin1(aState), QString::fromLatin1(theme)); };
		// Cards, at its top with nothing open.
		cards->close_thread();
		cards->verticalScrollBar()->setValue(0);
		render(name("cards"));
		const auto cardsFrame = frame_of(core::discuss_layout::cards);
		expect(cardsFrame.PageGround == cards->palette().color(QPalette::Active, QPalette::Base), "Discuss's page is drawn on the theme's base");
		{
			// Only this file puts the file's picker on the bar: the bar keeps
			// its row and its switch stays where it was.
			panel->only_this_file_button()->click();
			settle();
			const auto scoped = frame_of(core::discuss_layout::cards);
			expect(panel->only_this_file_button()->isChecked() && scoped.Bar == cardsFrame.Bar && scoped.Switch == cardsFrame.Switch,
				   "Only this file's picker leaves the bar and its switch where they were");
			panel->only_this_file_button()->click();
			settle();
		}
		// List, at its top with nothing open.
		show(core::discuss_layout::list);
		finder->list()->verticalScrollBar()->setValue(0);
		finder->list()->setFocus(Qt::OtherFocusReason);
		render(name("list"));
		same_frame(frame_of(core::discuss_layout::list), cardsFrame, QStringLiteral("%1 1440").arg(QString::fromLatin1(theme)));
		// The arrow that opens a thread stands clear of its line number,
		// however long the number is.
		auto numbered = 0;
		for (const auto& key : finder->shown_keys()) {
			const auto arrow  = finder->disclosure_rect(key);
			const auto number = finder->line_number_rect(key);
			if (!arrow.isEmpty() && !number.isEmpty()) {
				++numbered;
				expect(arrow.right() < number.left(), "a row's arrow is clear of its line number");
			}
		}
		expect(numbered > 5, "the list shows threads with line numbers");
		// List with the branched thread open under its row: the thread is
		// read once, in its card. Its branches' rows fold into its first
		// row while it is open, and come back when it closes.
		const auto thread = branched();
		expect(!thread.empty(), "bot-threads-v1 has a branched thread at line 667");
		const auto rows = [&] {
			return std::ranges::count_if(finder->shown_keys(), [&thread](const std::string& aKey) { return aKey.starts_with("row:" + thread + "/"); });
		};
		const auto key      = rowKey(thread);
		const auto branches = rows();
		expect(!key.empty() && branches > 1, "its rows are listed, one a branch");
		const auto before = finder->row_rect(key).top();
		finder->toggle_expansion(key);
		wait_for_state([&] { return finder->expanded_thread() == thread && finder->expansion() != nullptr; }, "the thread opens under its row");
		settle();
		expect(rows() == 1, "open under its row, a branched thread is its first row and its card, drawn once");
		expect(finder->row_rect(key).top() == before, "the row pressed does not move");
		{
			const auto row           = finder->row_rect(key);
			const auto card          = finder->expansion()->geometry();
			const auto [left, width] = finder->column();
			expect(card.top() > row.bottom() && card.top() - row.bottom() <= 12 && card.left() == left && card.width() == width,
				   "the card is under its row, in the page's column");
		}
		render(name("list-open"));
		// Cards on the same thread: the selection is shared.
		show(core::discuss_layout::cards);
		wait_for_state([&] { return cards->open_thread_id() == thread; }, "Cards shows the same thread open");
		settle();
		expect(cards->open_card() != nullptr && cards->open_card()->parentWidget() == cards->viewport() && cards->open_card()->geometry().top() >= 0
				   && cards->open_card()->geometry().top() < cards->viewport()->height() / 3,
			   "and from its top, as List showed it under its row");
		render(name("cards-open"));
		show(core::discuss_layout::list);
		wait_for_state([&] { return finder->expanded_thread() == thread && rows() == 1; }, "back in List the thread is still open under its row");
		finder->toggle_expansion(key);
		wait_for_state([&] { return finder->expanded_thread().empty(); }, "the thread closes");
		settle();
		expect(rows() == branches, "closed, its branches' rows are listed again");
		// The page's frame at the design's other two widths.
		for (const auto& [w, h] : { std::pair{ 1100, 800 }, std::pair{ 820, 700 } }) {
			window.resize(w, h);
			settle();
			const auto listFrame = frame_of(core::discuss_layout::list);
			if (mode == core::appearance_mode::light) {
				render(QStringLiteral("list-%1-light").arg(w));
			}
			show(core::discuss_layout::cards);
			if (mode == core::appearance_mode::light) {
				render(QStringLiteral("cards-%1-light").arg(w));
			}
			same_frame(listFrame, frame_of(core::discuss_layout::cards), QStringLiteral("%1 %2").arg(QString::fromLatin1(theme)).arg(w), w >= 1100);
			show(core::discuss_layout::list);
		}
		show(core::discuss_layout::cards);
		cards->close_thread();
		settle();
	}
	expect(access::apply_appearance_gesture(*application, core::appearance_mode::light, 4U), "back to light");
	settle();

	// The text zoom widens the reading column, in both layouts alike: a
	// window wide enough that the column, not the page, sets its edges.
	{
		window.resize(1900, 900);
		show(core::discuss_layout::cards);
		cards->setFocus(Qt::OtherFocusReason);
		settle();
		const auto actual   = qt::text_zoom_percent(window);
		const auto unzoomed = cards->column().second;
		expect(window.zoom_target() == core::zoom_target::text && window.zoom_in_action()->isEnabled(), "in Discuss the zoom commands scale the text");
		window.zoom_in_action()->trigger();
		wait_for_state([&] { return qt::text_zoom_percent(window) > actual; }, "the text zooms in");
		settle();
		expect(cards->column().second > unzoomed, "a larger text widens Cards' column");
		const auto zoomedCards = frame_of(core::discuss_layout::cards);
		show(core::discuss_layout::list);
		render(QStringLiteral("list-zoomed-light"));
		same_frame(frame_of(core::discuss_layout::list), zoomedCards, QStringLiteral("light 1900 zoomed"));
		show(core::discuss_layout::cards);
		render(QStringLiteral("cards-zoomed-light"));
		window.actual_size_action()->trigger();
		wait_for_state([&] { return qt::text_zoom_percent(window) == actual; }, "the text is back at its actual size");
		settle();
	}

	application->begin_shutdown();
	wait_for_state([&] { return application->status().ShutdownComplete; }, "course quiescence");
	std::cout << "DISCUSS_ONE_PAGE_PUBLIC_PATH_OK\n";
	return EXIT_SUCCESS;
} catch (...) {
	return bpr::tests::failing_exit();
}
