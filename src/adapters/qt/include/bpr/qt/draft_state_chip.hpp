#ifndef BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_DRAFT_STATE_CHIP_HPP
#define BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_DRAFT_STATE_CHIP_HPP

#include "bpr/core/author_mode.hpp"

#include <QLabel>
#include <QPalette>

class QPainter;

namespace bpr::qt {
	/// \brief [[BPR-1852]]. "Draft", the way GitHub marks a draft pull
	/// request: a solid grey pill with a dashed ring before the word.
	///
	/// \details The owner, 2026-11-03: "I can only barely tell that my PR is
	/// a draft from the overview tab". The chip stands beside the pull
	/// request's name wherever it is shown (the title row and Overview's
	/// title) in the theme's own quiet ink, filled so it reads at a glance.
	/// The word is the label's text, so it is its accessible name; the shape
	/// is never the only sign. It takes no focus and performs nothing.
	///
	/// [[BPR-2684]]. The same chip says "Local" for a local draft that has
	/// no pull request on GitHub. The owner, 2026-12-18, of the words
	/// "· Local draft" trailing the title: "I don't understand why that's not
	/// a chip like draft is And it should probably just say local at that
	/// point." One shape, one place, one ink: the word is what differs, and
	/// the dashed ring means the same in both, a pull request not yet open
	/// for review. The core says which it is (`core::title_chip`).
	class draft_state_chip final : public QLabel
	{
	public:
		explicit draft_state_chip(QWidget* aParent = nullptr);

		/// \brief Says Draft (`title_chip::draft`, and the default) or Local
		/// (`title_chip::local`), with the name and tooltip that go with it.
		void               set_kind(core::title_chip aKind);
		[[nodiscard]] auto kind() const noexcept -> core::title_chip;

		[[nodiscard]] auto sizeHint() const -> QSize override;
		[[nodiscard]] auto minimumSizeHint() const -> QSize override;

	protected:
		void paintEvent(QPaintEvent* aEvent) override;

	private:
		core::title_chip Kind = core::title_chip::draft;
	};

	/// \brief [[BPR-2691]]. The chip's size for `aText` in `aFont`.
	[[nodiscard]] auto draft_state_chip_size(const QFont& aFont, const QString& aText) -> QSize;

	/// \brief [[BPR-2691]]. Paints the chip, its left edge at `aLeft` and
	/// centred on `aCentreY`: the chip itself, and Home's In preparation rows,
	/// which draw a local draft's Local where a row's reason goes.
	void paint_draft_state_chip(QPainter& aPainter, qreal aLeft, qreal aCentreY, const QPalette& aPalette, QPalette::ColorGroup aGroup, const QFont& aFont, const QString& aText);
} // namespace bpr::qt

#endif
