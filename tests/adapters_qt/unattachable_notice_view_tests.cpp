// The warning a draft comment GitHub cannot attach to its line shows (owner,
// 2026-12-01: "not clearly a warning ... it should include the corrective
// actions with it"): its words for each reason the core gives, its actions in
// the core's order with the agent's in its accent, and the block on Finish
// your review's held row.
#include "bpr/core/review_file_comment.hpp"
#include "bpr/qt/agent_feature.hpp"
#include "bpr/qt/quiet_push_button.hpp"
#include "bpr/qt/unattachable_notice_view.hpp"

#include <QApplication>
#include <QLabel>
#include <QVBoxLayout>
#include <QWidget>

#include <cstdlib>
#include <iostream>
#include <optional>
#include <vector>

namespace {
	using namespace bpr;
	using action = core::unattachable_action;

	void expect(const bool aValue, const char* aMessage)
	{
		if (!aValue) {
			std::cerr << "unattachable-notice-view:fail " << aMessage << '\n';
			std::exit(EXIT_FAILURE);
		}
	}

	auto decision(const core::unattachable_reason aReason, std::vector<action> aActions, const std::optional<std::uint32_t> aMove = std::nullopt, const core::diff_side aSide = core::diff_side::right)
		-> core::unattachable_comment_decision
	{
		return { .Reason = aReason, .Side = aSide, .Line = 44U, .MoveTo = aMove, .Actions = std::move(aActions) };
	}

	void words_for_each_reason()
	{
		const auto near = qt::unattachable_notice_of(decision(core::unattachable_reason::outside_changes, { action::move_to_line, action::post_as_file_comment }, 22U), QStringLiteral("Claude"), QString{ });
		expect(near.Reason == QStringLiteral("GitHub can't attach a comment to line 45: no change in this pull request is near it. Nothing is sent until you choose where it goes."), "the reason in plain words, and that nothing is sent");
		expect(near.Actions.size() == 2U && near.Actions[0].Kind == action::move_to_line && near.Actions[0].Words == QStringLiteral("Move to line 23")
				   && near.Actions[1].Words == QStringLiteral("Post on file"),
			   "Move names its line; Post on file is short (owner, 2026-12-01)");
		expect(near.Actions[1].Tip.contains(QStringLiteral("not part of a review")) && near.Actions[1].Tip.contains(QStringLiteral("links to line 45")) && near.Actions[0].Tip.contains(QStringLiteral("Your words stay as written")),
			   "each says what it does, and Post the line it links to");
		// [[BPR-2457]]. With a review in progress Post on file adds it there.
		const auto inReview = qt::unattachable_notice_of(decision(core::unattachable_reason::outside_changes, { action::move_to_line, action::post_as_file_comment }, 22U), QStringLiteral("Claude"), QString{ }, false, false, true);
		expect(inReview.Actions[1].Words == QStringLiteral("Post on file") && inReview.Actions[1].Tip.contains(QStringLiteral("Adds it to your review")) && inReview.Actions[1].Tip.contains(QStringLiteral("when you submit the review")),
			   "in a review, Post on file says it joins the review and is posted with it");
		const auto far = qt::unattachable_notice_of(decision(core::unattachable_reason::outside_changes, { action::ask_agent, action::post_as_file_comment }), QStringLiteral("Claude"), QString{ });
		expect(far.Actions[0].Words == QStringLiteral("Place nearby") && far.Actions[0].Tip.contains(QStringLiteral("Asks Claude")) && far.Actions[0].Enabled && far.Outcome.isEmpty(), "Place nearby, the agent named in its tip");
		const auto running = qt::unattachable_notice_of(decision(core::unattachable_reason::outside_changes, { action::ask_agent, action::post_as_file_comment }), QString{ }, QString{ }, true);
		expect(running.Actions[0].Words == QStringLiteral("Place nearby") && !running.Actions[0].Enabled && running.Outcome == QStringLiteral("Asking the agent where this comment goes…"),
			   "while it runs Place nearby waits and the block says so");
		const auto base = qt::unattachable_notice_of(decision(core::unattachable_reason::changed_after_merge_base, { action::post_as_file_comment }, std::nullopt, core::diff_side::left), QString{ }, QString{ });
		expect(base.Reason.startsWith(QStringLiteral("GitHub can't attach a comment to base line 45: it changed after the merge base")) && base.Actions[0].Tip.contains(QStringLiteral("links to base line 45")),
			   "a base line says so");
		const auto refused = qt::unattachable_notice_of(core::decide_held_file_comment(core::diff_side::right, 44U), QString{ }, QString{ });
		expect(refused.Reason.startsWith(QStringLiteral("This GitHub server doesn't take a comment on the file in a review")) && refused.Actions.size() == 1U && refused.Actions[0].Tip.contains(QStringLiteral("Posts it now")),
			   "a file comment GitHub refused in a review is posted on its own");
		const auto later = qt::unattachable_notice_of(decision(core::unattachable_reason::changed_by_later_commit, { action::post_as_file_comment }), QString{ }, QStringLiteral("abc1234"));
		expect(later.Reason.contains(QStringLiteral("a later commit changed it, and commit abc1234 shows no change near it")), "an outdated line names its commit");
		const auto range = qt::unattachable_notice_of(decision(core::unattachable_reason::range_outside_changes, { }), QString{ }, QString{ });
		expect(range.Reason.endsWith(QStringLiteral("Write it on one line near a change, or delete it.")) && range.Actions.empty(), "with nothing to offer it says what to do");
		// [[BPR-2323]]. A suggested change goes on the file only as code: the
		// block says so before Post, and Post's tip says it makes one.
		const auto code = qt::unattachable_notice_of(decision(core::unattachable_reason::outside_changes, { action::move_to_line, action::post_as_file_comment }, 22U), QString{ }, QString{ }, false, false, false, true);
		expect(code.Reason.endsWith(QStringLiteral("Nothing is sent until you choose where it goes. On the file, its suggested change becomes a code block, without Commit suggestion.")),
			   "a suggestion says it goes on the file as code");
		expect(code.Actions[1].Words == QStringLiteral("Post on file") && code.Actions[1].Tip.endsWith(QStringLiteral("Its suggested change is made a code block in the file's language first.")) && code.Actions[0].Tip == near.Actions[0].Tip,
			   "Post on file's tip says so too; Move's is unchanged");
		const auto noPost = qt::unattachable_notice_of(decision(core::unattachable_reason::range_outside_changes, { }), QString{ }, QString{ }, false, false, false, true);
		expect(noPost.Reason == range.Reason, "where Post on file is not offered nothing is said of the file");
	}

	void the_block()
	{
		auto host   = QWidget{ };
		auto layout = QVBoxLayout{ &host };
		auto view   = new qt::unattachable_notice_view{ QStringLiteral("probe"), &host };
		layout.addWidget(view);
		host.resize(280, 400);
		host.show();
		QApplication::processEvents();
		expect(view->isHidden(), "nothing to say: hidden");
		auto pressed = std::vector<action>{ };
		view->set_dispatch([&pressed](const action aAction) { pressed.push_back(aAction); });
		const auto shown = qt::unattachable_notice_of(decision(core::unattachable_reason::outside_changes, { action::ask_agent, action::post_as_file_comment }), QStringLiteral("Claude"), QString{ });
		view->present(shown);
		QApplication::processEvents();
		expect(view->isVisible() && view->reason_label()->text() == shown.Reason && view->accessibleDescription() == shown.Reason, "the warning shows, read whole by assistive technology");
		expect(view->button_for(action::move_to_line) == nullptr && view->button_for(action::ask_agent) != nullptr && view->button_for(action::post_as_file_comment) != nullptr, "exactly the actions offered");
		expect(qt::agent_run_control(*view->button_for(action::ask_agent)) && !qt::agent_run_control(*view->button_for(action::post_as_file_comment)), "Ask wears the agent's accent; Post does not");
		expect(view->findChild<QLabel*>(QStringLiteral("probeMark")) != nullptr && !view->findChild<QLabel*>(QStringLiteral("probeMark"))->pixmap().isNull(), "the warning mark is drawn");
		// No drawer pans sideways: at 280 pixels everything fits its width.
		for (auto* const child : view->findChildren<QWidget*>()) {
			if (child->isVisible()) {
				expect(child->geometry().right() <= view->width(), "every part fits the drawer's narrowest width");
			}
		}
		view->button_for(action::ask_agent)->click();
		view->button_for(action::post_as_file_comment)->click();
		expect(pressed == std::vector{ action::ask_agent, action::post_as_file_comment }, "each press reports its action");
		auto running = qt::unattachable_notice_of(decision(core::unattachable_reason::outside_changes, { action::ask_agent }), QStringLiteral("Claude"), QString{ }, true);
		view->present(running);
		QApplication::processEvents();
		expect(!view->button_for(action::ask_agent)->isEnabled() && view->outcome_label()->isVisible() && view->outcome_label()->text() == running.Outcome, "running: Ask waits and the outcome line says so");
		running.Outcome            = QStringLiteral("Claude found no line this comment fits. It is still on line 45.");
		running.Actions[0].Enabled = true;
		view->present(running);
		expect(view->outcome_label()->text() == running.Outcome && view->button_for(action::ask_agent)->isEnabled(), "a failure is said plainly, and Ask is offered again");
		view->present({ });
		expect(view->isHidden(), "attachable again: the block goes");
	}

	/// The owner, 2026-12-01: every action fits one row at the drawer's
	/// default width (375 pixels, the block inside the composer's margins).
	void all_actions_fit_one_row()
	{
		auto host   = QWidget{ };
		auto layout = QVBoxLayout{ &host };
		layout.setContentsMargins(12, 0, 12, 0);
		auto view = new qt::unattachable_notice_view{ QStringLiteral("row"), &host };
		layout.addWidget(view);
		host.resize(375, 400);
		host.show();
		view->present(qt::unattachable_notice_of(decision(core::unattachable_reason::outside_changes, { action::move_to_line, action::ask_agent, action::post_as_file_comment }, 22U), QStringLiteral("Claude"), QString{ }));
		QApplication::processEvents();
		host.layout()->activate();
		QApplication::processEvents();
		const auto top = view->button_for(action::move_to_line)->geometry().top();
		for (const auto kind : { action::move_to_line, action::ask_agent, action::post_as_file_comment }) {
			const auto* button = view->button_for(kind);
			expect(button->geometry().top() == top, "Move, Place nearby and Post on file share one row at the default width");
			expect(button->sizeHint().width() <= button->width(), "each button is as wide as its words");
		}
	}

} // namespace

auto main(int argc, char** argv) -> int
{
	QApplication application{ argc, argv };
	words_for_each_reason();
	the_block();
	all_actions_fit_one_row();
	std::cout << "unattachable-notice-view:pass\n";
	return EXIT_SUCCESS;
}
