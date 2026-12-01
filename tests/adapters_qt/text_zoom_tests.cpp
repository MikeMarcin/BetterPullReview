/// \file
/// \brief The text zoom scales every font a reading surface draws, and only
/// those.
///
/// \details Owner, 2026-11-30: "I want my zoom in controls to work with agent
/// tabs/side chats and reports tabs too... right now it seems that cmd= is
/// limited to code tabs". A reading surface's parts set their fonts in every
/// way Qt allows: inherited, emphasised from `font()` (which, under a zoomed
/// parent, carries the parent's size as the part's own), made smaller from
/// it, or handed whole as the code font. Each must follow every step of the
/// zoom, including a part made after a zoom and a surface first shown after
/// one, and return to the interface's own size at Actual Size, inheriting
/// again. What stands outside a surface never moves, and the window's real
/// reading surfaces are registered: the Agent tab's conversation and
/// question field.
///
/// [[BPR-2459]], owner on the look of 2026-12-01: "No author tour document
/// isn't affected". A part that reads in one place and is chrome in another
/// (the tour editor: the tour's tab, the drawer's route) stops being a
/// surface and starts again, and the tour's tab reads at the zoom.

#include "bpr/qt/agent_tab_view.hpp"
#include "bpr/qt/quiet_push_button.hpp"
#include "bpr/qt/review_tour_editor.hpp"
#include "bpr/qt/text_zoom.hpp"
#include "bpr/qt/workbench_window.hpp"

#include <QApplication>
#include <QFont>
#include <QLabel>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QVBoxLayout>
#include <QWidget>

#include <cmath>
#include <cstdlib>
#include <iostream>
#include <string>

namespace {
	using namespace bpr;

	void expect(const bool aCondition, const std::string& aMessage)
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

	[[nodiscard]] auto near(const qreal aOne, const qreal aOther) -> bool { return std::abs(aOne - aOther) < 0.02; }

	/// \brief A label emphasised from its own font, as most parts are made.
	[[nodiscard]] auto bold_label(QWidget& aParent, const QString& aText) -> QLabel*
	{
		auto* const label = new QLabel{ aText, &aParent };
		auto        bold  = label->font();
		bold.setBold(true);
		label->setFont(bold);
		aParent.layout()->addWidget(label);
		return label;
	}

	/// \brief A label made smaller from its own font, as captions are.
	[[nodiscard]] auto small_label(QWidget& aParent, const QString& aText) -> QLabel*
	{
		auto* const label = new QLabel{ aText, &aParent };
		auto        small = label->font();
		small.setPointSizeF(small.pointSizeF() * 0.86);
		label->setFont(small);
		aParent.layout()->addWidget(label);
		return label;
	}

	void test_every_part_follows_each_step()
	{
		auto        window  = QWidget{ };
		auto* const column  = new QVBoxLayout{ &window };
		auto* const outside = new QLabel{ QStringLiteral("A drawer's own tool"), &window };
		column->addWidget(outside);
		auto* const surface = new QWidget{ &window };
		column->addWidget(surface);
		new QVBoxLayout{ surface };
		qt::make_text_zoom_root(*surface);
		auto* const plain = new QLabel{ QStringLiteral("Inherited"), surface };
		surface->layout()->addWidget(plain);
		auto* const bold    = bold_label(*surface, QStringLiteral("Emphasised"));
		auto* const caption = small_label(*surface, QStringLiteral("Smaller"));
		window.show();
		settle();
		const auto native = QApplication::font().pointSizeF();
		expect(near(plain->font().pointSizeF(), native) && near(caption->font().pointSizeF(), native * 0.86), "at Actual Size everything keeps its own size");
		expect(qt::text_zoom_percent(window) == core::actual_text_zoom_percent && near(qt::text_zoom_factor(*plain), 1.0), "a window starts at Actual Size");

		expect(qt::set_text_zoom(window, 150U), "a new text zoom moves");
		expect(!qt::set_text_zoom(window, 150U), "the same text zoom again does not");
		settle();
		expect(near(plain->font().pointSizeF(), native * 1.5), "an inherited part follows the zoom");
		expect(near(bold->font().pointSizeF(), native * 1.5) && bold->font().bold(), "an emphasised part follows it and stays emphasised");
		expect(near(caption->font().pointSizeF(), native * 0.86 * 1.5), "a smaller part keeps its proportion");
		expect(near(outside->font().pointSizeF(), native), "a part outside the reading surface keeps the interface's size");
		expect(near(qt::text_zoom_factor(*caption), 1.5) && !qt::text_zoom_root_of(*outside), "the factor is the surface's and nothing outside it has one");

		// Made at 150%: copies of the zoomed font carry its size as their own.
		auto* const later      = bold_label(*surface, QStringLiteral("Made after the zoom"));
		auto* const laterSmall = small_label(*surface, QStringLiteral("Smaller, made after"));
		settle();
		expect(near(later->font().pointSizeF(), native * 1.5) && near(laterSmall->font().pointSizeF(), native * 0.86 * 1.5), "a part made after the zoom is made at it");
		auto code = QFont{ QStringLiteral("Menlo") };
		code.setPointSizeF(12.0);
		expect(near(qt::at_text_zoom(code, *later).pointSizeF(), 18.0) && near(qt::at_text_zoom(code, *outside).pointSizeF(), 12.0), "a font handed whole is scaled inside the surface only");

		expect(qt::set_text_zoom(window, 200U), "twice the size");
		settle();
		for (const auto* const part : { plain, bold, later }) {
			expect(near(part->font().pointSizeF(), native * 2.0), "every part is at twice the size: " + part->text().toStdString());
		}
		expect(near(caption->font().pointSizeF(), native * 0.86 * 2.0) && near(laterSmall->font().pointSizeF(), native * 0.86 * 2.0), "the smaller parts are at twice their own size, whenever they were made");

		expect(qt::set_text_zoom(window, 67U), "two thirds");
		settle();
		expect(near(bold->font().pointSizeF(), native * 0.67) && near(laterSmall->font().pointSizeF(), native * 0.86 * 0.67), "Zoom Out reaches every part too");

		expect(qt::set_text_zoom(window, core::actual_text_zoom_percent), "Actual Size");
		settle();
		for (const auto* const part : { plain, bold, later }) {
			expect(near(part->font().pointSizeF(), native), "every part is back at the interface's size: " + part->text().toStdString());
		}
		expect(near(caption->font().pointSizeF(), native * 0.86) && near(laterSmall->font().pointSizeF(), native * 0.86), "the smaller parts are back at their own size");
		expect(!surface->testAttribute(Qt::WA_SetFont), "at Actual Size the surface inherits the interface's font again");
	}

	void test_a_surface_shown_after_a_zoom_takes_it()
	{
		auto window = QWidget{ };
		new QVBoxLayout{ &window };
		window.show();
		settle();
		expect(qt::set_text_zoom(window, 125U), "the window is zoomed before the surface exists");
		auto* const surface = new QWidget{ &window };
		new QVBoxLayout{ surface };
		qt::make_text_zoom_root(*surface);
		auto* const words = bold_label(*surface, QStringLiteral("A side chat opened later"));
		window.layout()->addWidget(surface);
		surface->show();
		settle();
		expect(near(words->font().pointSizeF(), QApplication::font().pointSizeF() * 1.25), "a reading surface shown after a zoom shows at it");
	}

	void test_the_agent_tab_reads_at_the_zoom()
	{
		auto window = qt::workbench_window{ };
		window.resize(1400, 900);
		window.show();
		window.open_agent_question();
		settle();
		auto* const tab = window.agent_tab();
		expect(tab != nullptr, "the window has an Agent tab");
		auto* const field = tab->question_editor();
		expect(field != nullptr && qt::text_zoom_root_of(*field) != nullptr, "the Agent tab's question field is a reading surface");
		const auto* const transcript = tab->findChild<QScrollArea*>(QStringLiteral("agentConversationScroll"));
		expect(transcript != nullptr && qt::text_zoom_root_of(*transcript) == transcript, "the Agent tab's conversation is a reading surface");
		const auto before = field->font().pointSizeF();
		qt::set_text_zoom(window, 200U);
		settle();
		expect(near(field->font().pointSizeF(), before * 2.0), "the question field is at twice the size");
		window.adopt_text_zoom(core::ui_font_settings{ .ZoomPercent = 150U });
		settle();
		expect(qt::text_zoom_percent(window) == 150U && near(field->font().pointSizeF(), before * 1.5), "the window adopts the accepted record's zoom");
		field->setFocus(Qt::OtherFocusReason);
		settle();
		expect(window.zoom_target() == core::zoom_target::text || !window.isActiveWindow(), "with the keyboard in the question field the commands scale the text");
	}

	void test_a_part_stops_and_starts_being_a_surface()
	{
		auto window = QWidget{ };
		new QVBoxLayout{ &window };
		auto* const part = new QWidget{ &window };
		new QVBoxLayout{ part };
		window.layout()->addWidget(part);
		auto* const words = bold_label(*part, QStringLiteral("The tour's stop"));
		window.show();
		settle();
		const auto native = QApplication::font().pointSizeF();
		expect(qt::set_text_zoom(window, 150U), "the window is zoomed");
		settle();
		expect(near(words->font().pointSizeF(), native) && qt::text_zoom_root_of(*words) == nullptr, "a part that is not a surface keeps the interface's size");

		// Made a surface where it stands: it takes the window's zoom at once.
		qt::make_text_zoom_root(*part);
		expect(near(words->font().pointSizeF(), native * 1.5) && near(qt::text_zoom_factor(*words), 1.5), "a part made a surface in a zoomed window is drawn at the zoom at once");
		auto* const later = bold_label(*part, QStringLiteral("Made while a surface"));
		expect(qt::set_text_zoom(window, 200U), "twice the size");
		settle();
		expect(near(words->font().pointSizeF(), native * 2.0) && near(later->font().pointSizeF(), native * 2.0), "it follows the zoom while it is one");

		// No longer a surface: back at the interface's size, and a zoom no
		// longer reaches it.
		qt::end_text_zoom_root(*part);
		settle();
		expect(near(words->font().pointSizeF(), native) && near(later->font().pointSizeF(), native) && qt::text_zoom_root_of(*words) == nullptr && near(qt::text_zoom_factor(*words), 1.0),
			   "a part that stops being a surface is at the interface's size");
		expect(!part->testAttribute(Qt::WA_SetFont), "and inherits the interface's font again");
		expect(qt::set_text_zoom(window, 125U), "the zoom moves on");
		part->hide();
		part->show();
		settle();
		expect(near(words->font().pointSizeF(), native), "neither a zoom nor a show reaches a part that is not a surface");

		// A surface again: at the zoom in effect, once.
		qt::make_text_zoom_root(*part);
		settle();
		expect(near(words->font().pointSizeF(), native * 1.25) && part->findChildren<QObject*>(QStringLiteral("textZoomFollower"), Qt::FindDirectChildrenOnly).size() == 1,
			   "a surface again takes the zoom in effect, with one follower");
	}

	void test_the_tour_tab_reads_at_the_zoom()
	{
		auto window = QWidget{ };
		new QVBoxLayout{ &window };
		auto* const editor = new qt::review_tour_editor{ &window };
		window.layout()->addWidget(editor);
		window.resize(900, 700);
		window.show();
		settle();
		// A window stands the editor in its drawer: the route.
		editor->set_mode(qt::tour_editor_mode::route);
		expect(qt::set_text_zoom(window, 200U), "the window is at twice the size");
		settle();
		auto* const title  = editor->document_title();
		const auto  native = title->font().pointSizeF();
		expect(qt::text_zoom_root_of(*editor) == nullptr, "the drawer's route is chrome, not a reading surface");

		editor->set_mode(qt::tour_editor_mode::document);
		settle();
		expect(qt::text_zoom_root_of(*title) == editor && near(title->font().pointSizeF(), native * 2.0), "the tour's tab reads at the window's zoom, its title included");
		expect(near(qt::text_zoom_factor(*editor->head_card()), 2.0), "the head card reads at it too");
		// A native push button keeps the platform's bezel and the interface's
		// size; a quiet one paints its own face and zooms.
		for (auto* const button : editor->findChildren<QPushButton*>()) {
			if (!button->isFlat() && dynamic_cast<qt::quiet_push_button*>(button) == nullptr && !button->text().isEmpty()) {
				expect(near(button->font().pointSizeF(), QApplication::font(button).pointSizeF()) && qt::text_zoom_root_of(*button) == nullptr,
					   "a native button keeps the interface's size: " + button->text().toStdString());
			}
		}
		auto* const later = new QPushButton{ QStringLiteral("Made later"), editor->head_card() };
		editor->head_card()->layout()->addWidget(later);
		later->show();
		settle();
		expect(near(later->font().pointSizeF(), QApplication::font(later).pointSizeF()) && qt::text_zoom_root_of(*later) == nullptr,
			   "a native button made after the zoom keeps the interface's size too");
		qt::set_text_zoom(window, 150U);
		settle();
		expect(near(title->font().pointSizeF(), native * 1.5), "it follows each step");

		editor->set_mode(qt::tour_editor_mode::route);
		settle();
		expect(qt::text_zoom_root_of(*editor) == nullptr && near(title->font().pointSizeF(), native), "back in the drawer the route is at the interface's size");
	}
} // namespace

int main(int argc, char** argv)
{
	QApplication application{ argc, argv };
	test_every_part_follows_each_step();
	test_a_surface_shown_after_a_zoom_takes_it();
	test_the_agent_tab_reads_at_the_zoom();
	test_a_part_stops_and_starts_being_a_surface();
	test_the_tour_tab_reads_at_the_zoom();
	std::cout << "text-zoom:pass\n";
	return EXIT_SUCCESS;
}
