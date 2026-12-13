/// \file
/// \brief [[BPR-1088]]. Proves Comments › Labels (Reviews & queue › Comment
/// labels until [[BPR-1597]]) as the owner
/// accepted it (BPR-1079 selected design, Settings; RFC-BPR-0049 R20, R28;
/// RFC-BPR-0048's remembered authoring preference): the label helper, off by
/// default and following only what is published (since [[BPR-1565]] it sends
/// the Review feedback guidance with a workshop request and no longer touches
/// the comment editor); the Overview's
/// starting count; the Overview chips, ticked and put in order; the Mark
/// colours link; a Reset scoped to this section; what a load left out of the
/// stored chips; and every row following the published record, so a refused
/// or failed save reverts.

#include "bpr/qt/appearance_profile.hpp"
#include "bpr/qt/appearance_settings_panel.hpp"
#include "bpr/qt/colour_role_list.hpp"
#include "bpr/qt/feedback_label_controls.hpp"
#include "bpr/qt/feedback_label_marks.hpp"
#include "bpr/qt/feedback_label_settings.hpp"
#include "bpr/qt/info_glyph.hpp"
#include "bpr/qt/quiet_tool_button.hpp"
#include "bpr/qt/review_draft_editor.hpp"
#include "bpr/qt/settings_window.hpp"
#include "bpr/qt/workbench_window.hpp"
#include "bpr/qt/writing_hooks_panel.hpp"

#include <QAccessible>
#include <QApplication>
#include <QCheckBox>
#include <QFontMetrics>
#include <QFrame>
#include <QImage>
#include <QKeyEvent>
#include <QLabel>
#include <QLayout>
#include <QLineEdit>
#include <QListWidget>
#include <QPalette>
#include <QPoint>
#include <QRect>
#include <QScrollArea>
#include <QStatusBar>
#include <QStyle>
#include <QToolButton>

#include <algorithm>
#include <array>
#include <cstdlib>
#include <iostream>
#include <set>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {
	using namespace bpr;

	auto expect(const bool aCondition, const std::string_view aMessage) -> void
	{
		if (!aCondition) {
			std::cerr << "FAILED: " << aMessage << '\n';
			std::exit(EXIT_FAILURE);
		}
	}

	void settle()
	{
		for (auto round = 0; round < 4; ++round) {
			QApplication::processEvents();
		}
	}

	void save_render(QWidget& aWidget, const char* const aName)
	{
		const auto folder = qEnvironmentVariable("BPR_FEEDBACK_RENDER_DIR");
		if (!folder.isEmpty()) {
			static_cast<void>(aWidget.grab().save(folder + QLatin1Char{ '/' } + QString::fromLatin1(aName) + QStringLiteral(".png")));
		}
	}

	auto columns_of(std::initializer_list<core::feedback_label> aLabels) -> core::feedback_label_columns
	{
		const auto labels = std::vector<core::feedback_label>(aLabels);
		const auto made   = core::make_feedback_label_columns(labels);
		expect(made.has_value(), "the test's own label columns are a selection");
		return *made;
	}

	/// \brief A window whose dispatched records are kept, and a way to publish one.
	struct fixture
	{
		qt::workbench_window                                Window;
		std::vector<application::review_behaviour_settings> Records;

		fixture()
		{
			Window.set_behaviour_dispatch([this](const application::review_behaviour_settings& aSettings) { Records.push_back(aSettings); });
		}

		void publish(const application::review_behaviour_settings& aSettings)
		{
			auto projection      = application::workbench_projection{ };
			projection.Behaviour = aSettings;
			Window.publish(projection);
			settle();
		}

		auto find(const char* const aName) -> QToolButton* { return Window.findChild<QToolButton*>(QString::fromLatin1(aName)); }
	};

	/// \brief The rows, in the owner's order, with their words and defaults.
	void test_the_section_offers_every_row_with_safe_defaults()
	{
		fixture     f;
		auto* const page    = f.Window.settings()->page_widget(qt::settings_page::comments);
		auto* const helper  = f.Window.label_helper_switch();
		auto* const marks   = f.find("feedbackMarksLetters");
		auto* const open    = f.find("overviewCountsOpen");
		auto* const all     = f.find("overviewCountsAll");
		auto* const link    = f.Window.mark_colours_link();
		auto* const chips   = f.Window.label_columns_editor();
		auto* const reset   = f.find("resetCommentLabels");
		auto* const info    = dynamic_cast<qt::info_glyph*>(f.Window.findChild<QToolButton*>(QStringLiteral("labelHelperInfo")));
		auto* const heading = f.Window.findChild<QLabel*>(QStringLiteral("resetCommentLabelsHeading"));
		expect(helper != nullptr && marks != nullptr && open != nullptr && all != nullptr && link != nullptr && chips != nullptr && reset != nullptr && info != nullptr && heading != nullptr,
			   "Comment labels holds Label marks, Overview counts, Mark colours and Overview chips; Comment workshop the helper");
		for (QWidget* const widget : std::array<QWidget*, 6>{ helper, marks, open, link, chips, reset }) {
			expect(page->isAncestorOf(widget), "every row is on Comments");
		}
		expect(heading->text() == QStringLiteral("Labels"), "[[BPR-1597]] on the Comments page the section is named Labels");
		// [[BPR-1089]]. Open carries the round open state mark the Overview
		// draws beside its own Open; All carries none.
		expect(!open->icon().isNull() && open->toolButtonStyle() == Qt::ToolButtonTextBesideIcon && open->text() == QStringLiteral("Open") && all->icon().isNull(),
			   "Overview counts: Open shows the round open mark beside its word");
		const auto top = [page](const QWidget* aWidget) { return aWidget->mapTo(page, QPoint{ 0, 0 }).y(); };
		f.Window.settings()->resize(1'100, 900);
		f.Window.settings()->present(qt::settings_page::comments);
		settle();
		// [[BPR-1568]] v002. The helper left Comment labels for its own group,
		// Comment workshop, below it (negative control: no row of Comment
		// labels is the helper any more, and no row there is named for it).
		auto* const workshop = f.Window.findChild<QLabel*>(QStringLiteral("resetCommentWorkshopHeading"));
		auto* const guidance = f.Window.workshop_guidance_link();
		expect(workshop != nullptr && workshop->text() == QStringLiteral("Comment workshop") && guidance != nullptr && page->isAncestorOf(guidance),
			   "Comments has a Comment workshop group with the guidance link");
		expect(top(marks) < top(open) && top(open) < top(link) && top(link) < top(chips) && top(chips) < top(workshop) && top(workshop) < top(helper) && top(helper) < top(guidance),
			   "in order: Label marks, Overview counts, Mark colours, Overview chips; then Comment workshop: Feedback guidance, Guidance text");
		const auto label = [&f](const char* const aName) { return f.Window.findChild<QLabel*>(QString::fromLatin1(aName)); };
		expect(label("labelHelperLabel")->text() == QStringLiteral("Feedback guidance") && label("workshopGuidanceLabel")->text() == QStringLiteral("Guidance text")
				   && label("overviewCountsLabel")->text() == QStringLiteral("Overview counts")
				   && label("markColoursLabel")->text() == QStringLiteral("Mark colours") && label("labelColumnsLabel")->text() == QStringLiteral("Overview chips"),
			   "the row names are the design's");
		for (const auto* const each : page->findChildren<QLabel*>()) {
			expect(!each->text().contains(QStringLiteral("Label helper")), "no row is named Label helper any more");
		}
		expect(info->consequence() == QStringLiteral("The Review feedback guidance tells the agent how comment labels and decorations work. On: each comment workshop request carries it. Off, the default: requests go without it. Labels count either way."),
			   "the switch's info glyph says what it sends");
		expect(helper->text() == QStringLiteral("Send with comment workshop requests") && helper->accessibleDescription() == info->consequence()
				   && (helper->focusPolicy() & Qt::TabFocus) != 0,
			   "the switch says what it does, is described like its glyph, and Tab reaches it");
		// The button draws "&&" as one "&"; a single "&" would draw as a
		// mnemonic underline ("Agents _context", v002's first render).
		expect(guidance->text() == QStringLiteral("Agents › Review feedback ›") && guidance->accessibleName() == QStringLiteral("Guidance text: Agents, Review feedback"),
			   "Guidance text names where the guidance lives, with its ampersand drawn");
		expect(!helper->isChecked(), "the helper is off by default");
		expect(open->isChecked() && !all->isChecked(), "Overview counts start on Open");
		expect(link->text() == QStringLiteral("Appearance › Colours ›") && link->toolTip() == QStringLiteral("Opens Appearance with the filter set to Label"), "Mark colours is the design's link");
		expect(reset->toolTip() == QStringLiteral("Reset comment labels") && reset->accessibleName() == QStringLiteral("Reset comment labels"), "the section's Reset says what it resets");
		expect(chips->count() == 13 && chips->columns() == core::feedback_label_columns{ } && chips->separator_item()->isHidden(), "no chip is ticked and the rule is hidden");
		for (std::size_t index = 0U; index < core::feedback_label_count; ++index) {
			const auto  each = static_cast<core::feedback_label>(index);
			auto* const row  = chips->item_of(each);
			expect(row != nullptr && chips->row(row) == static_cast<int>(index + 1U) && row->text() == qt::feedback_label_text(each) && row->checkState() == Qt::Unchecked && !row->icon().isNull(),
				   "each of the twelve labels is a row in catalog order with its mark");
		}
		expect(chips->verticalScrollBarPolicy() == Qt::ScrollBarAlwaysOff && chips->height() >= chips->sizeHint().height(), "the list is as tall as its rows, so it never scrolls inside the page");
		expect(f.Records.empty(), "showing the section dispatches nothing");
		save_render(*page, "comment-labels-default");
	}

	/// \brief The switch asks the host and shows only what is published.
	void test_the_helper_switch_follows_the_published_record()
	{
		fixture f;
		f.publish({ });
		auto* const helper = f.Window.label_helper_switch();
		helper->click();
		expect(!f.Records.empty() && f.Records.back().LabelHelper == application::review_label_helper::on, "turning the switch on dispatches the whole record with the helper on");
		auto expected        = application::review_behaviour_settings{ };
		expected.LabelHelper = application::review_label_helper::on;
		expect(f.Records.back() == expected, "and nothing else changed in it");
		f.publish(f.Records.back());
		expect(helper->isChecked() && f.Window.behaviour().LabelHelper == application::review_label_helper::on, "the published choice is the window's");
		f.publish({ });
		expect(!helper->isChecked() && f.Window.behaviour().LabelHelper == application::review_label_helper::off, "published off turns it off again, so every window of the profile follows");

		// Another window of the same profile is handed the same publication.
		fixture other;
		other.publish(expected);
		expect(other.Window.label_helper_switch()->isChecked(), "a second window follows the same published record");
	}

	/// \brief A refused or failed save is answered by the held record, which the
	/// rows then show again.
	void test_every_row_reverts_to_the_published_record()
	{
		fixture f;
		auto    held        = application::review_behaviour_settings{ };
		held.LabelColumns   = columns_of({ core::feedback_label::issue });
		held.CommentsFilter = application::review_comments_filter::unread;
		f.publish(held);
		f.Window.label_helper_switch()->click();
		f.find("overviewCountsAll")->click();
		f.Window.label_columns_editor()->item_of(core::feedback_label::question)->setCheckState(Qt::Checked);
		settle();
		expect(f.Records.size() == 3U && f.Records.back().LabelHelper == application::review_label_helper::on && f.Records.back().OverviewCounts == application::review_overview_counts::all
				   && f.Records.back().LabelColumns == columns_of({ core::feedback_label::issue, core::feedback_label::question }),
			   "three gestures dispatch three records, each building on the last");
		expect(f.Records.back().CommentsFilter == application::review_comments_filter::unread, "the Comments drawer's own filter is carried untouched");
		f.publish(held);
		expect(!f.Window.label_helper_switch()->isChecked() && f.find("overviewCountsOpen")->isChecked() && f.Window.label_columns_editor()->columns() == held.LabelColumns
				   && f.Window.label_columns_editor()->item_of(core::feedback_label::question)->checkState() == Qt::Unchecked,
			   "the held record, republished after a refusal or a failed write, puts every row back");
	}

	/// \brief Ticking, ordering and unticking the Overview chips.
	void test_the_overview_chips_are_ticked_and_ordered()
	{
		fixture     f;
		auto* const chips = f.Window.label_columns_editor();
		f.publish({ });
		chips->item_of(core::feedback_label::note)->setCheckState(Qt::Checked);
		settle();
		chips->item_of(core::feedback_label::note)->setCheckState(Qt::Unchecked);
		settle();
		expect(f.Records.size() == 2U && f.Records[0].LabelColumns == columns_of({ core::feedback_label::note }) && f.Records[1].LabelColumns == core::feedback_label_columns{ },
			   "unticking before the first tick is answered is still sent, though it equals the published record");
		f.publish({ });
		f.Records.clear();
		chips->item_of(core::feedback_label::issue)->setCheckState(Qt::Checked);
		chips->item_of(core::feedback_label::question)->setCheckState(Qt::Checked);
		settle();
		expect(f.Records.size() == 2U && f.Records[0].LabelColumns == columns_of({ core::feedback_label::issue })
				   && f.Records[1].LabelColumns == columns_of({ core::feedback_label::issue, core::feedback_label::question }),
			   "a ticked label joins the end of the chips");
		f.publish(f.Records.back());
		expect(chips->item(0) == chips->item_of(core::feedback_label::issue) && chips->item(1) == chips->item_of(core::feedback_label::question)
				   && chips->item(2) == chips->separator_item() && !chips->separator_item()->isHidden() && chips->item(3) == chips->item_of(core::feedback_label::praise),
			   "ticked rows come first in order, then the rule, then the rest in catalog order");
		f.Window.settings()->resize(1'100, 900);
		f.Window.settings()->present(qt::settings_page::comments);
		settle();
		save_render(*f.Window.settings()->page_widget(qt::settings_page::comments), "comment-labels-two-chips");
		chips->setFocus();
		chips->setCurrentItem(chips->item_of(core::feedback_label::issue));
		auto altDown = QKeyEvent{ QEvent::KeyPress, Qt::Key_Down, Qt::AltModifier };
		QApplication::sendEvent(chips, &altDown);
		settle();
		expect(f.Records.back().LabelColumns == columns_of({ core::feedback_label::question, core::feedback_label::issue }), "Alt+Down moves the current chip one place later");
		expect(chips->currentItem() == chips->item_of(core::feedback_label::issue) && chips->item(1) == chips->item_of(core::feedback_label::issue), "the moved row stays current, in its new place");
		auto altUp = QKeyEvent{ QEvent::KeyPress, Qt::Key_Up, Qt::AltModifier };
		QApplication::sendEvent(chips, &altUp);
		settle();
		expect(f.Records.back().LabelColumns == columns_of({ core::feedback_label::issue, core::feedback_label::question }), "Alt+Up moves it back");
		const auto before = f.Records.size();
		QApplication::sendEvent(chips, &altUp);
		settle();
		expect(f.Records.size() == before, "the first chip cannot move earlier, and nothing is dispatched");
		chips->setCurrentItem(chips->item_of(core::feedback_label::praise));
		QApplication::sendEvent(chips, &altUp);
		settle();
		expect(f.Records.size() == before, "an unticked row has no place to move to");
		chips->item_of(core::feedback_label::issue)->setCheckState(Qt::Unchecked);
		settle();
		expect(f.Records.back().LabelColumns == columns_of({ core::feedback_label::question }), "unticking removes a chip and keeps the others' order");

		// All twelve, in an order of the reviewer's own.
		auto all   = application::review_behaviour_settings{ };
		auto order = std::array<core::feedback_label, core::feedback_label_count>{ };
		for (std::size_t index = 0U; index < order.size(); ++index) {
			order[index] = static_cast<core::feedback_label>((index * 7U + 2U) % core::feedback_label_count);
		}
		all.LabelColumns = *core::make_feedback_label_columns(order);
		f.publish(all);
		expect(chips->columns() == all.LabelColumns && chips->separator_item()->isHidden(), "all twelve show in the published order, with no rule under them");
		for (std::size_t index = 0U; index < order.size(); ++index) {
			expect(chips->item(static_cast<int>(index)) == chips->item_of(order[index]), "each ticked row in its place");
		}
		expect(chips->row_tooltip(*chips->item_of(order[0])).startsWith(qt::feedback_label_description(order[0]))
				   && chips->row_tooltip(*chips->item_of(order[0])).endsWith(qt::feedback_label_columns_editor::reorder_hint()),
			   "a ticked row's tooltip is its description and how to reorder it");
		expect(qt::feedback_label_columns_editor::reorder_hint().startsWith(QStringLiteral("Drag to reorder (")), "the design's reorder words");
		auto repeated                   = all;
		repeated.LabelColumns.Labels[1] = repeated.LabelColumns.Labels[0];
		f.publish(repeated);
		expect(chips->columns() == all.LabelColumns, "a record naming a label twice is never shown");
	}

	/// \brief Reset returns this section only to its defaults.
	void test_reset_covers_this_section_only()
	{
		fixture f;
		auto    chosen        = application::review_behaviour_settings{ };
		chosen.OpenModality   = application::review_open_modality::review;
		chosen.CommentsFilter = application::review_comments_filter::unresolved;
		chosen.DrawerControls = application::review_drawer_controls::shown;
		chosen.FeedbackMarks  = application::review_feedback_marks::letters;
		chosen.LabelHelper    = application::review_label_helper::on;
		chosen.OverviewCounts = application::review_overview_counts::all;
		chosen.LabelColumns   = columns_of({ core::feedback_label::todo, core::feedback_label::issue });
		f.publish(chosen);
		f.find("resetCommentLabels")->click();
		auto expected           = chosen;
		expected.FeedbackMarks  = application::review_feedback_marks::icons;
		expected.OverviewCounts = application::review_overview_counts::open;
		expected.LabelColumns   = { };
		expect(!f.Records.empty() && f.Records.back() == expected && f.Records.back().LabelHelper == application::review_label_helper::on,
			   "Reset dispatches the label defaults and keeps every other preference, the drawer filter and (BPR-1568) the helper included");
		// [[BPR-1568]]. Comment workshop's own Reset turns the helper off and nothing else.
		f.Records.clear();
		f.find("resetCommentWorkshop")->click();
		auto workshopExpected        = chosen;
		workshopExpected.LabelHelper = application::review_label_helper::off;
		expect(!f.Records.empty() && f.Records.back() == workshopExpected, "Comment workshop's Reset turns the feedback guidance off and changes nothing else");
		expect(f.find("resetCommentWorkshop")->toolTip() == QStringLiteral("Reset comment workshop"), "and says what it resets");
		f.Records.clear();
		f.find("resetReadingBehaviour")->click();
		expect(!f.Records.empty() && f.Records.back().LabelColumns == chosen.LabelColumns && f.Records.back().LabelHelper == chosen.LabelHelper
				   && f.Records.back().OverviewCounts == chosen.OverviewCounts,
			   "another group's Reset leaves the label preferences alone");
	}

	/// \brief What a load left out of the stored chips is said, with how to
	/// save a clean list, until the reviewer's edit.
	void test_a_recovered_list_is_explained()
	{
		fixture f;
		auto    loaded              = application::review_behaviour_settings{ };
		loaded.LabelColumns         = columns_of({ core::feedback_label::issue, core::feedback_label::note });
		loaded.LabelColumnsRecovery = application::review_label_columns_recovery{ .Unknown = 1U, .Repeated = 2U };
		f.publish(loaded);
		auto* const notice = f.Window.label_columns_recovery();
		expect(notice != nullptr && !notice->isHidden(), "the Overview chips row says what was left out");
		expect(notice->text() == QStringLiteral("Some saved chips were left out: 1 unknown label and 2 repeats. The rest keep their order. Change a chip or Reset to save this list."),
			   "how many, and how to save a clean list");
		expect(f.Window.label_columns_editor()->columns() == loaded.LabelColumns, "the valid chips show in their saved order");
		f.Window.label_columns_editor()->item_of(core::feedback_label::praise)->setCheckState(Qt::Checked);
		settle();
		expect(!f.Records.empty() && !f.Records.back().LabelColumnsRecovery.has_value(), "an edit asks for preferences only, carrying no load report");
		f.publish(f.Records.back());
		expect(notice->isHidden(), "once saved, the notice is gone");
		expect(qt::feedback_label_columns_recovery_text(2U, 0U) == QStringLiteral("Some saved chips were left out: 2 unknown labels. The rest keep their order. Change a chip or Reset to save this list.")
				   && qt::feedback_label_columns_recovery_text(0U, 1U).contains(QStringLiteral(": 1 repeat.")),
			   "the counts read naturally alone");
	}

	/// \brief Mark colours opens Appearance filtered to the label tints.
	void test_mark_colours_opens_the_label_tints()
	{
		fixture f;
		f.Window.settings()->present(qt::settings_page::comments);
		settle();
		f.Window.mark_colours_link()->click();
		settle();
		auto* const colours = f.Window.appearance_settings()->colours();
		expect(f.Window.settings()->current_page() == qt::settings_page::appearance, "Appearance opens");
		expect(colours->filter_field()->text() == QStringLiteral("label"), "with its colour filter set to label");
		auto listed = colours->listed_roles();
		auto tints  = std::vector<core::appearance_role>{ };
		for (std::size_t index = 0U; index < core::feedback_label_count; ++index) {
			tints.push_back(qt::feedback_label_appearance_role(static_cast<core::feedback_label>(index)));
		}
		std::ranges::sort(listed);
		std::ranges::sort(tints);
		expect(listed == tints, "listing exactly the twelve label tints");
	}

	/// \brief [[BPR-1566]]. Comment labels opens with a sentence and About
	/// Conventional Comments. The link names the page to the window's
	/// application dispatch and nothing else: no preference is dispatched, the
	/// section's Reset leaves it alone, a page that did not open says so under
	/// it, and the window's label menus are bound by the same dispatch.
	void test_about_conventional_comments_names_the_page()
	{
		fixture f;
		f.Window.settings()->resize(1'100, 900);
		f.Window.settings()->present(qt::settings_page::comments);
		settle();
		auto* const page    = f.Window.settings()->page_widget(qt::settings_page::comments);
		auto* const caption = f.Window.conventional_comments_caption();
		auto* const link    = f.Window.conventional_comments_link();
		auto* const status  = f.Window.conventional_comments_status();
		auto* const heading = f.Window.findChild<QLabel*>(QStringLiteral("resetCommentLabelsHeading"));
		auto* const editor  = f.Window.review_editor()->label_controls();
		expect(caption != nullptr && link != nullptr && status != nullptr && page->isAncestorOf(link), "Comment labels has the Conventional Comments line");
		expect(!link->isVisibleTo(page) && !caption->isVisibleTo(page) && !editor->reference_offered(), "unbound, neither Settings nor the composer's menu offers it");

		auto asked  = std::vector<core::reference_page>{ };
		auto answer = core::markdown_link_result::opened;
		f.Window.set_reference_page_dispatch([&](const core::reference_page aPage) {
			asked.push_back(aPage);
			return answer;
		});
		settle();
		expect(link->isVisibleTo(page) && caption->isVisibleTo(page) && status->isHidden(), "bound, the line shows and says nothing about an outcome yet");
		expect(caption->text() == QStringLiteral("These labels follow a widely used format for review comments.") && link->text() == QStringLiteral("About Conventional Comments"),
			   "the sentence and the link are the design's");
		expect(link->accessibleName() == QStringLiteral("About Conventional Comments")
				   && link->accessibleDescription() == QStringLiteral("Where the comment labels come from and how to use them. Opens conventionalcomments.org in your browser.")
				   && link->toolTip().contains(QStringLiteral("conventionalcomments.org")) && (link->focusPolicy() & Qt::TabFocus) != 0,
			   "the link says where it goes, for the eye and assistive technology, and Tab reaches it");
		expect(link->palette().color(QPalette::ButtonText) == qt::readable_link_colour(link->palette()), "it is drawn as a link");
		const auto top = [page](const QWidget* aWidget) { return aWidget->mapTo(page, QPoint{ 0, 0 }).y(); };
		expect(top(heading) < top(link) && top(link) < top(f.find("feedbackMarksIcons")), "it sits under the heading, above Label marks");
		save_render(*page, "comment-labels-conventional-comments");
		// Review renders in the built-in Light and Dark palettes, applied to
		// the window as the composition applies a profile; Settings follows.
		if (!qEnvironmentVariable("BPR_FEEDBACK_RENDER_DIR").isEmpty()) {
			const auto original = f.Window.palette();
			for (const auto& [mode, name] : { std::pair{ core::appearance_mode::light, "settings-about-light" }, std::pair{ core::appearance_mode::dark, "settings-about-dark" } }) {
				auto profile = qt::appearance_profile{ };
				static_cast<void>(profile.select_mode(mode));
				f.Window.setPalette(profile.derive(original));
				settle();
				expect(link->palette().color(QPalette::ButtonText) == qt::readable_link_colour(link->parentWidget()->palette())
						   && f.Window.mark_colours_link()->palette().color(QPalette::ButtonText) == link->palette().color(QPalette::ButtonText),
					   "both links follow the palette's link colour, readable on its ground");
				expect(qt::contrast_ratio(qt::to_appearance_color(link->palette().color(QPalette::ButtonText)), qt::to_appearance_color(link->parentWidget()->palette().color(QPalette::Window))) >= 4.5,
					   "the link reads at 4.5:1 or better on the Settings ground");
				save_render(*f.Window.settings(), name);
			}
			f.Window.setPalette(original);
			settle();
		}

		// The keyboard: Space on the focused link.
		const auto records = f.Records.size();
		f.Window.settings()->activateWindow();
		link->setFocus(Qt::TabFocusReason);
		auto press = QKeyEvent{ QEvent::KeyPress, Qt::Key_Space, Qt::NoModifier, QStringLiteral(" ") };
		QApplication::sendEvent(link, &press);
		auto release = QKeyEvent{ QEvent::KeyRelease, Qt::Key_Space, Qt::NoModifier, QStringLiteral(" ") };
		QApplication::sendEvent(link, &release);
		settle();
		expect(asked == std::vector<core::reference_page>{ core::reference_page::conventional_comments }, "Space on the link names the Conventional Comments page, once");
		expect(f.Records.size() == records, "and dispatches no preference");
		expect(status->isHidden() && f.Window.statusBar()->currentMessage() == QStringLiteral("Opened conventionalcomments.org in your browser."), "an open says so in the window's status bar only");

		answer = core::markdown_link_result::failed;
		link->click();
		settle();
		expect(!status->isHidden() && status->text() == QStringLiteral("The browser could not open conventionalcomments.org.") && status->accessibleName() == status->text(),
			   "a browser that declines is said under the link, where Settings shows it");
		answer = core::markdown_link_result::unavailable;
		link->click();
		settle();
		expect(status->text() == QStringLiteral("This window has no browser to open conventionalcomments.org with."), "no browser is said too");
		answer = core::markdown_link_result::refused;
		link->click();
		settle();
		expect(status->text() == QStringLiteral("conventionalcomments.org cannot be opened safely from here."), "and a refusal");
		answer = core::markdown_link_result::opened;
		link->click();
		settle();
		expect(status->isHidden() && asked.size() == 5U, "an open afterwards clears it");

		f.find("resetCommentLabels")->click();
		settle();
		expect(link->isVisibleTo(page) && asked.size() == 5U, "the section's Reset neither hides the link nor asks for the page");

		// The composer's label menu in this window goes through the same dispatch.
		expect(editor->reference_offered(), "the window binds the composer's label menu");
		editor->open_reference(core::reference_page::conventional_comments);
		expect(asked.size() == 6U && asked.back() == core::reference_page::conventional_comments && status->isHidden()
				   && f.Window.statusBar()->currentMessage() == QStringLiteral("Opened conventionalcomments.org in your browser."),
			   "the composer's request reaches the window's dispatch and is said in the status bar");

		f.Window.set_reference_page_dispatch({ });
		settle();
		expect(!link->isVisibleTo(page) && !editor->reference_offered(), "unbinding takes both away");
	}

	/// \brief [[BPR-1568]] v002. Guidance text opens Agents with the
	/// Review feedback hook chosen, whose line says whether it is sent and
	/// where that is decided; the switch is keyboard-operable.
	void test_the_comment_workshop_group()
	{
		fixture f;
		f.publish({ });
		f.Window.settings()->resize(1'100, 900);
		f.Window.settings()->present(qt::settings_page::comments);
		settle();
		auto* const helper = f.Window.label_helper_switch();
		helper->setFocus(Qt::TabFocusReason);
		auto press = QKeyEvent{ QEvent::KeyPress, Qt::Key_Space, Qt::NoModifier, QStringLiteral(" ") };
		QApplication::sendEvent(helper, &press);
		auto release = QKeyEvent{ QEvent::KeyRelease, Qt::Key_Space, Qt::NoModifier, QStringLiteral(" ") };
		QApplication::sendEvent(helper, &release);
		settle();
		auto on        = application::review_behaviour_settings{ };
		on.LabelHelper = application::review_label_helper::on;
		expect(!f.Records.empty() && f.Records.back() == on, "Space on the switch asks for the whole record with only the helper on");
		f.publish(on);
		expect(helper->isChecked(), "and it shows what is published");

		f.Window.workshop_guidance_link()->click();
		settle();
		auto* const hooks = f.Window.writing_hooks();
		auto* const scope = hooks->findChild<QLabel*>(QStringLiteral("writingHookScope"));
		// [[BPR-2179]]: the system prompts are in Settings › Prompts.
		expect(f.Window.settings()->current_page() == qt::settings_page::prompts && hooks->selected_hook() == core::writing_hook::feedback,
			   "Guidance text opens Prompts on the Review feedback hook");
		expect(scope->isVisibleTo(hooks) && scope->text() == QStringLiteral("On. Sent with each comment workshop request: Comments › Comment workshop."),
			   "whose line says it is sent and where that is decided");
		// [[BPR-1959]]. The separately adopted Review skill page keeps its
		// copy-before-reset choice; it is not the feedback prompt's switch.
		auto* const feedbackPage = scope->parentWidget();
		auto* const keepCopy     = hooks->findChild<QCheckBox*>(QStringLiteral("reviewSkillKeepCopy"));
		expect(keepCopy != nullptr && !feedbackPage->isAncestorOf(keepCopy) && !keepCopy->isVisibleTo(hooks),
			   "the separate Review skill page keeps its hidden copy-before-reset choice");
		expect(feedbackPage->findChildren<QCheckBox*>().isEmpty(), "the feedback hook page has no switch of its own");
		save_render(*hooks, "writing-hooks-pointer-on");
		f.publish({ });
		expect(scope->text() == QStringLiteral("Off. Not sent with comment workshop requests; turn it on in Comments › Comment workshop."), "and when it is not");

		// Review renders of the two Settings pages in the built-in Light and
		// Dark palettes, the switch on, applied as the composition does.
		if (!qEnvironmentVariable("BPR_FEEDBACK_RENDER_DIR").isEmpty()) {
			f.publish(on);
			const auto original = f.Window.palette();
			for (const auto& [mode, name] : { std::pair{ core::appearance_mode::light, "light" }, std::pair{ core::appearance_mode::dark, "dark" } }) {
				auto profile = qt::appearance_profile{ };
				static_cast<void>(profile.select_mode(mode));
				f.Window.setPalette(profile.derive(original));
				f.Window.settings()->present(qt::settings_page::comments);
				auto* const page   = f.Window.settings()->page_widget(qt::settings_page::comments);
				auto* const scroll = f.Window.settings()->findChild<QScrollArea*>();
				if (scroll != nullptr) {
					scroll->ensureWidgetVisible(f.Window.workshop_guidance_link(), 0, 120);
				}
				settle();
				expect(page != nullptr && qt::contrast_ratio(qt::to_appearance_color(f.Window.workshop_guidance_link()->palette().color(QPalette::ButtonText)), qt::to_appearance_color(page->palette().color(QPalette::Window))) >= 4.5,
					   "the guidance link reads at 4.5:1 or better");
				save_render(*f.Window.settings(), (std::string{ "page-comments-" } + name).c_str());
				f.Window.settings()->present(qt::settings_page::review);
				settle();
				save_render(*f.Window.settings(), (std::string{ "page-review-" } + name).c_str());
				f.Window.settings()->present(qt::settings_page::home_and_queue);
				settle();
				save_render(*f.Window.settings(), (std::string{ "page-home-queue-" } + name).c_str());
				f.Window.settings()->present(qt::settings_page::comments);
				settle();
				f.Window.workshop_guidance_link()->click();
				settle();
				save_render(*f.Window.settings(), (std::string{ "workshop-hooks-" } + name).c_str());
			}
			f.Window.setPalette(original);
			f.publish({ });
		}
	}

	/// \brief RFC-BPR-0087: the composed Settings choices share Overview's chip,
	/// while Qt keeps exclusive choice, keyboard activation and disabled behavior.
	void test_settings_choices_share_the_overview_treatment()
	{
		fixture f;
		f.publish({ });
		f.Window.settings()->resize(1'100, 900);
		f.Window.settings()->present(qt::settings_page::review);
		settle();
		auto* const selected = f.find("openModalityOverview");
		auto* const other    = f.find("openModalityReview");
		auto* const reset    = f.find("resetOpening");
		expect(selected != nullptr && other != nullptr && reset != nullptr, "the real Review page supplies the choice and its Reset");
		for (auto* const button : { selected, other, reset, f.find("feedbackMarksIcons"), f.find("overviewCountsOpen"), f.find("appearanceTabWidth4") }) {
			expect(dynamic_cast<qt::quiet_tool_button*>(button) != nullptr, "Review, Comments and Appearance opt in to the shared component");
		}
		const auto imageOf = [](QToolButton& aButton) {
			auto image = QImage{ aButton.size() * 2, QImage::Format_ARGB32_Premultiplied };
			image.setDevicePixelRatio(2.0);
			image.fill(aButton.palette().color(QPalette::Window));
			aButton.render(&image, QPoint{ }, QRegion{ }, QWidget::DrawChildren);
			return image;
		};
		const auto at       = [](const QImage& aImage, const int aX, const int aY) { return aImage.pixelColor(aX * 2, aY * 2); };
		const auto contrast = [](const QColor& aA, const QColor& aB) { return qt::contrast_ratio(qt::to_appearance_color(aA), qt::to_appearance_color(aB)); };
		const auto original = f.Window.palette();
		for (const auto mode : { core::appearance_mode::light, core::appearance_mode::dark, core::appearance_mode::high_contrast_light, core::appearance_mode::high_contrast_dark }) {
			auto profile = qt::appearance_profile{ };
			static_cast<void>(profile.select_mode(mode));
			const auto name = std::string{ "shared-buttons-review-" } + std::string{ core::stable_name(profile.variant()) };
			f.Window.setPalette(profile.derive(original));
			f.Window.settings()->present(qt::settings_page::review);
			f.publish({ });
			selected->clearFocus();
			other->clearFocus();
			selected->setAttribute(Qt::WA_UnderMouse, false);
			other->setAttribute(Qt::WA_UnderMouse, false);
			settle();
			const auto ground = selected->palette().color(QPalette::Window);
			const auto chosen = imageOf(*selected);
			const auto bare   = imageOf(*other);
			expect(selected->isChecked() && !other->isChecked(), "the published default selects Overview only");
			expect(contrast(at(chosen, 0, selected->height() / 2), ground) >= 3.0, "the selected choice has the reference's visible border in every theme");
			expect(contrast(at(chosen, 3, selected->height() / 2), ground) > 1.0 && contrast(at(chosen, 3, selected->height() / 2), ground) <= 1.35,
				   "its fill stays a quiet tint");
			expect(at(bare, 0, other->height() / 2) == ground && at(bare, 3, other->height() / 2) == ground, "the other choice is bare");
			// [[BPR-2302]]. Reset sits on its card's header strip, the
			// raised `Light` ground, and its border is read against that.
			const auto strip  = reset->palette().color(QPalette::Light);
			auto       raised = QImage{ reset->size() * 2, QImage::Format_ARGB32_Premultiplied };
			raised.setDevicePixelRatio(2.0);
			raised.fill(strip);
			reset->render(&raised, QPoint{ }, QRegion{ }, QWidget::DrawChildren);
			expect(contrast(at(raised, 0, reset->height() / 2), strip) >= 3.0, "Reset is a quiet raised action even though it is not checkable");
			other->setAttribute(Qt::WA_UnderMouse, true);
			const auto hovered = imageOf(*other);
			expect(at(hovered, 3, other->height() / 2) != ground, "an enabled hover has feedback");
			save_render(*f.Window.settings(), (name + "-hover").c_str());
			other->setDown(true);
			expect(at(imageOf(*other), 3, other->height() / 2) != at(hovered, 3, other->height() / 2), "press feedback differs from hover");
			save_render(*f.Window.settings(), (name + "-pressed").c_str());
			other->setDown(false);
			other->setAttribute(Qt::WA_UnderMouse, false);
			f.Window.settings()->activateWindow();
			other->setFocus(Qt::TabFocusReason);
			settle();
			expect(other->hasFocus() && contrast(at(imageOf(*other), 2, other->height() / 2), ground) >= 3.0, "Tab focus is visible on the unselected choice");
			save_render(*f.Window.settings(), (name + "-focus").c_str());
			const auto before  = f.Records.size();
			auto       press   = QKeyEvent{ QEvent::KeyPress, Qt::Key_Space, Qt::NoModifier };
			auto       release = QKeyEvent{ QEvent::KeyRelease, Qt::Key_Space, Qt::NoModifier };
			QApplication::sendEvent(other, &press);
			QApplication::sendEvent(other, &release);
			settle();
			expect(f.Records.size() == before + 1U && f.Records.back().OpenModality == application::review_open_modality::review
					   && other->isChecked() && !selected->isChecked(),
				   "Space selects Review exclusively and dispatches once");
			other->clearFocus();
			const auto enabled = imageOf(*other);
			other->setEnabled(false);
			other->click();
			expect(f.Records.size() == before + 1U && imageOf(*other) != enabled, "disabled choices change their rendering and cannot dispatch");
			save_render(*f.Window.settings(), (name + "-disabled").c_str());
			other->setAttribute(Qt::WA_UnderMouse, true);
			const auto disabledHover = imageOf(*other);
			other->setAttribute(Qt::WA_UnderMouse, false);
			expect(imageOf(*other) == disabledHover, "disabled choices ignore hover feedback");
			other->setEnabled(true);
			f.publish({ });
			save_render(*f.Window.settings(), name.c_str());
			f.Window.settings()->present(qt::settings_page::comments);
			settle();
			save_render(*f.Window.settings(), (std::string{ "shared-buttons-comments-" } + std::string{ core::stable_name(profile.variant()) }).c_str());
		}
		f.Window.setPalette(original);
	}

	/// \brief At Settings' minimum size the list fits and drops the descriptions.
	void test_the_section_fits_at_the_minimum_size()
	{
		fixture f;
		f.Window.settings()->resize(760, 560);
		f.Window.settings()->present(qt::settings_page::comments);
		settle();
		auto* const page  = f.Window.settings()->page_widget(qt::settings_page::comments);
		auto* const chips = f.Window.label_columns_editor();
		const auto  box   = QRect{ chips->mapTo(page, QPoint{ 0, 0 }), chips->size() };
		expect(box.left() >= 0 && box.right() <= page->width() && chips->width() >= chips->minimumSizeHint().width(), "the chips list fits the page at 760 by 560");
		save_render(*page, "comment-labels-narrow");
		f.Window.settings()->resize(1'100, 900);
		settle();
		expect(chips->descriptions_shown() == (chips->width() >= qt::feedback_label_columns_editor::description_width), "descriptions show only where the list is wide enough");
		// Each row's phrase is the design's short one, whole beside its ID at
		// the narrowest width that shows it (grip, check and mark take 70 px).
		const auto metrics = QFontMetrics{ chips->font() };
		auto       phrases = std::set<QString>{ };
		for (std::size_t index = 0U; index < core::feedback_label_count; ++index) {
			const auto label  = static_cast<core::feedback_label>(index);
			const auto phrase = qt::feedback_label_phrase(label);
			phrases.insert(phrase);
			expect(!phrase.isEmpty() && phrase != qt::feedback_label_description(label)
					   && 70 + metrics.horizontalAdvance(qt::feedback_label_text(label)) + 12 + metrics.horizontalAdvance(phrase) + 6 <= qt::feedback_label_columns_editor::description_width,
				   "each label's row phrase is short and fits whole beside its ID");
		}
		expect(phrases.size() == core::feedback_label_count, "the twelve phrases differ");
	}

	/// \brief [[BPR-2302]]. A Review or Comments section: its page, Reset
	/// and title.
	struct settings_section
	{
		qt::settings_page Page;
		const char*       Reset;
		const char*       Title;
	};

	constexpr auto review_and_comments_sections = std::array{
		settings_section{ qt::settings_page::review, "resetOpening", "Opening" },
		settings_section{ qt::settings_page::review, "resetReadingBehaviour", "Reading" },
		settings_section{ qt::settings_page::review, "resetFinishReview", "Finishing a review" },
		settings_section{ qt::settings_page::review, "resetLayout", "Layout" },
		settings_section{ qt::settings_page::comments, "resetCommentLabels", "Labels" },
		settings_section{ qt::settings_page::comments, "resetCommentWorkshop", "Comment workshop" },
		settings_section{ qt::settings_page::comments, "resetDescriptionsAndComments", "Descriptions and comments" },
	};

	/// \brief [[BPR-2302]]. The owner, 2026-11-19: "the review settings page
	/// has these things that look like they are section headers but they
	/// don't look like section headers", "Actually it looks like comments
	/// has this too", and "take the section header style from the appearance
	/// menu and port it to those two menus". Every Review and Comments
	/// section is the card Appearance draws: the same frame, the same raised
	/// header strip and margins, the same semibold title announced as a
	/// heading, and its Reset in the header. Negative controls: a row's name
	/// stays an ordinary label, and no other bold label on either page poses
	/// as a heading outside a card's header.
	void test_review_and_comments_sections_wear_the_appearance_header()
	{
		fixture     f;
		auto* const settings = f.Window.settings();
		settings->resize(1'100, 900);
		settings->present(qt::settings_page::appearance);
		settle();
		auto* const appearanceCard   = f.Window.findChild<QFrame*>(QStringLiteral("appearanceThemeCard"));
		auto* const appearanceHeader = f.Window.findChild<QWidget*>(QStringLiteral("appearanceThemeCardHeader"));
		auto* const appearanceTitle  = f.Window.findChild<QLabel*>(QStringLiteral("appearanceThemeCardTitle"));
		expect(appearanceCard != nullptr && appearanceHeader != nullptr && appearanceTitle != nullptr, "Appearance's Theme card is the reference");
		const auto headingRole = [](QLabel* const aTitle) {
			auto* const accessible = QAccessible::queryAccessibleInterface(aTitle);
			return accessible != nullptr && accessible->role() == QAccessible::Heading && accessible->text(QAccessible::Name) == aTitle->text();
		};
		expect(headingRole(appearanceTitle), "Appearance's section title is announced as a heading, by its words");
		for (const auto& section : review_and_comments_sections) {
			const auto  reset  = QString::fromLatin1(section.Reset);
			auto* const page   = settings->page_widget(section.Page);
			auto* const card   = f.Window.findChild<QFrame*>(reset + QStringLiteral("Card"));
			auto* const header = f.Window.findChild<QWidget*>(reset + QStringLiteral("CardHeader"));
			auto* const title  = f.Window.findChild<QLabel*>(reset + QStringLiteral("Heading"));
			auto* const button = f.find(section.Reset);
			const auto  named  = std::string{ section.Title };
			expect(card != nullptr && header != nullptr && title != nullptr && button != nullptr && page->isAncestorOf(card),
				   named + ": the section is a card on its page");
			expect(title->text() == QString::fromLatin1(section.Title) && card->accessibleName() == title->text(), named + ": the card is named for its title");
			expect(card->frameShape() == appearanceCard->frameShape() && card->frameShadow() == appearanceCard->frameShadow(), named + ": the card's frame is Appearance's");
			expect(title->parentWidget() == header && button->parentWidget() == header && header->parentWidget() == card,
				   named + ": the title and its Reset sit in the card's header");
			expect(header->autoFillBackground() && header->backgroundRole() == appearanceHeader->backgroundRole()
					   && header->layout()->contentsMargins() == appearanceHeader->layout()->contentsMargins(),
				   named + ": the header strip is Appearance's, ground and margins");
			expect(title->font().weight() == appearanceTitle->font().weight() && title->font().pointSizeF() == appearanceTitle->font().pointSizeF()
					   && title->font().family() == appearanceTitle->font().family(),
				   named + ": the title's face is Appearance's");
			expect(headingRole(title), named + ": the title is announced as a heading");
		}
		for (const auto page : { qt::settings_page::review, qt::settings_page::comments }) {
			for (auto* const label : settings->page_widget(page)->findChildren<QLabel*>()) {
				// The page's own title is the one heading above the cards.
				if (label->font().weight() >= QFont::DemiBold && !label->text().isEmpty() && label->objectName() != QStringLiteral("settingsPageTitle")) {
					expect(label->parentWidget() != nullptr && label->parentWidget()->objectName().endsWith(QStringLiteral("CardHeader")),
						   "no bold label poses as a heading outside a card's header: " + label->objectName().toStdString());
				}
			}
		}
		auto* const rowName = f.Window.findChild<QLabel*>(QStringLiteral("markReadLabel"));
		expect(rowName != nullptr && rowName->font().weight() < QFont::DemiBold && !headingRole(rowName), "a row's name is an ordinary label, not a heading");
	}

	/// \brief [[BPR-2302]]. `--section-headers-render FOLDER` saves every
	/// Settings page in Light and Dark, so Review's and Comments' sections can
	/// be set beside Appearance's and the other pages' headings.
	void render_section_headers(const QString& aFolder)
	{
		fixture     f;
		auto* const settings = f.Window.settings();
		settings->resize(980, 900);
		const auto original = f.Window.palette();
		const auto ratio    = QString::number(settings->devicePixelRatioF(), 'f', 1);
		for (const auto& [mode, scheme] : { std::pair{ core::appearance_mode::light, "light" }, std::pair{ core::appearance_mode::dark, "dark" } }) {
			auto profile = qt::appearance_profile{ };
			static_cast<void>(profile.select_mode(mode));
			f.Window.setPalette(profile.derive(original));
			for (auto index = std::size_t{ 0U }; index < qt::settings_page_count; ++index) {
				const auto page = static_cast<qt::settings_page>(index);
				const auto name = qt::settings_page_title(page).toLower().remove(QLatin1Char{ ' ' }).remove(QLatin1Char{ '&' });
				settings->present(page);
				settle();
				expect(settings->grab().save(QStringLiteral("%1/%2-%3-%4x.png").arg(aFolder, name, QString::fromLatin1(scheme), ratio)), "the render saves");
			}
		}
		f.Window.setPalette(original);
	}
} // namespace

auto main(int argc, char** argv) -> int
{
	QApplication application{ argc, argv };
	if (argc > 2 && std::string_view{ argv[1] } == "--section-headers-render") {
		render_section_headers(QString::fromLocal8Bit(argv[2]));
		std::cout << "feedback-label-settings:rendered\n";
		return EXIT_SUCCESS;
	}
	test_the_section_offers_every_row_with_safe_defaults();
	test_the_helper_switch_follows_the_published_record();
	test_every_row_reverts_to_the_published_record();
	test_the_overview_chips_are_ticked_and_ordered();
	test_reset_covers_this_section_only();
	test_a_recovered_list_is_explained();
	test_mark_colours_opens_the_label_tints();
	test_the_section_fits_at_the_minimum_size();
	test_about_conventional_comments_names_the_page();
	test_the_comment_workshop_group();
	test_settings_choices_share_the_overview_treatment();
	test_review_and_comments_sections_wear_the_appearance_header();
	std::cout << "feedback-label-settings-tests:pass qt=" << qVersion() << " platform=" << QApplication::platformName().toStdString()
			  << " style=" << QApplication::style()->name().toStdString() << " dpr=" << application.devicePixelRatio() << '\n';
	return EXIT_SUCCESS;
}
