#ifndef BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_EDITOR_FIND_HPP
#define BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_EDITOR_FIND_HPP

/// \file
/// \brief [[BPR-2672]]. Find and replace in the file Author's Edit view holds.
///
/// \details The owner, 2026-12-18: "In Author mode, edit file on disk doesn't
/// have line numbers. Doesn't have find and replace or just find in file."
/// This is the pane's own Find bar (`source_find_bar`, in its replace scope)
/// floating over the editor's top right corner, as it floats over a pane. It
/// reads the text the editor holds and nothing else. The core finds the
/// matches (`core::find_in_text`, the source search's own matcher), decides a
/// step (`core::step_text_find`) and what a replace changes
/// (`core::plan_replace`, `core::plan_replace_all`); a replace is one edit of
/// the editing model (`core::replace_ranges`), so the editor's undo takes it
/// back in one step. This marks the matches, keeps the match in front
/// selected and in view, and writes no file: Save is the Edit view's.

#include "bpr/core/diff_compute.hpp"

#include <QObject>
#include <QString>

#include <cstddef>
#include <functional>
#include <optional>
#include <string>
#include <vector>

class QWidget;

namespace bpr::qt {
	class appearance_profile;
	class source_find_bar;
	class suggestion_editor;

	/// \brief The find of one editor; the editor's page owns it.
	class editor_find final : public QObject
	{
	public:
		/// \param aEditor The editor searched. Its `FindOutdated` is taken.
		/// \param aHost The editor's parent, which the bar is made a child of
		/// and floats in, over the editor. Not the editor itself: an editor
		/// being typed in keeps Tab, and the bar's fields need it.
		/// \param aName What the bar says it searches ("file").
		editor_find(suggestion_editor& aEditor, QWidget& aHost, const QString& aName);

		/// \brief Shows the bar, with the replace row when asked and the file
		/// can be edited. A selection within one line seeds the query; the
		/// query typed before is otherwise kept and selected. The match at or
		/// after the caret comes in front.
		void open(bool aReplace);
		/// \brief Hides the bar and takes every mark off the text. The
		/// keyboard goes back to the editor unless the editor itself is going
		/// (\p aReturnFocus false). The query stays for the next time.
		void               close(bool aReturnFocus = true);
		[[nodiscard]] auto shown() const -> bool;
		/// \brief The next or previous match, wrapping at either end. With
		/// the bar closed and a query kept, it shows the bar and goes on from
		/// the caret, leaving the keyboard where it is.
		void step(bool aForward);
		/// \brief Replaces the match in front with the replacement and brings
		/// the next one in front.
		void replace();
		/// \brief Replaces every match, as one step of the editor's undo.
		void replace_all();
		/// \brief The editor became editable or read-only: Replace follows.
		void refresh_availability();
		/// \brief Called when the bar opened or closed or its matches
		/// changed, for whoever enables Next and Previous.
		void set_changed(std::function<void()> aChanged);
		/// \brief The bar's error colour, and the marks' wash and ring from
		/// the theme's find roles, as the review panes mark a match.
		void adopt_appearance(const appearance_profile& aProfile);

		[[nodiscard]] auto bar() const noexcept -> source_find_bar* { return Bar; }
		[[nodiscard]] auto match_count() const noexcept -> std::size_t { return Matches.size(); }
		[[nodiscard]] auto current_match() const noexcept -> std::optional<std::size_t> { return Current; }
		/// \brief Whether a query is held, shown or not.
		[[nodiscard]] auto has_query() const -> bool;

	protected:
		auto eventFilter(QObject* aWatched, QEvent* aEvent) -> bool override;

	private:
		/// Finds the bar's query in the editor's text. The match in front is
		/// the first at or after byte \p aFrom; it is selected and brought
		/// into view when \p aSelect.
		void search(std::size_t aFrom, bool aSelect);
		/// Shows and places the bar, with its replace row when asked.
		void               reveal(bool aReplace);
		void               present();
		void               show_current(bool aSelect);
		void               place_bar();
		void               text_outdated();
		[[nodiscard]] auto stale() const -> bool;
		[[nodiscard]] auto caret() const -> std::size_t;
		[[nodiscard]] auto seed() const -> QString;

		suggestion_editor&           Editor;
		QWidget&                     Host;
		source_find_bar*             Bar = nullptr;
		std::vector<core::byte_span> Matches;
		std::optional<std::size_t>   Current;
		std::function<void()>        Changed;
		bool                         Wrapped = false;
		/// More matches than one find holds: the count is the first of them.
		bool Limited = false;
		/// The query cannot be searched (too long).
		bool Refused = false;
		/// An edit of this find's own is being applied.
		bool Applying = false;
		/// What the matches were found for.
		std::string Searched;
		bool        SearchedCase = false;
		bool        SearchedWord = false;
	};
} // namespace bpr::qt

#endif // BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_EDITOR_FIND_HPP
