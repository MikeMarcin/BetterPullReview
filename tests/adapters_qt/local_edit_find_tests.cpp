/// \file
/// \brief [[BPR-2672]]. The owner, 2026-12-18, of Author's Edit view: "In
/// Author mode, edit file on disk doesn't have line numbers. Doesn't have
/// find and replace or just find in file." Held through the window that
/// composes the Edit view, at 100, 125 and 200%: the line-number gutter (its
/// place, its width, the review panes' font and colours, a number beside each
/// row, its marks' lane), Find in the file (the window's Find key and its Next
/// and Previous, Return and Shift+Return, the count, every match marked, Match
/// Case, Escape), Find and Replace (its key, the bar's chevron, Replace,
/// Replace All, each one step of the editor's undo) and whose Find the key is
/// when the comparison, a read-only file or another mode is in front.
///
/// [[BPR-2675]]. The owner, accepting BPR-2672: "any change to the file
/// seems to break syntax highlighting for changed lines." A line typed in or
/// replaced keeps its colours at once and is classified again, through the
/// window's syntax dispatch, once typing pauses; a stale answer is dropped.

#include "../support/cut_controls.hpp"
#include "../support/document_tab_stand_in.hpp"
#include "bpr/application/local_changes_host.hpp"
#include "bpr/application/local_draft_workbench.hpp"
#include "bpr/core/appearance_contrast.hpp"
#include "bpr/core/local_changes.hpp"
#include "bpr/core/local_draft.hpp"
#include "bpr/core/suggestion_text_editing.hpp"
#include "bpr/qt/appearance_profile.hpp"
#include "bpr/qt/diff_workbench.hpp"
#include "bpr/qt/editor_find.hpp"
#include "bpr/qt/keyboard_shortcuts.hpp"
#include "bpr/qt/local_draft_parts.hpp"
#include "bpr/qt/source_find_bar.hpp"
#include "bpr/qt/suggestion_editor.hpp"
#include "bpr/qt/view_picker.hpp"
#include "bpr/qt/workbench_window.hpp"

#include <QAbstractButton>
#include <QAction>
#include <QApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFontMetrics>
#include <QImage>
#include <QKeyEvent>
#include <QKeySequence>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollBar>
#include <QStyleHints>
#include <QThread>
#include <QToolButton>
#include <QWindow>
#include <qpa/qwindowsysteminterface.h>

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {
	using namespace bpr;

	void expect(const bool aCondition, const std::string_view aMessage)
	{
		if (!aCondition) {
			std::cerr << "FAILED: " << aMessage << '\n';
			std::exit(EXIT_FAILURE);
		}
	}

	void settle()
	{
		for (int pass = 0; pass < 4; ++pass) {
			QApplication::processEvents();
		}
	}

	/// One key pressed and released, delivered as the platform plugin does:
	/// the window's shortcuts are offered it first (the Cocoa plugin offers a
	/// key to the shortcut map itself; the others do inside the key event),
	/// and a key no shortcut takes goes to the widget with the keyboard.
	void platform_key(QWidget& aWindow, const QKeyCombination aKey, const QString& aText = { })
	{
		auto* const target = aWindow.windowHandle();
		expect(target != nullptr, "a key has a window to go to");
		if (QWindowSystemInterface::handleShortcutEvent(target, 0UL, static_cast<int>(aKey.key()), aKey.keyboardModifiers(), 0U, 0U, 0U, aText)) {
			settle();
			return;
		}
		for (const auto type : { QEvent::KeyPress, QEvent::KeyRelease }) {
			QWindowSystemInterface::handleKeyEvent<QWindowSystemInterface::SynchronousDelivery>(target, type, static_cast<int>(aKey.key()), aKey.keyboardModifiers(), aText);
		}
		settle();
	}

	[[nodiscard]] auto first_key(const qt::shortcut_command aCommand) -> QKeyCombination
	{
		const auto keys = qt::shortcut_keys(aCommand);
		expect(!keys.isEmpty() && keys.front().count() == 1, "the command has a key");
		return keys.front()[0];
	}

	[[nodiscard]] auto commit_oid(const char aDigit) -> core::git_commit_oid { return core::parse_git_commit_oid(std::string(40U, aDigit)).value(); }

	/// The file the Edit view holds: 64 lines, with `count` in several cases
	/// and inside `counter`, a tab-indented body and LF endings.
	[[nodiscard]] auto ranking_source() -> std::string
	{
		auto text = std::string{ "#include \"ranking.hpp\"\n\nint Count = 0;\n\nint count_matches(const int* values, int count)\n{\n\tint counter = 0;\n" };
		for (int line = 0; line < 50; ++line) {
			text += line % 10 == 0 ? "\tcounter += values[" + std::to_string(line) + "] > count ? 1 : 0;\n" : "\tcounter += values[" + std::to_string(line) + "];\n";
		}
		text += "\treturn counter;\n}\n\nint total()\n{\n\treturn Count;\n}\n";
		return text;
	}

	[[nodiscard]] auto bytes_of(const std::string& aText) -> std::vector<std::uint8_t> { return { aText.begin(), aText.end() }; }

	/// \brief A draft on `feature/search`, opened in the author's own worktree.
	[[nodiscard]] auto draft_projection(const std::string& aPath) -> application::local_draft_workbench_projection
	{
		auto first                     = core::local_draft_candidate{ };
		first.Head                     = commit_oid('a');
		first.TargetTip                = commit_oid('b');
		first.Base                     = commit_oid('c');
		auto worktree                  = core::local_draft_worktree{ };
		worktree.Location              = "/work/engine";
		worktree.Repository            = { .Volume = 1, .ObjectLow = 10 };
		worktree.Worktree              = { .Volume = 1, .ObjectLow = 11 };
		auto target                    = core::chosen_target{ };
		target.Target.Remote           = "origin";
		target.Target.Repository.Host  = "ghe.example.test";
		target.Target.Repository.Owner = "acme";
		target.Target.Repository.Name  = "engine";
		target.Target.Branch           = "main";
		auto made                      = core::create_local_draft({ }, { std::string(32U, '1') }, worktree, "feature/search", target, { }, first, 100);
		expect(made.has_value(), "the draft is created");
		auto projected     = application::local_draft_workbench_projection{ };
		projected.Stage    = application::local_draft_stage::open;
		projected.Outcome  = application::local_draft_open_outcome::resumed;
		projected.Location = made->Worktree.Location;
		projected.Shown    = 1U;
		projected.Branch   = made->Branch;
		projected.Source   = core::source_state::branch;
		projected.Draft    = std::move(*made);
		projected.File     = application::local_draft_file_view{ .Path = aPath };
		return projected;
	}

	/// \brief The author's own worktree with `aText` as the file on disk.
	[[nodiscard]] auto worktree_changes(const std::string& aText, const std::string& aPath = "src/ranking.cpp") -> application::local_changes_projection
	{
		auto local             = application::local_changes_projection{ };
		local.Active           = true;
		local.Observed         = true;
		local.Subject.Worktree = "/work/engine";
		local.Subject.Branch   = "feature/search";
		local.Hosted.Observed  = true;
		local.Push.State       = core::local_push_state::up_to_date;
		auto file              = application::local_changes_file{ };
		file.Path              = aPath;
		file.Disk              = bytes_of(aText);
		// The course's own file has one line the comparison marks as added.
		if (aPath == "src/ranking.cpp") {
			file.Marks = { core::local_line_mark{ .Line = 2U, .Kind = core::local_line_mark_kind::added } };
		}
		local.File = std::move(file);
		return local;
	}

	/// The window with a local draft's file in Author's Edit view.
	struct edit_view
	{
		qt::appearance_profile                        Profile;
		std::unique_ptr<qt::workbench_window>         Window;
		std::shared_ptr<core::document_tabs_state>    Tabs;
		application::local_draft_workbench_projection Projected;
		std::string                                   Text;
		std::string                                   Path;

		[[nodiscard]] auto parts() const -> qt::local_draft_parts* { return Window->local_draft(); }
		[[nodiscard]] auto editor() const -> qt::suggestion_editor* { return parts()->editor(); }
		[[nodiscard]] auto find() const -> qt::editor_find* { return parts()->edit_find(); }
		[[nodiscard]] auto bar() const -> qt::source_find_bar* { return find()->bar(); }
		[[nodiscard]] auto action(const char* const aName) const -> QAction*
		{
			auto* const found = Window->findChild<QAction*>(QString::fromLatin1(aName));
			expect(found != nullptr, std::string{ "the window has " } + aName);
			return found;
		}
	};

	[[nodiscard]] auto open_edit_view(const core::appearance_mode aMode = core::appearance_mode::light, std::string aText = ranking_source(), std::string aPath = "src/ranking.cpp")
		-> std::unique_ptr<edit_view>
	{
		auto view = std::make_unique<edit_view>();
		expect(view->Profile.select_mode(aMode), "the built-in theme is selected");
		view->Window = std::make_unique<qt::workbench_window>();
		auto& window = *view->Window;
		window.resize(1280, 800);
		view->Profile.apply_to(window);
		window.show();
		settle();
		view->Tabs        = tests::stand_in_for_document_tabs(window);
		view->Text        = std::move(aText);
		view->Path        = std::move(aPath);
		view->Projected   = draft_projection(view->Path);
		auto dispatch     = qt::local_draft_dispatch{ };
		dispatch.OpenFile = [raw = view.get()](const std::string& aOpened) {
			raw->Projected.File = application::local_draft_file_view{ .Path = aOpened };
			raw->Window->present_local_draft(raw->Projected);
		};
		window.local_draft()->set_dispatch(dispatch);
		window.show_local_draft(QStringLiteral("Search ranking"));
		window.present_local_draft(view->Projected);
		window.present_local_changes(worktree_changes(view->Text, view->Path));
		window.local_draft()->adopt_appearance(view->Profile);
		settle();
		window.choose_modality(qt::review_modality::author);
		settle();
		window.review_view_picker()->segment(qt::review_view::edit)->click();
		settle();
		// A window kept off screen is never made active; the keyboard is
		// only somewhere in an active window.
		QT_WARNING_PUSH
		QT_WARNING_DISABLE_DEPRECATED
		QApplication::setActiveWindow(&window);
		QT_WARNING_POP
		settle();
		expect(window.review_view_picker()->view() == qt::review_view::edit && view->parts()->edit_page()->isVisibleTo(&window), "Author's Edit view stands");
		expect(view->editor()->text() == view->Text && !view->editor()->read_only(), "with the file as it is on disk, editable");
		view->editor()->setFocus(Qt::OtherFocusReason);
		settle();
		return view;
	}

	[[nodiscard]] auto near(const QColor& aLeft, const QColor& aRight, const int aTolerance = 28) -> bool
	{
		return std::abs(aLeft.red() - aRight.red()) <= aTolerance && std::abs(aLeft.green() - aRight.green()) <= aTolerance && std::abs(aLeft.blue() - aRight.blue()) <= aTolerance;
	}

	[[nodiscard]] auto distance(const QColor& aLeft, const QColor& aRight) -> int
	{
		return std::abs(aLeft.red() - aRight.red()) + std::abs(aLeft.green() - aRight.green()) + std::abs(aLeft.blue() - aRight.blue());
	}

	/// The rows of device pixels of one band of an image that hold ink: a
	/// pixel further from \p aGround than antialiasing alone leaves.
	struct ink
	{
		int    First = -1;
		int    Last  = -1;
		int    Left  = -1;
		int    Right = -1;
		QColor Strongest;
	};

	[[nodiscard]] auto ink_in(const QImage& aImage, const QRect& aBand, const QColor& aGround) -> ink
	{
		auto       found  = ink{ };
		auto       strong = 0;
		const auto area   = aBand.intersected(aImage.rect());
		for (int y = area.top(); y <= area.bottom(); ++y) {
			for (int x = area.left(); x <= area.right(); ++x) {
				const auto pixel = aImage.pixelColor(x, y);
				const auto far   = distance(pixel, aGround);
				if (far < 48) {
					continue;
				}
				found.First = found.First < 0 ? y : found.First;
				found.Last  = y;
				found.Left  = found.Left < 0 ? x : std::min(found.Left, x);
				found.Right = std::max(found.Right, x);
				if (far > strong) {
					strong          = far;
					found.Strongest = pixel;
				}
			}
		}
		return found;
	}

	void save_render(const edit_view& aView, const char* const aName)
	{
		const auto root = qEnvironmentVariable("BPR_LOCAL_EDIT_FIND_RENDER_DIR");
		if (root.isEmpty()) {
			return;
		}
		const auto folder = QStringLiteral("%1/%2-%3").arg(root, QGuiApplication::platformName(), QApplication::style()->name().toLower());
		expect(QDir{ }.mkpath(folder), "the render directory exists");
		const auto scale = QString::number(qRound(aView.Window->devicePixelRatioF() * 100.0));
		settle();
		expect(aView.parts()->edit_page()->grab().save(QStringLiteral("%1/%2-%3.png").arg(folder, QString::fromLatin1(aName), scale)), "the render is saved");
	}

	/// Line numbers: present, beside the text, the review panes' measure,
	/// font and colours, one number per row, and the marks' lane at the edge.
	void the_gutter_numbers_every_line()
	{
		const auto  view   = open_edit_view();
		auto* const editor = view->editor();
		auto* const gutter = editor->gutter_widget();
		expect(gutter != nullptr && gutter->isVisibleTo(view->Window.get()) && gutter->objectName() == QStringLiteral("suggestionEditorLineNumbers"), "the Edit view's editor has a line-number gutter");
		// Its place: the left margin of the text, as tall as the text.
		const auto text = editor->viewport()->geometry();
		expect(gutter->geometry().top() == text.top() && gutter->geometry().height() == text.height(), "the gutter is as tall as the text, from its top");
		expect(gutter->geometry().right() + 1 == text.left() && gutter->geometry().left() == editor->contentsRect().left(), "and stands immediately left of it");
		// Its measure: the review panes' own, in the code font.
		const auto codeFont = view->Profile.code_font();
		expect(QFontInfo{ editor->font() }.family() == QFontInfo{ qt::fixed_pitch_code_font(codeFont) }.family() && editor->font().pointSizeF() == codeFont.pointSizeF(), "the editor is in the theme's code font");
		const auto digit = [&] {
			const auto metrics = QFontMetrics{ editor->font(), editor->viewport() };
			auto       widest  = 0;
			for (const auto glyph : QStringLiteral("0123456789")) {
				widest = std::max(widest, metrics.horizontalAdvance(glyph));
			}
			return widest;
		}();
		const auto lines = editor->model().state().Lines.size();
		expect(lines == 65U, "the file has 64 lines and the empty one after its last line break");
		expect(editor->gutter_width() == 2 * digit + 12 && gutter->width() == editor->gutter_width(), "two digits of the code font and the panes' padding");

		// What it draws: the theme's gutter ground, a number in the theme's
		// line-number ink right-aligned beside each row, nothing below the text.
		const auto ground  = view->Profile.color(core::appearance_role::code_gutter_background);
		const auto number  = view->Profile.color(core::appearance_role::code_line_number_text);
		const auto ratio   = gutter->devicePixelRatioF();
		const auto device  = [ratio](const qreal aLogical) { return static_cast<int>(std::lround(aLogical * ratio)); };
		const auto row     = editor->line_height();
		const auto visible = static_cast<int>(std::floor(static_cast<qreal>(text.height()) / row));
		{
			const auto image = gutter->grab().toImage();
			expect(near(image.pixelColor(1, 1), ground, 6), "the gutter is on the theme's gutter ground, as a pane's is");
			const auto lane = device(8.0);
			for (int line = 0; line < std::min(visible, 12); ++line) {
				const auto band  = QRect{ 0, device(line * row), image.width() - lane, device(row) };
				const auto drawn = ink_in(image, band, ground);
				expect(drawn.First >= 0, "row " + std::to_string(line + 1) + " has its number");
				expect(drawn.First > band.top() && drawn.Last < band.bottom(), "the number is inside its row, not across two");
				expect(drawn.Right >= image.width() - lane - device(3.0) && drawn.Right < image.width() - lane + 1, "right-aligned, the panes' padding from the marks' lane");
				expect(near(drawn.Strongest, number, 40), "in the theme's line-number ink");
				// One digit to nine, two from ten: the ink grows to the left.
				expect((line < 9) == (drawn.Left > image.width() - lane - device(1.6 * digit)), "row " + std::to_string(line + 1) + " has as many digits as its number");
			}
			// The line the comparison marks as added has its bar in the lane.
			const auto added = ink_in(image, QRect{ image.width() - device(5.0), device(2 * row) + 1, device(5.0), device(row) - 2 }, ground);
			expect(added.First >= 0 && near(added.Strongest, QColor{ 26, 127, 55 }, 40), "the gutter keeps the comparison: the added line's bar is in its lane");
			const auto clear = ink_in(image, QRect{ image.width() - device(5.0), device(4 * row) + 1, device(5.0), device(row) - 2 }, ground);
			expect(clear.First < 0, "and an unchanged line has none");
		}
		// A row of text and its number share one band.
		{
			const auto page  = editor->viewport()->grab().toImage();
			const auto base  = editor->palette().color(QPalette::Base);
			const auto glyph = ink_in(page, QRect{ 0, device(2 * row), page.width(), device(row) }, base);
			const auto image = gutter->grab().toImage();
			const auto mark  = ink_in(image, QRect{ 0, device(2 * row), image.width() - device(8.0), device(row) }, ground);
			expect(glyph.First >= 0 && mark.First >= 0 && std::abs((glyph.First + glyph.Last) - (mark.First + mark.Last)) <= device(row) / 2, "a number stands level with its line's text");
		}
		save_render(*view, "gutter");

		// It follows the text: scrolled, the first row's number has more digits.
		editor->scroll_to_line(12U);
		settle();
		{
			const auto image = gutter->grab().toImage();
			const auto drawn = ink_in(image, QRect{ 0, 0, image.width() - device(8.0), device(row) }, ground);
			expect(editor->first_visible_line() == 12U && drawn.First >= 0 && drawn.Left <= image.width() - device(8.0) - device(1.6 * digit), "scrolled to line 13, the first row is numbered with two digits");
		}
		editor->scroll_to_line(0U);
		settle();

		// A file that gains a digit gains gutter; the text's left edge moves with it.
		auto longer = view->Text;
		for (int line = 0; line < 40; ++line) {
			longer += "// more\n";
		}
		view->Window->present_local_changes(worktree_changes(longer));
		settle();
		expect(editor->model().state().Lines.size() == 105U && editor->gutter_width() == 3 * digit + 12, "a hundred lines: three digits");
		expect(gutter->geometry().right() + 1 == editor->viewport()->geometry().left() && gutter->width() == editor->gutter_width(), "and the text begins where the wider gutter ends");

		// Typing a line break in a 9-line file makes it 10: the gutter follows the edit.
		view->Window->present_local_changes(worktree_changes("1\n2\n3\n4\n5\n6\n7\n8\n9"));
		settle();
		expect(editor->gutter_width() == digit + 12, "nine lines: one digit");
		{
			// Past the last line there is no number.
			const auto image = gutter->grab().toImage();
			const auto last  = ink_in(image, QRect{ 0, device(8 * row), image.width() - device(8.0), device(row) }, ground);
			const auto below = ink_in(image, QRect{ 0, device(10 * row), image.width() - device(8.0), device(6 * row) }, ground);
			expect(last.First >= 0 && below.First < 0, "the ninth line is numbered and nothing below the last line is");
		}
		editor->apply(core::insert_line_break{ });
		settle();
		expect(editor->gutter_width() == 2 * digit + 12, "the tenth line typed widens it");
		editor->apply(core::undo_edit{ });
		settle();
		expect(editor->gutter_width() == digit + 12, "and undo narrows it again");
		std::cout << "gutter:pass\n";
	}

	/// The theme's gutter colours in a dark theme too, and Find's marks.
	void the_gutter_follows_the_theme()
	{
		QGuiApplication::styleHints()->setColorScheme(Qt::ColorScheme::Dark);
		const auto  view   = open_edit_view(core::appearance_mode::dark);
		auto* const gutter = view->editor()->gutter_widget();
		const auto  image  = gutter->grab().toImage();
		const auto  ground = view->Profile.color(core::appearance_role::code_gutter_background);
		expect(near(image.pixelColor(1, 1), ground, 6), "dark: the gutter is on the dark theme's gutter ground");
		const auto ratio = gutter->devicePixelRatioF();
		const auto row   = view->editor()->line_height();
		const auto drawn = ink_in(image, QRect{ 0, 0, image.width() - static_cast<int>(std::lround(8.0 * ratio)), static_cast<int>(std::lround(row * ratio)) }, ground);
		expect(drawn.First >= 0 && near(drawn.Strongest, view->Profile.color(core::appearance_role::code_line_number_text), 40), "dark: the number is in the dark theme's line-number ink");
		save_render(*view, "gutter-dark");
		QGuiApplication::styleHints()->setColorScheme(Qt::ColorScheme::Light);
		std::cout << "gutter-theme:pass\n";
	}

	void type_query(const edit_view& aView, const QString& aQuery)
	{
		aView.bar()->query_editor()->setPlainText(aQuery);
		aView.bar()->flush();
		settle();
	}

	[[nodiscard]] auto selected_text(const edit_view& aView) -> std::string
	{
		const auto [start, end] = aView.editor()->selected_bytes();
		return aView.editor()->text().substr(static_cast<std::size_t>(start), static_cast<std::size_t>(end - start));
	}

	/// The window's Find key is the file's while the Edit view stands: it
	/// opens the file's bar, counts, marks every match and steps.
	void find_counts_marks_and_steps()
	{
		const auto  view   = open_edit_view();
		auto&       window = *view->Window;
		auto* const editor = view->editor();
		auto* const find   = view->action("sourceFindAction");
		auto* const next   = view->action("sourceFindNextAction");
		auto* const prior  = view->action("sourceFindPreviousAction");
		expect(find->shortcuts() == qt::shortcut_keys(qt::shortcut_command::find) && find->isEnabled(), "View > Find holds the Find key and is enabled in the Edit view");
		expect(!next->isEnabled() && !prior->isEnabled(), "with nothing found yet, Next and Previous wait");
		expect(!view->find()->shown() && view->bar()->isHidden(), "no bar until asked");

		// The key itself, with the keyboard in the editor.
		expect(editor->hasFocus(), "the keyboard is in the editor");
		platform_key(window, first_key(qt::shortcut_command::find));
		expect(view->find()->shown() && view->bar()->isVisibleTo(&window), "the Find key opens the file's Find");
		expect(window.comparison_surface()->source_find()->isHidden(), "and not the pane's, which the Edit view covers");
		expect(view->bar()->query_editor()->hasFocus(), "with the keyboard in its query");
		expect(view->bar()->accessibleName() == QStringLiteral("Find in the file") && view->bar()->option_button(qt::source_find_option::regular_expression)->isHidden(), "it is the pane's bar, named for the file, with no pattern language");
		expect(editor->text() == view->Text, "the key typed nothing into the file");
		// Its place: floating over the text's top right corner, inside the editor.
		{
			const auto area = QRect{ editor->viewport()->mapTo(view->parts()->edit_page(), QPoint{ 0, 0 }), editor->viewport()->size() };
			const auto box  = view->bar()->geometry();
			expect(area.contains(box) && area.right() - box.right() <= 10 && box.top() - area.top() <= 6, "the bar floats at the text's top right corner, as the pane's does");
			expect(view->bar()->replace_toggle()->isVisibleTo(&window) && !view->bar()->replacing(), "with a chevron for Replace, closed");
		}

		// A query: counted, every match marked, the first from the caret in front and selected.
		type_query(*view, QStringLiteral("count"));
		const auto total = view->find()->match_count();
		expect(total == 61U, "count, whatever its case, is found 61 times: " + std::to_string(total));
		expect(view->bar()->count_text() == QStringLiteral("1 of 61") && view->find()->current_match() == 0U, "the bar counts them: " + view->bar()->count_text().toStdString());
		expect(editor->find_marks() == total, "every match is marked in the text");
		expect(selected_text(*view) == "Count" && editor->selected_bytes().first == view->Text.find("Count"), "the match in front is selected in the text");
		expect(next->isEnabled() && prior->isEnabled(), "Next and Previous have somewhere to go");
		{
			const auto boxes   = editor->find_mark_boxes();
			const auto current = std::ranges::count_if(boxes, [](const auto& aBox) { return aBox.Current; });
			expect(boxes.size() > 8U && current == 1, "the visible matches each have a box, one of them the match in front");
			// The wash and ring are painted: a marked cell differs from the text's ground.
			const auto ratio = editor->viewport()->devicePixelRatioF();
			const auto page  = editor->viewport()->grab().toImage();
			const auto base  = editor->palette().color(QPalette::Base);
			for (const auto& mark : boxes) {
				// A box of a row the view cuts at its bottom edge is not all there to look at.
				if (mark.Current || !QRectF{ editor->viewport()->rect() }.contains(mark.Box)) {
					continue;
				}
				const auto edge = QPoint{ static_cast<int>(std::lround((mark.Box.left() + 0.5) * ratio)), static_cast<int>(std::lround((mark.Box.center().y()) * ratio)) };
				expect(page.rect().contains(edge) && distance(page.pixelColor(edge), base) > 24, "a match that is not in front is ringed too");
			}
			expect(std::ranges::all_of(boxes, [&](const auto& aBox) { return aBox.Box.width() >= 5.0 * editor->cell_rectangle({ 0U, 0U }).width() - 0.5; }), "each box spans its five characters");
		}
		save_render(*view, "find");

		// Next and Previous: the window's keys, and Return and Shift+Return in the query.
		platform_key(window, first_key(qt::shortcut_command::find_next));
		expect(view->bar()->count_text() == QStringLiteral("2 of 61") && selected_text(*view) == "count", "the Next key goes to the second match");
		next->trigger();
		settle();
		expect(view->bar()->count_text() == QStringLiteral("3 of 61"), "View > Find > Next goes on");
		platform_key(window, first_key(qt::shortcut_command::find_previous));
		expect(view->bar()->count_text() == QStringLiteral("2 of 61"), "the Previous key goes back");
		expect(view->bar()->query_editor()->hasFocus(), "the keyboard stays in the query while stepping");
		platform_key(window, QKeyCombination{ Qt::Key_Return }, QStringLiteral("\r"));
		expect(view->bar()->count_text() == QStringLiteral("3 of 61"), "Return in the query is Next");
		platform_key(window, QKeyCombination{ Qt::ShiftModifier, Qt::Key_Return }, QStringLiteral("\r"));
		platform_key(window, QKeyCombination{ Qt::ShiftModifier, Qt::Key_Return }, QStringLiteral("\r"));
		expect(view->bar()->count_text() == QStringLiteral("1 of 61"), "Shift+Return is Previous");
		expect(editor->text() == view->Text, "Return in the query breaks no line of the file");
		prior->trigger();
		settle();
		expect(view->bar()->count_text() == QStringLiteral("61 of 61") && view->bar()->status_text().contains(QStringLiteral("wrapped")), "Previous from the first wraps to the last and says so");
		expect(selected_text(*view) == "Count" && editor->first_visible_line() > 0U, "the last match is selected and scrolled into view");
		{
			// The match in front is never under the bar.
			const auto cell = editor->cell_rectangle(editor->model().point_of(static_cast<std::size_t>(editor->selected_bytes().first))).toAlignedRect();
			const auto at   = QRect{ editor->viewport()->mapTo(view->parts()->edit_page(), cell.topLeft()), cell.size() };
			expect(!view->bar()->geometry().intersects(at) && editor->viewport()->rect().contains(cell), "and it is in view, clear of the bar");
		}
		next->trigger();
		settle();
		expect(view->bar()->count_text() == QStringLiteral("1 of 61") && view->bar()->status_text().contains(QStringLiteral("wrapped")), "Next from the last wraps to the first");

		// Match Case narrows the count; Whole Word narrows it again.
		expect(view->bar()->toggle_option(qt::source_find_option::match_case), "Match Case toggles");
		settle();
		expect(view->find()->match_count() == 59U && view->bar()->count_text().endsWith(QStringLiteral("of 59")), "Match Case leaves the two capitalised ones out: " + view->bar()->count_text().toStdString());
		expect(view->bar()->toggle_option(qt::source_find_option::whole_word), "Whole Word toggles");
		settle();
		expect(view->find()->match_count() == 6U, "Whole Word leaves counter and count_matches out: " + std::to_string(view->find()->match_count()));
		expect(view->bar()->toggle_option(qt::source_find_option::whole_word) && view->bar()->toggle_option(qt::source_find_option::match_case), "both off again");
		settle();
		type_query(*view, QStringLiteral("no such words"));
		expect(view->find()->match_count() == 0U && view->bar()->status_text() == QStringLiteral("No results") && editor->find_marks() == 0U && !next->isEnabled(), "a query that finds nothing says No results and marks nothing");

		// From the caret: put elsewhere, Next goes to the match after it.
		type_query(*view, QStringLiteral("count"));
		const auto later = view->Text.find("return counter");
		editor->select_bytes(later, later);
		settle();
		next->trigger();
		settle();
		expect(editor->selected_bytes().first == later + 7U, "with the caret put elsewhere, Next is the first match after the caret");

		// Typing in the file while Find is open finds again; the count follows.
		editor->setFocus(Qt::OtherFocusReason);
		editor->select_bytes(0U, 0U);
		editor->apply(core::insert_text{ "// count\n" });
		settle();
		expect(view->find()->match_count() == 62U && editor->find_marks() == 62U, "a match typed into the file is found: " + std::to_string(view->find()->match_count()));
		editor->apply(core::undo_edit{ });
		settle();
		expect(view->find()->match_count() == 61U && editor->text() == view->Text, "and undone, it is gone");

		// Escape closes it, from the query and from the text.
		view->bar()->query_editor()->setFocus(Qt::OtherFocusReason);
		settle();
		platform_key(window, first_key(qt::shortcut_command::find_next));
		const auto held = editor->selected_bytes();
		platform_key(window, QKeyCombination{ Qt::Key_Escape });
		expect(!view->find()->shown() && view->bar()->isHidden() && editor->find_marks() == 0U && editor->find_mark_boxes().empty(), "Escape closes Find and takes every mark off the text");
		expect(editor->hasFocus(), "the keyboard is back in the file");
		expect(editor->selected_bytes() == held && selected_text(*view) == "Count", "on the match that was in front");
		// With the bar closed, the Next key finds the query kept.
		expect(next->isEnabled(), "the query is kept, so Next is still offered");
		platform_key(window, first_key(qt::shortcut_command::find_next));
		expect(view->find()->shown() && view->find()->match_count() == 61U && view->bar()->query() == "count", "the Next key with the bar closed shows it on the query kept");
		expect(editor->hasFocus() && editor->selected_bytes().first > held.first && view->bar()->count_text() == QStringLiteral("2 of 61"), "and goes on to the next match, the keyboard still in the file");
		const auto onward = editor->selected_bytes();
		platform_key(window, QKeyCombination{ Qt::Key_Escape });
		expect(!view->find()->shown() && editor->hasFocus() && editor->selected_bytes() == onward, "Escape in the text closes Find first and keeps the match selected");

		// A selection in one line seeds the query.
		const auto word = view->Text.find("values");
		editor->select_bytes(word, word + 6U);
		platform_key(window, first_key(qt::shortcut_command::find));
		expect(view->bar()->query() == "values" && view->find()->match_count() == 51U && view->find()->current_match() == 0U && editor->selected_bytes().first == word,
			   "Find with a word selected finds that word, the selection itself in front");
		expect(tests::cut_controls(*view->bar()).empty(), "every control of the bar is drawn whole");
		view->find()->close();
		std::cout << "find:pass\n";
	}

	/// Find and Replace: its key and the bar's chevron show the replace row;
	/// Replace and Replace All change the file through the editor's undo.
	void replace_goes_through_the_editors_undo()
	{
		const auto  view    = open_edit_view();
		auto&       window  = *view->Window;
		auto* const editor  = view->editor();
		auto* const replace = view->action("sourceReplaceAction");
		expect(replace->shortcuts() == qt::shortcut_keys(qt::shortcut_command::find_replace) && replace->isEnabled() && replace->text() == QStringLiteral("Find and Replace"), "View > Find > Find and Replace holds its key in the Edit view");
#if defined(Q_OS_MACOS)
		expect(qt::shortcut_keys(qt::shortcut_command::find_replace) == QList<QKeySequence>{ QKeySequence{ QStringLiteral("Ctrl+Alt+F") } }, "Option-Command-F on macOS");
#else
		expect(qt::shortcut_keys(qt::shortcut_command::find_replace) == QList<QKeySequence>{ QKeySequence{ QStringLiteral("Ctrl+H") } }, "Ctrl+H elsewhere");
#endif
		// The chevron of the Find bar.
		platform_key(window, first_key(qt::shortcut_command::find));
		auto* const bar = view->bar();
		expect(!bar->replacing() && !bar->replacement_editor()->isVisibleTo(&window), "Find alone shows no replace row");
		const auto plain = bar->height();
		bar->replace_toggle()->click();
		settle();
		expect(bar->replacing() && bar->replacement_editor()->isVisibleTo(&window) && bar->replace_button()->isVisibleTo(&window) && bar->replace_all_button()->isVisibleTo(&window), "the chevron adds the replacement, Replace and Replace All");
		expect(bar->height() > plain && bar->rect().contains(bar->replace_all_button()->geometry().translated(bar->replace_button()->parentWidget()->pos())), "the bar grows to hold the row");
		expect(bar->replace_button()->text() == QStringLiteral("Replace") && bar->replace_all_button()->text() == QStringLiteral("Replace All"), "worded Replace and Replace All");
		{
			// The replacement stands under the query: the same left edge.
			const auto query = bar->query_editor()->mapTo(bar, QPoint{ 0, 0 });
			const auto under = bar->replacement_editor()->mapTo(bar, QPoint{ 0, 0 });
			expect(query.x() == under.x() && under.y() > query.y(), "the replacement stands under the query");
		}
		expect(!bar->replace_button()->isEnabled() && !bar->replace_all_button()->isEnabled(), "with nothing found there is nothing to replace");
		bar->replace_toggle()->click();
		settle();
		expect(!bar->replacing() && bar->height() == plain, "the chevron takes the row away again");
		view->find()->close();

		// The key: the row, with the keyboard in the query while it is empty.
		platform_key(window, first_key(qt::shortcut_command::find_replace));
		expect(view->find()->shown() && bar->replacing() && bar->query_editor()->hasFocus(), "the Find and Replace key opens the bar with its replace row");
		expect(editor->text() == view->Text, "the key typed nothing into the file");
		type_query(*view, QStringLiteral("counter"));
		expect(view->find()->match_count() == 52U && bar->replace_button()->isEnabled() && bar->replace_all_button()->isEnabled(), "counter is found 52 times, and both can act");
		// Tab goes from the query to the replacement.
		platform_key(window, QKeyCombination{ Qt::Key_Tab }, QStringLiteral("\t"));
		expect(bar->replacement_editor()->hasFocus() && editor->text() == view->Text, "Tab goes from the query to the replacement, and types no tab into the file");
		bar->replacement_editor()->setPlainText(QStringLiteral("tally"));
		settle();
		save_render(*view, "replace");

		// Replace: the match in front, then the next is in front.
		const auto first = view->Text.find("counter");
		expect(editor->selected_bytes().first == first, "the first counter is in front");
		bar->replace_button()->click();
		settle();
		auto expected = view->Text;
		expected.replace(first, 7U, "tally");
		expect(editor->text() == expected, "Replace changes the match in front and nothing else");
		expect(view->find()->match_count() == 51U && view->find()->current_match() == 0U && selected_text(*view) == "counter" && editor->selected_bytes().first > first, "and the next match comes in front");
		expect(view->parts()->unsaved_edits(), "the Edit view knows the file is not saved");
		// Return in the replacement replaces too.
		platform_key(window, QKeyCombination{ Qt::Key_Return }, QStringLiteral("\r"));
		const auto second = expected.find("counter");
		expected.replace(second, 7U, "tally");
		expect(editor->text() == expected && view->find()->match_count() == 50U, "Return in the replacement replaces the match in front");
		// Each Replace is one step of the editor's undo.
		expect(editor->apply(core::undo_edit{ }), "undo");
		settle();
		expect(view->find()->match_count() == 51U, "one undo takes one Replace back, and Find finds it again");
		expect(editor->apply(core::undo_edit{ }) && editor->text() == view->Text && !view->parts()->unsaved_edits(), "a second undo restores the file byte for byte");
		settle();
		expect(!editor->model().can_undo() && view->find()->match_count() == 52U, "and nothing else was on the undo stack");

		// Replace All: every match, one step.
		bar->replace_all_button()->click();
		settle();
		auto all = view->Text;
		for (auto at = all.find("counter"); at != std::string::npos; at = all.find("counter", at)) {
			all.replace(at, 7U, "tally");
		}
		expect(editor->text() == all, "Replace All changes every match and nothing else");
		expect(view->find()->match_count() == 0U && bar->status_text() == QStringLiteral("Replaced 52 matches") && bar->count_text() == QStringLiteral("52 replaced"), "and says how many: " + bar->status_text().toStdString());
		expect(!bar->replace_button()->isEnabled() && !bar->replace_all_button()->isEnabled(), "with none left there is nothing to replace");
		// The undo key itself, with the keyboard in the file.
		editor->setFocus(Qt::OtherFocusReason);
		settle();
		platform_key(window, QKeySequence{ QKeySequence::Undo }[0]);
		expect(editor->text() == view->Text && !editor->model().can_undo(), "one Undo takes every replacement back");
		expect(view->find()->match_count() == 52U && editor->find_marks() == 52U, "and Find marks them again");
		expect(editor->apply(core::redo_edit{ }) && editor->text() == all, "Redo replaces them all again");
		editor->apply(core::undo_edit{ });
		settle();

		// Match Case and an empty replacement: the two capitalised ones are deleted.
		type_query(*view, QStringLiteral("Count"));
		expect(bar->toggle_option(qt::source_find_option::match_case), "Match Case on");
		settle();
		bar->replacement_editor()->setPlainText(QString{ });
		expect(view->find()->match_count() == 2U, "Count in that case is there twice");
		bar->replace_all_button()->click();
		settle();
		expect(editor->text().find("Count") == std::string::npos && editor->text().size() == view->Text.size() - 10U && bar->status_text() == QStringLiteral("Replaced 2 matches"), "an empty replacement deletes each match");
		editor->apply(core::undo_edit{ });
		settle();
		expect(editor->text() == view->Text, "and one undo brings them back");

		// Nothing is written: Save is the Edit view's own.
		expect(tests::cut_controls(*bar).empty(), "every control of the bar with its replace row is drawn whole");
		view->find()->close();
		std::cout << "replace:pass\n";
	}

	/// Whose Find the key is: the file's in the Edit view, the pane's over
	/// the comparison; and a file that cannot be edited is found in but not
	/// replaced in.
	void the_find_key_goes_to_the_page_in_front()
	{
		const auto  view    = open_edit_view();
		auto&       window  = *view->Window;
		auto* const find    = view->action("sourceFindAction");
		auto* const replace = view->action("sourceReplaceAction");
		auto* const picker  = window.review_view_picker();
		platform_key(window, first_key(qt::shortcut_command::find));
		type_query(*view, QStringLiteral("count"));
		expect(view->find()->shown() && view->find()->match_count() == 61U, "the Edit view's Find is open");

		// Two panes picked: the comparison stands, the file's Find closes with its view.
		picker->segment(qt::review_view::two_panes)->click();
		settle();
		expect(!view->parts()->edit_page()->isVisible() && !view->find()->shown() && view->editor()->find_marks() == 0U, "leaving the Edit view closes its Find");
		expect(!replace->isEnabled() && replace->toolTip().contains(QStringLiteral("Edit view")), "Find and Replace is the Edit view's alone, and says so elsewhere");
		platform_key(window, first_key(qt::shortcut_command::find_replace));
		expect(!view->find()->shown(), "its key does nothing over the comparison");
		platform_key(window, first_key(qt::shortcut_command::find));
		expect(!view->find()->shown(), "and the Find key is not the file's there");

		// Review reads the comparison: not the file's either.
		window.choose_modality(qt::review_modality::review);
		settle();
		platform_key(window, first_key(qt::shortcut_command::find));
		platform_key(window, first_key(qt::shortcut_command::find_replace));
		expect(!view->find()->shown() && !replace->isEnabled(), "in Review neither key reaches the Edit view's Find");

		// Back in the Edit view the key is the file's again, with its query kept.
		window.choose_modality(qt::review_modality::author);
		settle();
		picker->segment(qt::review_view::edit)->click();
		settle();
		expect(view->parts()->edit_page()->isVisibleTo(&window) && find->isEnabled() && replace->isEnabled(), "the Edit view stands again");
		platform_key(window, first_key(qt::shortcut_command::find));
		// The match left selected is what Find is asked for again.
		expect(view->find()->shown() && QString::fromStdString(view->bar()->query()).toLower() == QStringLiteral("count") && view->find()->match_count() == 61U, "and Find opens on the word selected");
		view->bar()->replace_toggle()->click();
		settle();
		expect(view->bar()->replacing(), "with its replace row");

		// With the keyboard in the drawer, the key is still the page's in front.
		view->find()->close();
		window.setFocus(Qt::OtherFocusReason);
		settle();
		platform_key(window, first_key(qt::shortcut_command::find));
		expect(view->find()->shown() && view->bar()->query_editor()->hasFocus(), "the key finds in the file whatever part of the window had the keyboard");
		view->find()->close();
		settle();
		std::cout << "routing:pass\n";
	}

	/// Find's bar as the Edit view narrows: every control inside it and whole.
	void the_bar_fits_a_narrow_editor()
	{
		const auto view = open_edit_view();
		platform_key(*view->Window, first_key(qt::shortcut_command::find_replace));
		type_query(*view, QStringLiteral("count"));
		view->bar()->replacement_editor()->setPlainText(QStringLiteral("total"));
		for (const auto width : { 1280, 1000, 860 }) {
			view->Window->resize(width, 700);
			settle();
			auto* const bar  = view->bar();
			auto* const page = view->parts()->edit_page();
			const auto  area = QRect{ view->editor()->viewport()->mapTo(page, QPoint{ 0, 0 }), view->editor()->viewport()->size() };
			expect(bar->isVisibleTo(view->Window.get()) && bar->geometry().left() >= page->rect().left() && bar->width() >= bar->minimumSizeHint().width(), "the bar keeps its least width at " + std::to_string(width));
			// Inside the text while the text is as wide as the bar's least
			// width; a narrower Edit view keeps every control at its least
			// width from the page's left edge, as a narrow pane's Find does.
			if (area.width() >= bar->minimumSizeHint().width() + 16) {
				expect(area.contains(bar->geometry()), "the bar stays inside the text at " + std::to_string(width));
			}
			for (auto* const control : bar->findChildren<QWidget*>()) {
				if (!control->isVisibleTo(bar)) {
					continue;
				}
				const auto box = QRect{ control->mapTo(bar, QPoint{ 0, 0 }), control->size() };
				expect(bar->rect().contains(box), "every control is inside the bar at " + std::to_string(width) + ": " + control->objectName().toStdString());
			}
			expect(tests::cut_controls(*bar).empty(), "and drawn whole");
		}
		std::cout << "narrow:pass\n";
	}
	/// Not a check: the Edit view holding a file of the caller's, drawn for an
	/// attended look's pictures (its gutter in a light and a dark theme, Find
	/// on \p aQuery, and the replace row) into `BPR_LOCAL_EDIT_FIND_RENDER_DIR`.
	/// [[BPR-2675]]. A stand-in classifier: `int`, `unsigned` and `return`
	/// are keywords and a run of digits is a number, by bytes of each line,
	/// as the host's classifier counts.
	[[nodiscard]] auto classify(const std::string& aText) -> application::shared_token_spans
	{
		auto spans = application::token_span_list{ };
		auto line  = std::uint32_t{ 0 };
		auto start = std::size_t{ 0 };
		while (start <= aText.size()) {
			const auto end     = std::min(aText.find('\n', start), aText.size());
			const auto content = std::string_view{ aText }.substr(start, end - start);
			for (std::size_t at = 0; at < content.size();) {
				const auto word = [&](const char aChar) { return std::isalnum(static_cast<unsigned char>(aChar)) != 0 || aChar == '_'; };
				if (!word(content[at])) {
					++at;
					continue;
				}
				auto stop = at;
				while (stop < content.size() && word(content[stop])) {
					++stop;
				}
				const auto token   = content.substr(at, stop - at);
				const auto keyword = token == "int" || token == "unsigned" || token == "return";
				const auto number  = std::ranges::all_of(token, [](const char aChar) { return std::isdigit(static_cast<unsigned char>(aChar)) != 0; });
				if (keyword || number) {
					spans.push_back({ .Line = line, .Column = static_cast<std::uint32_t>(at), .Length = static_cast<std::uint32_t>(stop - at), .Role = keyword ? core::appearance_role::syntax_keyword : core::appearance_role::syntax_number });
				}
				at = stop;
			}
			if (end == aText.size()) {
				break;
			}
			start = end + 1U;
			++line;
		}
		return std::make_shared<const application::token_span_list>(std::move(spans));
	}

	/// Whether line `aLine` is painted with a range of exactly [`aStart`,
	/// `aStart` + `aLength`) in `aColour`.
	[[nodiscard]] auto coloured(const qt::suggestion_editor& aEditor, const std::uint64_t aLine, const int aStart, const int aLength, const QColor& aColour) -> bool
	{
		const auto formats = aEditor.line_syntax(aLine);
		return std::ranges::any_of(formats, [&](const QTextLayout::FormatRange& aRange) {
			return aRange.start == aStart && aRange.length == aLength && aRange.format.hasProperty(QTextFormat::ForegroundBrush) && aRange.format.foreground().color() == aColour;
		});
	}

	/// Whether the row of `aLine` has a pixel drawn in `aColour`.
	[[nodiscard]] auto row_has_ink(qt::suggestion_editor& aEditor, const std::uint64_t aLine, const QColor& aColour) -> bool
	{
		settle();
		const auto image = aEditor.viewport()->grab().toImage();
		const auto ratio = aEditor.viewport()->devicePixelRatioF();
		const auto cell  = aEditor.cell_rectangle({ .Line = aLine, .Column = 0U });
		const auto top   = static_cast<int>(std::floor(cell.top() * ratio));
		const auto under = static_cast<int>(std::ceil(cell.bottom() * ratio));
		for (int y = std::max(0, top); y < std::min(image.height(), under); ++y) {
			for (int x = 0; x < image.width(); ++x) {
				if (distance(image.pixelColor(x, y), aColour) <= 40) {
					return true;
				}
			}
		}
		return false;
	}

	/// The owner, accepting BPR-2672: "any change to the file seems to break
	/// syntax highlighting for changed lines." Typed and replaced lines keep
	/// their colours, are classified again once typing pauses, and a stale
	/// classification is dropped; the find marks and the comparison's marks
	/// stand beside them.
	void edited_lines_keep_their_colours()
	{
		const auto  view   = open_edit_view();
		auto&       window = *view->Window;
		auto* const editor = view->editor();
		auto        asked  = std::vector<std::pair<std::string, std::string>>{ };
		window.set_local_syntax_dispatch([&asked](const std::string& aPath, const std::string& aDocument) { asked.emplace_back(aPath, aDocument); });
		const auto answer = [&](const std::string& aDocument) {
			window.adopt_local_syntax(aDocument, classify(aDocument));
			settle();
		};
		// Waits out the pause: the window asks once for the text it holds.
		const auto askedAfterPause = [&] {
			auto clock = QElapsedTimer{ };
			clock.start();
			const auto before = asked.size();
			while (asked.size() == before && clock.elapsed() < 3000) {
				QApplication::processEvents();
				QThread::msleep(5);
			}
			return asked.size() > before;
		};
		answer(view->Text);
		const auto keyword = view->Profile.color(core::appearance_role::syntax_keyword);
		const auto number  = view->Profile.color(core::appearance_role::syntax_number);
		expect(keyword != number && distance(keyword, editor->palette().text().color()) > 60, "the stand-in's keyword colour is told from the text's");
		// Line 6 is "\tint counter = 0;".
		constexpr auto line = std::uint64_t{ 6U };
		expect(coloured(*editor, line, 1, 3, keyword) && coloured(*editor, line, 15, 1, number), "the file as read is coloured");
		expect(row_has_ink(*editor, line, keyword), "and its keyword is painted in the keyword's colour");

		// Typed: "unsigned " before int, key by key.
		const auto at = view->Text.find("\tint counter") + 1U;
		editor->select_bytes(at, at);
		editor->setFocus(Qt::OtherFocusReason);
		settle();
		asked.clear();
		for (const auto letter : QStringLiteral("unsigned ")) {
			const auto key = letter == QLatin1Char{ ' ' } ? Qt::Key_Space : static_cast<Qt::Key>(Qt::Key_A + (letter.unicode() - u'a'));
			platform_key(window, QKeyCombination{ key }, QString{ letter });
		}
		auto typed = view->Text;
		typed.insert(at, "unsigned ");
		expect(editor->text() == typed, "the keys typed into the file, N too: a window command on a bare letter does not take it from the text");
		expect(coloured(*editor, line, 10, 3, keyword) && coloured(*editor, line, 24, 1, number), "at once, the typed line keeps its colours, moved along with its text");
		expect(coloured(*editor, 2U, 0, 3, keyword), "a line not edited keeps its own");
		expect(row_has_ink(*editor, line, keyword), "and the edited line is painted in them");
		expect(askedAfterPause() && asked.back() == std::pair{ view->Path, typed }, "once typing pauses, the edited text is asked to be classified");
		expect(asked.size() < 9U, "not once a key: the pause coalesces them");
		// A stale answer, for the file as read, is dropped.
		answer(view->Text);
		expect(coloured(*editor, line, 10, 3, keyword) && !coloured(*editor, line, 1, 8, keyword), "an answer for text no longer shown changes nothing");
		answer(typed);
		expect(coloured(*editor, line, 1, 8, keyword) && coloured(*editor, line, 10, 3, keyword) && coloured(*editor, line, 24, 1, number), "the answer for the text shown colours the edited line afresh");
		// Two edits without the event loop between them: one question.
		asked.clear();
		// At the end of line 6, so the step is not the typing's.
		const auto lineEnd = typed.find(";\n", at) + 1U;
		editor->select_bytes(lineEnd, lineEnd);
		expect(editor->apply(core::insert_text{ .Text = "1" }) && editor->apply(core::insert_text{ .Text = "2" }), "two edits at once");
		expect(askedAfterPause() && asked.size() == 1U && asked.back().second == editor->text(), "are asked about once, for the text after both");
		for (int step = 0; step < 4 && editor->text() != typed; ++step) {
			editor->apply(core::undo_edit{ });
		}
		expect(editor->text() == typed, "undo the two edits");
		expect(coloured(*editor, line, 1, 8, keyword), "a line undone to classified text has that classification's colours");
		for (int step = 0; step < 12 && editor->text() != view->Text; ++step) {
			editor->apply(core::undo_edit{ });
		}
		expect(editor->text() == view->Text, "undo the typing");
		settle();
		expect(coloured(*editor, line, 1, 3, keyword) && coloured(*editor, line, 15, 1, number), "and the line as read has its colours");

		// Replaced, with Find open and its marks shown.
		platform_key(window, first_key(qt::shortcut_command::find_replace));
		type_query(*view, QStringLiteral("counter"));
		view->bar()->replacement_editor()->setPlainText(QStringLiteral("tally"));
		settle();
		expect(editor->selected_bytes().first == view->Text.find("counter"), "the first counter, on line 6, is in front");
		asked.clear();
		view->bar()->replace_button()->click();
		settle();
		auto replaced = view->Text;
		replaced.replace(replaced.find("counter"), 7U, "tally");
		expect(editor->text() == replaced, "Replace changes line 6");
		expect(coloured(*editor, line, 1, 3, keyword) && coloured(*editor, line, 13, 1, number), "at once, the replaced line keeps its colours");
		expect(editor->find_marks() == 51U, "the find marks stand beside them");
		expect(askedAfterPause() && asked.back().second == replaced, "and the replaced text is asked about");
		answer(replaced);
		expect(coloured(*editor, line, 1, 3, keyword) && coloured(*editor, line, 13, 1, number), "its answer colours the replaced line");
		expect(editor->find_marks() == 51U, "and leaves the find marks");
		expect(row_has_ink(*editor, line, keyword), "both painted");
		// Replace All: every changed line keeps and regains its colours.
		view->bar()->replace_all_button()->click();
		settle();
		expect(coloured(*editor, 7U, 17, 1, number), "Replace All: a replaced line keeps its number's colour, moved");
		expect(askedAfterPause() && asked.back().second == editor->text(), "and the text is asked about");
		answer(editor->text());
		expect(coloured(*editor, 7U, 17, 1, number) && coloured(*editor, line, 1, 3, keyword), "and the answer colours it");
		view->find()->close();
		// The comparison's mark stays in its lane, and the edited line is dashed.
		editor->scroll_to_line(0U);
		settle();
		{
			auto* const gutter = editor->gutter_widget();
			const auto  image  = gutter->grab().toImage();
			const auto  ground = view->Profile.color(core::appearance_role::code_gutter_background);
			const auto  ratio  = gutter->devicePixelRatioF();
			const auto  device = [ratio](const qreal aLogical) { return static_cast<int>(std::lround(aLogical * ratio)); };
			const auto  row    = editor->line_height();
			const auto  added  = ink_in(image, QRect{ image.width() - device(5.0), device(2 * row) + 1, device(5.0), device(row) - 2 }, ground);
			expect(added.First >= 0 && near(added.Strongest, QColor{ 26, 127, 55 }, 40), "the comparison's added line keeps its bar");
			const auto edited = ink_in(image, QRect{ image.width() - device(5.0), device(static_cast<qreal>(line) * row) + 1, device(5.0), device(row) - 2 }, ground);
			expect(edited.First >= 0 && near(edited.Strongest, QColor{ 9, 105, 218 }, 40), "the edited line has its unsaved mark");
		}
		expect(coloured(*editor, line, 1, 3, keyword) && row_has_ink(*editor, line, keyword), "beside the coloured text");
		save_render(*view, "edited-colours");
		std::cout << "edited-colours:pass\n";
	}

	void render_look(const QString& aFile, const QString& aName, const QString& aQuery, const QString& aReplacement)
	{
		auto file = QFile{ aFile };
		expect(file.open(QIODevice::ReadOnly), "the look's file opens");
		const auto text = file.readAll().toStdString();
		{
			const auto view = open_edit_view(core::appearance_mode::light, text, aName.toStdString());
			save_render(*view, "look-gutter");
			platform_key(*view->Window, first_key(qt::shortcut_command::find));
			type_query(*view, aQuery);
			save_render(*view, "look-find");
			view->find()->close();
			platform_key(*view->Window, first_key(qt::shortcut_command::find_replace));
			type_query(*view, aQuery);
			view->bar()->replacement_editor()->setPlainText(aReplacement);
			save_render(*view, "look-replace");
		}
		QGuiApplication::styleHints()->setColorScheme(Qt::ColorScheme::Dark);
		const auto dark = open_edit_view(core::appearance_mode::dark, text, aName.toStdString());
		save_render(*dark, "look-gutter-dark");
	}
} // namespace

auto main(int argc, char** argv) -> int
{
	auto application = QApplication{ argc, argv };
	if (const auto arguments = QCoreApplication::arguments(); arguments.size() == 6 && arguments[1] == QStringLiteral("--render-look")) {
		render_look(arguments[2], arguments[3], arguments[4], arguments[5]);
		std::cout << "local-edit-find-look:rendered\n";
		return EXIT_SUCCESS;
	}
	the_gutter_numbers_every_line();
	the_gutter_follows_the_theme();
	find_counts_marks_and_steps();
	replace_goes_through_the_editors_undo();
	the_find_key_goes_to_the_page_in_front();
	the_bar_fits_a_narrow_editor();
	edited_lines_keep_their_colours();
	std::cout << "local-edit-find:pass\n";
	return EXIT_SUCCESS;
}
