#ifndef BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_REPLIES_SHEET_HPP
#define BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_REPLIES_SHEET_HPP

#include "bpr/application/markdown_code_syntax.hpp"
#include "bpr/core/replies_view.hpp"

#include <QString>
#include <QWidget>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

class QLabel;
class QPushButton;
class QTextEdit;
class QVBoxLayout;

namespace bpr::qt {
	class appearance_profile;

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
	///
	/// The code is drawn as the comparison draws it (owner, 2026-12-10: "need
	/// syntax highlighting"): the theme's code ground, gutter and code font,
	/// each token in its role's colour, the commented line under the thread
	/// marks' amber. The sheet classifies nothing itself. It asks the
	/// window's one highlighter (`application::markdown_code_syntax_host`,
	/// the panes' classifier and definitions) for each excerpt by its file's
	/// path and takes the answer for an excerpt it shows; until an answer
	/// comes, and for a file no definition reads, the code is in its plain ink.
	class replies_sheet final : public QWidget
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
		~replies_sheet() override;
		replies_sheet(const replies_sheet&)                    = delete;
		auto operator=(const replies_sheet&) -> replies_sheet& = delete;

		void set_dispatch(dispatch aDispatch);
		/// \brief Shows the view for pull request `aNumber` (zero when unknown).
		void               present(const core::replies_view& aView, std::uint64_t aNumber);
		[[nodiscard]] auto shown() const noexcept -> const core::replies_view& { return Shown; }
		/// \brief Sends every reply's unsaved words through Edit.
		void commit_edits();
		/// \brief Puts the keyboard on the first reply's words, or on Done.
		void focus_first();

		/// \brief The theme's code colours, code font and tab stops, for the
		/// excerpts. Before any is handed the built-in palette of the
		/// window's own lightness and the system's fixed font stand in.
		void adopt_appearance(const appearance_profile& aProfile);
		/// \brief Where the excerpts' classification is asked for; every
		/// excerpt shown is asked about at once.
		void set_code_syntax_dispatch(std::function<void(std::vector<application::markdown_code_syntax_request>)> aDispatch);
		/// \brief Asks again for every excerpt shown (a dispatch bound later).
		void request_code_syntax();
		/// \brief Takes the spans of an excerpt this sheet shows; any other
		/// answer is left alone.
		void apply_code_syntax(const application::markdown_code_syntax_publication& aSpans);

		/// \brief The height that shows every reply at `aWidth` without
		/// scrolling: the sheet is as long as what it holds, up to the room
		/// the window gives it.
		[[nodiscard]] auto fitting_height(int aWidth) const -> int;
		/// \brief Called when what the sheet holds grows or shrinks (a reply
		/// listed or gone, a reply's words onto another line).
		void set_refit(std::function<void()> aRefit);

		[[nodiscard]] auto summary() const -> QString;
		[[nodiscard]] auto card_for(core::review_draft_id aDraft) const -> QWidget*;
		[[nodiscard]] auto editor_for(core::review_draft_id aDraft) const -> QTextEdit*;
		[[nodiscard]] auto hold_button_for(core::review_draft_id aDraft) const -> QPushButton*;
		[[nodiscard]] auto discard_button_for(core::review_draft_id aDraft) const -> QPushButton*;
		[[nodiscard]] auto done_button() const noexcept -> QPushButton* { return DoneButton; }
		/// \brief The reply's code excerpt; hidden while the reply has no code.
		[[nodiscard]] auto code_for(core::review_draft_id aDraft) const -> QWidget*;
		/// \brief How many tokens of the reply's excerpt are drawn in a
		/// syntax role's colour; none until its classification has come.
		[[nodiscard]] auto coloured_code_tokens_for(core::review_draft_id aDraft) const -> std::size_t;

	protected:
		auto eventFilter(QObject* aWatched, QEvent* aEvent) -> bool override;
		void keyPressEvent(QKeyEvent* aEvent) override;
		void changeEvent(QEvent* aEvent) override;
		void paintEvent(QPaintEvent* aEvent) override;

	private:
		struct card;
		struct look;
		void               update_card(card& aCard, const core::reply_view_entry& aEntry);
		[[nodiscard]] auto make_card(const core::reply_view_entry& aEntry) -> card&;
		void               commit(card& aCard);
		void               fit_editor(QTextEdit& aEditor) const;
		void               dress_head();
		void               redress();
		void               queue_refit();

		dispatch                                                                    Dispatch;
		core::replies_view                                                          Shown;
		std::uint64_t                                                               Number     = 0U;
		QWidget*                                                                    Head       = nullptr;
		QLabel*                                                                     Title      = nullptr;
		QLabel*                                                                     Summary    = nullptr;
		QPushButton*                                                                DoneButton = nullptr;
		QWidget*                                                                    Viewport   = nullptr;
		QWidget*                                                                    Cards      = nullptr;
		QVBoxLayout*                                                                CardColumn = nullptr;
		QLabel*                                                                     Empty      = nullptr;
		std::unique_ptr<look>                                                       Look;
		std::function<void(std::vector<application::markdown_code_syntax_request>)> CodeDispatch;
		std::function<void()>                                                       Refit;
		bool                                                                        RefitQueued = false;
		std::map<std::uint64_t, std::unique_ptr<card>>                              CardsById;
	};
} // namespace bpr::qt

#endif // BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_REPLIES_SHEET_HPP
