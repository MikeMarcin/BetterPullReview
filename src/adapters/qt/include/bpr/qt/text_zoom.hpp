#ifndef BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_TEXT_ZOOM_HPP
#define BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_TEXT_ZOOM_HPP

#include "bpr/core/appearance_model.hpp"

#include <QFont>
#include <QWidget>

#include <cstdint>
#include <functional>

/// \file
/// \brief The text zoom: conversations and reports drawn larger or smaller.
///
/// \details The appearance host decides the zoom (`core::ui_font_settings`'s
/// `ZoomPercent`) and the composition hands it to the window. Here it reaches
/// the screen. A reading surface is one widget whose whole subtree reads:
/// a chat's transcript, a chat's question field, the comment cards, a
/// report's page. What stands around them (tabs, headers, chips, the drawer's
/// own tools) keeps the interface's size, so a narrow drawer stays sound at
/// any zoom.
///
/// Qt has no relative font size, and the parts of a surface set their own
/// fonts in many ways: inherited, emphasised from `font()`, made smaller from
/// it, or handed whole (the code font). A zoom therefore rescales every font
/// the surface draws by the ratio of the new zoom to the old one, parents
/// first, taking each part's size before any of them moves. A part that
/// follows its parent has already moved when it is reached and is left
/// alone. A font a part is handed whole is taken through `at_text_zoom` by
/// the part, so it arrives at the zoom in effect. A part's size must
/// therefore never be an absolute number of points: a part made after a zoom
/// would take that number unzoomed, and the next zoom would scale it from
/// the wrong size.
namespace bpr::qt {
	/// \brief Makes \p aRoot a reading surface: its window's text zoom scales
	/// everything drawn inside it.
	///
	/// \details It takes the window's zoom when first shown and whenever it
	/// moves to another parent, so a surface made after a zoom (a side chat
	/// opened later) shows at it. Surfaces do not nest.
	void make_text_zoom_root(QWidget& aRoot);

	/// \brief Ends \p aRoot's being a reading surface: everything drawn
	/// inside it returns to the interface's size, and a zoom no longer
	/// reaches it.
	///
	/// \details For a part that reads in one place and is chrome in another:
	/// the tour editor is a document in the tour's tab and the drawer's
	/// route beside the code. `make_text_zoom_root` makes it one again, at
	/// its window's zoom at once.
	void end_text_zoom_root(QWidget& aRoot);

	/// \brief Keeps \p aPart and what it holds at the interface's size inside a
	/// reading surface: a row of choices (the suggested prompts) that a zoom
	/// would only cut to an ellipsis in a narrow drawer.
	void keep_interface_size(QWidget& aPart);

	/// \brief Keeps every native push button inside \p aHolder, made now or
	/// later, at the interface's size.
	///
	/// \details The platform draws a native button's bezel at its own
	/// heights: on macOS a push button set in a larger font becomes a square
	/// bezel, unlike its neighbours. Inside a zoomed document (the tour's
	/// tab) such a button keeps its own look and size, as a drawer's chips
	/// do. A `quiet_push_button` paints its own face and zooms with the text.
	void keep_native_buttons_at_interface_size(QWidget& aHolder);

	/// \brief Sets \p aWindow's text zoom and draws every reading surface in
	/// it at that zoom.
	///
	/// \returns Whether the zoom moved.
	auto set_text_zoom(QWidget& aWindow, std::uint32_t aPercent) -> bool;

	/// \brief The text zoom \p aWindow draws its reading surfaces at.
	[[nodiscard]] auto text_zoom_percent(const QWidget& aWindow) -> std::uint32_t;

	/// \brief The reading surface \p aWidget is drawn in, or none.
	[[nodiscard]] auto text_zoom_root_of(const QWidget& aWidget) -> const QWidget*;

	/// \brief The scale \p aWidget is drawn at: its reading surface's zoom, or
	/// 1 outside any.
	[[nodiscard]] auto text_zoom_factor(const QWidget& aWidget) -> qreal;

	/// \brief \p aFont as \p aWidget draws it: scaled by its reading surface's
	/// zoom.
	///
	/// \details For a font a part is handed whole rather than inheriting
	/// (the profile's code font), which the zoom of its surface would
	/// otherwise never reach.
	[[nodiscard]] auto at_text_zoom(QFont aFont, const QWidget& aWidget) -> QFont;

	/// \brief Sends ⌘-scroll (Ctrl+wheel) and pinch over \p aWindow's reading
	/// surfaces to \p aDispatch as zoom steps.
	///
	/// \details One step per wheel notch or per 0.15 of pinch, as over the
	/// comparison's code. Without it a read-only text view zooms itself, by
	/// an amount no setting holds and nothing else follows.
	void route_text_zoom_gestures(QWidget& aWindow, std::function<void(core::zoom_step)> aDispatch);
} // namespace bpr::qt

#endif // BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_TEXT_ZOOM_HPP
