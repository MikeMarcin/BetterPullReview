#ifndef BPR_SRC_ADAPTERS_QT_SRC_REPORT_PAGE_FIND_HPP
#define BPR_SRC_ADAPTERS_QT_SRC_REPORT_PAGE_FIND_HPP

/// \file
/// \brief [[BPR-2643]]. Find on a report's page.
///
/// \details The owner, 2026-12-15, of the Feedback report: "I wish cmd+f
/// find worked on this page." No report page had a find. This is the pane's
/// own Find bar (`source_find_bar`, in its page scope) over the words a page
/// of widgets shows: its labels, its rendered bodies and its controls' text,
/// in reading order. It reads nothing but what the page already presents and
/// starts no effect. The core decides the step and its wrap
/// (`core::step_report_find`); this finds the words, marks the match in
/// front and scrolls it into view.

#include <QObject>
#include <QPointer>
#include <QString>

#include <cstddef>
#include <functional>
#include <optional>
#include <string>
#include <vector>

class QScrollArea;
class QWidget;

namespace bpr::qt {
	class source_find_bar;

	/// \brief The find of one report page; the page owns it.
	class report_page_find final : public QObject
	{
	public:
		/// \param aPage The report's page: every part searched is its child.
		/// \param aScroll The page's list, which a match is scrolled into.
		/// \param aRow The row of the page the bar stands in, hidden while
		/// Find is closed. The bar is made its child, at its trailing end.
		/// \param aName What the bar says it searches ("Feedback report").
		report_page_find(QWidget& aPage, QScrollArea& aScroll, QWidget& aRow, const QString& aName);

		/// \brief Shows the bar with the keyboard in its field. The query
		/// typed before is kept and selected.
		void open();
		/// \brief Hides the bar and takes every mark off the page. The
		/// keyboard goes back to the page unless the page itself is going
		/// (\p aReturnFocus false).
		void close(bool aReturnFocus = true);
		/// \brief Called when the bar opened or closed or its matches
		/// changed, for whoever enables Next and Previous.
		void               set_changed(std::function<void()> aChanged);
		[[nodiscard]] auto shown() const -> bool;
		/// \brief The next or previous match, wrapping at either end.
		void step(bool aForward);
		/// \brief The page's parts were built again: the same query is found
		/// in the new parts, and the match in front stays the same ordinal
		/// where it still exists.
		void page_changed();

		[[nodiscard]] auto bar() const noexcept -> source_find_bar* { return Bar; }
		[[nodiscard]] auto match_count() const noexcept -> std::size_t { return Matches.size(); }
		[[nodiscard]] auto current_match() const noexcept -> std::optional<std::size_t> { return Current; }
		/// \brief The part holding the match in front; null with none.
		[[nodiscard]] auto current_part() const -> QWidget*;
		/// \brief The words of the match in front, as the page shows them.
		[[nodiscard]] auto current_text() const -> QString;

	protected:
		auto eventFilter(QObject* aWatched, QEvent* aEvent) -> bool override;

	private:
		struct match
		{
			QPointer<QWidget> Part;
			/// In the part's own text, as its widget counts positions.
			int     Start  = 0;
			int     Length = 0;
			QString Text;
		};

		void search(bool aKeepCurrent);
		void present();
		void mark();
		void unmark();
		void place_bar();
		void place_outline();

		QWidget&         Page;
		QScrollArea&     Scroll;
		QWidget&         Row;
		source_find_bar* Bar = nullptr;
		/// A sibling of the marked part while it marks one, so it scrolls and
		/// clips with it; the page's parts are built again under it, so it is
		/// made again when one took it along.
		QPointer<QWidget>          Outline;
		std::vector<match>         Matches;
		std::optional<std::size_t> Current;
		QPointer<QWidget>          Marked;
		/// The marked label's interaction flags and focus policy before the
		/// mark, to give back.
		int                   MarkedFlags = -1;
		Qt::FocusPolicy       MarkedFocus = Qt::NoFocus;
		std::function<void()> Changed;
		bool                  Wrapped   = false;
		bool                  Searching = false;
		/// What the matches were found for.
		std::string Searched;
		bool        SearchedCase = false;
		bool        SearchedWord = false;
	};
} // namespace bpr::qt

#endif // BPR_SRC_ADAPTERS_QT_SRC_REPORT_PAGE_FIND_HPP
