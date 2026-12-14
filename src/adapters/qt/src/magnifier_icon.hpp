#ifndef BPR_SRC_ADAPTERS_QT_SRC_MAGNIFIER_ICON_HPP
#define BPR_SRC_ADAPTERS_QT_SRC_MAGNIFIER_ICON_HPP

#include <QIcon>

class QColor;

/// \file
/// \brief The magnifier a search or filter field carries at its leading edge.
/// Settings' sidebar search drew it first ([[BPR-1289]]); the Colours card's
/// filter wears the same one ([[BPR-2039]]) so both read as a search by shape.
namespace bpr::qt::detail {
	/// \brief A magnifier drawn in `aInk` at the sizes and scales a
	/// `QLineEdit` action may ask for.
	[[nodiscard]] auto magnifier_icon(const QColor& aInk) -> QIcon;
} // namespace bpr::qt::detail

#endif
