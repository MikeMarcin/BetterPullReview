#ifndef BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_UNATTACHABLE_NOTICE_VIEW_HPP
#define BPR_SRC_ADAPTERS_QT_INCLUDE_BPR_QT_UNATTACHABLE_NOTICE_VIEW_HPP

#include "bpr/core/unattachable_comment.hpp"

#include <QString>
#include <QWidget>

#include <functional>
#include <vector>

class QLabel;

/// \file
/// \brief A draft comment GitHub cannot attach to its line, said as a
/// warning with its corrective actions beside it.
///
/// The owner, 2026-12-01: the "GitHub can't attach a comment to this line"
/// warning "is not clearly a warning, it needs at least a different backdrop
/// from the normal draft text. Further it should include the corrective
/// actions with it." The block is drawn on the warning look (the attention
/// amber), with the warning mark, why GitHub refuses the line in plain words,
/// and the actions the core offers: Move to the nearest changed line, Place
/// nearby (the agent's, in its accent), Post on file with a link to the line,
/// worded short so all three fit one row at the drawer's default width (owner,
/// 2026-12-01). The draft composer and Finish your review's held row draw the
/// same block from the same decision.
namespace bpr::qt {
	class quiet_push_button;

	/// \brief What the block says and offers, worded from the core's decision.
	struct unattachable_notice_presentation
	{
		struct action
		{
			core::unattachable_action Kind = core::unattachable_action::post_as_file_comment;
			QString                   Words;
			QString                   Tip;
			bool                      Enabled                                 = true;
			auto                      operator==(const action&) const -> bool = default;
		};
		/// Why GitHub takes no comment on the line, and what to do; empty
		/// hides the block.
		QString             Reason;
		std::vector<action> Actions;
		/// What the agent's placement came to: running, or why it moved
		/// nothing. Empty says nothing.
		QString Outcome;

		[[nodiscard]] auto says() const noexcept -> bool { return !Reason.isEmpty(); }
		auto               operator==(const unattachable_notice_presentation&) const -> bool = default;
	};

	/// \brief The words of the block for `aDecision`.
	/// \param aAgent The agent's name as the Agent tab says it ("Claude"); an
	/// empty name says "the agent".
	/// \param aCommit The commit a later-changed line was written on,
	/// abbreviated; used only for that reason.
	/// \param aRunning The agent is placing it now: Ask is shown disabled.
	/// \param aAsksFirst [[BPR-1736]]. Nothing is learned yet about GitHub
	/// taking a comment outside its diff: Post asks GitHub for the line once
	/// first, so the block says GitHub may not attach it, not that it can't.
	/// \param aJoinsReview [[BPR-2457]]. A review is in progress and takes a
	/// file comment (`core::decide_file_comment_destination`): Post on file
	/// adds the comment to it rather than posting now.
	/// \param aSuggestion [[BPR-2323]]. The comment holds a suggested change
	/// (`core::classify_review_body`), which needs a line GitHub attaches it
	/// to: where Post on file is offered, the block says the change goes on
	/// the file as a code block, without Commit suggestion.
	[[nodiscard]] auto unattachable_notice_of(const core::unattachable_comment_decision& aDecision, const QString& aAgent, const QString& aCommit, bool aRunning = false,
											  bool aAsksFirst = false, bool aJoinsReview = false, bool aSuggestion = false) -> unattachable_notice_presentation;

	class unattachable_notice_view final : public QWidget
	{
	public:
		/// \param aPrefix The object names' prefix: each part is named
		/// `<prefix>Reason`, `<prefix>Move`, `<prefix>Ask`, `<prefix>Post`
		/// and `<prefix>Outcome`; the block itself is `<prefix>`.
		explicit unattachable_notice_view(const QString& aPrefix, QWidget* aParent = nullptr);

		/// \brief The action pressed; the window's to perform.
		void set_dispatch(std::function<void(core::unattachable_action)> aDispatch);
		/// \brief Draws `aPresentation`, and shows the block while it says anything.
		void               present(const unattachable_notice_presentation& aPresentation);
		[[nodiscard]] auto presentation() const noexcept -> const unattachable_notice_presentation& { return Shown; }
		[[nodiscard]] auto reason_label() const noexcept -> QLabel* { return Reason; }
		[[nodiscard]] auto outcome_label() const noexcept -> QLabel* { return Outcome; }
		/// \brief The button of `aAction`, while it shows; null otherwise.
		[[nodiscard]] auto button_for(core::unattachable_action aAction) const -> quiet_push_button*;

	protected:
		void paintEvent(QPaintEvent* aEvent) override;
		void changeEvent(QEvent* aEvent) override;

	private:
		void restyle();

		unattachable_notice_presentation               Shown;
		std::function<void(core::unattachable_action)> Dispatch;
		QLabel*                                        Mark    = nullptr;
		QLabel*                                        Reason  = nullptr;
		QLabel*                                        Outcome = nullptr;
		quiet_push_button*                             Move    = nullptr;
		quiet_push_button*                             Ask     = nullptr;
		quiet_push_button*                             Post    = nullptr;
		bool                                           Styling = false;
	};
} // namespace bpr::qt

#endif
