#ifndef BPR_SRC_ADAPTERS_QT_SRC_NAME_CONTROLS_ROW_HPP
#define BPR_SRC_ADAPTERS_QT_SRC_NAME_CONTROLS_ROW_HPP

#include <QLayout>

/// \file
/// \brief RFC-BPR-0136 ([[BPR-2547]]). A settings row, its name and then its
/// controls, that keeps its words at any font rather than widen Settings.
namespace bpr::qt::detail {
	/// \brief Lays out a row's name and its controls: side by side while both
	/// fit, and the name above the controls when they do not.
	///
	/// \details Side by side, the controls keep their own width (their size
	/// hint) and the name gives up its column, down to its own words, before
	/// the controls are narrowed, as a box layout of the name and each control
	/// would. Narrower still, the controls take what the name leaves and, when
	/// they can (a `wrapping_row`), wrap under their own start. Only when the
	/// name and the controls' narrowest form do not fit side by side does the
	/// name stand above the controls, which then have the whole width.
	///
	/// Side by side, the name stands at the row's top, as tall as the
	/// controls' first line, so its words line up with that line however many
	/// lines the controls take.
	///
	/// The first item added is the name, the second the controls; it holds
	/// no others.
	class name_controls_row final : public QLayout
	{
	public:
		explicit name_controls_row(QWidget* aParent = nullptr, int aHorizontalSpacing = 6, int aVerticalSpacing = 4);
		~name_controls_row() override;
		name_controls_row(const name_controls_row&)                    = delete;
		auto operator=(const name_controls_row&) -> name_controls_row& = delete;

		/// \brief Adds \p aLayout as the controls, its widgets kept children
		/// of the row's widget.
		void add_controls_layout(QLayout* aLayout);
		/// \brief [[BPR-2546]]. Controls that are never narrowed below their
		/// size hint (buttons that keep their words): beside the name only
		/// while they fit whole, and at their own width, from the start,
		/// under it.
		void set_controls_whole(bool aWhole);
		/// \brief [[BPR-2599]]. Controls that stand at the row's trailing
		/// edge, beside the name or under it, as a head's action does after
		/// a stretch; the name keeps the leading edge.
		void set_controls_trailing(bool aTrailing);
		/// \brief Whether the name stands above the controls at `aWidth`.
		[[nodiscard]] auto stacked_at(int aWidth) const -> bool;
		void               addItem(QLayoutItem* aItem) override;
		[[nodiscard]] auto count() const -> int override;
		[[nodiscard]] auto itemAt(int aIndex) const -> QLayoutItem* override;
		[[nodiscard]] auto takeAt(int aIndex) -> QLayoutItem* override;
		[[nodiscard]] auto expandingDirections() const -> Qt::Orientations override;
		[[nodiscard]] auto hasHeightForWidth() const -> bool override;
		[[nodiscard]] auto heightForWidth(int aWidth) const -> int override;
		[[nodiscard]] auto minimumSize() const -> QSize override;
		[[nodiscard]] auto sizeHint() const -> QSize override;
		void               setGeometry(const QRect& aRect) override;

	private:
		/// \brief Places the two items in \p aRect (or only measures, when
		/// \p aPlace is false) and returns the height they take.
		auto arrange(const QRect& aRect, bool aPlace) const -> int;
		/// \brief The narrowest the controls are laid out at.
		[[nodiscard]] auto controls_least() const -> int;

		QLayoutItem* Name     = nullptr;
		QLayoutItem* Controls = nullptr;
		int          HorizontalSpacing;
		int          VerticalSpacing;
		bool         ControlsWhole    = false;
		bool         ControlsTrailing = false;
	};
} // namespace bpr::qt::detail

#endif // BPR_SRC_ADAPTERS_QT_SRC_NAME_CONTROLS_ROW_HPP
