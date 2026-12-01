/// \file
/// \brief A draft comment GitHub cannot attach to its line, and the
/// corrective action the reviewer chose (owner, 2026-12-01). The core decided
/// why and what is offered; here the host performs the choice on the draft
/// shown: Move takes its words to the nearest changed line through the line's
/// own draft, as a note's promotion does, and deletes the old draft once the
/// new one holds them; Ask the agent sends the core's question as an Agent tab
/// turn of its own, and the core checks the line it names before the same
/// Move. Post on the file is the drawer's own Publish, which the window
/// performs. Nothing here publishes, and nothing moves without the press.

#include "github_application/window_composition.hpp"

#include "bpr/qt/agent_tab_view.hpp"
#include "bpr/qt/diff_workbench.hpp"

#include <QStatusBar>

#include <utility>

namespace bpr::app {
	namespace {
		[[nodiscard]] auto line_words(const core::diff_side aSide, const std::uint32_t aLine) -> QString
		{
			return aSide == core::diff_side::left ? QStringLiteral("base line %1").arg(static_cast<qulonglong>(aLine) + 1U)
												  : QStringLiteral("line %1").arg(static_cast<qulonglong>(aLine) + 1U);
		}
	} // namespace

	auto github_application::implementation::agent_ready_now() const -> bool
	{
#if defined(BPR_AGENT_INTEGRATIONS)
		return Window != nullptr && Window->agent_tab() != nullptr && Window->agent_tab()->setup_readiness() == qt::agent_setup_readiness::ready;
#else
		return false;
#endif
	}

	auto github_application::implementation::occupied_lines(const core::source_line_ref& aAnchor, const std::optional<core::review_draft_id> aExcept) const -> std::vector<std::uint32_t>
	{
		auto lines = std::vector<std::uint32_t>{ };
		if (!SharedDrafts) {
			return lines;
		}
		for (const auto& saved : SharedDrafts->recovery_snapshot()) {
			const auto& draft = saved.Draft;
			if (std::optional{ draft.Id } != aExcept && draft.State == core::review_draft_state::drafting && !draft.ReplyToThread && !draft.Body.empty()
				&& draft.Anchor.Comparison == aAnchor.Comparison && draft.Anchor.Side == aAnchor.Side) {
				lines.push_back(draft.Anchor.Line);
			}
		}
		return lines;
	}

	auto github_application::implementation::shown_own_side_lines() const -> std::optional<core::line_correspondence>
	{
		if (!ReviewDraft || !SelectedDiffPublication) {
			return std::nullopt;
		}
		const auto side = ReviewDraft->Anchor.Side;
		if (!SelectedDiffPublication->Key.Filter) {
			// A base line is GitHub's only when its document is the merge base's.
			if (side == core::diff_side::left && !(ReviewSourceMaterial && ReviewSourceMaterial->BaseNumberedAsGitHub)) {
				return std::nullopt;
			}
			const auto bytes  = SelectedDiffPublication->Request.File.CurrentPath.generic_u8string();
			const auto source = whole_diff_source(std::string{ bytes.begin(), bytes.end() });
			return source ? source->BaseToHead : std::nullopt;
		}
		const auto source = filtered_comment_source();
		if (!source || !source->Lines) {
			return std::nullopt;
		}
		const auto own = side == core::diff_side::right ? source->Diff.Right == source->Head : source->Diff.Left == source->MergeBase;
		return own ? source->Lines->BaseToHead : std::nullopt;
	}

	void github_application::implementation::act_on_unattachable_draft(const core::review_draft_id aDraft, const core::unattachable_action aAction, const core::unattachable_comment_decision& aDecision)
	{
		if (Closing || Window == nullptr || !ReviewDraft || ReviewDraft->Id != aDraft || ReviewDraft->Anchor.Side != aDecision.Side || ReviewDraft->Anchor.Line != aDecision.Line) {
			return;
		}
		switch (aAction) {
		case core::unattachable_action::move_to_line:
			if (aDecision.MoveTo) {
				move_shown_draft(*aDecision.MoveTo, QStringLiteral("Moved your comment to %1.").arg(line_words(aDecision.Side, *aDecision.MoveTo)));
			}
			return;
		case core::unattachable_action::ask_agent:
			ask_agent_to_place_shown_draft(aDecision);
			return;
		case core::unattachable_action::post_as_file_comment:
			// The window's own Publish, chosen.
			return;
		}
	}

	void github_application::implementation::move_shown_draft(const std::uint32_t aLine, QString aSaid)
	{
		auto* const surface = Window != nullptr ? Window->comparison_surface() : nullptr;
		if (Closing || surface == nullptr || !ReviewDraft || !SharedDrafts) {
			return;
		}
		const auto old     = ReviewDraft->Id;
		const auto from    = ReviewDraft->Anchor;
		const auto pending = core::pending_in_review(*ReviewDraft);
		const auto text    = Window->review_editor()->body_editor()->toPlainText().toStdString();
		auto       at      = from;
		at.Line            = aLine;
		const auto here    = line_words(from.Side, from.Line);
		auto       refused = [this, old, here, target = line_words(at.Side, aLine)] {
			if (Window != nullptr) {
				Window->present_placement_outcome(old, false, QStringLiteral("Not moved: no comment could be written on %1. Your comment is still on %2.").arg(target, here));
			}
		};
		// The words are the new draft's; then the old one goes, and the new
		// one joins the review the old one was in.
		auto done = [this, old, pending, said = std::move(aSaid)] {
			if (Closing || Window == nullptr || !SharedDrafts) {
				return;
			}
			if (const auto read = SharedDrafts->read(DraftConsumer, old); read.Accepted && read.Accepted->Draft.State == core::review_draft_state::drafting) {
				auto command             = core::revisioned_review_draft_command{ };
				command.Command          = core::review_draft_command{ .Id = old, .Kind = core::review_draft_command_kind::discard };
				command.ExpectedRevision = read.Accepted->Revision;
				command.Scope            = read.Accepted->Scope;
				change_review_drafts({ std::move(command) }, [](bool) { });
			}
			Window->present_placement_outcome(old, false, QString{ });
			if (pending) {
				static_cast<void>(start_review_on_shown_draft());
			}
			Window->tray_tabs()->setCurrentIndex(0);
			Window->open_review_composition(true);
			Window->statusBar()->showMessage(said, 6000);
		};
		// One line: a move makes a range a comment on the line moved to.
		PendingNotePromotion = pending_note_promotion{ .Text = text, .At = at, .Refused = std::move(refused), .Done = std::move(done), .StartLine = std::optional<std::optional<std::uint32_t>>{ std::nullopt } };
		if (!surface->select_conversation_line(at.Side, at.Line)) {
			PendingNotePromotion.reset();
			Window->present_placement_outcome(old, false, QStringLiteral("Not moved: %1 is not in the comparison on screen. Your comment is still on %2.").arg(line_words(at.Side, aLine), here));
		}
	}

	void github_application::implementation::ask_agent_to_place_shown_draft(const core::unattachable_comment_decision& aDecision)
	{
#if defined(BPR_AGENT_INTEGRATIONS)
		if (Closing || Window == nullptr || Window->agent_tab() == nullptr || !ReviewDraft || !SelectedDiffPublication) {
			return;
		}
		const auto id    = ReviewDraft->Id;
		const auto here  = line_words(aDecision.Side, aDecision.Line);
		const auto lines = shown_own_side_lines();
		if (!lines) {
			Window->present_placement_outcome(id, false, QStringLiteral("Not asked: where GitHub takes a comment in this file is not read yet. Your comment is still on %1.").arg(here));
			return;
		}
		const auto question = core::compose_agent_placement_question({
			.Path      = SelectedDiffPublication->Request.File.PresentationPath,
			.Side      = aDecision.Side,
			.Line      = aDecision.Line,
			.StartLine = ReviewDraft->StartLine,
			.Body      = Window->review_editor()->body_editor()->toPlainText().toStdString(),
			.Spans     = core::commentable_spans(*lines, aDecision.Side),
		});
		AgentPlacement      = pending_agent_placement{ .Draft = id, .Lines = *lines, .Side = aDecision.Side, .Line = aDecision.Line };
		Window->present_placement_outcome(id, true, QString{ });
		if (const auto refused = Window->agent_tab()->ask_place_comment(QString::fromStdString(question)); !refused.isEmpty() && AgentPlacement) {
			AgentPlacement.reset();
			Window->present_placement_outcome(id, false, QStringLiteral("%1 Your comment is still on %2.").arg(refused, here));
		}
#else
		static_cast<void>(aDecision);
#endif
	}

	void github_application::implementation::bind_agent_placement()
	{
#if defined(BPR_AGENT_INTEGRATIONS)
		if (Window == nullptr || Window->agent_tab() == nullptr) {
			return;
		}
		Window->agent_tab()->set_place_comment_observer([this](const qt::agent_tab_view::suggest_change_turn& aTurn) {
			if (Closing || Window == nullptr || !aTurn.Ended || !AgentPlacement) {
				return;
			}
			const auto asked = std::move(*AgentPlacement);
			AgentPlacement.reset();
			const auto agent = Window->agent_tab()->agent_display_name().isEmpty() ? QStringLiteral("The agent") : Window->agent_tab()->agent_display_name();
			const auto here  = line_words(asked.Side, asked.Line);
			if (!aTurn.Answered) {
				Window->present_placement_outcome(asked.Draft, false,
												  aTurn.Ending.isEmpty() ? QStringLiteral("%1 did not answer. Your comment is still on %2.").arg(agent, here)
																		 : QStringLiteral("%1 did not answer: %2 Your comment is still on %3.").arg(agent, aTurn.Ending, here));
				return;
			}
			const auto mine   = ReviewDraft && ReviewDraft->Id == asked.Draft ? occupied_lines(ReviewDraft->Anchor, asked.Draft) : std::vector<std::uint32_t>{ };
			const auto placed = core::decide_agent_placement(aTurn.AnswerText.toStdString(), asked.Lines, asked.Side, asked.Line, mine);
			switch (placed.Refusal) {
			case core::agent_placement_refusal::none:
				// The draft must still be the one asked about, at its line.
				if (!ReviewDraft || ReviewDraft->Id != asked.Draft || ReviewDraft->Anchor.Line != asked.Line) {
					Window->present_placement_outcome(asked.Draft, false, QString{ });
					return;
				}
				move_shown_draft(*placed.Line, QStringLiteral("%1 placed your comment on %2.").arg(agent, line_words(asked.Side, *placed.Line)));
				return;
			case core::agent_placement_refusal::no_line:
				Window->present_placement_outcome(asked.Draft, false, QStringLiteral("%1 found no line this comment fits. It is still on %2.").arg(agent, here));
				return;
			case core::agent_placement_refusal::not_commentable:
				Window->present_placement_outcome(asked.Draft, false,
												  QStringLiteral("%1 named line %2, where GitHub can't attach a comment either. It is still on %3.").arg(agent).arg(static_cast<qulonglong>(placed.Line.value_or(0U))).arg(here));
				return;
			case core::agent_placement_refusal::same_line:
				Window->present_placement_outcome(asked.Draft, false, QStringLiteral("%1 named the line it is on. It is still on %2.").arg(agent, here));
				return;
			case core::agent_placement_refusal::occupied:
				Window->present_placement_outcome(asked.Draft, false,
												  QStringLiteral("%1 named line %2, which holds another comment of yours. It is still on %3.").arg(agent).arg(static_cast<qulonglong>(placed.Line.value_or(0U))).arg(here));
				return;
			}
		});
#endif
	}
} // namespace bpr::app
