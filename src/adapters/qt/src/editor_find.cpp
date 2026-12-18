#include "bpr/qt/editor_find.hpp"

#include "bpr/application/source_search_projection.hpp"
#include "bpr/core/appearance_contrast.hpp"
#include "bpr/core/suggestion_text_editing.hpp"
#include "bpr/core/text_find.hpp"
#include "bpr/qt/appearance_profile.hpp"
#include "bpr/qt/source_find_bar.hpp"
#include "bpr/qt/suggestion_editor.hpp"

#include <QEvent>
#include <QKeyEvent>
#include <QPlainTextEdit>
#include <QRect>
#include <QWidget>

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <utility>

namespace bpr::qt {
	namespace {
		/// The bar's inset from the editor's top right corner, as the pane's Find has.
		constexpr auto bar_inset = 8;
		/// A selection longer than this is not what a person means to find.
		constexpr auto maximum_seed_bytes = std::uint64_t{ 256U };
	}

	editor_find::editor_find(suggestion_editor& aEditor, QWidget& aHost, const QString& aName)
		: QObject{ &aHost }
		, Editor{ aEditor }
		, Host{ aHost }
	{
		Bar = new source_find_bar{ &aHost };
		Bar->set_replace_scope(aName);
		Bar->setObjectName(QStringLiteral("editorFindBar"));
		Bar->Dispatch = [this](const source_find_gesture aGesture) {
			switch (aGesture) {
			case source_find_gesture::edit:     search(caret(), true); break;
			case source_find_gesture::next:     step(true); break;
			case source_find_gesture::previous: step(false); break;
			case source_find_gesture::close:
			case source_find_gesture::escape:   close(); break;
			case source_find_gesture::query_dirty:
				// What is marked is of the query before this keystroke.
				Matches.clear();
				Current.reset();
				Editor.set_find_marks({ }, std::nullopt);
				break;
			case source_find_gesture::selection:
			case source_find_gesture::document_changed: break;
			}
		};
		Bar->Replace = [this](const source_replace_gesture aGesture) {
			switch (aGesture) {
			case source_replace_gesture::toggled:
				place_bar();
				if (Changed) {
					Changed();
				}
				break;
			case source_replace_gesture::replace:     replace(); break;
			case source_replace_gesture::replace_all: replace_all(); break;
			}
		};
		Editor.FindOutdated = [this] { text_outdated(); };
		Editor.installEventFilter(this);
		aHost.installEventFilter(this);
	}

	void editor_find::open(const bool aReplace)
	{
		// The selection is what to find; with none, the query typed before
		// is offered again, selected.
		const auto words = seed();
		reveal(aReplace);
		Bar->seed(words, true);
		search(caret(), true);
		// With something to find already, Find and Replace goes on to what
		// it becomes.
		if (aReplace && Bar->replacing() && has_query()) {
			Bar->replacement_editor()->setFocus(Qt::ShortcutFocusReason);
			Bar->replacement_editor()->selectAll();
		}
	}

	void editor_find::reveal(const bool aReplace)
	{
		Bar->show();
		refresh_availability();
		if (aReplace) {
			Bar->set_replacing(true);
		}
		place_bar();
		Bar->raise();
	}

	void editor_find::close(const bool aReturnFocus)
	{
		if (!shown()) {
			return;
		}
		Matches.clear();
		Current.reset();
		Wrapped = false;
		Editor.set_find_marks({ }, std::nullopt);
		Bar->cancel_pending();
		Bar->hide();
		// The keyboard returns to the text it was taken from, on the match
		// that was in front.
		if (aReturnFocus) {
			Editor.setFocus(Qt::OtherFocusReason);
		}
		if (Changed) {
			Changed();
		}
	}

	auto editor_find::shown() const -> bool { return !Bar->isHidden(); }

	auto editor_find::has_query() const -> bool { return !Bar->query().empty(); }

	auto editor_find::stale() const -> bool
	{
		const auto options = Bar->options();
		return Bar->query() != Searched || options.MatchCase != SearchedCase || options.WholeWord != SearchedWord;
	}

	auto editor_find::caret() const -> std::size_t { return static_cast<std::size_t>(Editor.selected_bytes().first); }

	auto editor_find::seed() const -> QString
	{
		if (!Editor.has_selection() || Editor.model().state().Carets.size() != 1U) {
			return { };
		}
		const auto [start, end] = Editor.selected_bytes();
		if (end - start > maximum_seed_bytes) {
			return { };
		}
		const auto text = Editor.text().substr(static_cast<std::size_t>(start), static_cast<std::size_t>(end - start));
		return text.find('\n') == std::string::npos ? QString::fromUtf8(text.data(), static_cast<qsizetype>(text.size())) : QString{ };
	}

	void editor_find::step(const bool aForward)
	{
		if (!shown()) {
			// Next or Previous with the bar closed finds the query kept, from
			// the caret, and leaves the keyboard where it is.
			if (!has_query()) {
				return;
			}
			reveal(false);
			search(caret(), false);
		} else if (stale()) {
			// A query typed and not yet found is found first: its first match
			// from the caret is the answer to the press.
			Bar->cancel_pending();
			search(caret(), true);
			return;
		}
		const auto [start, end] = Editor.selected_bytes();
		const auto stepped      = core::step_text_find(Matches, Current, core::byte_span{ start, end }, aForward);
		Current                 = stepped.At;
		Wrapped                 = stepped.Wrapped;
		present();
		show_current(true);
		if (Changed) {
			Changed();
		}
	}

	void editor_find::replace()
	{
		if (!shown() || Editor.read_only()) {
			return;
		}
		if (stale()) {
			Bar->cancel_pending();
			search(caret(), true);
		}
		const auto ranges = core::plan_replace(Matches, Current);
		if (ranges.empty()) {
			return;
		}
		// The caret on the match: the editing model leaves it after the
		// replacement, which is where Find goes on from.
		Editor.select_bytes(ranges.front().Begin, ranges.front().End);
		Applying           = true;
		const auto applied = Editor.apply(core::replace_ranges{ .Ranges = ranges, .Text = Bar->replacement() });
		Applying           = false;
		search(caret(), true);
		if (!applied) {
			Bar->say(tr("Not replaced: the file would be too large to edit"), tr("Not replaced"));
		}
	}

	void editor_find::replace_all()
	{
		if (!shown() || Editor.read_only()) {
			return;
		}
		if (stale()) {
			Bar->cancel_pending();
			search(caret(), false);
		}
		const auto ranges = core::plan_replace_all(Matches);
		if (ranges.empty()) {
			return;
		}
		Applying           = true;
		const auto applied = Editor.apply(core::replace_ranges{ .Ranges = ranges, .Text = Bar->replacement() });
		Applying           = false;
		search(caret(), false);
		if (applied) {
			Bar->say(QString::fromStdString(core::replaced_words(ranges.size())), tr("%1 replaced").arg(ranges.size()));
		} else {
			Bar->say(tr("Not replaced: the file would be too large to edit"), tr("Not replaced"));
		}
	}

	void editor_find::refresh_availability()
	{
		const auto readOnly = Editor.read_only();
		Bar->set_replace_available(!readOnly && Current.has_value(), !readOnly && !Matches.empty(), readOnly ? tr("This file cannot be edited") : QString{ });
	}

	void editor_find::set_changed(std::function<void()> aChanged) { Changed = std::move(aChanged); }

	void editor_find::adopt_appearance(const appearance_profile& aProfile)
	{
		Bar->adopt_appearance(aProfile);
		using role        = core::appearance_role;
		const auto ground = aProfile.palette()[core::index_of(role::code_background)];
		Editor.set_find_colours({ .Wash        = aProfile.color(role::find_match_background),
								  .CurrentWash = aProfile.color(role::find_current_match_background),
								  .Ring        = to_presentation_color(core::find_match_ring(aProfile.palette(), ground, false)),
								  .CurrentRing = to_presentation_color(core::find_match_ring(aProfile.palette(), ground, true)) });
	}

	auto editor_find::eventFilter(QObject* const aWatched, QEvent* const aEvent) -> bool
	{
		const auto type = aEvent->type();
		if (shown() && (type == QEvent::Resize || type == QEvent::Move || type == QEvent::Show)) {
			place_bar();
		}
		// Escape in the text closes Find before it collapses a selection:
		// the match in front is the selection, and stays one.
		if (aWatched == &Editor && shown() && (type == QEvent::KeyPress || type == QEvent::ShortcutOverride)) {
			if (const auto* const key = static_cast<QKeyEvent*>(aEvent); key->key() == Qt::Key_Escape && key->modifiers() == Qt::NoModifier) {
				aEvent->accept();
				if (type == QEvent::KeyPress) {
					close();
				}
				return true;
			}
		}
		return QObject::eventFilter(aWatched, aEvent);
	}

	void editor_find::search(const std::size_t aFrom, const bool aSelect)
	{
		const auto options = Bar->options();
		Searched           = Bar->query();
		SearchedCase       = options.MatchCase;
		SearchedWord       = options.WholeWord;
		Wrapped            = false;
		auto found         = core::find_in_text(Editor.text(), Searched, options);
		Limited            = found.Status == core::source_search_status::result_limit;
		Refused            = found.Status != core::source_search_status::idle && found.Status != core::source_search_status::complete && !Limited;
		Matches            = std::move(found.Matches);
		Current            = core::first_match_from(Matches, aFrom);
		present();
		show_current(aSelect);
		if (Changed) {
			Changed();
		}
	}

	void editor_find::present()
	{
		auto shownNow            = application::source_search_projection{ };
		shownNow.Query           = Searched;
		shownNow.Options         = { .MatchCase = SearchedCase, .WholeWord = SearchedWord };
		shownNow.Input           = Searched.empty() ? core::source_search_input::empty : Refused ? core::source_search_input::input_limit
																								 : core::source_search_input::ready;
		shownNow.Status          = Searched.empty() ? core::source_search_status::idle : Refused ? core::source_search_status::invalid_input
			: Limited                                                                            ? core::source_search_status::result_limit
																								 : core::source_search_status::complete;
		shownNow.Summary.Matches = static_cast<std::uint32_t>(Matches.size());
		shownNow.CurrentMatch    = Current ? std::optional{ static_cast<std::uint32_t>(*Current) } : std::nullopt;
		shownNow.Open            = true;
		shownNow.Wrapped         = Wrapped;
		shownNow.NoResults       = !Searched.empty() && !Refused && Matches.empty();
		Bar->present(shownNow);
		refresh_availability();
	}

	void editor_find::show_current(const bool aSelect)
	{
		Editor.set_find_marks(Matches, Current);
		if (!aSelect || !Current) {
			return;
		}
		const auto& match  = Matches[*Current];
		const auto  rows   = std::max(1, static_cast<int>(std::floor(static_cast<qreal>(Editor.viewport()->height()) / Editor.line_height())));
		const auto  before = Editor.first_visible_line();
		const auto  line   = Editor.model().point_of(static_cast<std::size_t>(match.Begin)).Line;
		Editor.select_bytes(match.Begin, match.End);
		// A match brought in from out of view stands a third of the way
		// down, with the lines that lead to it above.
		if (line < before || line >= before + static_cast<std::uint64_t>(rows)) {
			const auto lead = static_cast<std::uint64_t>(rows / 3);
			Editor.scroll_to_line(line > lead ? line - lead : 0U);
		}
		// And never under the bar, where the text can be scrolled clear of it.
		const auto cell  = Editor.cell_rectangle(Editor.model().point_of(static_cast<std::size_t>(match.Begin)));
		const auto last  = Editor.cell_rectangle(Editor.model().point_of(static_cast<std::size_t>(match.End)));
		const auto box   = QRectF{ cell.topLeft(), QPointF{ std::max(last.left(), cell.right()), cell.bottom() } }.toAlignedRect();
		const auto under = Bar->geometry().adjusted(-2, 0, 2, 2).intersects(QRect{ Editor.viewport()->mapTo(&Host, box.topLeft()), box.size() });
		if (under) {
			const auto top   = Editor.viewport()->mapTo(&Host, QPoint{ 0, 0 }).y();
			const auto clear = static_cast<std::uint64_t>(std::ceil(static_cast<qreal>(Bar->geometry().bottom() + 3 - top) / Editor.line_height()));
			Editor.scroll_to_line(line > clear ? line - clear : 0U);
		}
	}

	void editor_find::place_bar()
	{
		if (!shown()) {
			return;
		}
		// Inset from the text's top right corner, as the pane's Find is from
		// its pane's; a narrow editor keeps every control at its least width.
		const auto* const view     = Editor.viewport();
		const auto        area     = QRect{ view->mapTo(&Host, QPoint{ 0, 0 }), view->size() };
		const auto        least    = Bar->fit_to(std::max(0, area.width() - 2 * bar_inset));
		const auto        inset    = std::clamp((area.width() - least) / 2, 0, bar_inset);
		const auto        wanted   = std::min(Bar->preferred_width(), area.width() - 2 * inset);
		const auto        width    = std::max(least, wanted);
		const auto        left     = std::max(0, area.right() - inset - width + 1);
		const auto        geometry = QRect{ left, area.top() + bar_inset / 2, width, Bar->sizeHint().height() };
		if (Bar->geometry() != geometry) {
			Bar->setGeometry(geometry);
		}
		Bar->raise();
	}

	void editor_find::text_outdated()
	{
		// The marks were of the text before; an edit of this find's own is
		// found again by the one that made it.
		if (Applying) {
			return;
		}
		if (!shown()) {
			Matches.clear();
			Current.reset();
			return;
		}
		search(caret(), false);
	}
} // namespace bpr::qt
