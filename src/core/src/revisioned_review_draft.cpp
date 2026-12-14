#include "bpr/core/revisioned_review_draft.hpp"
#include <algorithm>
#include <limits>
namespace bpr::core {
	auto unused_review_draft(const revisioned_review_draft& aDraft) noexcept -> bool
	{
		return aDraft.Revision == 1 && aDraft.Draft.State == review_draft_state::drafting && aDraft.Draft.Body.empty() && !aDraft.Draft.ReplyToThread && !aDraft.Draft.InReview && !aDraft.Composition;
	}
	auto settle_held_review_draft(const revisioned_review_draft& aSaved, std::string_view aKey, bool aPublished, const review_submission_proposal* aProposal) -> std::optional<revisioned_review_draft_command>
	{
		const auto& draft = aSaved.Draft;
		if (!held_by_review(draft) || draft.InReview->Submission != aKey || (aPublished && !aProposal)) {
			return std::nullopt;
		}
		if (aProposal) {
			const auto carried = std::ranges::find(aProposal->Comments, draft.Id, &review_submission_comment::Draft);
			if (carried == aProposal->Comments.end() || carried->DraftRevision == std::numeric_limits<std::uint64_t>::max() || aSaved.Revision != carried->DraftRevision + 1U || draft.Body != carried->Body || draft.InReview->Head != aProposal->Target.ExpectedHead || draft.InReview->Path != carried->Path || draft.Anchor.Side != carried->Side || draft.Anchor.Line != carried->Line || draft.StartLine != carried->StartLine || draft.FileSubject != carried->FileSubject) {
				return std::nullopt;
			}
		}
		auto command = revisioned_review_draft_command{ { draft.Id, aPublished ? review_draft_command_kind::complete_publish : review_draft_command_kind::fail_publish, { } }, aSaved.Revision, false, { }, aSaved.Scope };
		if (!aPublished) {
			auto mark = *draft.InReview;
			mark.Submission.clear();
			command.ChangePending = true;
			command.Pending       = std::move(mark);
		}
		return command;
	}
	namespace {
		auto valid_link(const review_composition_link& aLink, std::string_view aBody) -> bool
		{
			return valid_private_scope(aLink.Scope) && valid_private_id(aLink.Composition)
				&& valid_private_id(aLink.Revision) && aLink.BodyDigest == private_digest(aBody);
		}
		auto extends_link(const review_composition_link& aPrior, const review_composition_link& aNext) -> bool
		{
			return aPrior.Scope == aNext.Scope && aPrior.Composition == aNext.Composition
				&& (aNext.Revision > aPrior.Revision || aNext == aPrior);
		}
		/// [[BPR-1345]]. Applies the command's pending mark to `aNext`, the
		/// draft after the command, or says why it may not.
		/// \details A submission key is given and taken only by the review
		/// that holds the draft: given by its begin_publish to a mark that
		/// already names the same file and head, taken by its fail_publish.
		/// A draft that review holds is released by nothing else, and a
		/// pending draft is published on its own only by a begin_publish that
		/// takes it out of the review in the same revision.
		auto pending_mark_change(const review_comment_draft& aBefore, const revisioned_review_draft_command& aCommand, review_comment_draft& aNext) -> review_draft_rejection
		{
			using rejection = review_draft_rejection;
			const auto kind = aCommand.Command.Kind;
			const auto held = aBefore.InReview.has_value() && !aBefore.InReview->Submission.empty();
			if (!aCommand.ChangePending) {
				const auto releases  = held && kind == review_draft_command_kind::fail_publish;
				const auto unmarking = aBefore.InReview.has_value() && kind == review_draft_command_kind::begin_publish;
				return releases || unmarking ? rejection::invalid_review_mark : rejection::none;
			}
			const auto& mark = aCommand.Pending;
			if (mark && (!valid(*mark) || aNext.ReplyToThread || !supported_comment_target(aNext.Anchor.Side))) {
				return rejection::invalid_review_mark;
			}
			const auto sameFile = [&aBefore](const review_pending_mark& aMark) {
				return aBefore.InReview && aBefore.InReview->Path == aMark.Path && aBefore.InReview->Head == aMark.Head;
			};
			switch (kind) {
			case review_draft_command_kind::edit:
				// Start a review sets a mark with no key; Discard review clears
				// one. Neither touches a draft a submission holds, and a review
				// takes no comment without words.
				if (held || (mark && !mark->Submission.empty())) {
					return rejection::invalid_review_mark;
				}
				if (mark && !aBefore.InReview && std::ranges::all_of(aNext.Body, [](const char aValue) { return aValue == ' ' || aValue == '\t' || aValue == '\r' || aValue == '\n' || aValue == '\v' || aValue == '\f'; })) {
					return rejection::empty_body;
				}
				break;
			case review_draft_command_kind::begin_publish:
				// Add single comment takes the draft out of the review; a
				// review's Submit gives its existing mark the submission key.
				if (held || (mark && (mark->Submission.empty() || !sameFile(*mark)))) {
					return rejection::invalid_review_mark;
				}
				break;
			case review_draft_command_kind::fail_publish:
				// That review, definitely not published: the draft stays
				// pending, without the key.
				if (!held || !mark || !mark->Submission.empty() || !sameFile(*mark)) {
					return rejection::invalid_review_mark;
				}
				break;
			case review_draft_command_kind::discard:
			case review_draft_command_kind::complete_publish:
				return rejection::invalid_review_mark;
			}
			aNext.InReview = mark;
			return rejection::none;
		}
	}

	auto promote_private_text(const std::string_view                        aText,
							  const std::optional<revisioned_review_draft>& aTarget)
		-> std::optional<revisioned_review_draft_command>
	{
		if (!aTarget || aText.size() > maximum_shared_draft_body_bytes
			|| !std::ranges::any_of(aText, [](const char aValue) { return aValue != ' ' && aValue != '\t' && aValue != '\r' && aValue != '\n' && aValue != '\v' && aValue != '\f'; })
			|| aTarget->Draft.State != review_draft_state::drafting) {
			return std::nullopt;
		}
		auto command = revisioned_review_draft_command{
			.Command          = { .Id = aTarget->Draft.Id, .Kind = review_draft_command_kind::edit, .Body = std::string{ aText } },
			.ExpectedRevision = aTarget->Revision,
			.Scope            = aTarget->Scope
		};
		if (apply(*aTarget, command).Refusal != revisioned_draft_refusal::none) {
			return std::nullopt;
		}
		return command;
	}
	auto promote_private_text_on_lines(const std::string_view aText, const std::optional<revisioned_review_draft>& aTarget, const std::optional<std::uint32_t> aStartLine)
		-> std::optional<revisioned_review_draft_command>
	{
		auto command = promote_private_text(aText, aTarget);
		if (!command || aTarget->Draft.StartLine == aStartLine) {
			return command;
		}
		command->ChangeRange = true;
		command->StartLine   = aStartLine;
		if (apply(*aTarget, *command).Refusal != revisioned_draft_refusal::none) {
			return std::nullopt;
		}
		return command;
	}
	auto apply(const revisioned_review_draft& aDraft, const revisioned_review_draft_command& aCommand) -> revisioned_draft_outcome
	{
		auto result = revisioned_draft_outcome{ aDraft };
		if (aDraft.Scope.value() == 0 || aCommand.Scope != aDraft.Scope || aDraft.Draft.Id.value() == 0 || aDraft.Revision == 0 || aCommand.Command.Id != aDraft.Draft.Id) {
			result.Refusal = revisioned_draft_refusal::invalid_identity;
			return result;
		}
		if (aCommand.ExpectedRevision != aDraft.Revision) {
			result.Refusal = revisioned_draft_refusal::conflict;
			return result;
		}
		if (aCommand.Command.Body.size() > maximum_shared_draft_body_bytes || (aCommand.ReplyToThread && (aCommand.ReplyToThread->empty() || aCommand.ReplyToThread->size() > maximum_shared_draft_reply_bytes))) {
			result.Refusal = revisioned_draft_refusal::bounds;
			return result;
		}
		const auto pendingKind = aCommand.Command.Kind == review_draft_command_kind::edit || aCommand.Command.Kind == review_draft_command_kind::begin_publish
			|| aCommand.Command.Kind == review_draft_command_kind::fail_publish;
		if (aCommand.Command.Kind > review_draft_command_kind::fail_publish || (aCommand.ChangeReplyTarget && aCommand.Command.Kind != review_draft_command_kind::edit)
			|| (aCommand.ChangeRange && (aCommand.Command.Kind != review_draft_command_kind::edit || aCommand.ChangeReplyTarget)) || (!aCommand.ChangeRange && aCommand.StartLine)
			|| (aCommand.ChangePending && (!pendingKind || aCommand.ChangeReplyTarget || aCommand.ChangeRange)) || (!aCommand.ChangePending && aCommand.Pending)) {
			result.Refusal = revisioned_draft_refusal::invalid_command;
			return result;
		}
		if ((aCommand.ChangePlace && aCommand.Command.Kind != review_draft_command_kind::edit) || (!aCommand.ChangePlace && aCommand.Place)
			|| (aCommand.Place && !valid(*aCommand.Place))) {
			result.Refusal = revisioned_draft_refusal::invalid_command;
			return result;
		}
		if (aCommand.ToFileSubject
			&& (aCommand.Command.Kind != review_draft_command_kind::edit || aCommand.ChangeReplyTarget || aCommand.ChangeRange)) {
			result.Refusal = revisioned_draft_refusal::invalid_command;
			return result;
		}
		// [[BPR-2573]]. Holding back is an edit of a reply's own, never with a
		// change of the thread it answers.
		if ((aCommand.ChangeHeldBack && (aCommand.Command.Kind != review_draft_command_kind::edit || aCommand.ChangeReplyTarget || !aDraft.Draft.ReplyToThread))
			|| (!aCommand.ChangeHeldBack && aCommand.HeldBack)) {
			result.Refusal = revisioned_draft_refusal::invalid_command;
			return result;
		}
		// [[BPR-1745]]. A reply bound to its thread has no line, so it
		// cannot become a new comment, answer another thread, take a range or
		// go pending in a review: each would put it on a line it does not have.
		if (thread_bound_anchor(aDraft.Draft.Anchor) && (aCommand.ChangeReplyTarget || aCommand.ChangeRange || aCommand.ChangePending)) {
			result.Refusal = revisioned_draft_refusal::invalid_command;
			return result;
		}
		if (aDraft.Composition && !valid_link(*aDraft.Composition, aDraft.Draft.Body)) {
			result.Refusal = revisioned_draft_refusal::invalid_identity;
			return result;
		}
		if (aCommand.Composition && (aCommand.Command.Kind != review_draft_command_kind::edit || aCommand.ChangeReplyTarget || !valid_link(*aCommand.Composition, aCommand.Command.Body) || (aDraft.Composition && !extends_link(*aDraft.Composition, *aCommand.Composition)))) {
			result.Refusal = revisioned_draft_refusal::invalid_command;
			return result;
		}

		if (aDraft.Composition && aCommand.Command.Kind == review_draft_command_kind::edit
			&& aCommand.Command.Body != aDraft.Draft.Body && !aCommand.ChangeReplyTarget && !aCommand.Composition) {
			result.Refusal = revisioned_draft_refusal::invalid_command;
			return result;
		}
		auto command = aCommand.Command;
		if (aCommand.ChangeReplyTarget) {
			command.Body = aDraft.Draft.Body;
		}
		const auto applied = apply(aDraft.Draft, command);
		if (applied.Rejection != review_draft_rejection::none) {
			result.Refusal = revisioned_draft_refusal::policy;
			result.Policy  = applied.Rejection;
			return result;
		}
		auto next = applied.Draft;
		if (aCommand.ChangeReplyTarget) {
			next.ReplyToThread = aCommand.ReplyToThread;
			// [[BPR-1212]]. A reply is anchored by its thread, which has no
			// range of its own: answering a thread keeps the text and the
			// anchor and drops the first line.
			if (next.ReplyToThread) {
				next.StartLine.reset();
			}
		}
		if (aCommand.ChangeRange) {
			next.StartLine = aCommand.StartLine;
			if (!valid_comment_range(next)) {
				result.Refusal = revisioned_draft_refusal::policy;
				result.Policy  = review_draft_rejection::invalid_range;
				return result;
			}
		}
		if (aCommand.ChangePlace) {
			next.Place = aCommand.Place;
		}
		// [[BPR-2573]]. Held back, or let go; a draft that stops being a
		// reply has nothing to hold back.
		if (aCommand.ChangeHeldBack) {
			next.HeldBack = aCommand.HeldBack;
		}
		if (!next.ReplyToThread) {
			next.HeldBack = false;
		}
		// [[BPR-1345]]. A reply is anchored by its thread and is never
		// pending in a review.
		if (next.ReplyToThread) {
			next.InReview.reset();
		}
		if (const auto refusal = pending_mark_change(aDraft.Draft, aCommand, next); refusal != review_draft_rejection::none) {
			result.Refusal = revisioned_draft_refusal::policy;
			result.Policy  = refusal;
			return result;
		}
		// [[BPR-1732]]. Convert makes a file comment of a new comment on one
		// line: it leaves the review unless a submission holds it. A file
		// comment stays one, on one line, answering no thread.
		// [[BPR-2457]]. Post on file while a review is in progress gives it
		// the mark the command names instead, so that review carries it as a
		// comment on the file.
		if (aCommand.ToFileSubject) {
			if (held_by_review(aDraft.Draft)) {
				result.Refusal = revisioned_draft_refusal::policy;
				result.Policy  = review_draft_rejection::invalid_review_mark;
				return result;
			}
			next.FileSubject = true;
			if (!aCommand.ChangePending) {
				next.InReview.reset();
			}
		}
		if (!valid_file_subject(next)) {
			result.Refusal = revisioned_draft_refusal::policy;
			result.Policy  = next.InReview ? review_draft_rejection::invalid_review_mark : review_draft_rejection::invalid_range;
			return result;
		}
		const auto composition = aCommand.Composition ? aCommand.Composition : aDraft.Composition;
		if (next == aDraft.Draft && composition == aDraft.Composition) {
			return result;
		}
		if (aDraft.Revision == std::numeric_limits<std::uint64_t>::max()) {
			result.Refusal = revisioned_draft_refusal::exhausted;
			return result;
		}
		result.Accepted = { std::move(next), aDraft.Revision + 1, aDraft.Scope, composition };
		result.Changed  = true;
		return result;
	}
}
