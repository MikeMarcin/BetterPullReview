#include "bpr/core/conversation_reply.hpp"
#include "bpr/core/review_submission.hpp"
#include "bpr/core/review_submission_refusal.hpp"
#include "bpr/core/review_submission_unknown.hpp"

#include <algorithm>
#include <array>
#include <cstdlib>
#include <iostream>
#include <limits>
#include <string>
#include <string_view>
#include <vector>

namespace {
	using namespace bpr::core;
	using kind      = review_submission_command_kind;
	using state     = review_submission_state;
	using rejection = review_submission_rejection;

	void expect(const bool aCondition, const std::string_view aMessage)
	{
		if (!aCondition) {
			std::cerr << "FAILED: " << aMessage << '\n';
			std::exit(EXIT_FAILURE);
		}
	}

	[[nodiscard]] auto draft() -> review_submission_draft
	{
		auto bytes = std::array<std::uint8_t, 32>{ };
		bytes.fill(1U);
		return { .Id            = review_submission_draft_id{ 1U },
				 .Target        = { .Host = git_host_id{ 2U }, .Repository = repository_id{ 3U }, .PullRequest = pull_request_id{ 4U }, .ExpectedHead = git_commit_oid{ git_hash_algorithm::sha256, bytes } },
				 .ActingAccount = github_account_id{ 5U },
				 .Body          = "Review summary" };
	}

	[[nodiscard]] auto command(const kind aKind, const std::uint64_t aAttempt = 0U) -> review_submission_command
	{
		return { .Id = draft().Id, .Kind = aKind, .Attempt = review_submission_attempt_id{ aAttempt } };
	}

	void refused(const review_submission_draft&   aDraft,
				 const review_submission_command& aCommand, const rejection aReason)
	{
		const auto result = apply(aDraft, aCommand);
		expect(result.Rejection == aReason && !result.Changed && !result.Draft.has_value(),
			   "refusal returns no replacement draft and names its reason");
	}

	void test_decided_controls()
	{
		auto current = draft();
		current.Body.clear();
		expect(controls(current).Edit && controls(current).Discard && !controls(current).Submit, "blank comment stays editable without submit");
		current.Disposition = review_disposition::approve;
		expect(controls(current).Submit, "empty approval enables submit");
		current = *apply(current, command(kind::begin_submit)).Draft;
		expect(controls(current) == review_submission_controls{ .Reconcile = true }, "pending only reconciles");
		current = *apply(current, command(kind::complete_submit, 1U)).Draft;
		expect(controls(current) == review_submission_controls{ .NewReview = true }, "success requires explicit new draft");
		current = *apply(draft(), command(kind::discard)).Draft;
		expect(controls(current) == review_submission_controls{ .NewReview = true }, "discard is terminal");
		current.Id = { };
		expect(controls(current) == review_submission_controls{ }, "invalid identity enables nothing");
	}

	// [[BPR-1853]]. The author of a pull request may only Comment on it;
	// logins compare as GitHub compares them, without ASCII case.
	void test_author_controls()
	{
		auto current = draft();
		expect(own_pull_request("MikeMarcin", "mikemarcin") && own_pull_request("octo-Author", "OCTO-author"), "logins compare without ASCII case");
		expect(!own_pull_request("MikeMarcinTest", "MikeMarcin") && !own_pull_request("", "") && !own_pull_request("", "MikeMarcin") && !own_pull_request("MikeMarcin", ""),
			   "another login, or an unknown one, is not the author");
		expect(verdict_open(review_disposition::comment, "MikeMarcin", "MikeMarcin") && !verdict_open(review_disposition::approve, "MikeMarcin", "MIKEMARCIN")
				   && !verdict_open(review_disposition::request_changes, "MikeMarcin", "mikemarcin") && verdict_open(review_disposition::approve, "MikeMarcinTest", "MikeMarcin"),
			   "the author may only Comment; anyone else may give any verdict");
		const auto other = controls(current, "MikeMarcinTest", "MikeMarcin");
		expect(other == controls(current) && !other.Authored && other.SubmitAs == std::array{ true, true, true }, "another's pull request offers every verdict, as before");
		expect(controls(current, "", "MikeMarcin") == controls(current), "an unknown author changes nothing: GitHub's answer says why");
		const auto own = controls(current, "mikemarcin", "MikeMarcin");
		expect(own.Authored && own.SubmitAs == std::array{ true, false, false } && own.Submit && own.Edit && own.Discard, "my own pull request offers Comment only, and says why");
		current.Disposition = review_disposition::approve;
		expect(!controls(current, "MikeMarcin", "MikeMarcin").Submit && controls(current, "MikeMarcinTest", "MikeMarcin").Submit, "a draft holding Approve is not submitted on my own pull request");
		current.Disposition = review_disposition::request_changes;
		expect(!controls(current, "MikeMarcin", "MikeMarcin").Submit && controls(current, "MikeMarcin", "MikeMarcin").SubmitAs[0], "nor one holding Request changes, while Comment still submits");
		current = *apply(current, command(kind::begin_submit)).Draft;
		expect(controls(current, "MikeMarcin", "MikeMarcin") == review_submission_controls{ .Reconcile = true, .Authored = true }, "a submission in flight can still be checked");
	}

	// The owner, 2026-11-11. Until the pending comments are read their count
	// is unknown: the review says so and nothing submits, whatever verdict.
	void test_awaiting_comments()
	{
		auto       current = draft();
		const auto known   = controls(current);
		expect(known.Submit && known.SubmitAs == std::array{ true, true, true } && !known.CommentsUnknown, "a read review offers every verdict");
		const auto unknown = awaiting_comments(current, known);
		expect(unknown.CommentsUnknown && !unknown.Submit && unknown.SubmitAs == std::array{ false, false, false } && unknown.Edit && unknown.Discard,
			   "while the comments are unread the summary is written and kept, and nothing submits");
		for (const auto disposition : { review_disposition::comment, review_disposition::approve, review_disposition::request_changes }) {
			expect(!submits_as(unknown, disposition), "no verdict submits a review whose comments are unread");
		}
		const auto own = awaiting_comments(current, controls(current, "MikeMarcin", "MikeMarcin"));
		expect(own.Authored && own.CommentsUnknown && own.SubmitAs == std::array{ false, false, false }, "my own pull request keeps its reason and waits too");
		current = *apply(current, command(kind::begin_submit)).Draft;
		expect(awaiting_comments(current, controls(current)) == controls(current), "a submission in flight carries what Submit froze and is unchanged");
	}

	// [[BPR-1129]]. Compose review's mark: a summary or a verdict while
	// drafting, or a submission not yet settled, is kept work.
	void test_kept_drafts()
	{
		auto current = draft();
		expect(kept(current), "a drafted summary is kept");
		current.Body.clear();
		expect(!kept(current), "an empty comment draft keeps nothing");
		current.Disposition = review_disposition::approve;
		expect(kept(current), "a chosen verdict is kept even with no summary");
		current = *apply(draft(), command(kind::begin_submit)).Draft;
		expect(kept(current), "a submission in flight is kept");
		expect(!kept(*apply(current, command(kind::complete_submit, 1U)).Draft), "a submitted review keeps nothing");
		expect(!kept(*apply(draft(), command(kind::discard)).Draft), "a discarded draft keeps nothing");
	}

	void test_transitions()
	{
		const auto initial = draft();
		expect(valid(initial) && !propose(initial), "drafting has no proposal");
		auto edit         = command(kind::edit);
		edit.Body         = "Edited summary";
		const auto edited = apply(initial, edit);
		expect(edited.Changed && edited.Draft->Body == edit.Body, "edit replaces body");
		const auto sameEdit = apply(*edited.Draft, edit);
		expect(sameEdit.Rejection == rejection::none && sameEdit.Draft && !sameEdit.Changed
				   && *sameEdit.Draft == *edited.Draft,
			   "identical edit returns accepted unchanged state");
		auto choose        = command(kind::choose_disposition);
		choose.Disposition = review_disposition::request_changes;
		const auto chosen  = apply(*edited.Draft, choose);
		expect(chosen.Changed && chosen.Draft->Disposition == choose.Disposition,
			   "choice replaces disposition");
		const auto sameChoice = apply(*chosen.Draft, choose);
		expect(sameChoice.Rejection == rejection::none && sameChoice.Draft && !sameChoice.Changed
				   && *sameChoice.Draft == *chosen.Draft,
			   "identical choice returns accepted unchanged state");
		const auto begun = apply(*chosen.Draft, command(kind::begin_submit));
		expect(begun.Changed && begun.Draft->State == state::submitting
				   && begun.Draft->Attempt.value() == 1U,
			   "begin issues attempt one");
		const auto proposal = propose(*begun.Draft);
		expect(proposal && valid(*proposal) && proposal->Draft == initial.Id
				   && proposal->Attempt == begun.Draft->Attempt && proposal->Target == initial.Target
				   && proposal->ActingAccount == initial.ActingAccount && proposal->Body == edit.Body
				   && proposal->Disposition == choose.Disposition,
			   "proposal carries frozen exact semantic intent");
		const auto failed = apply(*begun.Draft, command(kind::fail_submit, 1U));
		expect(failed.Changed && failed.Draft->State == state::drafting
				   && failed.Draft->Body == edit.Body && failed.Draft->Disposition == choose.Disposition
				   && failed.Draft->Attempt.value() == 1U,
			   "definitive failure retains exact intent and counter");
		refused(*failed.Draft, command(kind::fail_submit, 1U), rejection::not_submitting);
		const auto retry = apply(*failed.Draft, command(kind::begin_submit));
		expect(retry.Changed && retry.Draft->Attempt.value() == 2U, "retry advances attempt");
		for (const auto terminal : { kind::complete_submit, kind::fail_submit }) {
			refused(*retry.Draft, command(terminal, 1U), rejection::stale_attempt);
			refused(*retry.Draft, command(terminal, 3U), rejection::stale_attempt);
			refused(*retry.Draft, command(terminal), rejection::invalid_identity);
		}
		const auto done = apply(*retry.Draft, command(kind::complete_submit, 2U));
		expect(done.Changed && done.Draft->State == state::submitted && !propose(*done.Draft),
			   "exact completion reaches terminal submitted");
		expect(done.Draft->Target == initial.Target && done.Draft->ActingAccount == initial.ActingAccount,
			   "all commands preserve creation authority");
		const auto discarded = apply(initial, command(kind::discard));
		expect(discarded.Changed && discarded.Draft->State == state::discarded && !propose(*discarded.Draft),
			   "discard is terminal and cannot propose");
		for (const auto action : { kind::edit, kind::choose_disposition, kind::discard,
								   kind::begin_submit, kind::complete_submit, kind::fail_submit }) {
			const auto terminal = action == kind::complete_submit || action == kind::fail_submit;
			const auto cmd      = command(action, terminal ? 2U : 0U);
			refused(*done.Draft, cmd, rejection::submitted_draft);
			refused(*discarded.Draft, cmd, rejection::discarded_draft);
			if (!terminal) {
				refused(*retry.Draft, cmd, rejection::already_submitting);
			} else {
				refused(initial, cmd, rejection::not_submitting);
			}
		}
	}

	void test_late_terminals_do_not_inspect_or_return_body()
	{
		auto current = draft();
		current.Body.assign(maximum_review_submission_body_bytes - 1U, 'x');
		current.Body += static_cast<char>(0xFF);
		current.Attempt = review_submission_attempt_id{ 2U };
		for (const auto terminal : { kind::complete_submit, kind::fail_submit }) {
			current.State = state::submitting;
			refused(current, command(terminal, 1U), rejection::stale_attempt);
			current.State = state::drafting;
			refused(current, command(terminal, 2U), rejection::not_submitting);
			current.State = state::submitted;
			refused(current, command(terminal, 2U), rejection::submitted_draft);
			current.State = state::discarded;
			refused(current, command(terminal, 2U), rejection::discarded_draft);
		}
	}

	void test_body_policy()
	{
		constexpr auto whitespace = std::array<std::string_view, 25>{
			"\x09", "\x0A", "\x0B", "\x0C", "\x0D", " ", "\xC2\x85", "\xC2\xA0",
			"\xE1\x9A\x80", "\xE2\x80\x80", "\xE2\x80\x81", "\xE2\x80\x82",
			"\xE2\x80\x83", "\xE2\x80\x84", "\xE2\x80\x85", "\xE2\x80\x86",
			"\xE2\x80\x87", "\xE2\x80\x88", "\xE2\x80\x89", "\xE2\x80\x8A",
			"\xE2\x80\xA8", "\xE2\x80\xA9", "\xE2\x80\xAF", "\xE2\x81\x9F", "\xE3\x80\x80"
		};
		for (const auto disposition : { review_disposition::comment, review_disposition::approve,
										review_disposition::request_changes }) {
			auto current        = draft();
			current.Disposition = disposition;
			current.Body.clear();
			for (const auto space : whitespace) {
				expect(valid(current), "blank drafts remain editable");
				const auto result = apply(current, command(kind::begin_submit));
				expect(result.Rejection == (disposition == review_disposition::approve ? rejection::none : rejection::blank_body), "empty and mixed Unicode whitespace follow disposition");
				current.Body += space;
			}
			const auto final = apply(current, command(kind::begin_submit));
			expect(final.Rejection == (disposition == review_disposition::approve ? rejection::none : rejection::blank_body), "entire White_Space set is blank");
			for (const auto text : { "\xE2\x80\x8B", "\xEF\xBB\xBF", "\xE1\xA0\x8E", "\xF4\x8F\xBF\xBF", "\xEF\xBF\xBD" }) {
				current.Body = text;
				expect(apply(current, command(kind::begin_submit)).Changed, "non-whitespace Unicode scalar is valid text");
			}
		}
		for (const auto bad : { "\x80", "\xC0\x80", "\xC1\xBF", "\xC2", "\xC2\x20",
								"\xE0\x80\x80", "\xED\xA0\x80", "\xED\xBF\xBF", "\xE2\x80",
								"\xF0\x80\x80\x80", "\xF4\x90\x80\x80", "\xF5\x80\x80\x80", "\xFF" }) {
			auto edit = command(kind::edit);
			edit.Body = std::string{ "valid prefix" } + bad;
			refused(draft(), edit, rejection::invalid_utf8);
			auto malformed = draft();
			malformed.Body = edit.Body;
			expect(!valid(malformed), "malformed initial text is refused");
			refused(malformed, command(kind::begin_submit), rejection::invalid_utf8);
		}
		auto edit = command(kind::edit);
		edit.Body.clear();
		expect(apply(draft(), edit).Changed, "edit may clear summary");
		edit.Body.assign(maximum_review_submission_body_bytes, 'x');
		const auto boundary = apply(draft(), edit);
		expect(boundary.Changed && apply(*boundary.Draft, command(kind::begin_submit)).Changed,
			   "exact 64 KiB semantic body accepted");
		edit.Body += 'x';
		refused(*boundary.Draft, edit, rejection::body_too_large);
		edit.Body.assign(maximum_review_submission_body_bytes - 2U, 'x');
		edit.Body += "\xC2\xA0";
		expect(apply(draft(), edit).Changed, "byte ceiling respects complete UTF-8 boundary");
		edit.Body.pop_back();
		refused(draft(), edit, rejection::invalid_utf8);
	}

	void test_invalid_identity_and_enums()
	{
		for (const auto mutation : std::array<void (*)(review_submission_draft&), 6>{
				 [](auto& aDraft) { aDraft.Id = { }; },
				 [](auto& aDraft) { aDraft.Target.Host = { }; },
				 [](auto& aDraft) { aDraft.Target.Repository = { }; },
				 [](auto& aDraft) { aDraft.Target.PullRequest = { }; },
				 [](auto& aDraft) { aDraft.Target.ExpectedHead = { }; },
				 [](auto& aDraft) { aDraft.ActingAccount = { }; } }) {
			auto current = draft();
			mutation(current);
			expect(!valid(current), "invalid creation identity refused");
			refused(current, command(kind::begin_submit), rejection::invalid_identity);
			current.State   = state::submitting;
			current.Attempt = review_submission_attempt_id{ 1U };
			expect(!propose(current), "invalid identity has no proposal");
		}
		auto current  = draft();
		current.State = static_cast<state>(255U);
		refused(current, command(kind::discard), rejection::invalid_state);
		expect(!valid(current) && !propose(current), "invalid state fails closed");
		current             = draft();
		current.Disposition = static_cast<review_disposition>(255U);
		refused(current, command(kind::begin_submit), rejection::invalid_disposition);
		auto invalid = command(static_cast<kind>(255U));
		refused(draft(), invalid, rejection::invalid_command);
		invalid             = command(kind::choose_disposition);
		invalid.Disposition = static_cast<review_disposition>(255U);
		refused(draft(), invalid, rejection::invalid_disposition);
		invalid    = command(kind::edit);
		invalid.Id = { };
		refused(draft(), invalid, rejection::invalid_identity);
		invalid.Id = review_submission_draft_id{ 99U };
		refused(draft(), invalid, rejection::unknown_draft);
		refused(draft(), command(kind::begin_submit, 1U), rejection::invalid_identity);
		current       = draft();
		current.State = state::submitting;
		refused(current, command(kind::complete_submit, 1U), rejection::invalid_identity);
		expect(!propose(current), "zero active attempt cannot propose");
		current         = draft();
		current.Attempt = review_submission_attempt_id{ std::numeric_limits<std::uint64_t>::max() - 1U };
		const auto last = apply(current, command(kind::begin_submit));
		expect(last.Changed && last.Draft->Attempt.value() == std::numeric_limits<std::uint64_t>::max(),
			   "last representable attempt is usable");
		const auto failed = apply(*last.Draft, command(kind::fail_submit, last.Draft->Attempt.value()));
		refused(*failed.Draft, command(kind::begin_submit), rejection::attempt_exhausted);
	}
	/// [[BPR-1540]]. Every reason has one stable name and survives the
	/// log line; the line carries enums and counts only, and nothing else
	/// is read back.
	void test_unknown_reasons()
	{
		for (std::size_t index = 0U; index < review_submission_unknown_reason_count; ++index) {
			const auto value = static_cast<review_submission_unknown_reason>(index);
			const auto named = name(value);
			expect(!named.empty() && review_submission_unknown_reason_named(named) == value, "every reason has one stable name");
			auto diagnosis             = review_submission_unknown_diagnosis{ };
			diagnosis.Reason           = value;
			diagnosis.PostAnswer       = review_submission_post_answer::error_status;
			diagnosis.PostStatusClass  = 5U;
			diagnosis.HttpStatusClass  = 4U;
			diagnosis.CommentsExpected = 3U;
			diagnosis.CommentsFound    = 2U;
			diagnosis.CommentsMatched  = 1U;
			diagnosis.CandidateReviews = 1U;
			diagnosis.PagesRead        = 2U;
			const auto line            = describe(diagnosis);
			expect(line == "review_submission=" + std::string{ named } + " post=error_status post_class=5 http_class=4 expected=3 found=2 matched=1 candidates=1 pages=2", "the log line is fixed keys, enums and counts");
			expect(parse_review_submission_unknown(line) == diagnosis, "the log line reads back exactly");
		}
		expect(name(static_cast<review_submission_unknown_reason>(review_submission_unknown_reason_count)).empty() && !review_submission_unknown_reason_named("unknown"), "nothing outside the set has a name");
		auto diagnosis = review_submission_unknown_diagnosis{ };
		expect(valid(diagnosis) && describe(diagnosis) == "review_submission=review_not_listed post=not_sent post_class=0 http_class=0 expected=0 found=0 matched=0 candidates=0 pages=0", "the default is a valid reason");
		for (const auto& invalid : std::array{
				 review_submission_unknown_diagnosis{ .Reason = static_cast<review_submission_unknown_reason>(review_submission_unknown_reason_count) },
				 review_submission_unknown_diagnosis{ .PostAnswer = static_cast<review_submission_post_answer>(4U) },
				 review_submission_unknown_diagnosis{ .HttpStatusClass = 1U },
				 review_submission_unknown_diagnosis{ .HttpStatusClass = 6U },
				 review_submission_unknown_diagnosis{ .PostStatusClass = 5U },
				 review_submission_unknown_diagnosis{ .CommentsExpected = 51U },
				 review_submission_unknown_diagnosis{ .CommentsExpected = 2U, .CommentsFound = 1U, .CommentsMatched = 2U },
			 }) {
			expect(!valid(invalid) && describe(invalid).empty(), "an out-of-range diagnosis is not valid and is never written");
		}
		const auto line = describe(diagnosis);
		for (const auto& text : std::array<std::string, 9>{ std::string{ }, line + " ", "x" + line, line + " host=example.invalid", "review_submission=review_not_listed", "review_submission=other post=not_sent post_class=0 http_class=0 expected=0 found=0 matched=0 candidates=0 pages=0",
															"review_submission=review_not_listed post=not_sent post_class=0 http_class=0 expected=00 found=0 matched=0 candidates=0 pages=0",
															"review_submission=review_not_listed post=not_sent post_class=0 http_class=0 expected=0 found=0 matched=0 candidates=0 pages=70000",
															"review_submission=review_not_listed post=not_sent http_class=0 post_class=0 expected=0 found=0 matched=0 candidates=0 pages=0" }) {
			expect(!parse_review_submission_unknown(text), "anything but the exact line is not read");
		}
	}
	/// [[BPR-2263]]. Every refusal before sending has its check, reason and
	/// part, its log line reads back, the core decides what the window
	/// repairs, and each reason has its own sentence that never blames the
	/// review for a cause outside it.
	void test_refusals()
	{
		using reason = review_submission_refusal_reason;
		using part   = review_submission_refusal_part;
		using check  = review_submission_refusal_check;
		using repair = review_submission_repair;
		for (auto index = std::size_t{ 0U }; index < review_submission_refusal_reason_count; ++index) {
			const auto value = static_cast<reason>(index);
			expect(!name(value).empty() && review_submission_refusal_reason_named(name(value)) == value, "every reason has a name that reads back");
		}
		for (auto index = std::size_t{ 0U }; index < review_submission_refusal_part_count; ++index) {
			const auto value = static_cast<part>(index);
			expect(!name(value).empty() && review_submission_refusal_part_named(name(value)) == value, "every part has a name that reads back");
		}
		expect(name(static_cast<reason>(review_submission_refusal_reason_count)).empty() && !review_submission_refusal_reason_named("other"), "nothing outside the set is named");
		expect(!valid(review_submission_refusal{ .Reason = reason::stale_head, .Part = part::summary_missing }), "a part only with an invalid request");
		expect(!valid(review_submission_refusal{ .Reason = reason::invalid_request, .Part = part::summary_missing, .Comment = 1U }), "a comment only with a comment's part");

		// Which part GitHub's request cannot carry.
		const auto comment = [](const std::uint64_t aDraft, std::string aBody) {
			return review_submission_comment{ .Draft = review_draft_id{ aDraft }, .DraftRevision = 1U, .Path = "src/sample.cpp", .Line = 11U, .Body = std::move(aBody) };
		};
		const auto blank = std::vector{ comment(1U, "Fine."), comment(2U, "  ") };
		expect(review_submission_content_refusal("", review_disposition::approve, blank) == review_submission_refusal{ .Check = check::session, .Reason = reason::invalid_request, .Part = part::comment_body_missing, .Comment = 2U }, "a blank comment is named by its place");
		expect(review_submission_content_refusal("", review_disposition::request_changes, { }).Part == part::summary_missing, "a verdict that needs a summary and has none");
		expect(review_submission_content_refusal(std::string(maximum_review_submission_body_bytes + 1U, 'x'), review_disposition::comment, { }).Part == part::summary_too_long, "a summary too long");
		expect(review_submission_content_refusal("\xff", review_disposition::comment, { }).Part == part::summary_not_text, "a summary that is not text");
		auto backwards      = comment(1U, "Range.");
		backwards.StartLine = 20U;
		expect(review_submission_content_refusal("", review_disposition::approve, std::vector{ backwards }).Part == part::comment_place, "a range that does not hold together");
		expect(review_submission_content_refusal("", review_disposition::approve, std::vector{ comment(1U, "One."), comment(1U, "Twice.") }).Part == part::comment_place, "a comment riding twice");
		auto pathless = comment(1U, "No file.");
		pathless.Path.clear();
		expect(review_submission_content_refusal("", review_disposition::approve, std::vector{ pathless }).Part == part::comment_path, "a comment with no path");
		expect(review_submission_content_refusal("", review_disposition::approve, std::vector(maximum_review_submission_comments + 1U, comment(1U, "Many."))).Part == part::too_many_comments, "too many comments");
		auto large = std::vector<review_submission_comment>{ };
		for (auto index = 1U; index <= 8U; ++index) {
			large.push_back(comment(index, std::string(8U * 1024U, 'w')));
		}
		expect(review_submission_content_refusal("", review_disposition::approve, large).Part == part::review_too_large, "a review too long for one request");
		expect(review_submission_content_refusal("Ship it.", review_disposition::approve, std::vector{ comment(1U, "Fine.") }).Part == part::none, "a review that holds every rule has no part");

		// What the window repairs: its own connection, once, for the same
		// account and pull request; a moved commit is read again and confirmed.
		for (const auto owned : { reason::grant_inactive, reason::provider_unavailable, reason::connection_lease_inactive, reason::connection_unavailable, reason::identity_mismatch_account, reason::identity_mismatch_pull_request }) {
			const auto refusal = review_submission_refusal{ .Check = check::host, .Reason = owned };
			expect(decide_review_submission_repair(refusal, false, true) == repair::reconnect_and_retry, "a cause the application owns is repaired");
			expect(decide_review_submission_repair(refusal, true, true) == repair::none, "and retried once, never again");
			expect(decide_review_submission_repair(refusal, false, false) == repair::none, "never for another account or pull request");
		}
		for (const auto moved : { reason::stale_head, reason::target_moved }) {
			expect(decide_review_submission_repair({ .Reason = moved }, false, true) == repair::reread_and_confirm && decide_review_submission_repair({ .Reason = moved }, true, true) == repair::reread_and_confirm,
				   "a moved commit is read again for the reviewer to confirm, never retried");
		}
		for (const auto own : { reason::request_stopped, reason::invalid_request, reason::recovery_record_unavailable, reason::review_list_unavailable, reason::binding_changed, reason::comments_not_held, reason::admission_refused }) {
			expect(decide_review_submission_repair({ .Reason = own, .Part = own == reason::invalid_request ? part::request : part::none }, false, true) == repair::none, "anything else is told to the reviewer");
		}

		// One sentence per reason; an application cause never blames the review.
		for (auto index = std::size_t{ 0U }; index < review_submission_refusal_reason_count; ++index) {
			const auto value = static_cast<reason>(index);
			const auto text  = sentence({ .Check = check::host, .Reason = value, .Part = value == reason::invalid_request ? part::request : part::none }, { .Comments = blank });
			expect(text.starts_with("Not published: ") && text.find("check them") == std::string::npos, "each reason's sentence says it was not published and never blames the review's contents");
		}
		expect(sentence({ .Reason = reason::invalid_request, .Part = part::comment_body_missing, .Comment = 2U }, { .Comments = blank }) == "Not published: the comment on src/sample.cpp:12 has no text. Write it or delete it, then submit again.", "an invalid comment is named by its file and line");
		expect(sentence({ .Reason = reason::invalid_request, .Part = part::request }, { }).find("Copy diagnostics") != std::string::npos, "a refusal the page cannot explain points to Copy diagnostics");
		// [[BPR-2265]]. Provider admission refusing a replaced lease says so.
		for (const auto replaced : { reason::provider_unavailable, reason::connection_lease_inactive }) {
			expect(sentence({ .Check = check::host, .Reason = replaced }, { }) == "Not published: the publishing connection was replaced while this review was open. Your review is kept.", "a replaced publishing connection has its own sentence");
		}
		expect(sentence({ .Reason = reason::stale_head }, { .Rereading = true }).find("reading the pull request again") != std::string::npos, "a moved head says it is read again");
		expect(sentence({ .Reason = reason::identity_mismatch_pull_request }, { .Subject = review_submission_refusal_subject::comment }).find("this comment") != std::string::npos, "inline publishing words it for a comment");

		// The log line names the check and reason, and reads back.
		const auto ended = review_submission_ending_diagnosis{ .Ending = review_submission_ending::not_sent, .Stop = review_submission_stop::unavailable, .Comments = 1U, .Cause = review_submission_refusal{ .Check = check::host, .Reason = reason::provider_unavailable } };
		expect(describe(ended) == "review_submission_ending=not_sent run=submit post=not_sent post_class=0 refusal=none stop=unavailable comments=1 duplicate=0 check=host reason=provider_unavailable part=none comment=0", "an ending names the check and reason that refused it");
		expect(parse_review_submission_ending(describe(ended)) == ended, "and reads back exactly");
		auto published   = ended;
		published.Ending = review_submission_ending::published;
		published.Stop   = review_submission_stop::none;
		expect(!valid(published), "a cause only for a run that sent nothing");
		expect(!parse_review_submission_ending(describe(ended) + " extra=1"), "nothing after the cause is read");
	}
	/// [[BPR-1722]]. A known ending is one line of fixed keys, enums
	/// and counts that reads back exactly; nothing else is read.
	void test_ending_lines()
	{
		using ending = review_submission_ending;
		for (const auto& [diagnosis, line] : std::initializer_list<std::pair<review_submission_ending_diagnosis, std::string_view>>{
				 { { .Ending = ending::published, .PostAnswer = review_submission_post_answer::success, .PostStatusClass = 2U, .Comments = 9U }, "review_submission_ending=published run=submit post=success post_class=2 refusal=none stop=none comments=9 duplicate=0" },
				 { { .Ending = ending::published, .Run = review_submission_run::check, .Duplicate = true }, "review_submission_ending=published run=check post=not_sent post_class=0 refusal=none stop=none comments=0 duplicate=1" },
				 { { .Ending = ending::refused, .PostAnswer = review_submission_post_answer::error_status, .PostStatusClass = 4U, .Refusal = review_submission_ending_refusal::unplaceable_line, .Comments = 9U }, "review_submission_ending=refused run=submit post=error_status post_class=4 refusal=unplaceable_line stop=none comments=9 duplicate=0" },
				 { { .Ending = ending::settled, .Run = review_submission_run::check, .PostAnswer = review_submission_post_answer::no_answer, .Comments = 9U }, "review_submission_ending=settled run=check post=no_answer post_class=0 refusal=none stop=none comments=9 duplicate=0" },
				 { { .Ending = ending::not_sent, .Stop = review_submission_stop::stale_head, .Comments = 1U }, "review_submission_ending=not_sent run=submit post=not_sent post_class=0 refusal=none stop=stale_head comments=1 duplicate=0" } }) {
			expect(valid(diagnosis) && describe(diagnosis) == line, "an ending is fixed keys, enums and counts");
			expect(parse_review_submission_ending(line) == diagnosis, "and reads back exactly");
		}
		for (const auto& invalid : std::array{
				 review_submission_ending_diagnosis{ .Ending = static_cast<ending>(4U) },
				 review_submission_ending_diagnosis{ .Run = static_cast<review_submission_run>(2U) },
				 review_submission_ending_diagnosis{ .PostStatusClass = 2U },
				 review_submission_ending_diagnosis{ .Refusal = review_submission_ending_refusal::review },
				 review_submission_ending_diagnosis{ .Stop = review_submission_stop::cancelled },
				 review_submission_ending_diagnosis{ .Ending = ending::refused, .Duplicate = true },
				 review_submission_ending_diagnosis{ .Comments = 51U },
			 }) {
			expect(!valid(invalid) && describe(invalid).empty(), "an out-of-range ending is not valid and is never written");
		}
		const auto line = describe(review_submission_ending_diagnosis{ });
		for (const auto& text : std::array<std::string, 7>{ std::string{ }, line + " ", line + " host=example.invalid", "x" + line,
															"review_submission_ending=published run=submit post=not_sent post_class=0 refusal=none stop=none comments=0 duplicate=2",
															"review_submission_ending=published run=submit post=not_sent post_class=0 refusal=none stop=none comments=00 duplicate=0",
															"review_submission_ending=published post=not_sent run=submit post_class=0 refusal=none stop=none comments=0 duplicate=0" }) {
			expect(!parse_review_submission_ending(text), "anything but the exact line is not read");
		}
		expect(!parse_review_submission_unknown(line) && !parse_review_submission_ending(describe(review_submission_unknown_diagnosis{ })), "an ending and an unknown reason are never read as each other");
	}
	/// [[BPR-1541]]. The core chooses each reason's line and the only numbers
	/// it may say: comment counts for a mismatch that carried comments, the
	/// status class 4 or 5 for an HTTP status; nothing else reaches the page.
	void test_unknown_notices()
	{
		for (std::size_t index = 0U; index < review_submission_unknown_reason_count; ++index) {
			const auto reason          = static_cast<review_submission_unknown_reason>(index);
			auto       diagnosis       = review_submission_unknown_diagnosis{ .Reason = reason };
			diagnosis.PostAnswer       = review_submission_post_answer::error_status;
			diagnosis.PostStatusClass  = 5U;
			diagnosis.HttpStatusClass  = 4U;
			diagnosis.CommentsExpected = 3U;
			diagnosis.CommentsFound    = 3U;
			diagnosis.CommentsMatched  = 2U;
			diagnosis.CandidateReviews = 1U;
			diagnosis.PagesRead        = 2U;
			const auto line            = notice(diagnosis);
			const auto counted         = reason == review_submission_unknown_reason::comments_mismatch;
			const auto classed         = reason == review_submission_unknown_reason::http_status;
			expect(line.Reason == reason && (line.Count != review_submission_unknown_count::none) == counted && (line.StatusClass != 0U) == classed,
				   "each reason keeps its line and only its own numbers");
		}
		auto mismatch = review_submission_unknown_diagnosis{ .Reason = review_submission_unknown_reason::comments_mismatch, .CommentsExpected = 3U, .CommentsFound = 3U, .CommentsMatched = 2U };
		auto line     = notice(mismatch);
		expect(line.Count == review_submission_unknown_count::matched_of_carried && line.Value == 2U && line.Of == 3U, "as many held as carried: how many matched");
		mismatch.CommentsFound   = 2U;
		mismatch.CommentsMatched = 0U;
		line                     = notice(mismatch);
		expect(line.Count == review_submission_unknown_count::held_of_carried && line.Value == 2U && line.Of == 3U, "another number held: how many it holds");
		mismatch.CommentsExpected = 0U;
		mismatch.CommentsFound    = 0U;
		expect(notice(mismatch).Count == review_submission_unknown_count::none, "a review that carried no comment says no count");
		for (const auto status : std::array<std::uint8_t, 3>{ 0U, 2U, 3U }) {
			expect(notice(review_submission_unknown_diagnosis{ .Reason = review_submission_unknown_reason::http_status, .HttpStatusClass = status }).StatusClass == 0U, "only a refusal or a server error is told apart");
		}
	}
	/// [[BPR-1715]]. Which kept answers settle an attempt no listed
	/// review can be: a refusal at once, no answer kept (never sent) at once,
	/// no definite answer after the delay; a success never.
	void test_post_answers_settle()
	{
		using answer          = review_submission_post_answer;
		constexpr auto at     = std::int64_t{ 1'792'600'000'000 };
		const auto     post   = [](const answer aAnswer, const std::uint8_t aClass) { return review_submission_post_record{ .Answer = aAnswer, .StatusClass = aClass, .RecordedUtcMs = at }; };
		const auto     settle = [](const std::optional<review_submission_post_record>& aPost, const std::int64_t aNow) { return definitely_unpublished(aPost, aNow); };
		expect(valid(post(answer::success, 2U)) && valid(post(answer::error_status, 4U)) && valid(post(answer::error_status, 5U)) && valid(post(answer::no_answer, 0U)), "sent answers with their classes are valid");
		for (const auto& invalid : { post(answer::not_sent, 0U), post(answer::success, 4U), post(answer::error_status, 2U), post(answer::no_answer, 5U), review_submission_post_record{ .RecordedUtcMs = -1 } }) {
			expect(!valid(invalid) && !settle(invalid, at + review_submission_settle_delay_ms), "an invalid answer never settles");
		}
		expect(settle(std::nullopt, at), "no answer kept: the POST never left");
		expect(settle(post(answer::error_status, 4U), at), "GitHub's refusal settles at once");
		for (const auto& pending : { post(answer::no_answer, 0U), post(answer::error_status, 5U), post(answer::error_status, 3U) }) {
			expect(!settle(pending, at + review_submission_settle_delay_ms - 1) && settle(pending, at + review_submission_settle_delay_ms), "no definite answer settles after the delay");
			expect(!settle(pending, at - 1), "a clock earlier than the record waits");
		}
		expect(!settle(post(answer::success, 2U), at + std::int64_t{ 365 } * 24 * 60 * 60 * 1000), "a review GitHub said it created never settles as unpublished");
		expect(settle(review_submission_post_record{ }, review_submission_settle_delay_ms), "a migrated record, no answer since time zero, settles");
	}
	/// [[BPR-1816]]. Finishing a review goes Home only on a published answer
	/// to the reviewer's own Submit, by that verdict's own choice.
	void test_finish_transition()
	{
		using transition    = review_finish_transition;
		const auto verdicts = std::array{ review_disposition::comment, review_disposition::approve, review_disposition::request_changes };
		const auto defaults = review_finish_settings{ };
		expect(valid(defaults) && defaults.Comment == review_finish_return::home && defaults.Approve == review_finish_return::home
				   && defaults.RequestChanges == review_finish_return::home,
			   "every verdict goes Home by default");
		for (const auto verdict : verdicts) {
			const auto published = review_finish_event{ .Disposition = verdict, .Answer = review_finish_answer::published };
			expect(decide_review_finish(defaults, published) == transition::close_review_and_go_home, "a confirmed Submit closes the review and goes Home");
			for (const auto answer : { review_finish_answer::not_published, review_finish_answer::unknown }) {
				auto failed   = published;
				failed.Answer = answer;
				expect(decide_review_finish(defaults, failed) == transition::keep_review, "a refused or unknown answer keeps the review and its draft");
				failed.Origin = review_finish_origin::recovery;
				expect(decide_review_finish(defaults, failed) == transition::keep_review, "so does a refused or unknown recovery");
			}
			auto recovered   = published;
			recovered.Origin = review_finish_origin::recovery;
			expect(decide_review_finish(defaults, recovered) == transition::return_to_pull_request, "a recovery's confirmation never leaves the pull request");
			auto waiting             = published;
			waiting.AnotherUnsettled = true;
			expect(decide_review_finish(defaults, waiting) == transition::return_to_pull_request, "a submission still awaiting its answer keeps the pull request open");
		}
		// Each verdict's choice is its own.
		for (std::size_t stays = 0U; stays < verdicts.size(); ++stays) {
			auto settings                                                            = review_finish_settings{ };
			(stays == 0U ? settings.Comment : stays == 1U ? settings.Approve
														  : settings.RequestChanges) = review_finish_return::pull_request;
			for (std::size_t index = 0U; index < verdicts.size(); ++index) {
				const auto decided = decide_review_finish(settings, { .Disposition = verdicts[index], .Answer = review_finish_answer::published });
				expect(decided == (index == stays ? transition::return_to_pull_request : transition::close_review_and_go_home),
					   "turning one verdict off changes only that verdict");
				expect(finish_return(settings, verdicts[index]) == (index == stays ? review_finish_return::pull_request : review_finish_return::home), "finish_return reads the verdict's own choice");
			}
		}
		auto unknown    = review_finish_settings{ };
		unknown.Approve = static_cast<review_finish_return>(2U);
		expect(!valid(unknown) && decide_review_finish(unknown, { .Disposition = review_disposition::comment, .Answer = review_finish_answer::published }) == transition::return_to_pull_request,
			   "an unknown stored choice is refused and never leaves the pull request");
		expect(finish_return(defaults, static_cast<review_disposition>(9U)) == review_finish_return::pull_request
				   && decide_review_finish(defaults, { .Disposition = static_cast<review_disposition>(9U), .Answer = review_finish_answer::published }) == transition::return_to_pull_request,
			   "an unknown verdict stays on the pull request");
	}
	/// [[BPR-2249]]. The review's Seen leaves the pull request exactly as
	/// Approve would: by Approve's own choice, and only once recorded.
	void test_seen_finish_transition()
	{
		using transition = review_finish_transition;
		const auto stay  = review_finish_settings{ .Approve = review_finish_return::pull_request };
		const auto other = review_finish_settings{ .Comment = review_finish_return::pull_request, .RequestChanges = review_finish_return::pull_request };
		for (const auto& settings : { review_finish_settings{ }, stay, other }) {
			const auto approve = decide_review_finish(settings, { .Disposition = review_disposition::approve, .Answer = review_finish_answer::published });
			expect(decide_seen_finish(settings, true) == approve, "a recorded Seen goes where a confirmed Approve goes");
			expect(decide_seen_finish(settings, false) == transition::keep_review, "a Seen not recorded keeps the review open");
		}
		expect(decide_seen_finish(review_finish_settings{ }, true) == transition::close_review_and_go_home, "by default Seen closes the review and goes Home");
		expect(decide_seen_finish(stay, true) == transition::return_to_pull_request, "with Approve unticked Seen returns to the pull request");
		expect(decide_seen_finish(other, true) == transition::close_review_and_go_home, "Comment's and Request changes' choices are not Seen's");
	}
	/// [[BPR-2513]]. The review bar's Seen shows from the opening request on;
	/// a press before the review is read waits for it.
	void test_review_seen_bar()
	{
		using step       = review_seen_step;
		const auto early = review_seen_bar_facts{ .Offered = true, .Reviewer = true };
		auto       bar   = decide_review_seen_bar(early);
		expect(bar.Shown && bar.Enabled && bar.Press == step::hold && bar.Waiting == step::none && bar.HeldTip.empty(),
			   "offered before the review is read: shown, and a press waits for the read");
		auto read = early;
		read.Read = true;
		bar       = decide_review_seen_bar(read);
		expect(bar.Shown && bar.Enabled && bar.Press == step::record && bar.Waiting == step::none, "once read, a press records at once");
		auto held = early;
		held.Held = true;
		bar       = decide_review_seen_bar(held);
		expect(bar.Shown && !bar.Enabled && bar.Press == step::none && bar.Waiting == step::none && !bar.HeldTip.empty(),
			   "a waiting press keeps Seen shown, not pressable again, and says it waits");
		held.Read = true;
		bar       = decide_review_seen_bar(held);
		expect(bar.Waiting == step::record && bar.Press == step::none, "the waiting press records once the review is read");
		for (auto gone : { review_seen_bar_facts{ .Offered = false, .Reviewer = true, .Held = true }, review_seen_bar_facts{ .Offered = true, .Reviewer = false, .Held = true },
						   review_seen_bar_facts{ .Offered = true, .Reviewer = true, .Drafting = false, .Read = true, .Held = true } }) {
			bar = decide_review_seen_bar(gone);
			expect(!bar.Shown && !bar.Enabled && bar.Waiting == step::drop && bar.Press == step::none && bar.HeldTip.empty(), "a waiting press is given up once Seen is not offered");
		}
		for (auto hidden : { review_seen_bar_facts{ .Offered = false, .Reviewer = true, .Read = true }, review_seen_bar_facts{ .Offered = true, .Reviewer = false, .Read = true },
							 review_seen_bar_facts{ .Offered = true, .Reviewer = true, .Drafting = false, .Read = true } }) {
			bar = decide_review_seen_bar(hidden);
			expect(bar == review_seen_bar{ }, "not offered, not the reviewer's, or a review being submitted: no Seen");
		}
	}
}

int main()
{
	const auto reply = conversation_reply_draft{ "issue-comment:one", "reviewer", "first\nsecond", "An explicit reply." };
	expect(render_conversation_reply(reply) == std::optional<std::string>{ "In reply to reviewer:\n\n> first\n> second\n\nAn explicit reply." }, "reply quotes every source line without changing the typed reply");
	expect(conversation_reply_can_send(reply), "written reply can send");
	auto empty = reply;
	empty.Text = " \t\n";
	expect(!conversation_reply_can_send(empty), "empty or whitespace reply cannot send");
	auto oversized  = reply;
	oversized.Quote = std::string(16385U, 'x');
	expect(!render_conversation_reply(oversized), "oversized quote is refused rather than silently truncated");
	// [[BPR-1781]]. A new comment on the pull request answers no post.
	const auto fresh = conversation_reply_draft{ std::string{ bpr::core::new_pull_request_comment }, "", "", "A comment of its own." };
	expect(render_conversation_reply(fresh) == std::optional<std::string>{ "A comment of its own." }, "a new pull request comment is sent as its text alone");
	expect(conversation_reply_can_send(fresh), "a written new comment can send");
	auto quoted  = fresh;
	quoted.Quote = "someone's words";
	expect(!render_conversation_reply(quoted) && !conversation_reply_can_send(quoted), "a new comment never carries a quote");
	// [[BPR-1773]]. Draft comment on an agent's answer: the thread asked
	// about first, then the lines asked on, then the pull request.
	using bpr::core::answer_draft_place;
	using bpr::core::answer_draft_place_for;
	expect(answer_draft_place_for(true, true) == answer_draft_place::thread_reply && answer_draft_place_for(true, false) == answer_draft_place::thread_reply,
		   "an answer about a review thread is drafted as its reply, lines or not");
	expect(answer_draft_place_for(false, true) == answer_draft_place::line_comment, "an answer asked on selected lines is drafted on them");
	expect(answer_draft_place_for(false, false) == answer_draft_place::pull_request_comment, "an answer with no anchor is a new pull request comment, never no draft");
	test_finish_transition();
	test_seen_finish_transition();
	test_review_seen_bar();
	test_unknown_reasons();
	test_unknown_notices();
	test_ending_lines();
	test_refusals();
	test_post_answers_settle();
	test_decided_controls();
	test_author_controls();
	test_awaiting_comments();
	test_kept_drafts();
	test_transitions();
	test_body_policy();
	test_late_terminals_do_not_inspect_or_return_body();
	test_invalid_identity_and_enums();
	return EXIT_SUCCESS;
}
