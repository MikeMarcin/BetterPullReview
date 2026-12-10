#ifndef BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_REPLIES_SHEET_HPP
#define BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_REPLIES_SHEET_HPP

#include "bpr/core/replies_view.hpp"

#include <QFrame>
#include <QString>

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>

class QLabel;
class QPushButton;
class QTextEdit;
class QVBoxLayout;

namespace bpr::qt {
	/// \brief RFC-BPR-0145 AC07 ([[BPR-2573]]). The replies view: every unsent
	/// draft reply of the pull request on one sheet, read in one pass.
	/// \details The owner's choice in the design round (candidate B,
	/// `docs/design/address-feedback-v1`). Each reply shows who raised the
	/// conversation, its file and line, the comment it answers, the code that
	/// comment is on and the item's disposition; beneath, the draft, editable
	/// where it stands, with Hold back (or Send with the rest) and Discard. It
	/// presents the core's `replies_view` and decides nothing: every gesture
	/// goes out through the dispatch, by draft identity. A card is updated in
	/// place, so a reply being written and the keyboard's place survive a
	/// refresh. Tab walks each reply's words, Hold back and Discard in order;
	/// Escape or Done closes the sheet, keeping what was written.
	class replies_sheet final : public QFrame
	{
	public:
		struct dispatch
		{
			/// New words for a reply, once its editor loses focus or the sheet closes.
			std::function<void(core::review_draft_id, std::string)> Edit;
			/// Hold back (true) or Send with the rest (false), with the
			/// reply's words as they stand, in one change.
			std::function<void(core::review_draft_id, bool, std::string)> HoldBack;
			std::function<void(core::review_draft_id)>                    Discard;
			std::function<void()>                                         Done;
		};

		explicit replies_sheet(QWidget* aParent = nullptr);

		void set_dispatch(dispatch aDispatch);
		/// \brief Shows the view for pull request `aNumber` (zero when unknown).
		void               present(const core::replies_view& aView, std::uint64_t aNumber);
		[[nodiscard]] auto shown() const noexcept -> const core::replies_view& { return Shown; }
		/// \brief Sends every reply's unsaved words through Edit.
		void commit_edits();
		/// \brief Puts the keyboard on the first reply's words, or on Done.
		void focus_first();

		[[nodiscard]] auto summary() const -> QString;
		[[nodiscard]] auto card_for(core::review_draft_id aDraft) const -> QFrame*;
		[[nodiscard]] auto editor_for(core::review_draft_id aDraft) const -> QTextEdit*;
		[[nodiscard]] auto hold_button_for(core::review_draft_id aDraft) const -> QPushButton*;
		[[nodiscard]] auto discard_button_for(core::review_draft_id aDraft) const -> QPushButton*;
		[[nodiscard]] auto done_button() const noexcept -> QPushButton* { return DoneButton; }

	protected:
		void keyPressEvent(QKeyEvent* aEvent) override;
		void changeEvent(QEvent* aEvent) override;

	private:
		struct card;
		void               update_card(card& aCard, const core::reply_view_entry& aEntry);
		[[nodiscard]] auto make_card(const core::reply_view_entry& aEntry) -> card&;
		void               commit(card& aCard);
		void               fit_editor(QTextEdit& aEditor) const;

		dispatch                                       Dispatch;
		core::replies_view                             Shown;
		std::uint64_t                                  Number     = 0U;
		QLabel*                                        Summary    = nullptr;
		QPushButton*                                   DoneButton = nullptr;
		QWidget*                                       Cards      = nullptr;
		QVBoxLayout*                                   CardColumn = nullptr;
		QLabel*                                        Empty      = nullptr;
		std::map<std::uint64_t, std::unique_ptr<card>> CardsById;
	};
} // namespace bpr::qt

#endif // BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_REPLIES_SHEET_HPP
