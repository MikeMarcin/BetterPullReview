/// \file
/// \brief [[BPR-2179]] (docs/design/prompts-settings-v4/SPEC.md): Settings ›
/// Prompts. Surfaces above the Prompt library; selection outlines every
/// placement; drag, Add to, Option-Up and Delete edit the surfaces and the
/// core refuses what a surface cannot take; New prompt, Duplicate, Reset to
/// default and Delete; conditions with All or Any and their kinds; the system
/// prompts in the library, never placed or duplicated; every change saves;
/// the page scrolls in a short window and the library keeps its height.
///
/// [[BPR-2220]] (owner, 2026-11-16): a prompt is always selected while the
/// library shows one, and its editor is hidden only while it shows none;
/// New prompt and Restore built-ins sit on the filter's row.
///
/// With `BPR_PROMPT_RENDER_ROOT` set, the page is saved there as PNGs.

#include "../support/present_while_editing.hpp"
#include "../support/wait_for_state.hpp"
#include "bpr/application/agent_launch.hpp"
#include "bpr/application/writing_hooks.hpp"
#include "bpr/core/agent_run_policy.hpp"
#include "bpr/core/prompt_features.hpp"
#include "bpr/core/prompt_request.hpp"
#include "bpr/core/prompt_surfaces.hpp"
#include "bpr/core/prompt_text_revision.hpp"
#include "bpr/qt/agent_setup_settings.hpp"
#include "bpr/qt/flow_prompt_editor.hpp"
#include "bpr/qt/prompt_words.hpp"
#include "bpr/qt/prompts_page.hpp"
#include "bpr/qt/skill_completer.hpp"

#include <QAbstractItemView>
#include <QAccessible>
#include <QAccessibleEvent>
#include <QApplication>
#include <QComboBox>
#include <QDir>
#include <QFrame>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QLocale>
#include <QMenu>
#include <QMimeData>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QSyntaxHighlighter>
#include <QTextBlock>
#include <QTextLayout>
#include <QTimer>
#include <QToolButton>

#include <algorithm>
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstdlib>
#include <iostream>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace {
	using namespace bpr;

	int failures = 0;

	void expect(const bool aCondition, const std::string_view aMessage)
	{
		if (!aCondition) {
			std::cerr << "FAILED: " << aMessage << '\n';
			++failures;
		}
	}

	// [[BPR-2150]], AC18. Listen to the same Qt announcement events
	// assistive technology receives. Projection replays must be quiet.
	QStringList heard;
	void        hear_prompt_change(QAccessibleEvent* const aEvent)
	{
		if (aEvent != nullptr && aEvent->type() == QAccessible::Announcement && aEvent->object() != nullptr
			&& aEvent->object()->objectName() == QStringLiteral("promptsStatus")) {
			heard.push_back(static_cast<const QAccessibleAnnouncementEvent*>(aEvent)->message());
		}
	}

	void settle()
	{
		for (int pass = 0; pass < 4; ++pass) {
			QApplication::processEvents();
			// Rows a rebuild retired go now, so a lookup finds the new ones.
			QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
		}
	}

	/// A host in miniature: a store with the revision rule, each save's
	/// outcome heard first and the store read back on the next turn, as the
	/// host does; identities minted here.
	struct harness
	{
		QScrollArea                                                                    Scroll;
		qt::prompts_page*                                                              Page  = nullptr;
		qt::flow_prompt_editor*                                                        Hooks = nullptr;
		std::vector<std::pair<std::vector<core::prompt_macro>, core::prompt_surfaces>> Saves;
		std::vector<std::uint64_t>                                                     From;
		core::prompt_macro_differences                                                 Stored;
		std::uint64_t                                                                  Revision = 0U;
		bool                                                                           Refuse   = false;
		int                                                                            Minted   = 0;

		[[nodiscard]] auto projection(const std::optional<core::prompt_save_outcome> aWrite = std::nullopt) const -> application::prompt_macro_projection
		{
			auto read      = application::prompt_macro_projection{ .Set = core::merge_prompt_macros(core::shipped_prompt_macros(), Stored), .Revision = Revision, .Readable = true, .Loaded = true };
			read.LastWrite = aWrite;
			return read;
		}

		harness()
		{
			Page  = new qt::prompts_page;
			Hooks = new qt::flow_prompt_editor{ Page };

			Page->adopt_flow_editor(Hooks);
			Page->set_identity_source([this] { return "own.minted-" + std::to_string(++Minted); });
			Page->set_save_dispatch([this](core::prompt_save_request aRequest) {
				From.push_back(aRequest.From);
				auto outcome = core::prompt_save_outcome::stored;
				if (Refuse) {
					outcome = core::prompt_save_outcome::failed;
				} else if (aRequest.From != Revision) {
					outcome = core::prompt_save_outcome::stale;
				} else {
					Stored         = aRequest.Differences;
					Revision       = aRequest.From + 1U;
					const auto set = core::merge_prompt_macros(core::shipped_prompt_macros(), Stored);
					Saves.emplace_back(set.macros(), set.Surfaces);
				}
				QTimer::singleShot(0, Page, [this, outcome] {
					Page->settle_save(outcome);
					Page->present(projection(outcome));
				});
			});
			Page->present(projection());
			Scroll.setWidgetResizable(true);
			Scroll.setWidget(Page);
			Scroll.resize(1180, 840);
			Scroll.show();
			settle();
		}

		[[nodiscard]] auto ids(const core::prompt_surface aSurface) const -> std::vector<std::string> { return Page->surfaces().Lists.at(static_cast<std::size_t>(aSurface)); }
	};

	void render(harness& aHarness, const QString& aName)
	{
		const auto root = qEnvironmentVariable("BPR_PROMPT_RENDER_ROOT");
		if (root.isEmpty()) {
			return;
		}
		QDir{ }.mkpath(root);
		settle();
		static_cast<void>(aHarness.Page->grab().save(QDir{ root }.filePath(aName + QStringLiteral(".png"))));
	}

	/// The library's rows that are prompts, in order, by identity.
	[[nodiscard]] auto shown_prompts(const qt::prompts_page& aPage) -> std::vector<std::string>
	{
		auto ids = std::vector<std::string>{ };
		for (int row = 0; row < aPage.library_list()->count(); ++row) {
			if (const auto id = aPage.library_list()->item(row)->data(Qt::UserRole + 1); id.isValid()) {
				ids.push_back(id.toString().toStdString());
			}
		}
		return ids;
	}

	[[nodiscard]] auto current_prompt(const qt::prompts_page& aPage) -> std::optional<std::string>
	{
		const auto* const item = aPage.library_list()->currentItem();
		if (item == nullptr || !item->data(Qt::UserRole + 1).isValid()) {
			return std::nullopt;
		}
		return item->data(Qt::UserRole + 1).toString().toStdString();
	}

	/// [[BPR-2220]]: the owner, 2026-11-16, "the bottom of prompt library
	/// looks like a broken menu when no prompt is selected... either always
	/// have one selected or hide that bottom area until one is."
	void test_always_selected(harness& aHarness)
	{
		auto&       page   = *aHarness.Page;
		auto* const editor = page.findChild<QWidget*>(QStringLiteral("promptsEditor"));
		auto* const filter = page.findChild<QLineEdit*>(QStringLiteral("promptsFilter"));
		expect(editor != nullptr && filter != nullptr, "the page has its editor and filter");
		if (editor == nullptr || filter == nullptr) {
			return;
		}
		// Narrow, the editor is the area under the library the owner saw.
		aHarness.Scroll.resize(620, 900);
		settle();
		render(aHarness, QStringLiteral("10-opened-narrow"));
		aHarness.Scroll.resize(1180, 840);
		settle();
		render(aHarness, QStringLiteral("11-opened-wide"));
		const auto first = shown_prompts(page);
		expect(!first.empty() && page.selected() == first.front() && current_prompt(page) == first.front(), "opened, the library's first prompt is selected");
		const auto        found = first.empty() ? page.library().end() : std::ranges::find(page.library(), first.front(), &core::prompt_macro::Id);
		const auto* const macro = found != page.library().end() ? &*found : nullptr;
		expect(macro != nullptr && page.name_field()->isEnabled() && page.name_field()->text() == QString::fromStdString(macro->Body.Name) && !page.text_field()->toPlainText().isEmpty(),
			   "and the editor shows it: " + page.name_field()->text().toStdString());
		expect(editor->isVisible(), "the editor is shown");

		// Deleting the selected prompt selects its neighbour.
		const auto a = page.new_prompt();
		const auto b = page.new_prompt();
		settle();
		page.select(a);
		settle();
		auto       shown     = shown_prompts(page);
		const auto at        = std::ranges::find(shown, a);
		const auto neighbour = at != shown.end() && std::next(at) != shown.end() ? *std::next(at) : (at != shown.begin() && at != shown.end() ? *std::prev(at) : std::string{ });
		expect(!neighbour.empty() && page.delete_prompt(a), "the selected prompt is deleted");
		settle();
		expect(page.selected() == neighbour && current_prompt(page) == neighbour && page.name_field()->isEnabled(), "deleting the selected prompt selects its neighbour");
		// Again from the other new prompt: the next row, else the one before.
		page.select(b);
		settle();
		shown            = shown_prompts(page);
		const auto atB   = std::ranges::find(shown, b);
		const auto other = atB == shown.end() ? std::string{ } : std::next(atB) != shown.end() ? *std::next(atB)
			: atB != shown.begin()                                                             ? *std::prev(atB)
																							   : std::string{ };
		expect(page.delete_prompt(b) && !other.empty() && page.selected() == other, "deleting it selects the next row, else the one before");
		settle();

		// [[BPR-2219]] (owner, 2026-11-16). The review prompt's body is its
		// real instructions, in the editor; under it, read-only, what is
		// always added: the report format the application reads. A prompt
		// that does not ask for findings has no such section.
		{
			page.set_review_result(QStringLiteral("# Reports\n\nThe first line is the title."));
			page.select("agent-tab.review-pull-request");
			settle();
			auto* const body   = page.findChild<QPlainTextEdit*>(QStringLiteral("promptsText"));
			auto* const box    = page.review_result_box();
			auto* const title  = page.findChild<QLabel*>(QStringLiteral("promptsResultTitle"));
			auto* const note   = page.findChild<QLabel*>(QStringLiteral("promptsResultNote"));
			auto*       format = page.findChild<QPlainTextEdit*>(QStringLiteral("promptsResultText"));
			expect(body != nullptr && body->toPlainText().startsWith(QStringLiteral("Review this pull request as a careful colleague would")) && body->toPlainText().contains(QStringLiteral("Sections, in this order"))
					   && body->toPlainText().contains(QStringLiteral("Severity:")) && body->toPlainText().contains(QStringLiteral("Tone:")) && !body->isReadOnly(),
				   "the review prompt's editor holds its instructions, editable");
			// Look review-report-v001: the Result is closed behind a
			// disclosure, under the prompt's own Insert row, and reads as
			// something read, not edited; the body's text is highlighted.
			auto* const toggle = page.findChild<QToolButton*>(QStringLiteral("promptsResultToggle"));
			auto* const insert = page.findChild<QWidget*>(QStringLiteral("promptsInsertRow"));
			expect(box != nullptr && box->isVisibleTo(&page) && toggle != nullptr && toggle->isCheckable() && !toggle->isChecked() && toggle->text().startsWith(QStringLiteral("Also sent with this prompt: "))
					   && toggle->text().endsWith(QStringLiteral("\u2014 show")) && format != nullptr && !format->isVisibleTo(&page) && note != nullptr && !note->isVisibleTo(&page),
				   "what is also sent is one closed disclosure: its format is not shown by default");
			expect(body->mapTo(&page, QPoint{ }).y() < box->mapTo(&page, QPoint{ }).y() && (insert == nullptr || insert->mapTo(&page, QPoint{ }).y() < box->mapTo(&page, QPoint{ }).y()),
				   "it stands under the body and the body's own Insert row");
			toggle->click();
			settle();
			format = page.findChild<QPlainTextEdit*>(QStringLiteral("promptsResultText"));
			expect(format != nullptr && format->isVisibleTo(&page) && note->isVisibleTo(&page) && note->text().startsWith(QStringLiteral("Read-only. Always added after the text"))
					   && toggle->text().endsWith(QStringLiteral("\u2014 hide")),
				   "a click shows the format and says it is read-only and always added");
			expect(format->isReadOnly() && (format->textInteractionFlags() & Qt::TextEditable) == 0 && format->frameShape() == QFrame::NoFrame && format->viewport()->backgroundRole() == QPalette::Window
					   && format->toPlainText() == QStringLiteral("# Reports\n\nThe first line is the title.") && format->accessibleName().contains(QStringLiteral("read-only")),
				   "the format is drawn as something read: no field's frame or ground, no caret, text that can only be selected");
			const auto focus = body->document()->find(QStringLiteral("Focus:")).block();
			expect(body->document()->findChild<QSyntaxHighlighter*>() != nullptr && focus.isValid() && !focus.layout()->formats().isEmpty(), "the body's Markdown is highlighted: a line's label is set apart");
			static_cast<void>(title);
			page.select("agent-tab.what-could-break");
			settle();
			// [[BPR-2227]] (AC03). A Report's own contract is sent with it, so a
			// prompt whose text says nothing of its form still answers in it.
			const auto* const reportContract = page.findChild<QPlainTextEdit*>(QStringLiteral("promptsResultText"));
			expect(box->isVisibleTo(&page) && reportContract != nullptr && reportContract->toPlainText().startsWith(QStringLiteral("Result: Report (bpr.result.report).")) && reportContract->isReadOnly(),
				   "a Report shows its Result's own contract, read-only");
			toggle->setChecked(false);
			settle();
		}

		// A filter that still shows the selection keeps it.
		page.select("agent-tab.what-could-break");
		settle();
		filter->setText(QStringLiteral("break"));
		settle();
		expect(page.selected() == "agent-tab.what-could-break" && current_prompt(page) == "agent-tab.what-could-break", "a filter that still shows the selection keeps it");
		// One that hides it selects the first shown.
		filter->setText(QStringLiteral("summarize"));
		settle();
		shown = shown_prompts(page);
		expect(!shown.empty() && page.selected() == shown.front() && current_prompt(page) == shown.front(), "a filter that hides the selection selects the first prompt shown");
		const auto kept = page.selected();
		// One that shows nothing hides the editor; the list says so.
		filter->setText(QStringLiteral("no prompt is named this"));
		settle();
		expect(!editor->isVisible() && shown_prompts(page).empty() && page.library_list()->count() == 1 && page.library_list()->item(0)->text() == QStringLiteral("No prompts match."),
			   "a filter that shows nothing hides the editor, and the list says so");
		aHarness.Scroll.resize(620, 900);
		settle();
		render(aHarness, QStringLiteral("12-filtered-to-nothing-narrow"));
		aHarness.Scroll.resize(1180, 840);
		settle();
		// Cleared, the editor is back with the selection it had.
		filter->clear();
		settle();
		expect(editor->isVisible() && page.selected() == kept && current_prompt(page) == kept, "cleared, the editor is back with the selection it had");
		// Yours with none of your own says what to do.
		page.set_filter(qt::prompt_library_filter::yours);
		settle();
		expect(!editor->isVisible() && page.library_list()->count() == 1 && page.library_list()->item(0)->text().contains(QStringLiteral("New prompt")), "Yours with none says how to write one");
		page.set_filter(qt::prompt_library_filter::all);
		settle();
		expect(editor->isVisible() && page.selected() == kept, "All again, the same selection");
	}

	/// [[BPR-2220]]: the owner, 2026-11-16, "we can probably move the restore
	/// built-ins and new prompt to the same row as the filter for the prompt
	/// library." The filter takes the room left; the row fits the page's
	/// narrowest width.
	void test_tools_row(harness& aHarness)
	{
		auto&       page     = *aHarness.Page;
		auto* const filter   = page.findChild<QLineEdit*>(QStringLiteral("promptsFilter"));
		auto* const restore  = page.findChild<QPushButton*>(QStringLiteral("promptsRestore"));
		auto* const create   = page.findChild<QPushButton*>(QStringLiteral("promptsNew"));
		auto* const segment  = page.findChild<QWidget*>(QStringLiteral("promptsFilter-3"));
		auto* const segment0 = page.findChild<QWidget*>(QStringLiteral("promptsFilter-0"));
		expect(filter != nullptr && restore != nullptr && create != nullptr && segment != nullptr && segment0 != nullptr, "the library's tools are there");
		if (filter == nullptr || restore == nullptr || create == nullptr || segment == nullptr || segment0 == nullptr) {
			return;
		}
		const auto box     = [&page](const QWidget* aWidget) { return QRect{ aWidget->mapTo(&page, QPoint{ 0, 0 }), aWidget->size() }; };
		const auto sameRow = [&box](const QWidget* aOne, const QWidget* aOther) {
			return box(aOne).center().y() >= box(aOther).top() && box(aOne).center().y() <= box(aOther).bottom();
		};
		for (const auto width : { 1180, 900, 700, 500 }) {
			aHarness.Scroll.resize(width, 840);
			settle();
			const auto here  = "at " + std::to_string(width) + ": ";
			const auto right = page.width();
			expect(aHarness.Scroll.horizontalScrollBar()->maximum() == 0, here + "the page does not scroll sideways");
			for (const auto* const widget : { static_cast<const QWidget*>(filter), static_cast<const QWidget*>(restore), static_cast<const QWidget*>(create), static_cast<const QWidget*>(segment), static_cast<const QWidget*>(segment0) }) {
				expect(box(widget).left() >= 0 && box(widget).right() < right && widget->width() >= widget->minimumSizeHint().width(), here + widget->objectName().toStdString() + " fits unclipped");
			}
			for (auto index = 0; index < 5; ++index) {
				const auto* option = page.findChild<QWidget*>(QStringLiteral("promptsFilter-%1").arg(index));
				expect(option && option->width() >= option->minimumSizeHint().width() && box(option).left() >= 0 && box(option).right() < right && option->parentWidget()->rect().contains(option->geometry()), here + "each filter fits inside its wrapped row");
			}
			expect(sameRow(restore, filter) && sameRow(create, filter), here + "New prompt and Restore built-ins are on the filter's row");
			expect(box(restore).left() > box(filter).right() && box(create).left() > box(restore).right(), here + "at its right, Restore then New prompt");
			expect(box(create).right() >= right - 24, here + "New prompt ends the row");
			expect(filter->width() >= 120, here + "the filter keeps a usable width: " + std::to_string(filter->width()));
		}
		aHarness.Scroll.resize(500, 840);
		settle();
		render(aHarness, QStringLiteral("13-tools-narrowest"));
		aHarness.Scroll.resize(1180, 840);
		settle();
		expect(sameRow(segment0, filter), "as drawn the filter choices share its row");
		render(aHarness, QStringLiteral("14-tools-wide"));
	}

	void test_layout(harness& aHarness)
	{
		auto& page = *aHarness.Page;
		for (std::size_t surface = 0U; surface < core::prompt_surface_count; ++surface) {
			expect(page.surface_list(static_cast<core::prompt_surface>(surface)) != nullptr, "every surface has its list");
		}
		expect(page.surface_list(core::prompt_surface::pull_request_menu)->count() == static_cast<int>(aHarness.ids(core::prompt_surface::pull_request_menu).size()), "a surface lists its placements");
		expect(page.surface_list(core::prompt_surface::thread_menu)->verticalScrollBarPolicy() == Qt::ScrollBarAlwaysOff, "Surfaces has no scroll bar of its own");
		// The owner, look v004: the page scrolls; the library is not squashed.
		aHarness.Scroll.resize(1180, 520);
		settle();
		expect(aHarness.Scroll.verticalScrollBar()->maximum() > 0, "a short window scrolls the page");
		expect(page.library_list()->height() >= 360, "the library keeps its full height");
		aHarness.Scroll.resize(1180, 840);
		settle();
		// The flow prompts are in the library, under Flows.
		auto system = false;
		for (int row = 0; row < page.library_list()->count(); ++row) {
			system = system || page.library_list()->item(row)->text() == QStringLiteral("Flows");
		}
		expect(system, "the flow prompts are in the library");
		render(aHarness, QStringLiteral("01-page"));
	}

	void test_selection_outlines(harness& aHarness)
	{
		auto& page = *aHarness.Page;
		page.select("conversation.summarize");
		settle();
		expect(page.footer_text() == QStringLiteral("On 2 surfaces, outlined above"), "the footer counts its surfaces: " + page.footer_text().toStdString());
		auto* const menu     = page.surface_list(core::prompt_surface::thread_menu);
		auto        outlined = false;
		for (int row = 0; row < menu->count(); ++row) {
			outlined = outlined || (menu->item(row)->data(Qt::UserRole + 1).toString() == QStringLiteral("conversation.summarize") && (menu->item(row)->data(Qt::UserRole + 5).toInt() & 8) != 0);
		}
		expect(outlined, "each placement of the selected prompt is outlined");
		expect(page.name_field()->text() == QStringLiteral("Summarize this conversation") && page.name_field()->isEnabled(), "the editor shows it, no hover or double-click");
		const auto name = page.placement_name(core::prompt_surface::thread_menu, 0U);
		expect(name.startsWith(QStringLiteral("Thread menu, 1 of ")), "a placement is named with its surface and position: " + name.toStdString());
		const auto* const entry       = page.library_list()->currentItem();
		const auto        description = entry != nullptr ? entry->data(Qt::AccessibleDescriptionRole).toString() : QString{ };
		expect(entry != nullptr && entry->data(Qt::AccessibleTextRole).toString() == page.name_field()->text() && description.contains(QStringLiteral("On"))
				   && description.contains(qt::prompt_surface_name(core::prompt_surface::thread_menu)) && description.contains(qt::prompt_surface_name(core::prompt_surface::thread_chips)),
			   "a prompt exposes its name, state and both placements to a screen reader");
		render(aHarness, QStringLiteral("02-selected"));
	}

	void test_placing(harness& aHarness)
	{
		auto&      page = *aHarness.Page;
		const auto n    = aHarness.Saves.size();
		// The owner: action rows are menu only, never chips.
		expect(page.place("agent-tab.what-changed", core::prompt_surface::pull_request_chips) == core::placement_refusal::action_not_chip && !page.last_refusal().isEmpty(),
			   "a chip surface refuses an action row, with a reason");
		auto menu = QMenu{ };
		page.fill_add_to(menu, "agent-tab.what-changed");
		const auto* const chips = menu.findChild<QAction*>(QStringLiteral("promptsAddTo-pull-request-chips"));
		expect(chips != nullptr && !chips->isEnabled() && !chips->toolTip().isEmpty(), "Add to disables a surface that cannot take it, and says why");
		const auto* const ticked = menu.findChild<QAction*>(QStringLiteral("promptsAddTo-pull-request-menu"));
		expect(ticked != nullptr && ticked->isChecked(), "Add to ticks a surface it is on");
		// A drop from the library adds it where the line is.
		expect(page.drop("agent-tab.what-could-break", std::nullopt, core::prompt_surface::thread_chips, 0U, false) == core::placement_refusal::none
				   && aHarness.ids(core::prompt_surface::thread_chips).front() == "agent-tab.what-could-break",
			   "a drop from the library places it at the line");
		// Dragged to another surface it moves; with Option it is copied.
		expect(page.drop("agent-tab.what-could-break", core::prompt_surface::thread_chips, core::prompt_surface::file_chips, 0U, false) == core::placement_refusal::none
				   && aHarness.ids(core::prompt_surface::thread_chips).front() != "agent-tab.what-could-break" && aHarness.ids(core::prompt_surface::file_chips).front() == "agent-tab.what-could-break",
			   "dragged to another surface it moves");
		expect(page.drop("agent-tab.what-could-break", core::prompt_surface::file_chips, core::prompt_surface::thread_chips, 0U, true) == core::placement_refusal::none
				   && aHarness.ids(core::prompt_surface::file_chips).front() == "agent-tab.what-could-break",
			   "with Option it is copied");
		// A drop refused shows no line: the list does not accept it.
		auto* const data = new QMimeData;
		data->setData(QStringLiteral("application/x-bpr-prompt-placement"), QByteArrayLiteral("agent-tab.explain-file\n-1"));
		expect(page.refusal("agent-tab.explain-file", core::prompt_surface::file_chips) == core::placement_refusal::action_not_chip, "the not-allowed drop");
		delete data;
		// Option-Up moves the selected placement; Delete removes it.
		auto* const list   = page.surface_list(core::prompt_surface::thread_chips);
		const auto  before = aHarness.ids(core::prompt_surface::thread_chips);
		list->setFocus();
		list->setCurrentRow(1);
		settle();
		const auto previous = QAccessible::installUpdateHandler(hear_prompt_change);
		heard.clear();
		{
			auto up = QKeyEvent{ QEvent::KeyPress, Qt::Key_Up, Qt::AltModifier };
			QApplication::sendEvent(list, &up);
		}
		settle();
		static_cast<void>(QAccessible::installUpdateHandler(previous));
		expect(heard == QStringList{ QStringLiteral("Moved to 1 of %1 in %2.").arg(before.size()).arg(qt::prompt_surface_name(core::prompt_surface::thread_chips)) },
			   "a keyboard move announces its new position and destination once");
		expect(aHarness.ids(core::prompt_surface::thread_chips).front() == before.at(1), "Option-Up moves a placement up");
		list->setCurrentRow(0);
		settle();
		{
			auto remove = QKeyEvent{ QEvent::KeyPress, Qt::Key_Delete, Qt::NoModifier };
			QApplication::sendEvent(list, &remove);
		}
		settle();
		expect(aHarness.ids(core::prompt_surface::thread_chips).size() == before.size() - 1U, "Delete removes it");
		expect(std::ranges::any_of(page.library(), [&before](const core::prompt_macro& aMacro) { return aMacro.Id == before.at(1); }), "removing a placement never deletes the prompt");
		expect(aHarness.Saves.size() > n && aHarness.Saves.back().second == page.surfaces(), "every change saves, surfaces included");
		expect(page.saved_text() == QStringLiteral("Saved"), "and says Saved: " + page.saved_text().toStdString());
	}

	void test_library_actions(harness& aHarness)
	{
		auto&      page = *aHarness.Page;
		const auto id   = page.new_prompt();
		settle();
		expect(page.selected() == id && page.name_field()->text() == QStringLiteral("New prompt") && page.window()->focusWidget() == page.name_field(), "New prompt: selected, its name focused");
		expect(core::surfaces_of(page.surfaces(), id).empty(), "on no surface");
		page.edit_selected([](core::prompt_macro& aMacro) {
			aMacro.Body.Name     = "Explain the risk";
			aMacro.Body.Template = "What could go wrong in {file}?";
		});
		expect(page.place(id, core::prompt_surface::pull_request_chips) == core::placement_refusal::placeholder_unfilled, "the pull request can't fill {file}");
		expect(page.place(id, core::prompt_surface::file_chips) == core::placement_refusal::none, "the file can");
		const auto copy = page.duplicate(id);
		settle();
		expect(copy && page.selected() == *copy && core::surfaces_of(page.surfaces(), *copy).empty() && page.name_field()->text() == QStringLiteral("Explain the risk copy"), "Duplicate: a copy, on no surface, selected");
		expect(page.delete_prompt(id), "an own prompt can be deleted");
		expect(core::surfaces_of(page.surfaces(), id).empty() && std::ranges::none_of(page.library(), [&id](const core::prompt_macro& aMacro) { return aMacro.Id == id; }), "with its placements");
		expect(!page.delete_prompt("agent-tab.review-pull-request"), "a built-in cannot be deleted");
		// Reset to default: the shipped text, On and placements untouched.
		page.select("agent-tab.what-could-break");
		page.edit_selected([](core::prompt_macro& aMacro) { aMacro.Body.Name = "What breaks?"; });
		page.set_on("agent-tab.what-could-break", false);
		const auto placed = core::surfaces_of(page.surfaces(), "agent-tab.what-could-break");
		page.reset_to_default("agent-tab.what-could-break");
		const auto found = std::ranges::find(page.library(), std::string{ "agent-tab.what-could-break" }, &core::prompt_macro::Id);
		expect(found->Body.Name == "What could this change break?" && !found->On && core::surfaces_of(page.surfaces(), "agent-tab.what-could-break") == placed, "Reset restores the text, not On or placements");
		page.set_on("agent-tab.what-could-break", true);
		// The library row's menu: built-ins have no Delete….
		auto menu = QMenu{ };
		page.fill_library_menu(menu, "agent-tab.what-could-break");
		expect(std::ranges::none_of(menu.actions(), [](const QAction* aAction) { return aAction->text().startsWith(QStringLiteral("Delete")); }), "a built-in's menu has no Delete…");
		// Filters.
		page.set_filter(qt::prompt_library_filter::flows);
		auto placeable = 0;
		for (int row = 0; row < page.library_list()->count(); ++row) {
			placeable += page.library_list()->item(row)->data(Qt::UserRole + 1).isValid() ? 1 : 0;
		}
		expect(placeable == 0 && page.library_list()->count() > 3, "Flows lists only the flow prompts");
		page.set_filter(qt::prompt_library_filter::all);
	}

	/// The owner, 2026-11-15: "there's no information on where we're adding
	/// it to". The library row's Add to heads each group with the surface the
	/// Surfaces section shows it under, in that order.
	void test_add_to_headings(harness& aHarness)
	{
		auto& page = *aHarness.Page;
		auto  menu = QMenu{ };
		page.fill_library_menu(menu, "agent-tab.what-could-break");
		const auto   actions = menu.actions();
		const auto   addTo   = std::ranges::find(actions, QStringLiteral("Add to"), &QAction::text);
		QMenu* const sub     = addTo != actions.end() ? (*addTo)->menu() : nullptr;
		expect(sub != nullptr, "the library row's menu has Add to");
		if (sub == nullptr) {
			return;
		}
		// Each group, heading first: its title, then its items' words.
		auto groups = std::vector<QStringList>{ };
		for (const auto* const action : sub->actions()) {
			if (action->isSeparator()) {
				continue;
			}
			if (action->objectName() == QStringLiteral("promptsAddToHeading")) {
				expect(!action->isEnabled() && action->font().bold() && !action->isCheckable(), "a heading is a bold title, not a choice");
				groups.push_back({ action->text() });
			} else if (action->objectName().startsWith(QStringLiteral("promptsAddTo-")) && !groups.empty()) {
				groups.back() << action->text();
			}
		}
		const auto expected = std::vector<QStringList>{
			{ QStringLiteral("Pull request"), QStringLiteral("Ask menu"), QStringLiteral("Suggested chips") },
			{ QStringLiteral("File"), QStringLiteral("Ask menu"), QStringLiteral("Suggested chips") },
			{ QStringLiteral("Thread"), QStringLiteral("Ask menu"), QStringLiteral("Suggested chips") },
			{ QStringLiteral("Tour"), QStringLiteral("Tour stop"), QStringLiteral("Whole tour") },
			// [[BPR-2248]]. The Commits tab's selection menu.
			{ QStringLiteral("Commits"), QStringLiteral("Selection menu") },
			// RFC-BPR-0119. The Agent tab's chips while a failed check is attached.
			{ QStringLiteral("Check"), QStringLiteral("Suggested chips") },
		};
		auto seen = QStringList{ };
		for (const auto& group : groups) {
			seen << group.join(QStringLiteral(" / "));
		}
		expect(groups == expected, "Add to heads Pull request, File, Thread, Tour, Commits and Check, in that order: " + seen.join(QStringLiteral(" | ")).toStdString());
		// Every item and every group is the Surfaces section's own words.
		for (std::size_t surface = 0U; surface < core::prompt_surface_count; ++surface) {
			const auto* const action = sub->findChild<QAction*>(QStringLiteral("promptsAddTo-%1").arg(QString::fromLatin1(core::stable_name(static_cast<core::prompt_surface>(surface)))));
			expect(action != nullptr && action->isCheckable(), "every surface is a checkable choice under its heading");
		}
		// The tour surfaces are greyed for another chat's prompt, and say why
		// under them as well as in their tooltips.
		const auto tours = std::array{ core::prompt_surface::tour_stop, core::prompt_surface::whole_tour };
		auto       why   = QString{ };
		for (const auto tour : tours) {
			const auto* const action = sub->findChild<QAction*>(QStringLiteral("promptsAddTo-%1").arg(QString::fromLatin1(core::stable_name(tour))));
			expect(action != nullptr && !action->isEnabled() && !action->toolTip().isEmpty(), "a tour surface is greyed for this prompt, with its reason as a tooltip");
			why = action != nullptr ? action->toolTip() : why;
		}
		const auto        subActions = sub->actions();
		const auto* const note       = *std::ranges::find_if(subActions, [](const QAction* aAction) { return aAction->objectName() == QStringLiteral("promptsAddToNote"); });
		expect(note->objectName() == QStringLiteral("promptsAddToNote") && !note->isEnabled() && note->text() == why && !why.isEmpty(), "the greyed Tour group says why under it: " + note->text().toStdString());
		const auto notes = std::ranges::count(sub->actions(), QStringLiteral("promptsAddToNote"), &QAction::objectName);
		expect(notes == 1, "only a group greyed throughout gets a note");
		const auto root = qEnvironmentVariable("BPR_PROMPT_RENDER_ROOT");
		if (!root.isEmpty()) {
			QDir{ }.mkpath(root);
			sub->ensurePolished();
			sub->adjustSize();
			static_cast<void>(sub->grab().save(QDir{ root }.filePath(QStringLiteral("06-add-to-menu.png"))));
		}
		static_cast<void>(aHarness);
	}

	void test_conditions(harness& aHarness)
	{
		auto& page = *aHarness.Page;
		page.select("conversation.summarize");
		page.edit_selected([](core::prompt_macro& aMacro) {
			aMacro.Body.Conditions = { { .Fact = core::prompt_fact::thread_unresolved }, { .Fact = core::prompt_fact::takes_replies } };
			aMacro.Body.Match      = core::prompt_match::any;
		});
		settle();
		auto* const any = page.findChild<QToolButton*>(QStringLiteral("promptsMatchAny"));
		expect(any != nullptr && any->isChecked(), "Any of these is shown chosen");
		const auto* const first = page.findChild<QWidget*>(QStringLiteral("promptsCondition-0"));
		auto              kinds = QStringList{ };
		if (first != nullptr) {
			for (const auto* const label : first->findChildren<QLabel*>()) {
				kinds << label->text();
			}
		}
		// Look prompts-v003: no kind on a condition; the prompt chooses.
		expect(!kinds.contains(QStringLiteral("Disable")) && kinds.contains(QStringLiteral("Thread is unresolved")), "a condition row shows its name, no kind: " + kinds.join(QLatin1Char('|')).toStdString());
		auto* const unmetHide = page.findChild<QToolButton*>(QStringLiteral("promptsUnmetHide"));
		expect(unmetHide != nullptr && unmetHide->isVisible(), "the prompt offers Hide it and Show it disabled");
		unmetHide->click();
		settle();
		expect(std::ranges::find(page.library(), std::string{ "conversation.summarize" }, &core::prompt_macro::Id)->Body.WhenUnmet == core::prompt_when_unmet::hide, "Hide it is the prompt's choice");
		expect(qt::prompt_condition_reason({ .Fact = core::prompt_fact::thread_unresolved }) == QStringLiteral("This thread is resolved."), "its greyed reason");
		auto* const add = page.findChild<QPushButton*>(QStringLiteral("promptsAddCondition"));
		page.edit_selected([](core::prompt_macro& aMacro) {
			aMacro.Body.Conditions.resize(core::maximum_prompt_conditions, { .Fact = core::prompt_fact::draft });
			aMacro.Body.Groups.resize(core::maximum_prompt_conditions);
		});
		expect(add != nullptr && !add->isEnabled() && !add->toolTip().isEmpty(), "full, the add button is disabled and says so");
		// Look prompts-v001: groups nest (All, Any, None), each its own box.
		page.edit_selected([](core::prompt_macro& aMacro) {
			aMacro.Body.Conditions = { { .Fact = core::prompt_fact::thread_unresolved } };
			aMacro.Body.Match      = core::prompt_match::all;
			aMacro.Body.Groups     = { { .Match = core::prompt_match::any, .Conditions = { { .Fact = core::prompt_fact::replies_since_mine } }, .Groups = { { .Match = core::prompt_match::none, .Conditions = { { .Fact = core::prompt_fact::draft } } } } } };
		});
		settle();
		auto* const outer = page.findChild<QWidget*>(QStringLiteral("promptsConditionGroup-g.0"));
		auto* const inner = page.findChild<QWidget*>(QStringLiteral("promptsConditionGroup-g.0.0"));
		auto* const none  = page.findChild<QToolButton*>(QStringLiteral("promptsGroupMatch-g.0.0-none"));
		expect(outer != nullptr && inner != nullptr && inner->parentWidget() == outer && none != nullptr && none->isChecked(), "a group holds a group, each with its own match");
		auto* const anyOuter = page.findChild<QToolButton*>(QStringLiteral("promptsGroupMatch-g.0-all"));
		if (anyOuter != nullptr) {
			anyOuter->click();
			settle();
		}
		const auto changed = std::ranges::find(page.library(), std::string{ "conversation.summarize" }, &core::prompt_macro::Id);
		expect(changed->Body.Groups.front().Match == core::prompt_match::all && aHarness.Saves.back().first == page.library(), "a group's match is edited and saved");
		// Look prompts-v002: Undo and Redo step through condition edits; the
		// list itself offers no None; Add offers Condition and Group; the
		// conditions do not scroll on their own.
		expect(page.undo(), "Undo");
		expect(std::ranges::find(page.library(), std::string{ "conversation.summarize" }, &core::prompt_macro::Id)->Body.Groups.front().Match == core::prompt_match::any, "Undo puts the group's match back");
		expect(page.redo() && std::ranges::find(page.library(), std::string{ "conversation.summarize" }, &core::prompt_macro::Id)->Body.Groups.front().Match == core::prompt_match::all, "Redo does it again");
		expect(page.findChild<QToolButton*>(QStringLiteral("promptsMatchNone"))->isHidden(), "the list itself offers no None");
		auto addMenu = QMenu{ };
		page.fill_condition_menu_for_test(addMenu);
		auto words = QStringList{ };
		for (const auto* const action : addMenu.actions()) {
			words << action->text();
		}
		expect(words == QStringList{ QStringLiteral("Condition"), QStringLiteral("Group") }, "Add offers Condition and Group: " + words.join(QLatin1Char('|')).toStdString());
		expect(page.findChild<QScrollArea*>(QStringLiteral("promptsConditionsScroll")) == nullptr && page.findChild<QWidget*>(QStringLiteral("promptsRemoveCondition")) != nullptr, "no inner scroll, and a trash can removes");
		render(aHarness, QStringLiteral("03-conditions"));
		page.reset_to_default("conversation.summarize");
	}

	/// RFC-BPR-0136 ([[BPR-2539]]). Patterns being typed stay when another
	/// window's save is presented and the conditions are drawn again.
	void test_patterns_present_while_editing(harness& aHarness)
	{
		auto& page = *aHarness.Page;
		page.select("conversation.summarize");
		page.edit_selected([](core::prompt_macro& aMacro) {
			aMacro.Body.Conditions = { { .Fact = core::prompt_fact::repository, .Patterns = { "octo/*" } } };
			aMacro.Body.Groups.clear();
			aMacro.Body.Match = core::prompt_match::all;
		});
		settle();
		if (auto* const row = page.findChild<QWidget*>(QStringLiteral("promptsCondition-0")); row != nullptr) {
			if (auto* const disclosure = row->findChildren<QToolButton*>().value(0); disclosure != nullptr) {
				disclosure->click();
			}
		}
		settle();
		auto pattern   = bpr::tests::present_while_editing_case{ };
		pattern.View   = "prompts_page patterns";
		pattern.Typed  = QStringLiteral("octo/*, src/**");
		pattern.Editor = [&page]() -> QWidget* {
			for (auto* const field : page.findChildren<QLineEdit*>(QStringLiteral("promptsConditionPatterns"))) {
				if (field->isVisible()) {
					return field;
				}
			}
			return nullptr;
		};
		const auto* const editedPattern = pattern.Editor();
		const auto* const comparison    = editedPattern != nullptr ? editedPattern->parentWidget()->findChild<QComboBox*>() : nullptr;
		expect(comparison != nullptr && comparison->accessibleName().contains(QStringLiteral("comparison")) && editedPattern->accessibleName().contains(QStringLiteral("patterns")),
			   "the pattern editor and its comparison have distinct accessible names");
		// Another window turns a different built-in off and saves.
		auto other = std::string{ };
		for (const auto& builtin : core::shipped_prompt_macros()) {
			if (builtin.Macro.Id != "conversation.summarize" && std::ranges::none_of(aHarness.Stored.Changes, [&builtin](const core::prompt_builtin_change& aChange) { return aChange.Id == builtin.Macro.Id; })) {
				other = builtin.Macro.Id;
				break;
			}
		}
		pattern.PresentAgain = [&aHarness, &page, &other] {
			auto change = core::prompt_builtin_change{ };
			change.Id   = other;
			change.On   = false;
			aHarness.Stored.Changes.push_back(std::move(change));
			++aHarness.Revision;
			page.present(aHarness.projection());
			settle();
		};
		pattern.Commit = [&pattern] {
			if (auto* const field = pattern.Editor(); field != nullptr) {
				auto press   = QKeyEvent{ QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier };
				auto release = QKeyEvent{ QEvent::KeyRelease, Qt::Key_Return, Qt::NoModifier };
				QApplication::sendEvent(field, &press);
				QApplication::sendEvent(field, &release);
			}
			settle();
		};
		pattern.Committed = [&page]() -> std::optional<QString> {
			const auto library = page.library();
			const auto macro   = std::ranges::find(library, std::string{ "conversation.summarize" }, &core::prompt_macro::Id);
			if (macro == library.end() || macro->Body.Conditions.empty()) {
				return std::nullopt;
			}
			auto joined = QStringList{ };
			for (const auto& one : macro->Body.Conditions.front().Patterns) {
				joined << QString::fromStdString(one);
			}
			return joined.join(QStringLiteral(", "));
		};
		for (const auto& failure : bpr::tests::check_present_while_editing(pattern)) {
			expect(false, failure);
		}
		// The other window turns it back on.
		std::erase_if(aHarness.Stored.Changes, [&other](const core::prompt_builtin_change& aChange) { return aChange.Id == other; });
		++aHarness.Revision;
		page.present(aHarness.projection());
		settle();
		page.reset_to_default("conversation.summarize");
		settle();
	}

	// Slice 7: a repository's layer (spec section 11).
	void test_repository(harness& aHarness)
	{
		auto& page = *aHarness.Page;
		page.set_repositories({ QStringLiteral("octo/render") });
		page.choose_repository("octo/render");
		settle();
		expect(page.repository() == "octo/render", "Prompts for chooses the repository");
		// Remove an inherited placement: the row stays, struck, Removed here.
		page.remove("agent-tab.review-pull-request", core::prompt_surface::pull_request_chips);
		auto* const chips   = page.surface_list(core::prompt_surface::pull_request_chips);
		auto        removed = false;
		for (int row = 0; row < chips->count(); ++row) {
			removed = removed || (chips->item(row)->data(Qt::UserRole + 4).toString() == QStringLiteral("Removed here") && (chips->item(row)->data(Qt::UserRole + 5).toInt() & 32) != 0);
		}
		expect(removed, "a placement removed here stays, struck through, Removed here");
		// Off here, a changed text, one of its own.
		page.set_on("agent-tab.what-could-break", false);
		page.select("agent-tab.what-could-break");
		page.edit_selected([](core::prompt_macro& aMacro) { aMacro.Body.Template = "What could break in octo/render?"; });
		const auto own = page.new_prompt();
		expect(page.place(own, core::prompt_surface::thread_chips) == core::placement_refusal::none, "one of its own, placed here");
		settle();
		const auto& layers = page.layers();
		const auto  layer  = std::ranges::find(layers, std::string{ "octo/render" }, &core::prompt_repository_layer::Repository);
		expect(layer != layers.end() && layer->Own.size() == 1U && layer->Overrides.size() == 1U && layer->Overrides.front().On == false && layer->Overrides.front().Template && !layer->Overrides.front().Name,
			   "the layer holds each change on its own");
		page.select("agent-tab.what-could-break");
		settle();
		auto* const differs = page.findChild<QLabel*>(QStringLiteral("promptsDiffers"));
		expect(differs != nullptr && differs->isVisible() && differs->text().contains(QStringLiteral("Use app-wide text")), "the editor says which fields differ, each with its way back");
		render(aHarness, QStringLiteral("05-repository"));
		// The ways back.
		page.use_app_wide_field("agent-tab.what-could-break", QStringLiteral("text"));
		page.revert_placement("agent-tab.review-pull-request", core::prompt_surface::pull_request_chips);
		page.use_app_wide("agent-tab.what-could-break");
		expect(page.delete_prompt(own) && !page.delete_prompt("agent-tab.what-could-break"), "only its own prompt is deleted here");
		settle();
		const auto after = std::ranges::find(page.layers(), std::string{ "octo/render" }, &core::prompt_repository_layer::Repository);
		expect(after == page.layers().end(), "every change reverted: no layer left");
		// All repositories again: untouched.
		page.choose_repository({ });
		const auto appChips = aHarness.ids(core::prompt_surface::pull_request_chips);
		expect(std::ranges::find(appChips, std::string{ "agent-tab.review-pull-request" }) != appChips.end(), "the app-wide surfaces are untouched");
	}

	// [[BPR-2185]] (review N1, N2): the save protocol and undo over every
	// edit, through the page.
	void test_saving(harness& aHarness)
	{
		auto&      page = *aHarness.Page;
		const auto id   = std::string{ "agent-tab.what-could-break" };
		const auto on   = [&page, &id] { return std::ranges::find(page.library(), id, &core::prompt_macro::Id)->On; };
		settle();
		const auto previous = QAccessible::installUpdateHandler(hear_prompt_change);
		heard.clear();
		page.present(aHarness.projection());
		settle();
		expect(heard.isEmpty(), "refreshing the prompt library announces no edit");
		// A failed write keeps the edit.
		aHarness.Refuse = true;
		page.set_on(id, false);
		settle();
		auto* const status = page.findChild<QLabel*>(QStringLiteral("promptsStatus"));
		expect(!on() && status->text().contains(QStringLiteral("couldn't be saved")), "review N1(a): a failed write keeps the edit and says so");
		expect(heard == QStringList{ status->text() }, "a rejected save announces its explanation once");
		heard.clear();
		aHarness.Refuse = false;
		page.set_on("agent-tab.review-pull-request", false);
		settle();
		const auto stored = core::merge_prompt_macros(core::shipped_prompt_macros(), aHarness.Stored).macros();
		expect(std::ranges::find(stored, id, &core::prompt_macro::Id)->On == false && page.saved_text() == QStringLiteral("Saved"), "it saves with the next edit");
		page.settle_save(core::prompt_save_outcome::stored);
		page.present(aHarness.projection());
		settle();
		expect(heard == QStringList{ QStringLiteral("Prompts saved.") }, "a successful save announces once, even across a readback and a repeated completion");
		heard.clear();
		// Undo covers On, and clears Redo.
		expect(page.undo() && std::ranges::find(page.library(), std::string{ "agent-tab.review-pull-request" }, &core::prompt_macro::Id)->On, "review N2: Undo turns a prompt back on");
		page.set_on(id, true);
		expect(!page.redo(), "an edit clears Redo");
		settle();
		heard.clear();
		// Another window writes; this window's edit was made before it read it.
		const auto from = aHarness.Revision;
		aHarness.Stored.Own.push_back(core::prompt_macro{ .Id = "own.theirs", .Body = { .Name = "Theirs", .Template = "Theirs" } });
		++aHarness.Revision;
		page.set_on(id, false);
		settle();
		expect(aHarness.From.back() == from, "review N1(b): the save names the revision its edit came from");
		expect(std::ranges::any_of(page.library(), [](const core::prompt_macro& aMacro) { return aMacro.Id == "own.theirs"; }) && status->text().contains(QStringLiteral("Another window")),
			   "the store refuses it as stale and the page shows theirs");
		expect(heard == QStringList{ status->text() }, "a stale save announces the conflicting edit once");
		static_cast<void>(QAccessible::installUpdateHandler(previous));
		// The host mints a new prompt's identity.
		const auto minted = page.new_prompt();
		expect(minted.starts_with("own.minted-"), "review N2: a new prompt's identity comes from the host");
		static_cast<void>(page.delete_prompt(minted));
		static_cast<void>(page.delete_prompt("own.theirs"));
		page.set_on(id, true);
		page.set_on("agent-tab.review-pull-request", true);
		settle();
	}

	constexpr auto labelsIndex = static_cast<std::size_t>(core::writing_hook::comment_labels);
	constexpr auto styleIndex  = static_cast<std::size_t>(core::writing_hook::writing_style);
	constexpr auto flowIndex   = static_cast<int>(core::flow_prompt::comment);
	constexpr auto labelsRow   = static_cast<int>(core::flow_prompt_count + 1U);

	void version_sample(harness& aHarness, const bool aLabels)
	{
		auto settings                             = core::writing_hook_settings{ };
		settings.flow(core::flow_prompt::comment) = { .Text = "Start with what changed. Explain why a reviewer needs to know.", .WrittenAgainst = "tour-stop-comment-v1" };
		settings.Overrides[labelsIndex]           = core::blank_feature_override;
		settings.Overrides[styleIndex]            = "Use one short paragraph.";
		auto* const editor                        = aHarness.Hooks;
		editor->set_dispatch([editor](const std::string_view aId, std::string aText) {
			auto next = editor->settings();
			if (const auto key = core::find_flow(aId)) {
				next.flow(*key) = { .Text = std::move(aText), .WrittenAgainst = std::string{ application::flow_version(*key) } };
			} else {
				next.Overrides[aId == "feature.comment-labels" ? labelsIndex : styleIndex] = std::move(aText);
			}
			QTimer::singleShot(0, editor, [editor, next] { editor->present(next); });
			return true;
		},
							 { });
		editor->present(settings);
		editor->present_provenance(core::writing_hook::comment_labels, settings.Overrides[labelsIndex], "comment-labels-v2");
		editor->present_provenance(core::writing_hook::writing_style, settings.Overrides[styleIndex], "writing-style-v0");
		aHarness.Page->set_filter(qt::prompt_library_filter::flows);
		aHarness.Page->select_flow(aLabels ? labelsRow : flowIndex);
		settle();
		aHarness.Scroll.ensureWidgetVisible(editor, 8, 12);
		settle();
	}

	void check_versions(harness& aHarness)
	{
		expect(core::newer_prompt_text("team-v9", "team-v10") && !core::newer_prompt_text("team-v10", "team-v9")
				   && !core::newer_prompt_text("team-v1", "team-v1") && !core::newer_prompt_text("result-v1", "team-v2")
				   && !core::newer_prompt_text("team-v1-old", "team-v2") && !core::newer_prompt_text({ }, "team-v2"),
			   "only a newer text revision of this prompt counts");
		auto&       page    = *aHarness.Page;
		auto* const editor  = aHarness.Hooks;
		const auto  button  = [editor](const char* aName) { return editor->findChild<QPushButton*>(QString::fromLatin1(aName)); };
		auto* const compare = button("writingHookCompare");
		auto* const reset   = button("writingHookReset");
		auto* const source  = editor->findChild<QLabel*>(QStringLiteral("writingHookSource"));
		auto* const saved   = editor->findChild<QPlainTextEdit*>(QStringLiteral("writingHookSavedCopy"));
		auto* const builtin = editor->findChild<QPlainTextEdit*>(QStringLiteral("writingHookBuiltInCopy"));
		const auto  press   = [](QPushButton* aButton) {
			aButton->setFocus(Qt::TabFocusReason);
			for (const auto type : { QEvent::KeyPress, QEvent::KeyRelease }) {
				auto key = QKeyEvent{ type, Qt::Key_Space, Qt::NoModifier };
				QApplication::sendEvent(aButton, &key);
			}
			settle();
		};
		page.select_flow(flowIndex);
		settle();
		expect(!compare->isVisible() && application::effective_flow_prompt(editor->settings(), core::flow_prompt::comment) == application::default_flow_prompt(core::flow_prompt::comment), "untouched flows follow the current text");
		version_sample(aHarness, false);
		const auto first = editor->settings();
		expect(compare->isVisible() && source->text() == QStringLiteral("A newer built-in version exists") && reset->text() == QStringLiteral("Use built-in"), "an older edit offers the choice");
		press(button("writingHookPreviewMode"));
		press(compare);
		expect(saved->isVisible() && saved->isReadOnly() && builtin->isVisible() && builtin->isReadOnly() && compare->isChecked()
				   && saved->accessibleName() == QStringLiteral("Your saved text") && builtin->accessibleName() == QStringLiteral("Current built-in text"),
			   "the keyboard opens two named, read-only texts from Preview");
		expect(saved->toPlainText().toStdString() == first.flow(core::flow_prompt::comment).Text && builtin->toPlainText().toStdString() == application::default_flow_prompt(core::flow_prompt::comment)
				   && editor->settings() == first && application::effective_flow_prompt(first, core::flow_prompt::comment) == first.flow(core::flow_prompt::comment).Text,
			   "Compare keeps the saved request intact");
		render(aHarness, QStringLiteral("compare-flow"));
		press(button("writingHookEditMode"));
		expect(!saved->isVisible() && editor->settings() == first, "Edit returns without a write");
		press(compare);
		press(reset);
		expect(!compare->isVisible() && editor->settings().flow(core::flow_prompt::comment).Text.empty() && editor->unsaved_count() == 0U, "Use built-in removes the override");
		page.select_flow(labelsRow);
		settle();
		press(compare);
		expect(compare->isVisible() && saved->isVisible() && saved->toPlainText().isEmpty() && !builtin->toPlainText().isEmpty()
				   && editor->settings().Overrides[labelsIndex] == core::blank_feature_override,
			   "disabled labels remain a distinct, blank override");
		render(aHarness, QStringLiteral("compare-labels"));
		press(reset);
		expect(!compare->isVisible() && editor->settings().Overrides[labelsIndex].empty(), "using the built-in re-enables labels");
		page.select_flow(labelsRow - 1);
		settle();
		expect(compare->isVisible(), "Writing style has the same affordance");
		editor->present_provenance(core::writing_hook::writing_style, "another edit", "writing-style-v1");
		expect(compare->isVisible(), "late provenance for other text is ignored");
		editor->present_provenance(core::writing_hook::writing_style, first.Overrides[styleIndex], std::string{ application::writing_hook_version_of(core::writing_hook::writing_style) });
		expect(!compare->isVisible(), "the contract alone cannot raise a text flag");
	}

	void test_system_prompts(harness& aHarness)
	{
		auto& page = *aHarness.Page;
		page.select_flow(static_cast<int>(core::flow_prompt::workshop));
		settle();
		expect(!page.selected() && aHarness.Hooks->isVisible() && aHarness.Hooks->selected_hook() == core::writing_hook::feedback, "a flow prompt opens its own editor");
		QListWidgetItem* row = nullptr;
		for (int at = 0; at < page.library_list()->count(); ++at) {
			if (page.library_list()->item(at)->data(Qt::UserRole + 2).toInt() == static_cast<int>(core::flow_prompt::workshop) && page.library_list()->item(at)->data(Qt::UserRole + 2).isValid()) {
				row = page.library_list()->item(at);
			}
		}
		expect(row != nullptr && (row->flags() & Qt::ItemIsDragEnabled) == 0 && (row->flags() & Qt::ItemIsUserCheckable) == 0, "a system row is never dragged and has no on/off");
		expect(row != nullptr && row->text().contains(QStringLiteral("Built-in")), "and is a built-in");
		render(aHarness, QStringLiteral("04-system"));
		page.select_flow(static_cast<int>(core::flow_prompt::enhance_writing));
		settle();
		expect(aHarness.Hooks->selected_hook() == core::writing_hook::enhance_writing, "Enhance writing is a flow prompt");
		render(aHarness, QStringLiteral("enhance-writing"));
	}
} // namespace

namespace {
	/// [[BPR-2223]], RFC-BPR-0129 AC01, AC02, AC04 (the editor half), AC05,
	/// AC09: the Result field replaces Answer as; classes 2 to 7 read-only,
	/// verbatim, from the assembled request, class 8 by field name; `/` in
	/// the text lists Features; an unknown `/bpr:` name is marked and the save
	/// is refused, naming it; a repeat is marked.
	void test_result_and_sent(harness& aHarness)
	{
		auto& page = *aHarness.Page;
		page.set_filter(qt::prompt_library_filter::all);
		page.select("agent-tab.review-pull-request");
		settle();
		auto* const field = page.result_field();
		expect(field != nullptr && field->isEnabled() && field->currentText() == QStringLiteral("Findings report") && field->accessibleName() == QStringLiteral("Result")
				   && page.findChild<QToolButton*>(QStringLiteral("promptsAsQuestion")) == nullptr,
			   "the Result field replaces Answer as, named for assistive technology");
		auto listed = QStringList{ };
		for (int index = 0; index < field->count(); ++index) {
			listed << field->itemText(index);
		}
		expect(listed.contains(QStringLiteral("Answer")) && listed.contains(QStringLiteral("Report")) && !listed.contains(QStringLiteral("Rewrite text")) && !listed.contains(QStringLiteral("Tour reply")),
			   "it lists the Results that open where the prompt asks");
		expect(std::ranges::none_of(listed, [](const QString& aLabel) { return aLabel.contains(QStringLiteral("skill"), Qt::CaseInsensitive); }), "AC01: no Result is called a skill");
		expect(field->focusPolicy() != Qt::NoFocus, "the field is reachable by keyboard");
		render(aHarness, QStringLiteral("result-field"));

		// AC02: a Result a placement cannot open is refused, naming it.
		const auto previous = QAccessible::installUpdateHandler(hear_prompt_change);
		heard.clear();
		const auto saves = aHarness.Saves.size();
		expect(!page.choose_result(core::prompt_result::thread_claims) && page.editor().Document.Library.end() != std::ranges::find(page.editor().Document.Library, "agent-tab.review-pull-request", &core::prompt_macro::Id)
				   && field->currentText() == QStringLiteral("Findings report"),
			   "Thread claims is refused while it is on the pull request's surfaces");
		auto* const status = page.findChild<QLabel*>(QStringLiteral("promptsStatus"));
		expect(status != nullptr && status->text().contains(QStringLiteral("can't open on")) && status->text().contains(qt::prompt_surface_name(core::prompt_surface::pull_request_chips)),
			   "the refusal names the placements");
		settle();
		expect(aHarness.Saves.size() == saves, "and nothing is saved");
		expect(heard == QStringList{ status->text() }, "the Result refusal is announced once");

		// AC04 (the editor half): classes 2 to 7 verbatim, by part.
		auto* const toggle = page.findChild<QToolButton*>(QStringLiteral("promptsResultToggle"));
		toggle->setChecked(true);
		settle();
		const auto& sent = page.sent_request();
		const auto  has  = [&sent](const core::prompt_request_class aClass, const std::string_view aName) {
			return std::ranges::any_of(sent.Parts, [&](const core::prompt_request_part& aPart) { return aPart.Class == aClass && (aName.empty() || aPart.Name == aName); });
		};
		expect(has(core::prompt_request_class::family_contract, core::agent_tab_contract_identity) && has(core::prompt_request_class::feature_contract, core::writing_style_feature)
				   && has(core::prompt_request_class::agent_addendum, "Codex") && has(core::prompt_request_class::grant_addendum, { }) && !sent.Material.empty(),
			   "the family contract, the editable Features, the Codex addendum, the grant addenda and the material are all in the request");
		auto shown = QStringList{ };
		for (auto* const text : page.findChild<QWidget*>(QStringLiteral("promptsSentParts"))->findChildren<QPlainTextEdit*>()) {
			shown << text->toPlainText();
			expect(text->isReadOnly() && text->accessibleName().endsWith(QStringLiteral("read-only")), "each part is read-only and says so");
		}
		for (const auto& part : sent.Parts) {
			if (part.Class != core::prompt_request_class::text) {
				expect(shown.contains(QString::fromStdString(part.Text)), "every appended part is shown verbatim: " + std::string{ core::stable_name(part.Class) } + " " + part.Name);
			}
		}
		auto* const material = page.findChild<QLabel*>(QStringLiteral("promptsSentMaterial"));
		auto* const frame    = page.findChild<QLabel*>(QStringLiteral("promptsSentFrame"));
		auto* const size     = page.findChild<QLabel*>(QStringLiteral("promptsSentSize"));
		// The bounds are written in the reader's locale: 24,576 and 8,388,608
		// in English, 24576 and 8388608 under C.UTF-8 (Ubuntu's default).
		const auto bound = [](const std::size_t aBytes) { return QLocale{ }.toString(static_cast<qulonglong>(aBytes)); };
		expect(material != nullptr && material->text().contains(QStringLiteral("brief.*")) && frame != nullptr && frame->text().contains(QStringLiteral("ai-agent-boundary.md")) && size != nullptr
				   && size->text().contains(bound(core::maximum_system_prompt_argument_bytes)) && size->text().contains(bound(application::maximum_agent_input_bytes)),
			   "class 8 by field name, class 9 where it is documented, the size against both bounds");
		auto headings = QStringList{ };
		for (auto* const label : page.findChild<QWidget*>(QStringLiteral("promptsSentParts"))->findChildren<QLabel*>()) {
			headings << label->text();
		}
		expect(headings.contains(QStringLiteral("Only for Codex")) && headings.contains(QStringLiteral("While Use scratch folder is on"))
				   && std::ranges::none_of(headings, [](const QString& aHeading) { return aHeading.startsWith(QStringLiteral("Skill")) && aHeading.contains(QStringLiteral("bpr:")); }),
			   "agent addenda under their agent kind, grant addenda under their condition; no Feature is called a skill");
		render(aHarness, QStringLiteral("prompts-sent-open"));

		// `/bpr:` in the text: declared, its contract added once; a repeat and
		// an unknown name marked; the save refused while one is unknown.
		auto* const text = page.text_field();
		page.edit_selected([](core::prompt_macro& aMacro) { aMacro.Body.Template += "\n/bpr:suggested-comment /bpr:suggested-comment"; });
		settle();
		expect(has(core::prompt_request_class::feature_contract, core::suggested_comment_feature)
				   && std::ranges::count(page.sent_request().Parts, std::string{ core::suggested_comment_feature }, &core::prompt_request_part::Name) == 1,
			   "a named Feature's contract is added once");
		// [[BPR-2227]]: the review prompt's own text names the Suggested
		// comment already, so both added names are repeats.
		expect(page.feature_note()->isVisibleTo(&page) && page.feature_note()->text().contains(QStringLiteral("/bpr:suggested-comment is named again")) && text->extraSelections().size() == 2,
			   "the repeat is marked in the text and said under it");
		heard.clear();
		const auto before = aHarness.Saves.size();
		page.edit_selected([](core::prompt_macro& aMacro) { aMacro.Body.Template += " /bpr:nope"; });
		settle();
		auto* const warning = page.findChild<QLabel*>(QStringLiteral("promptsUnknownFeature"));
		expect(warning && warning->isVisibleTo(&page) && warning->textFormat() == Qt::PlainText && warning->font().bold()
				   && warning->text().contains(QStringLiteral("/bpr:nope")) && warning->text().contains(QStringLiteral("Not saved")) && warning->text().contains(QStringLiteral("type /"))
				   && warning->parentWidget()->parentWidget() == text->parentWidget() && text->extraSelections().size() == 3,
			   "an unknown name is marked and the correction appears in a warning below the text");
		// A run of typing saves when it pauses: wait for the pause to end.
		tests::wait_for_state([&page] { return page.editor().Notice == core::prompt_edit_notice::unknown_feature; }, "the save after the pause is refused");
		expect(aHarness.Saves.size() == before && status->text().contains(QStringLiteral("/bpr:nope")) && page.saved_text() == QStringLiteral("Not saved"), "saving is refused, naming it");
		expect(heard == QStringList{ status->text() }, "a save held on an unknown Feature announces its reason once");
		static_cast<void>(QAccessible::installUpdateHandler(previous));
		render(aHarness, QStringLiteral("prompts-unknown-feature"));
		if (const auto root = qEnvironmentVariable("BPR_PROMPT_RENDER_ROOT"); !root.isEmpty() && warning != nullptr) {
			auto* const editorParent = text->parentWidget();
			const auto  area         = text->geometry().united(warning->parentWidget()->geometry()).adjusted(-4, -4, 4, 4);
			static_cast<void>(editorParent->grab(area).save(QDir{ root }.filePath(QStringLiteral("prompts-warning-detail.png"))));
		}
		page.edit_selected([](core::prompt_macro& aMacro) {
			const auto at = aMacro.Body.Template.find("\n/bpr:suggested-comment");
			aMacro.Body.Template.erase(at);
		});
		tests::wait_for_state([&] { return aHarness.Saves.size() > before; }, "the prompt saves once the unknown name is gone");
		settle();
		expect(aHarness.Saves.size() > before && !page.feature_note()->isVisibleTo(&page) && warning && !warning->isVisibleTo(&page) && text->extraSelections().isEmpty(), "once it is gone the prompt saves");

		// AC05 in the editor: `/` lists the Features the Result can carry.
		auto* const completion = page.skill_completion();
		expect(completion != nullptr && completion->result() == core::prompt_result::findings_report, "the text's `/` list checks Features against its Result");
		toggle->setChecked(false);
		settle();
	}
}

auto main(int aArgc, char** aArgv) -> int
{
	auto application = QApplication{ aArgc, aArgv };
	auto harnessed   = harness{ };
	if (aArgc >= 3 && std::string_view{ aArgv[1] } == "--prompt-versions") {
		const auto step = std::string_view{ aArgv[2] };
		if (step != "flow" && step != "labels") {
			return EXIT_FAILURE;
		}
		version_sample(harnessed, step == "labels");
		auto* const compare = harnessed.Hooks->findChild<QPushButton*>(QStringLiteral("writingHookCompare"));
		if (!compare || !compare->isVisible()) {
			return EXIT_FAILURE;
		}
		compare->setFocus(Qt::TabFocusReason);
		settle();
		std::cout << "ATTENDED_VERSIONS_" << step << std::endl;
		if (aArgc == 4 && std::string_view{ aArgv[3] } == "--check") {
			return EXIT_SUCCESS;
		}
		return QApplication::exec();
	}
	test_always_selected(harnessed);
	test_tools_row(harnessed);
	test_layout(harnessed);
	test_selection_outlines(harnessed);
	test_placing(harnessed);
	test_library_actions(harnessed);
	test_add_to_headings(harnessed);
	test_conditions(harnessed);
	test_patterns_present_while_editing(harnessed);
	test_repository(harnessed);
	test_saving(harnessed);
	test_system_prompts(harnessed);
	test_result_and_sent(harnessed);
	auto versions = harness{ };
	check_versions(versions);
	if (failures != 0) {
		return EXIT_FAILURE;
	}
	std::cout << "prompts-page:pass\n";
	return EXIT_SUCCESS;
}
