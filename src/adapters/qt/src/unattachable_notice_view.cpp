#include "bpr/qt/unattachable_notice_view.hpp"

#include "agent_card_frame.hpp"
#include "bpr/qt/agent_feature.hpp"
#include "bpr/qt/quiet_push_button.hpp"
#include "conversation_glyphs.hpp"
#include "wrapping_row.hpp"

#include <QEvent>
#include <QHBoxLayout>
#include <QLabel>
#include <QPalette>
#include <QVBoxLayout>

#include <utility>

namespace bpr::qt {
	namespace {
		using action = core::unattachable_action;

		[[nodiscard]] auto one_based(const std::uint32_t aLine) -> qulonglong { return static_cast<qulonglong>(aLine) + 1U; }

		/// "line 45", or "base line 45" on the left.
		[[nodiscard]] auto line_words(const core::diff_side aSide, const std::uint32_t aLine) -> QString
		{
			return aSide == core::diff_side::left ? QStringLiteral("base line %1").arg(one_based(aLine)) : QStringLiteral("line %1").arg(one_based(aLine));
		}
	} // namespace

	auto unattachable_notice_of(const core::unattachable_comment_decision& aDecision, const QString& aAgent, const QString& aCommit, const bool aRunning, const bool aAsksFirst,
								const bool aJoinsReview, const bool aSuggestion) -> unattachable_notice_presentation
	{
		const auto agent = aAgent.isEmpty() ? QStringLiteral("the agent") : aAgent;
		const auto here  = line_words(aDecision.Side, aDecision.Line);
		auto       why   = QString{ };
		switch (aDecision.Reason) {
		case core::unattachable_reason::server_refused_line:
			why = QStringLiteral("GitHub refused to attach the comment to %1. Your draft is kept.").arg(here);
			break;
		case core::unattachable_reason::patch_unavailable:
			why = QStringLiteral("GitHub’s diff is unavailable for this file, so line placement can’t be checked.");
			break;
		case core::unattachable_reason::outside_changes:
			why = aAsksFirst ? QStringLiteral("GitHub may not attach a comment to %1: no change in this pull request is near it.").arg(here)
							 : QStringLiteral("GitHub can't attach a comment to %1: no change in this pull request is near it.").arg(here);
			break;
		case core::unattachable_reason::changed_after_merge_base:
			why = QStringLiteral("GitHub can't attach a comment to %1: it changed after the merge base, where GitHub counts base lines.").arg(here);
			break;
		case core::unattachable_reason::changed_by_later_commit:
			why = aCommit.isEmpty() ? QStringLiteral("GitHub can't attach a comment to %1: a later commit changed it.").arg(here)
									: QStringLiteral("GitHub can't attach a comment to %1: a later commit changed it, and commit %2 shows no change near it.").arg(here, aCommit);
			break;
		case core::unattachable_reason::range_outside_changes:
			why = QStringLiteral("GitHub can't attach a comment to these lines: some of them are not near a change, and a comment on several lines can't go on the file.");
			break;
		case core::unattachable_reason::file_comment_refused_in_review:
			// [[BPR-2457]]. Learned from GitHub's own refusal of a review.
			why = QStringLiteral("This GitHub server doesn't take a comment on the file in a review, so this one can't go with it.");
			break;
		}
		auto shown   = unattachable_notice_presentation{ };
		shown.Reason = aDecision.Actions.empty() ? (aDecision.Reason == core::unattachable_reason::patch_unavailable
														? QStringLiteral("%1 Write it on one line to post it on the file.").arg(why)
														: QStringLiteral("%1 Write it on one line near a change, or delete it.").arg(why))
												 : QStringLiteral("%1 Nothing is sent until you choose where it goes.").arg(why);
		// [[BPR-2323]]. A suggested change on the file can only be shown as
		// code: said before Post, which makes it one.
		const auto code = aSuggestion && aDecision.offers(action::post_as_file_comment);
		if (code) {
			shown.Reason += QStringLiteral(" On the file, its suggested change becomes a code block, without Commit suggestion.");
		}
		for (const auto kind : aDecision.Actions) {
			switch (kind) {
			case action::move_to_line: {
				const auto target = line_words(aDecision.Side, aDecision.MoveTo.value_or(aDecision.Line));
				shown.Actions.push_back({ .Kind    = kind,
										  .Words   = QStringLiteral("Move to %1").arg(target),
										  .Tip     = QStringLiteral("Moves this comment to %1, the nearest line GitHub can attach it to. Your words stay as written.").arg(target),
										  .Enabled = true });
				break;
			}
			case action::ask_agent:
				// The owner, 2026-12-01: short enough that every action fits
				// one row at the drawer's default width; the agent's run keeps
				// its accent.
				shown.Actions.push_back({ .Kind    = kind,
										  .Words   = QStringLiteral("Place nearby"),
										  .Tip     = QStringLiteral("Asks %1 to read the file and name a nearby line GitHub can attach this comment to. It moves only to such a line, and nothing is posted.").arg(agent),
										  .Enabled = !aRunning });
				break;
			case action::post_as_file_comment: {
				// [[BPR-2457]]. Into the review in progress, or now on its own.
				auto tip = aJoinsReview ? QStringLiteral("Adds it to your review as a comment on the file that links to %1. It is posted when you submit the review.").arg(here)
					: aAsksFirst        ? QStringLiteral("Posts it now, on its own. GitHub is asked for %1 first; if it refuses, it is a comment on the file that links to %1. It is not part of a review.").arg(here)
										: QStringLiteral("Posts it now, on its own, as a comment on the file that links to %1. It is not part of a review.").arg(here);
				if (code) {
					tip += QStringLiteral(" Its suggested change is made a code block in the file's language first.");
				}
				shown.Actions.push_back({ .Kind = kind, .Words = QStringLiteral("Post on file"), .Tip = std::move(tip), .Enabled = true });
				break;
			}
			}
		}
		if (aRunning) {
			shown.Outcome = QStringLiteral("Asking %1 where this comment goes…").arg(agent);
		}
		return shown;
	}

	unattachable_notice_view::unattachable_notice_view(const QString& aPrefix, QWidget* aParent)
		: QWidget{ aParent }
	{
		setObjectName(aPrefix);
		setAccessibleName(QStringLiteral("Placement warning"));
		auto* const across = new QHBoxLayout{ this };
		across->setContentsMargins(10, 9, 10, 9);
		across->setSpacing(8);
		Mark = new QLabel{ this };
		Mark->setObjectName(aPrefix + QStringLiteral("Mark"));
		Mark->setFixedSize(16, 16);
		Mark->setAccessibleName(QStringLiteral("Warning"));
		across->addWidget(Mark, 0, Qt::AlignTop);
		auto* const column = new QVBoxLayout{ };
		column->setContentsMargins(0, 0, 0, 0);
		column->setSpacing(6);
		Reason = new QLabel{ this };
		Reason->setObjectName(aPrefix + QStringLiteral("Reason"));
		Reason->setWordWrap(true);
		Reason->setTextFormat(Qt::PlainText);
		Reason->setTextInteractionFlags(Qt::TextSelectableByMouse);
		column->addWidget(Reason);
		auto* const actions = new detail::wrapping_row{ nullptr, 6, 4 };
		const auto  make    = [this, actions](const QString& aName, const action aKind) {
			auto* const button = new quiet_push_button{ this };
			button->setObjectName(aName);
			// A chip paints its whole rect: laid out by a bezel it does not
			// have, it is drawn over its neighbour under the macOS style.
			button->setAttribute(Qt::WA_LayoutUsesWidgetRect);
			button->set_word_wrap(true);
			button->setFocusPolicy(Qt::StrongFocus);
			button->hide();
			connect(button, &QPushButton::clicked, this, [this, aKind] {
				if (Dispatch) {
					Dispatch(aKind);
				}
			});
			actions->addWidget(button);
			return button;
		};
		Move = make(aPrefix + QStringLiteral("Move"), action::move_to_line);
		Ask  = make(aPrefix + QStringLiteral("Ask"), action::ask_agent);
		Post = make(aPrefix + QStringLiteral("Post"), action::post_as_file_comment);
		// Ask the agent is a run: it wears the agent's accent.
		wear_agent_accent(*Ask, palette());
		column->addLayout(actions);
		Outcome = new QLabel{ this };
		Outcome->setObjectName(aPrefix + QStringLiteral("Outcome"));
		Outcome->setWordWrap(true);
		Outcome->setTextFormat(Qt::PlainText);
		Outcome->hide();
		column->addWidget(Outcome);
		across->addLayout(column, 1);
		restyle();
		hide();
	}

	void unattachable_notice_view::set_dispatch(std::function<void(core::unattachable_action)> aDispatch) { Dispatch = std::move(aDispatch); }

	void unattachable_notice_view::present(const unattachable_notice_presentation& aPresentation)
	{
		if (aPresentation == Shown && isVisible() == aPresentation.says()) {
			return;
		}
		Shown = aPresentation;
		Reason->setText(aPresentation.Reason);
		// Assistive technology reads the warning whole, without opening it.
		setAccessibleDescription(aPresentation.Reason);
		for (auto* const button : { Move, Ask, Post }) {
			button->hide();
		}
		for (const auto& shown : aPresentation.Actions) {
			auto* const button = shown.Kind == action::move_to_line ? Move : shown.Kind == action::ask_agent ? Ask
																											 : Post;
			button->setText(shown.Words);
			button->setAccessibleName(shown.Words);
			button->setToolTip(shown.Tip);
			button->setAccessibleDescription(shown.Tip);
			button->setEnabled(shown.Enabled);
			button->show();
		}
		Outcome->setText(aPresentation.Outcome);
		Outcome->setAccessibleName(aPresentation.Outcome);
		Outcome->setVisible(!aPresentation.Outcome.isEmpty());
		setVisible(aPresentation.says());
		updateGeometry();
		update();
	}

	auto unattachable_notice_view::button_for(const core::unattachable_action aAction) const -> quiet_push_button*
	{
		auto* const button = aAction == action::move_to_line ? Move : aAction == action::ask_agent ? Ask
																								   : Post;
		return button != nullptr && !button->isHidden() ? button : nullptr;
	}

	void unattachable_notice_view::paintEvent(QPaintEvent* /*aEvent*/)
	{
		agent_card::paint_card(*this, agent_card::card_look::warning);
	}

	void unattachable_notice_view::changeEvent(QEvent* aEvent)
	{
		QWidget::changeEvent(aEvent);
		if (!Styling && (aEvent->type() == QEvent::PaletteChange || aEvent->type() == QEvent::ApplicationPaletteChange || aEvent->type() == QEvent::StyleChange)) {
			restyle();
		}
	}

	void unattachable_notice_view::restyle()
	{
		Styling           = true;
		const auto ground = palette();
		const auto ink    = agent_card::warning_ink(ground);
		const auto side   = 16;
		Mark->setPixmap(conversation_icon(conversation_glyph::warning, ink).pixmap(QSize{ side, side }, devicePixelRatioF()));
		// The agent's words are its accent's; the outcome says what the agent did.
		auto outcome = Outcome->palette();
		outcome.setColor(QPalette::WindowText, agent_accent(ground));
		Outcome->setPalette(outcome);
		wear_agent_accent(*Ask, ground);
		Styling = false;
	}
} // namespace bpr::qt
