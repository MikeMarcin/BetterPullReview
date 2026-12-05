#include "bpr/core/review_submission.hpp"
#include "bpr/core/review_role.hpp"
#include "bpr/core/review_submission_refusal.hpp"
#include "bpr/core/utf8.hpp"

#include <algorithm>
#include <limits>

namespace bpr::core {
	namespace {
		using rejection = review_submission_rejection;
		using state     = review_submission_state;
		using kind      = review_submission_command_kind;

		[[nodiscard]] auto next_code_point(const std::string_view aText, std::size_t& aPosition) noexcept -> std::optional<std::uint32_t>
		{
			// [[BPR-1434]]. The shared utf8proc decoder; an ill-formed byte is skipped.
			auto       next  = aPosition;
			const auto value = utf8::decode(aText, next);
			aPosition        = value ? next : aPosition + 1U;
			return value ? std::optional{ static_cast<std::uint32_t>(*value) } : std::nullopt;
		}

		// Unicode White_Space, fixed independently of locale and Qt versions.
		[[nodiscard]] auto whitespace(const std::uint32_t aPoint) noexcept -> bool
		{
			return (aPoint >= 0x09U && aPoint <= 0x0DU) || aPoint == 0x20U
				|| aPoint == 0x85U || aPoint == 0xA0U || aPoint == 0x1680U
				|| (aPoint >= 0x2000U && aPoint <= 0x200AU)
				|| aPoint == 0x2028U || aPoint == 0x2029U || aPoint == 0x202FU
				|| aPoint == 0x205FU || aPoint == 0x3000U;
		}

		[[nodiscard]] auto validate_body(const std::string_view aBody,
										 const bool             aRequireNonblank) noexcept -> rejection
		{
			if (aBody.size() > maximum_review_submission_body_bytes) {
				return rejection::body_too_large;
			}
			bool        blank    = true;
			std::size_t position = 0U;
			while (position < aBody.size()) {
				const auto point = next_code_point(aBody, position);
				if (!point) {
					return rejection::invalid_utf8;
				}
				blank = blank && whitespace(*point);
			}
			return aRequireNonblank && blank ? rejection::blank_body : rejection::none;
		}

		[[nodiscard]] auto valid_utf8(const std::string_view aText) noexcept -> bool
		{
			std::size_t position = 0U;
			while (position < aText.size()) {
				if (!next_code_point(aText, position)) {
					return false;
				}
			}
			return true;
		}

		/// [[BPR-1345]]. The summary's own rule, then the carried comments'.
		[[nodiscard]] auto validate_review(const std::string_view aBody, const review_disposition aDisposition,
										   const std::span<const review_submission_comment> aComments, const bool aSubmitting) noexcept -> rejection
		{
			if (const auto reason = review_comments_rejection(aBody, aComments, aSubmitting); reason != rejection::none) {
				return reason;
			}
			return validate_body(aBody, aSubmitting && summary_required(aDisposition, aComments));
		}

		[[nodiscard]] auto validate_draft_identity(const review_submission_draft& aDraft) noexcept -> rejection
		{
			if (aDraft.Id.value() == 0U || !valid(aDraft.Target)
				|| aDraft.ActingAccount.value() == 0U) {
				return rejection::invalid_identity;
			}
			if (!valid(aDraft.Disposition)) {
				return rejection::invalid_disposition;
			}
			switch (aDraft.State) {
			case state::drafting:
			case state::discarded:
				return rejection::none;
			case state::submitting:
			case state::submitted:
				if (aDraft.Attempt.value() == 0U) {
					return rejection::invalid_identity;
				}
				return rejection::none;
			}
			return rejection::invalid_state;
		}

		[[nodiscard]] auto validate_draft(const review_submission_draft& aDraft) noexcept -> rejection
		{
			if (const auto reason = validate_draft_identity(aDraft); reason != rejection::none) {
				return reason;
			}
			const auto pendingOrSubmitted = aDraft.State == state::submitting || aDraft.State == state::submitted;
			return validate_review(aDraft.Body, aDraft.Disposition, aDraft.Comments, pendingOrSubmitted);
		}

		[[nodiscard]] auto validate_command(const review_submission_command& aCommand) noexcept -> rejection
		{
			if (aCommand.Id.value() == 0U) {
				return rejection::invalid_identity;
			}
			if (!valid(aCommand.Disposition)) {
				return rejection::invalid_disposition;
			}
			switch (aCommand.Kind) {
			case kind::edit:
			case kind::choose_disposition:
			case kind::discard:
			case kind::begin_submit:
			case kind::set_comments:
				return aCommand.Attempt.value() == 0U ? rejection::none : rejection::invalid_identity;
			case kind::complete_submit:
			case kind::fail_submit:
				return aCommand.Attempt.value() != 0U ? rejection::none : rejection::invalid_identity;
			}
			return rejection::invalid_command;
		}

		[[nodiscard]] auto command_rejection(const review_submission_draft&   aDraft,
											 const review_submission_command& aCommand) noexcept -> rejection
		{
			// Correlation is independent of summary size, before content validation.
			if (aDraft.Id.value() != 0U && aCommand.Id.value() != 0U && aCommand.Id != aDraft.Id) {
				return rejection::unknown_draft;
			}
			if (aDraft.State == state::submitting && aDraft.Attempt.value() != 0U
				&& aCommand.Attempt.value() != 0U && aCommand.Attempt != aDraft.Attempt
				&& (aCommand.Kind == kind::complete_submit || aCommand.Kind == kind::fail_submit)) {
				return rejection::stale_attempt;
			}
			if (const auto reason = validate_draft_identity(aDraft); reason != rejection::none) {
				return reason;
			}
			if (const auto reason = validate_command(aCommand); reason != rejection::none) {
				return reason;
			}
			if (aDraft.State == state::submitted) {
				return rejection::submitted_draft;
			}
			if (aDraft.State == state::discarded) {
				return rejection::discarded_draft;
			}
			if (aCommand.Kind == kind::complete_submit || aCommand.Kind == kind::fail_submit) {
				if (aDraft.State != state::submitting) {
					return rejection::not_submitting;
				}
				return validate_review(aDraft.Body, aDraft.Disposition, aDraft.Comments, true);
			}
			if (aDraft.State == state::submitting) {
				return rejection::already_submitting;
			}
			if (const auto reason = validate_body(aDraft.Body, false); reason != rejection::none) {
				return reason;
			}
			if (aCommand.Kind == kind::edit) {
				if (const auto reason = validate_body(aCommand.Body, false); reason != rejection::none) {
					return reason;
				}
				return review_comments_rejection(aCommand.Body, aDraft.Comments, false) == rejection::review_too_large ? rejection::review_too_large : rejection::none;
			}
			if (aCommand.Kind == kind::set_comments) {
				return review_comments_rejection(aDraft.Body, aCommand.Comments, false);
			}
			if (aCommand.Kind == kind::begin_submit) {
				if (aDraft.Attempt.value() == std::numeric_limits<std::uint64_t>::max()) {
					return rejection::attempt_exhausted;
				}
				return validate_review(aDraft.Body, aDraft.Disposition, aDraft.Comments, true);
			}
			return rejection::none;
		}
	} // namespace

	auto summary_required(const review_disposition aDisposition, const std::span<const review_submission_comment> aComments) noexcept -> bool
	{
		return aDisposition == review_disposition::request_changes || (aDisposition == review_disposition::comment && aComments.empty());
	}

	auto review_comments_rejection(const std::string_view aSummary, const std::span<const review_submission_comment> aComments, const bool aSubmitting) noexcept
		-> review_submission_rejection
	{
		if (aComments.size() > maximum_review_submission_comments) {
			return rejection::too_many_comments;
		}
		auto content = aSummary.size();
		for (auto index = std::size_t{ 0U }; index < aComments.size(); ++index) {
			const auto& comment = aComments[index];
			const auto  side    = comment.Side == diff_side::left || comment.Side == diff_side::right;
			if (comment.Draft.value() == 0U || comment.DraftRevision == 0U || comment.Path.empty() || comment.Path.size() > maximum_pending_mark_path_bytes
				|| comment.Path.find('\0') != std::string::npos || !valid_utf8(comment.Path) || !side
				|| (comment.StartLine && *comment.StartLine >= comment.Line) || (comment.FileSubject && comment.StartLine)
				|| comment.Body.size() > maximum_review_submission_body_bytes || !valid_utf8(comment.Body)) {
				return rejection::invalid_comment;
			}
			for (auto earlier = std::size_t{ 0U }; earlier < index; ++earlier) {
				if (aComments[earlier].Draft == comment.Draft) {
					return rejection::invalid_comment;
				}
			}
			content += comment.Body.size() + comment.Path.size() + (comment.FileSubject ? review_file_comment_link_bytes : 0U);
		}
		// A summary alone keeps its own 64 KiB bound.
		if (!aComments.empty() && content > maximum_review_submission_content_bytes) {
			return rejection::review_too_large;
		}
		if (aSubmitting) {
			for (const auto& comment : aComments) {
				if (validate_body(comment.Body, true) != rejection::none) {
					return rejection::blank_comment;
				}
			}
		}
		return rejection::none;
	}

	auto kept(const review_submission_draft& aDraft) noexcept -> bool
	{
		switch (aDraft.State) {
		case review_submission_state::drafting:
			return !aDraft.Body.empty() || aDraft.Disposition != review_disposition::comment;
		case review_submission_state::submitting:
			return true;
		case review_submission_state::submitted:
		case review_submission_state::discarded:
			return false;
		}
		return false;
	}

	auto controls(const review_submission_draft& aDraft) noexcept -> review_submission_controls
	{
		if (!valid(aDraft)) {
			return { };
		}
		const auto editing   = aDraft.State == state::drafting;
		const auto submitsAs = [&aDraft, editing](const review_disposition aDisposition) {
			auto chosen        = aDraft;
			chosen.Disposition = aDisposition;
			return editing && command_rejection(chosen, { .Id = aDraft.Id, .Kind = kind::begin_submit }) == rejection::none;
		};
		return {
			.Edit      = editing,
			.Submit    = editing && command_rejection(aDraft, { .Id = aDraft.Id, .Kind = kind::begin_submit }) == rejection::none,
			.Discard   = editing,
			.Reconcile = aDraft.State == state::submitting,
			.NewReview = aDraft.State == state::submitted || aDraft.State == state::discarded,
			.SubmitAs  = { submitsAs(review_disposition::comment), submitsAs(review_disposition::approve), submitsAs(review_disposition::request_changes) }
		};
	}

	auto own_pull_request(const std::string_view aAuthor, const std::string_view aViewer) noexcept -> bool
	{
		return !aAuthor.empty() && !aViewer.empty() && same_login(aAuthor, aViewer);
	}

	auto verdict_open(const review_disposition aDisposition, const std::string_view aAuthor, const std::string_view aViewer) noexcept -> bool
	{
		return aDisposition == review_disposition::comment || !own_pull_request(aAuthor, aViewer);
	}

	auto controls(const review_submission_draft& aDraft, const std::string_view aAuthor, const std::string_view aViewer) noexcept -> review_submission_controls
	{
		auto result = controls(aDraft);
		if (!own_pull_request(aAuthor, aViewer)) {
			return result;
		}
		result.Authored = true;
		result.Submit   = result.Submit && verdict_open(aDraft.Disposition, aAuthor, aViewer);
		result.SubmitAs = { result.SubmitAs[0], false, false };
		return result;
	}

	auto awaiting_comments(const review_submission_draft& aDraft, review_submission_controls aControls) noexcept -> review_submission_controls
	{
		if (aDraft.State != state::drafting) {
			return aControls;
		}
		aControls.Submit          = false;
		aControls.SubmitAs        = { };
		aControls.CommentsUnknown = true;
		return aControls;
	}

	auto submits_as(const review_submission_controls& aControls, const review_disposition aDisposition) noexcept -> bool
	{
		switch (aDisposition) {
		case review_disposition::comment:         return aControls.SubmitAs[0];
		case review_disposition::approve:         return aControls.SubmitAs[1];
		case review_disposition::request_changes: return aControls.SubmitAs[2];
		}
		return false;
	}

	auto valid(const review_disposition aDisposition) noexcept -> bool
	{
		switch (aDisposition) {
		case review_disposition::comment:
		case review_disposition::approve:
		case review_disposition::request_changes:
			return true;
		}
		return false;
	}

	auto valid(const review_mutation_target& aTarget) noexcept -> bool
	{
		return aTarget.Host.value() != 0U && aTarget.Repository.value() != 0U
			&& aTarget.PullRequest.value() != 0U && aTarget.ExpectedHead.valid();
	}

	auto valid(const review_submission_draft& aDraft) noexcept -> bool
	{
		return validate_draft(aDraft) == rejection::none;
	}

	auto valid(const review_submission_proposal& aProposal) noexcept -> bool
	{
		return aProposal.Draft.value() != 0U && aProposal.Attempt.value() != 0U
			&& valid(aProposal.Target) && aProposal.ActingAccount.value() != 0U
			&& valid(aProposal.Disposition)
			&& validate_review(aProposal.Body, aProposal.Disposition, aProposal.Comments, true) == rejection::none;
	}

	auto apply(const review_submission_draft&   aDraft,
			   const review_submission_command& aCommand) -> review_submission_outcome
	{
		const auto reason = command_rejection(aDraft, aCommand);
		if (reason != rejection::none) {
			return { .Rejection = reason };
		}
		auto outcome = review_submission_outcome{ .Draft = aDraft };
		switch (aCommand.Kind) {
		case kind::edit:
			outcome.Draft->Body = aCommand.Body;
			break;
		case kind::choose_disposition:
			outcome.Draft->Disposition = aCommand.Disposition;
			break;
		case kind::discard:
			outcome.Draft->State = state::discarded;
			break;
		case kind::begin_submit:
			outcome.Draft->Attempt = review_submission_attempt_id{ aDraft.Attempt.value() + 1U };
			outcome.Draft->State   = state::submitting;
			break;
		case kind::complete_submit:
			outcome.Draft->State = state::submitted;
			break;
		case kind::fail_submit:
			outcome.Draft->State = state::drafting;
			break;
		case kind::set_comments:
			outcome.Draft->Comments = aCommand.Comments;
			break;
		}
		outcome.Changed = *outcome.Draft != aDraft;
		return outcome;
	}

	auto propose(const review_submission_draft& aDraft) -> std::optional<review_submission_proposal>
	{
		if (aDraft.State != state::submitting || !valid(aDraft)) {
			return std::nullopt;
		}
		return review_submission_proposal{
			.Draft = aDraft.Id, .Attempt = aDraft.Attempt, .Target = aDraft.Target, .ActingAccount = aDraft.ActingAccount, .Body = aDraft.Body, .Disposition = aDraft.Disposition, .Comments = aDraft.Comments
		};
	}

	auto valid(const review_finish_settings& aSettings) noexcept -> bool
	{
		const auto known = [](const review_finish_return aReturn) {
			return aReturn == review_finish_return::home || aReturn == review_finish_return::pull_request;
		};
		return known(aSettings.Comment) && known(aSettings.Approve) && known(aSettings.RequestChanges);
	}

	auto finish_return(const review_finish_settings& aSettings, const review_disposition aDisposition) noexcept -> review_finish_return
	{
		switch (aDisposition) {
		case review_disposition::comment:         return aSettings.Comment;
		case review_disposition::approve:         return aSettings.Approve;
		case review_disposition::request_changes: return aSettings.RequestChanges;
		}
		return review_finish_return::pull_request;
	}

	auto decide_review_finish(const review_finish_settings& aSettings, const review_finish_event& aEvent) noexcept -> review_finish_transition
	{
		if (aEvent.Answer != review_finish_answer::published) {
			// Not published, or not known to be: the draft is the reviewer's
			// only copy of what they meant, so it stays in front of them.
			return review_finish_transition::keep_review;
		}
		// A recovery was not this gesture's finish, and a waiting submission
		// is shown next and needs Check status on this pull request.
		if (aEvent.Origin != review_finish_origin::submit || aEvent.AnotherUnsettled || !valid(aSettings)) {
			return review_finish_transition::return_to_pull_request;
		}
		return finish_return(aSettings, aEvent.Disposition) == review_finish_return::home
			? review_finish_transition::close_review_and_go_home
			: review_finish_transition::return_to_pull_request;
	}

	auto decide_seen_finish(const review_finish_settings& aSettings, const bool aRecorded) noexcept -> review_finish_transition
	{
		return decide_review_finish(aSettings, review_finish_event{
												   .Disposition = review_disposition::approve,
												   .Answer      = aRecorded ? review_finish_answer::published : review_finish_answer::not_published,
												   .Origin      = review_finish_origin::submit,
											   });
	}

	auto decide_review_seen_bar(const review_seen_bar_facts& aFacts) noexcept -> review_seen_bar
	{
		auto bar    = review_seen_bar{ };
		bar.Shown   = aFacts.Offered && aFacts.Reviewer && aFacts.Drafting;
		bar.Enabled = bar.Shown && !aFacts.Held;
		if (bar.Enabled) {
			bar.Press = aFacts.Read ? review_seen_step::record : review_seen_step::hold;
		}
		if (aFacts.Held) {
			bar.Waiting = !bar.Shown ? review_seen_step::drop : aFacts.Read ? review_seen_step::record
																			: review_seen_step::none;
			if (bar.Shown) {
				bar.HeldTip = "Seen is pressed: the new commits are marked seen once the pull request's comments are read. Nothing is submitted to GitHub.";
			}
		}
		return bar;
	}
	auto review_submission_content_refusal(const std::string_view aSummary, const review_disposition aDisposition, const std::span<const review_submission_comment> aComments) noexcept
		-> review_submission_refusal
	{
		using part        = review_submission_refusal_part;
		const auto refuse = [](const part aPart, const std::size_t aComment = 0U) {
			return review_submission_refusal{ .Check = review_submission_refusal_check::session, .Reason = review_submission_refusal_reason::invalid_request, .Part = aPart, .Comment = static_cast<std::uint16_t>(aComment) };
		};
		if (aComments.size() > maximum_review_submission_comments) {
			return refuse(part::too_many_comments);
		}
		auto content = aSummary.size();
		for (auto index = std::size_t{ 0U }; index < aComments.size(); ++index) {
			const auto& comment = aComments[index];
			if (comment.Path.empty() || comment.Path.size() > maximum_pending_mark_path_bytes || comment.Path.find('\0') != std::string::npos || !valid_utf8(comment.Path)) {
				return refuse(part::comment_path, index + 1U);
			}
			const auto side      = comment.Side == diff_side::left || comment.Side == diff_side::right;
			const auto twice     = std::ranges::any_of(aComments.first(index), [&comment](const review_submission_comment& aEarlier) { return aEarlier.Draft == comment.Draft; });
			const auto unhealthy = comment.Draft.value() == 0U || comment.DraftRevision == 0U || !side || (comment.StartLine && *comment.StartLine >= comment.Line);
			if (unhealthy || twice) {
				return refuse(part::comment_place, index + 1U);
			}
			if (comment.Body.size() > maximum_review_submission_body_bytes) {
				return refuse(part::comment_body_too_long, index + 1U);
			}
			if (!valid_utf8(comment.Body)) {
				return refuse(part::comment_not_text, index + 1U);
			}
			content += comment.Body.size() + comment.Path.size();
		}
		if (!aComments.empty() && content > maximum_review_submission_content_bytes) {
			return refuse(part::review_too_large);
		}
		for (auto index = std::size_t{ 0U }; index < aComments.size(); ++index) {
			if (validate_body(aComments[index].Body, true) != rejection::none) {
				return refuse(part::comment_body_missing, index + 1U);
			}
		}
		switch (validate_body(aSummary, summary_required(aDisposition, aComments))) {
		case rejection::body_too_large: return refuse(part::summary_too_long);
		case rejection::invalid_utf8:   return refuse(part::summary_not_text);
		case rejection::blank_body:     return refuse(part::summary_missing);
		default:                        return refuse(part::none);
		}
	}
} // namespace bpr::core
