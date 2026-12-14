#include "bpr/qt/review_landing_model.hpp"

#include "bpr/qt/home_row_delegate.hpp"

#include "bpr/core/address_feedback.hpp"

#include <QDateTime>
#include <QList>
#include <QLocale>
#include <QStringList>

#include <algorithm>
#include <array>
#include <cstdint>
#include <ranges>
#include <set>
#include <tuple>
#include <utility>

namespace bpr::qt {
	namespace {
		[[nodiscard]] auto text(const std::string_view aValue) -> QString
		{
			return QString::fromUtf8(
				aValue.data(), static_cast<qsizetype>(aValue.size()));
		}
	} // namespace

	auto badge_for(const core::attention_bucket aBucket) -> QString
	{
		return QStringLiteral("[%1]").arg(text(core::name(aBucket)));
	}

	auto home_group_of(const core::attention_bucket aBucket) noexcept -> home_group
	{
		return core::home_section_for(core::queue_membership{ }, aBucket);
	}

	auto home_group_label(const home_group aGroup) -> QString
	{
		switch (aGroup) {
		case home_group::needs_you:
			return QStringLiteral("Needs me");
		case home_group::my_pull_requests:
			return QStringLiteral("My pull requests");
		case home_group::waiting_on_others:
			return QStringLiteral("Waiting on others");
		case home_group::ignored:
			return QStringLiteral("Ignored");
		case home_group::following:
			break;
		}
		return QStringLiteral("Following");
	}

	auto parse_pull_request_locator(const QString& aText)
		-> std::optional<core::setup_destination>
	{
		if (aText.size() > 4096) {
			return std::nullopt;
		}
		return application::parse_setup_destination(aText.toStdString());
	}

	auto reason_for(const core::queue_item& aItem) -> QString
	{
		auto reason = aItem.Facts.TooLarge || aItem.Membership.Assigned || core::next_move_for(aItem) || core::review_waiting(aItem.Facts.Waiting) || core::merge_blocked(aItem.Facts.Waiting) ? home_why_sentence(aItem) : text(core::explanation(aItem.Bucket));
		// The rule is named only when it is why the item is here at all. Saying
		// "you watch src/parser" about a review someone asked for would bury
		// the fact that they were asked.
		if (aItem.Membership.MatchedRule
			&& aItem.Membership.Role == core::github_role::none) {
			reason += QStringLiteral(" You watch %1 %2.")
						  .arg(text(core::name(aItem.Membership.Rule.Kind)))
						  .arg(text(aItem.Membership.Rule.Pattern));
		}
		return reason;
	}

	namespace {
		[[nodiscard]] auto counted(const std::uint64_t aCount, const QString& aOne, const QString& aMany) -> QString
		{
			return QStringLiteral("%1 %2").arg(QString::number(aCount), aCount == 1U ? aOne : aMany);
		}

		[[nodiscard]] auto new_comments(const std::uint64_t aCount) -> QString
		{
			return counted(aCount, QStringLiteral("new comment"), QStringLiteral("new comments"));
		}
	} // namespace

	auto home_reason_word(const core::attention_bucket aBucket) -> QString
	{
		switch (aBucket) {
		case core::attention_bucket::initial_review_requested:
			return QStringLiteral("Requested");
		case core::attention_bucket::review_re_requested:
			return QStringLiteral("Re-requested");
		case core::attention_bucket::changed_since_my_review:
			return QStringLiteral("Changed");
		case core::attention_bucket::new_comments_or_author_replies:
			return QStringLiteral("Replied");
		case core::attention_bucket::fixes_awaiting_verification:
			return QStringLiteral("Verify");
		case core::attention_bucket::authored_awaiting_reviewer_action:
			return QStringLiteral("Waiting");
		case core::attention_bucket::observed_with_new_activity:
			return QStringLiteral("Following");
		case core::attention_bucket::detail_unknown:
			return QStringLiteral("Unknown");
		case core::attention_bucket::quiet:
			break;
		}
		return QStringLiteral("Quiet");
	}

	auto home_move_word(const core::authored_next_move aMove) -> QString
	{
		switch (aMove) {
		case core::authored_next_move::returned:   return QStringLiteral("Returned");
		case core::authored_next_move::failing:    return QStringLiteral("Failing");
		case core::authored_next_move::blocked:    return QStringLiteral("Blocked");
		case core::authored_next_move::ready:      return QStringLiteral("Ready");
		case core::authored_next_move::unread:     return QStringLiteral("Unread");
		case core::authored_next_move::unassigned: return QStringLiteral("Unassigned");
		case core::authored_next_move::draft:      return QStringLiteral("Draft");
		case core::authored_next_move::waiting:    return QStringLiteral("Waiting");
		case core::authored_next_move::checking:   return QStringLiteral("Checking");
		case core::authored_next_move::unknown:    return QStringLiteral("Unknown");
		case core::authored_next_move::quiet:      break;
		}
		return QStringLiteral("Quiet");
	}

	auto home_row_word(const core::queue_item& aItem) -> QString
	{
		if (const auto move = core::next_move_for(aItem); move) {
			// Owner, 2026-12-08. "Unassigned" beside "Assigned to me" would
			// contradict it: the move is that nobody is asked to review.
			if (*move == core::authored_next_move::unassigned && !aItem.Membership.authored()) {
				return QStringLiteral("No reviewer");
			}
			return home_move_word(*move);
		}
		return aItem.Bucket == core::attention_bucket::quiet && core::merge_blocked(aItem.Facts.Waiting) ? QStringLiteral("Blocked") : home_reason_word(aItem.Bucket);
	}

	auto home_move_tone(const core::queue_item& aItem) -> std::optional<int>
	{
		const auto move = core::next_move_for(aItem);
		if (!move) {
			return std::nullopt;
		}
		auto tone = home_row_tone::my_pull_requests;
		switch (*move) {
		case core::authored_next_move::returned:   tone = home_row_tone::needs_me; break;
		case core::authored_next_move::ready:      tone = home_row_tone::confirmed; break;
		case core::authored_next_move::failing:
		case core::authored_next_move::blocked:    tone = home_row_tone::error; break;
		case core::authored_next_move::waiting:    tone = home_row_tone::waiting_on_others; break;
		case core::authored_next_move::unread:
		case core::authored_next_move::unassigned:
		case core::authored_next_move::draft:
		case core::authored_next_move::checking:
		case core::authored_next_move::quiet:
		case core::authored_next_move::unknown:    break;
		}
		return static_cast<int>(tone);
	}

	auto home_ignore_text() -> QString
	{
		return QStringLiteral("Ignore");
	}

	auto home_unignore_text() -> QString
	{
		return QStringLiteral("Unignore");
	}

	auto home_address_feedback_text() -> QString
	{
		return QStringLiteral("Address feedback");
	}

	auto home_identity(const core::queue_item& aItem) -> QString
	{
		return QStringLiteral("%1#%2").arg(text(aItem.Ref.Repository), QString::number(aItem.Ref.Number));
	}

	namespace {
		/// \brief "A", "A and B", "A, B and C", or "A, B and 2 more".
		[[nodiscard]] auto bounded_list(const std::vector<std::string>& aNames, const std::size_t aTotal) -> QString
		{
			constexpr auto shown = std::size_t{ 3U };
			auto           names = QStringList{ };
			for (const auto& name : aNames | std::views::take(aTotal > shown ? shown - 1U : shown)) {
				names.push_back(text(name));
			}
			const auto rest = aTotal - static_cast<std::size_t>(names.size());
			if (rest > 0U) {
				return QStringLiteral("%1 and %2 more").arg(names.join(QStringLiteral(", ")), QString::number(rest));
			}
			if (names.size() < 2) {
				return names.join(QString{ });
			}
			const auto last = names.takeLast();
			return QStringLiteral("%1 and %2").arg(names.join(QStringLiteral(", ")), last);
		}
	} // namespace

	auto home_waiting_clauses(const core::queue_item& aItem) -> QStringList
	{
		const auto& waiting = aItem.Facts.Waiting;
		auto        clauses = QStringList{ };
		// Who else someone else's pull request waits on is its author's
		// business ([[RFC-BPR-0070]] waiting is authored); its blockers are not.
		// Owner, 2026-12-08. Nor is it to the assignee answering for it.
		const auto authored = aItem.Membership.responsible();
		const auto named    = authored ? waiting.CodeOwners.size() + waiting.Reviewers.size() : 0U;
		// [[BPR-1407]]. The owner: "just show waiting on # reviewers". People
		// and teams, code owners among them, are counted; Overview names them.
		const auto requests = authored ? std::max(static_cast<std::size_t>(waiting.Requests.value_or(0U)), waiting.NamesKnown ? named : 0U) : 0U;
		if (requests > 0U) {
			clauses.push_back(QStringLiteral("Waiting on %1").arg(counted(requests, QStringLiteral("reviewer"), QStringLiteral("reviewers"))));
		}
		if (authored && named == 0U && requests == 0U && waiting.RequiredReview.value_or(false)) {
			clauses.push_back(QStringLiteral("Required review outstanding"));
		}
		if (!waiting.FailedChecks.empty()) {
			clauses.push_back(QStringLiteral("%1 failed").arg(bounded_list(waiting.FailedChecks, waiting.FailedChecks.size())));
		} else if (waiting.MergeBlocked.value_or(false)) {
			clauses.push_back(QStringLiteral("Merge blocked"));
		}
		if (!clauses.isEmpty() && (waiting.RequestsStale || waiting.AssessmentStale || waiting.ChecksStale)) {
			clauses.push_back(QStringLiteral("last known"));
		}
		return clauses;
	}

	namespace {
		/// The logins whose standing verdict is `aState`, in review order.
		[[nodiscard]] auto reviewers_who(const core::queue_waiting_facts& aFacts, const core::my_review_verdict aState) -> std::vector<std::string>
		{
			auto names = std::vector<std::string>{ };
			for (const auto& reviewer : aFacts.LatestReviews) {
				if (reviewer.State == aState) {
					names.push_back(reviewer.Login);
				}
			}
			return names;
		}

		/// "3 conversations await my reply", "1 conversation awaits my
		/// reply", "2 or more …" when there were more threads than were read;
		/// empty when none await or none were read.
		[[nodiscard]] auto awaiting_reply(const core::queue_waiting_facts& aFacts) -> QString
		{
			const auto count = aFacts.AwaitingReply.value_or(0U);
			if (count == 0U) {
				return { };
			}
			const auto more = aFacts.MoreConversations ? QStringLiteral(" or more") : QString{ };
			return count == 1U && more.isEmpty() ? QStringLiteral("1 conversation awaits my reply")
												 : QStringLiteral("%1%2 conversations await my reply").arg(QString::number(count), more);
		}

		/// [[RFC-BPR-0098]]. The sentence of a pull request of mine: who and
		/// what, for its next move.
		[[nodiscard]] auto move_sentence(const core::queue_item& aItem, const core::authored_next_move aMove) -> QString
		{
			const auto& facts     = aItem.Facts.Waiting;
			const auto  unseen    = static_cast<std::uint64_t>(aItem.Facts.UnseenComments);
			const auto  approvers = reviewers_who(facts, core::my_review_verdict::approved);
			const auto  approval  = approvers.empty() ? QStringLiteral("Approved") : QStringLiteral("Approved by %1").arg(bounded_list(approvers, approvers.size()));
			auto        clauses   = QStringList{ };
			auto        coda      = QString{ };
			switch (aMove) {
			case core::authored_next_move::returned: {
				const auto requesters = reviewers_who(facts, core::my_review_verdict::changes_requested);
				if (!requesters.empty()) {
					clauses.push_back(QStringLiteral("%1 requested changes").arg(bounded_list(requesters, requesters.size())));
				} else if (core::changes_requested(facts)) {
					clauses.push_back(QStringLiteral("Changes were requested"));
				}
				if (const auto replies = awaiting_reply(facts); !replies.isEmpty()) {
					clauses.push_back(replies);
				}
				break;
			}
			case core::authored_next_move::failing:
				clauses.push_back(QStringLiteral("%1 failed").arg(bounded_list(facts.FailedChecks, facts.FailedChecks.size())));
				if (core::approved(facts)) {
					clauses.push_back(approval);
				}
				break;
			case core::authored_next_move::blocked:
				clauses.push_back(facts.Merge == core::queue_merge_state::conflicts ? QStringLiteral("It conflicts with the base branch")
									  : facts.Merge == core::queue_merge_state::behind
									  ? QStringLiteral("The base branch must be merged in first")
									  : QStringLiteral("Merge blocked"));
				break;
			case core::authored_next_move::ready:
				clauses.push_back(approval);
				clauses.push_back(QStringLiteral("checks passed"));
				coda = QStringLiteral(" Ready to merge.");
				break;
			case core::authored_next_move::checking:
				clauses.push_back(approval);
				clauses.push_back(facts.PendingChecks == 1U ? QStringLiteral("1 check is running") : QStringLiteral("%1 checks are running").arg(facts.PendingChecks));
				break;
			case core::authored_next_move::unread:
				clauses.push_back(unseen > 0U ? new_comments(unseen) + QStringLiteral(" I have not read") : QStringLiteral("Something here is unread"));
				break;
			case core::authored_next_move::unassigned:
				clauses.push_back(QStringLiteral("No reviewer is requested"));
				break;
			case core::authored_next_move::draft:
				clauses.push_back(QStringLiteral("Still a draft"));
				break;
			case core::authored_next_move::waiting:
				if (core::waiting_after_response(facts)) {
					const auto requesters = reviewers_who(facts, core::my_review_verdict::changes_requested);
					clauses.push_back(QStringLiteral("Asked %1 to review again").arg(bounded_list(requesters, requesters.size())));
					break;
				}
				clauses.append(home_waiting_clauses(aItem));
				// The wait explains the block; the move says so already.
				clauses.removeAll(QStringLiteral("last known"));
				clauses.removeAll(QStringLiteral("Merge blocked"));
				if (clauses.isEmpty()) {
					clauses.push_back(QStringLiteral("Waiting on reviewers"));
				}
				break;
			case core::authored_next_move::quiet:
				clauses.push_back(QStringLiteral("Nothing here is waiting on anyone"));
				break;
			case core::authored_next_move::unknown:
				clauses.push_back(aItem.Bucket == core::attention_bucket::detail_unknown ? QStringLiteral("Nothing about it has been read yet")
																						 : QStringLiteral("Its reviews and checks have not been read yet"));
				break;
			}
			if (aMove != core::authored_next_move::unread && unseen > 0U) {
				clauses.push_back(new_comments(unseen));
			}
			// The existing staleness wording, for every fact a move is decided from.
			if (aMove != core::authored_next_move::unknown
				&& (facts.RequestsStale || facts.AssessmentStale || facts.ChecksStale || facts.ReviewsStale || facts.ConversationsStale)) {
				clauses.push_back(QStringLiteral("last known"));
			}
			for (auto index = qsizetype{ 1 }; index < clauses.size(); ++index) {
				if (!clauses[index].isEmpty() && clauses[index].startsWith(QStringLiteral("Approved"))) {
					clauses[index][0] = clauses[index][0].toLower();
				}
			}
			return clauses.join(QStringLiteral("; ")) + QLatin1Char{ '.' } + coda;
		}
	} // namespace

	namespace {
		/// The sentence of a row with no next move: what happened.
		[[nodiscard]] auto activity_sentence(const core::queue_item& aItem) -> QString
		{
			const auto unseen  = static_cast<std::uint64_t>(aItem.Facts.UnseenComments);
			auto       clauses = QStringList{ };
			// [[BPR-1406]] [[BPR-1414]]. The author is not a clause here: every row
			// names it in one place of its own, beside the number, whoever it is.
			// A clause after a leading one continues its sentence.
			const auto lead = [&clauses](QString aClause) {
				if (!clauses.isEmpty()) {
					aClause[0] = aClause[0].toLower();
				}
				clauses.push_back(aClause);
			};
			switch (aItem.Bucket) {
			case core::attention_bucket::initial_review_requested:
				lead(QStringLiteral("My review is requested"));
				break;
			// [[BPR-2466]]. In this sentence's voice; the verdict pill beside it
			// still says what my earlier review was.
			case core::attention_bucket::review_re_requested:
				lead(QStringLiteral("My review was requested again"));
				break;
			case core::attention_bucket::changed_since_my_review:
				lead(QStringLiteral("The code moved since my last review"));
				break;
			case core::attention_bucket::new_comments_or_author_replies:
				lead(unseen > 0U ? new_comments(unseen) + QStringLiteral(" I have not read")
								 : QStringLiteral("Something here is unread"));
				break;
			case core::attention_bucket::fixes_awaiting_verification:
				lead(QStringLiteral("A defect I filed is marked fixed"));
				clauses.push_back(QStringLiteral("I have not checked it"));
				break;
			case core::attention_bucket::authored_awaiting_reviewer_action:
				lead(QStringLiteral("My pull request waits on reviewers"));
				break;
			case core::attention_bucket::observed_with_new_activity:
				lead(QStringLiteral("New activity on a pull request I follow"));
				break;
			case core::attention_bucket::quiet:
				if (!core::merge_blocked(aItem.Facts.Waiting)) {
					lead(QStringLiteral("Nothing here is waiting on anyone"));
				}
				break;
			case core::attention_bucket::detail_unknown:
				lead(QStringLiteral("Nothing about it has been read yet"));
				break;
			}
			// [[BPR-2048]]. Its own read was too large: what the row says beyond
			// this is what was last read, and GitHub has the rest.
			if (aItem.Facts.TooLarge) {
				lead(QStringLiteral("Too large to load here; open it on GitHub"));
			}
			// [[BPR-1405]]. Who or what is awaited, said once and bounded; the
			// whole roster is in Overview.
			const auto waitingClauses = home_waiting_clauses(aItem);
			if (!waitingClauses.isEmpty() && aItem.Bucket == core::attention_bucket::authored_awaiting_reviewer_action) {
				clauses.removeAll(QStringLiteral("My pull request waits on reviewers"));
			}
			clauses.append(waitingClauses);
			if (aItem.Bucket != core::attention_bucket::new_comments_or_author_replies && unseen > 0U) {
				clauses.push_back(new_comments(unseen));
			}
			// As `reason_for`: the rule is named only when it is why the row is here.
			if (aItem.Membership.MatchedRule && aItem.Membership.Role == core::github_role::none) {
				clauses.push_back(QStringLiteral("I watch %1 %2")
									  .arg(text(core::name(aItem.Membership.Rule.Kind)), text(aItem.Membership.Rule.Pattern)));
			}
			auto sentence = clauses.join(QStringLiteral("; ")) + QLatin1Char{ '.' };
			// RFC-BPR-0140 ([[BPR-2559]]). What babysitting found in the update
			// to a pull request I reviewed, after why the row is here; on a row
			// it marked seen, in place of "nothing is waiting".
			if (!aItem.Facts.UpdateNote.empty()) {
				const auto note = text(aItem.Facts.UpdateNote);
				return aItem.Bucket == core::attention_bucket::quiet && clauses.size() == 1 && clauses.front() == QStringLiteral("Nothing here is waiting on anyone") ? note
																																									  : sentence + QLatin1Char{ ' ' } + note;
			}
			return sentence;
		}

		[[nodiscard]] auto why_sentence(const core::queue_item& aItem) -> QString
		{
			// [[RFC-BPR-0098]]. A pull request of mine says its next move; the
			// section says it is mine.
			if (const auto move = core::next_move_for(aItem); move) {
				return aItem.Facts.TooLarge ? move_sentence(aItem, *move) + QStringLiteral(" Too large to load here; open it on GitHub.") : move_sentence(aItem, *move);
			}
			return activity_sentence(aItem);
		}
	} // namespace

	auto home_why_sentence(const core::queue_item& aItem) -> QString
	{
		// Owner, 2026-12-08. One someone else opened is in My pull requests
		// because GitHub assigns it to me, and says so first.
		if (aItem.Membership.responsible() && !aItem.Membership.authored()) {
			return QStringLiteral("Assigned to me. ") + why_sentence(aItem);
		}
		return why_sentence(aItem);
	}

	auto home_state_summary(const home_group aGroup, const std::span<const core::queue_item> aRows) -> QString
	{
		if (aRows.empty()) {
			return { };
		}
		auto unseen = std::uint64_t{ 0U };
		for (const auto& row : aRows) {
			unseen += row.Facts.UnseenComments;
		}
		auto summary = QString{ };
		switch (aGroup) {
		case home_group::needs_you: {
			auto parts = QStringList{ };
			for (const auto bucket : std::array{ core::attention_bucket::initial_review_requested,
												 core::attention_bucket::review_re_requested,
												 core::attention_bucket::changed_since_my_review,
												 core::attention_bucket::new_comments_or_author_replies,
												 core::attention_bucket::fixes_awaiting_verification }) {
				const auto count = std::ranges::count(aRows, bucket, &core::queue_item::Bucket);
				if (count > 0) {
					parts.push_back(QStringLiteral("%1 %2").arg(
						QString::number(count),
						bucket == core::attention_bucket::fixes_awaiting_verification
							? QStringLiteral("to verify")
							: home_reason_word(bucket).toLower()));
				}
			}
			summary = parts.join(QStringLiteral(", "));
			break;
		}
		case home_group::my_pull_requests: {
			// [[RFC-BPR-0098]]. What came back and what can merge; the rows say
			// the rest.
			const auto moved = [&aRows](const core::authored_next_move aMove) {
				return std::ranges::count_if(aRows, [aMove](const core::queue_item& aRow) { return core::next_move_for(aRow) == aMove; });
			};
			auto parts = QStringList{ };
			if (const auto returned = moved(core::authored_next_move::returned); returned > 0) {
				parts.push_back(QStringLiteral("%1 returned").arg(QString::number(returned)));
			}
			if (const auto ready = moved(core::authored_next_move::ready); ready > 0) {
				parts.push_back(QStringLiteral("%1 ready to merge").arg(QString::number(ready)));
			}
			const auto unknown = moved(core::authored_next_move::unknown);
			if (unknown > 0) {
				parts.push_back(QStringLiteral("%1 unknown").arg(QString::number(unknown)));
			}
			return parts.join(QStringLiteral(", "));
		}
		case home_group::waiting_on_others:
			summary = QStringLiteral("%1 of mine").arg(QString::number(aRows.size()));
			break;
		case home_group::following:
			summary = QStringLiteral("%1 followed").arg(QString::number(aRows.size()));
			break;
		case home_group::ignored:
			// [[BPR-1683]]. Ignored rows ask nothing, so their summary
			// counts them and says nothing else about them.
			return QStringLiteral("%1 ignored").arg(QString::number(aRows.size()));
		}
		const auto blocked = std::ranges::count_if(aRows, [](const auto& aRow) { return core::merge_blocked(aRow.Facts.Waiting); });
		const auto waiting = std::ranges::count_if(aRows, [](const auto& aRow) { return core::review_waiting(aRow.Facts.Waiting); });
		// [[BPR-1405]]. Every row of Waiting on others awaits review; saying
		// so again is noise.
		if (waiting > 0 && aGroup != home_group::waiting_on_others) {
			summary += QStringLiteral("; %1 awaiting review").arg(waiting);
		}
		if (blocked > 0) {
			summary += QStringLiteral("; %1 blocked").arg(blocked);
		}
		if (unseen > 0U) {
			summary += QStringLiteral("; ") + new_comments(unseen);
		}
		return summary;
	}

	auto home_recent_summary(const std::span<const application::recent_review_entry> aEntries) -> QString
	{
		if (aEntries.empty()) {
			return { };
		}
		auto       summary = QStringLiteral("%1 viewed").arg(QString::number(aEntries.size()));
		const auto saved   = std::ranges::count(aEntries, true, &application::recent_review_entry::Resumable);
		if (saved > 0) {
			summary += QStringLiteral("; ")
				+ counted(static_cast<std::uint64_t>(saved), QStringLiteral("saved reading"), QStringLiteral("saved readings"));
		}
		return summary;
	}

	auto home_all_empty_sentence() -> QString
	{
		return QStringLiteral("Nothing needs me. Pull requests from saved repositories and observer rules appear here.");
	}

	auto home_discovery_time(const std::int64_t aSeconds) -> QString
	{
		return QLocale{ }.toString(QDateTime::fromSecsSinceEpoch(aSeconds).time(), QLocale::ShortFormat);
	}

	auto home_discovery_sentence(const application::queue_discovery_status& aStatus) -> QString
	{
		using state             = application::queue_discovery_state;
		using problem           = application::queue_discovery_problem;
		const auto repositories = aStatus.Repositories == 1U
			? QStringLiteral("1 saved repository")
			: QStringLiteral("%1 saved repositories").arg(aStatus.Repositories);
		const auto last         = aStatus.LastSuccess.has_value() ? home_discovery_time(*aStatus.LastSuccess) : QString{ };
		auto       sentence     = QString{ };
		switch (aStatus.State) {
		case state::idle:
			break;
		case state::unavailable:
			if (aStatus.Problem == problem::no_saved_repository) {
				sentence = QStringLiteral("Save a repository to find the pull requests in it that need me.");
			}
			break;
		case state::refreshing:
			sentence = last.isEmpty() ? QStringLiteral("Finding my pull requests in %1…").arg(repositories)
									  : QStringLiteral("Finding my pull requests in %1; last found at %2.").arg(repositories, last);
			break;
		case state::current:
			sentence = QStringLiteral("Found at %1 in %2.").arg(last, repositories);
			break;
		case state::partial: {
			auto why = QString{ };
			switch (aStatus.Problem) {
			case problem::incomplete_results: why = QStringLiteral("GitHub said its search was incomplete"); break;
			case problem::result_limit:       why = QStringLiteral("more matched than one search returns"); break;
			case problem::detail_limit:       why = QStringLiteral("more review requests than could be checked"); break;
			default:                          why = QStringLiteral("part of the search was not read"); break;
			}
			sentence = QStringLiteral("Found at %1 in %2, but the list may be missing some: %3.").arg(last, repositories, why);
			break;
		}
		case state::stale: {
			auto why = QString{ };
			switch (aStatus.Problem) {
			case problem::rate_limited:           why = QStringLiteral("GitHub's rate limit was reached"); break;
			case problem::secondary_rate_limited: why = QStringLiteral("GitHub asked to slow down"); break;
			case problem::offline:                why = QStringLiteral("GitHub could not be reached"); break;
			case problem::authentication:         why = QStringLiteral("the account needs to sign in again"); break;
			case problem::repository_unavailable: why = QStringLiteral("a saved repository could not be read"); break;
			default:                              why = QStringLiteral("GitHub's answer could not be used"); break;
			}
			sentence = last.isEmpty() ? QStringLiteral("Not refreshed: %1.").arg(why)
									  : QStringLiteral("Not refreshed: %1. Showing what was found at %2.").arg(why, last);
			break;
		}
		}
		if (aStatus.RetryAfterSeconds.has_value() && !sentence.isEmpty()) {
			sentence += *aStatus.RetryAfterSeconds == 1U
				? QStringLiteral(" Refresh again in 1 second.")
				: QStringLiteral(" Refresh again in %1 seconds.").arg(*aStatus.RetryAfterSeconds);
		}
		return sentence;
	}

	namespace {
		/// [[BPR-1407]]. Whole days from opening to `aNow`; none without both.
		[[nodiscard]] auto days_open(const core::queue_change_facts& aChange, const std::optional<std::int64_t> aNow) -> std::optional<std::int64_t>
		{
			constexpr auto day = std::int64_t{ 24 * 60 * 60 };
			if (!aChange.OpenedAt || !aNow) {
				return std::nullopt;
			}
			// A clock behind GitHub's says nothing older than today.
			return std::max(std::int64_t{ 0 }, (*aNow - *aChange.OpenedAt) / day);
		}

		[[nodiscard]] auto grouped(const std::uint64_t aCount) -> QString
		{
			return QLocale{ }.toString(static_cast<qulonglong>(aCount));
		}

		[[nodiscard]] auto comments(const std::uint64_t aCount) -> QString
		{
			return aCount == 0U ? QStringLiteral("no comments") : aCount == 1U ? QStringLiteral("1 comment")
																			   : QStringLiteral("%1 comments").arg(grouped(aCount));
		}

		/// Capitalises a clause that begins its sentence.
		[[nodiscard]] auto leading(QString aClause) -> QString
		{
			if (!aClause.isEmpty()) {
				aClause[0] = aClause[0].toUpper();
			}
			return aClause;
		}
	} // namespace

	auto home_size_text(const core::queue_change_facts& aChange) -> QString
	{
		if (!aChange.Additions || !aChange.Deletions) {
			return { };
		}
		// A true minus, so the sign is as wide as the plus and reads as one.
		return QStringLiteral("+%1 / \u2212%2").arg(grouped(*aChange.Additions), grouped(*aChange.Deletions));
	}

	auto home_age_text(const core::queue_change_facts& aChange, const std::optional<std::int64_t> aNow) -> QString
	{
		const auto days = days_open(aChange, aNow);
		if (!days) {
			return { };
		}
		return *days == 0 ? QStringLiteral("<1d") : QStringLiteral("%1d").arg(grouped(static_cast<std::uint64_t>(*days)));
	}

	auto home_comments_text(const core::queue_change_facts& aChange) -> QString
	{
		return aChange.Comments ? grouped(*aChange.Comments) : QString{ };
	}

	auto home_change_sentence(const core::queue_change_facts& aChange, const std::optional<std::int64_t> aNow) -> QString
	{
		auto clauses = QStringList{ };
		if (const auto days = days_open(aChange, aNow); days) {
			clauses.push_back(*days == 0 ? QStringLiteral("opened less than a day ago") : *days == 1 ? QStringLiteral("opened 1 day ago")
																									 : QStringLiteral("opened %1 days ago").arg(grouped(static_cast<std::uint64_t>(*days))));
		}
		if (aChange.Additions && aChange.Deletions) {
			clauses.push_back(QStringLiteral("%1 %2 added and %3 removed")
								  .arg(grouped(*aChange.Additions), *aChange.Additions == 1U ? QStringLiteral("line") : QStringLiteral("lines"), grouped(*aChange.Deletions)));
		}
		if (aChange.Comments) {
			clauses.push_back(comments(*aChange.Comments));
		}
		return clauses.isEmpty() ? QString{ } : leading(clauses.join(QStringLiteral("; "))) + QLatin1Char{ '.' };
	}

	auto home_verdict_text(const core::queue_my_review& aReview) -> QString
	{
		auto word = QString{ };
		switch (aReview.Verdict) {
		case core::my_review_verdict::approved:          word = QStringLiteral("Approved"); break;
		case core::my_review_verdict::changes_requested: word = QStringLiteral("Changes requested"); break;
		case core::my_review_verdict::commented:         word = QStringLiteral("Commented"); break;
		case core::my_review_verdict::dismissed:         return QStringLiteral("Review dismissed");
		case core::my_review_verdict::none:              return { };
		}
		return aReview.NewCommits ? word + QStringLiteral(" · new commits") : word;
	}

	auto home_verdict_sentence(const core::queue_my_review& aReview) -> QString
	{
		// The day it was submitted, in the reviewer's own time zone; the month
		// is named, so no locale reads it as another day.
		const auto date = aReview.SubmittedAt
			? QLocale{ }.toString(QDateTime::fromSecsSinceEpoch(*aReview.SubmittedAt).date(), QStringLiteral("d MMM yyyy"))
			: QString{ };
		const auto on   = [&date](const QString& aSaid) {
			return date.isEmpty() ? aSaid + QLatin1Char{ '.' } : QStringLiteral("%1 on %2.").arg(aSaid, date);
		};
		auto sentence = QString{ };
		switch (aReview.Verdict) {
		case core::my_review_verdict::approved:          sentence = on(QStringLiteral("You approved this")); break;
		case core::my_review_verdict::changes_requested: sentence = on(QStringLiteral("You requested changes")); break;
		case core::my_review_verdict::commented:         sentence = on(QStringLiteral("You commented on this")); break;
		case core::my_review_verdict::dismissed:
			return date.isEmpty() ? QStringLiteral("Your review was dismissed.") : QStringLiteral("Your review from %1 was dismissed.").arg(date);
		case core::my_review_verdict::none:
			return { };
		}
		return aReview.NewCommits ? sentence + QStringLiteral(" New commits were pushed after it.") : sentence;
	}

	review_landing_model::review_landing_model(QObject* const aParent)
		: QAbstractListModel{ aParent }
	{
	}

	auto review_landing_model::rowCount(const QModelIndex& aParent) const -> int
	{
		return aParent.isValid() ? 0 : static_cast<int>(Items.size());
	}

	auto review_landing_model::data(
		const QModelIndex& aIndex, const int aRequestedRole) const -> QVariant
	{
		const auto item = item_at(aIndex);
		if (!item) {
			return { };
		}
		switch (aRequestedRole) {
		case Qt::DisplayRole:
			return QStringLiteral("%1 %2 #%3")
				.arg(badge_for(item->Bucket))
				.arg(text(item->Ref.Repository))
				.arg(item->Ref.Number);
		case badge_role:
			return badge_for(item->Bucket);
		case reason_role:
			return reason_for(*item);
		case Qt::AccessibleTextRole: {
			auto label = item->Facts.Title.empty() ? home_identity(*item) : QStringLiteral("%1 %2").arg(home_identity(*item), text(item->Facts.Title));
			// [[BPR-1718]]. My verdict, as its chip's tooltip says it.
			if (const auto verdict = home_verdict_sentence(item->Facts.MyReview); !verdict.isEmpty()) {
				label = QStringLiteral("%1. %2").arg(label, verdict);
			}
			return item->Facts.Draft.value_or(false) ? QStringLiteral("Draft pull request; %1").arg(label) : label;
		}
		case Qt::AccessibleDescriptionRole: {
			auto why = QStringLiteral("%1 %2").arg(home_why_sentence(*item), home_row_word(*item));
			// [[BPR-1414]]. Every row says who opened it, as it is drawn.
			if (!item->Facts.Author.empty()) {
				why = QStringLiteral("Opened by %1. %2").arg(text(item->Facts.Author), why);
			}
			// [[BPR-1407]]. The facts drawn at the row's right, in words.
			if (const auto change = home_change_sentence(item->Facts.Change, Now); !change.isEmpty()) {
				why += QStringLiteral(". %1").arg(change);
			}
			// [[BPR-1683]]. An ignored row says so first, as its panel does.
			if (item->Ignored) {
				why = QStringLiteral("Ignored; %1").arg(why);
			}
			// [[BPR-1365]]. The open review is said in words, as it is drawn.
			return Reviewing == item->Ref ? QStringLiteral("%1; %2").arg(home_reviewing_description(), why) : why;
		}
		case repository_role:
			return text(item->Ref.Repository);
		case host_role:
			return text(item->Ref.Host);
		case account_role:
			return text(item->Ref.Account);
		case number_role:
			return QVariant::fromValue(item->Ref.Number);
		case bucket_role:
			return static_cast<int>(item->Bucket);
		case title_role:
			return text(item->Facts.Title);
		case author_role:
			return text(item->Facts.Author);
		case role_role:
			// The first role the item holds, in the order "My role" lists them.
			for (const auto role : { core::github_role::author,
									 core::github_role::requested_reviewer,
									 core::github_role::reviewer,
									 core::github_role::participant }) {
				if (core::holds_role(*item, role)) {
					return text(core::name(role));
				}
			}
			return QString{ };
		case group_role:
			// [[BPR-1683]]. The decided item's section, ignored included.
			return static_cast<int>(core::home_section_for(*item, DraftPlacement));
		case unseen_role:
			return item->Facts.UnseenComments > 0U;
		// [[BPR-0776]]. The roles Home's one row anatomy reads. Time and
		// progress are not projected for a queue row, so they are empty and
		// nothing is drawn for them.
		case home_row_role::identity:
		case home_row_role::shown_identity:
			return home_identity(*item);
		case home_row_role::title:
			return text(item->Facts.Title);
		case home_row_role::why:
			return home_why_sentence(*item);
		case home_row_role::author:
			return text(item->Facts.Author);
		case home_row_role::reason_word:
			return home_row_word(*item);
		case home_row_role::tone:
			// [[RFC-BPR-0098]]. Mine says its move; an ignored row says nothing.
			if (const auto tone = home_move_tone(*item); tone && !item->Ignored) {
				return *tone;
			}
			return { };
		case home_row_role::state:
			// [[BPR-1683]]. Colour means state; an ignored row has asked
			// to be left alone, so it carries none and is drawn neutral.
			if (item->Ignored) {
				return { };
			}
			return static_cast<int>(home_group_of(item->Bucket));
		case home_row_role::account_chip:
			// [[BPR-0783]]. The chip is drawn only when the queue names more than
			// one account; with one there is nothing to tell apart, so every row
			// would carry the same word.
			return Accounts.size() > 1U
				? home_account_chip_text(text(item->Ref.Account), text(item->Ref.Host))
				: QString{ };
		case home_row_role::icon_action:
			// [[BPR-1338]]. Every queue row's pull request has a page on GitHub.
			return QStringLiteral("Open on GitHub");
		case home_row_role::draft:
			return item->Facts.Draft.value_or(false);
		case home_row_role::reviewing:
			return Reviewing == item->Ref;
		case home_row_role::size:
			return home_size_text(item->Facts.Change);
		case home_row_role::age:
			return home_age_text(item->Facts.Change, Now);
		case home_row_role::comments:
			return home_comments_text(item->Facts.Change);
		case home_row_role::verdict:
			return home_verdict_text(item->Facts.MyReview);
		case home_row_role::verdict_state:
			return static_cast<int>(item->Facts.MyReview.Verdict);
		case home_row_role::verdict_stale:
			return item->Facts.MyReview.NewCommits;
		case home_row_role::verdict_tip:
			return home_verdict_sentence(item->Facts.MyReview);
		case home_row_role::row_action:
			// [[BPR-1683]]. An ignored row's own action, on hover and focus.
			// [[BPR-2217]]. Seen and Approve again are the review's, not the
			// row's (owner, 2026-11-16).
			// RFC-BPR-0122 ([[BPR-2105]]). A Returned row of mine: Address feedback.
			if (item->Ignored) {
				return home_unignore_text();
			}
			return core::address_feedback_offered(*item) ? home_address_feedback_text() : QString{ };
		case home_row_role::row_action_tip:
			if (item->Ignored) {
				return QStringLiteral("Puts this pull request back in its section; nothing changes on GitHub");
			}
			return core::address_feedback_offered(*item) ? QStringLiteral("Open the current Feedback stage. The selected agent can evaluate new feedback.") : QString{ };
		case home_row_role::time:
		case home_row_role::progress:
			return QString{ };
		default:
			break;
		}
		return { };
	}

	auto review_landing_model::roleNames() const -> QHash<int, QByteArray>
	{
		auto names = QAbstractListModel::roleNames();
		names.insert(badge_role, QByteArrayLiteral("badge"));
		names.insert(reason_role, QByteArrayLiteral("reason"));
		names.insert(repository_role, QByteArrayLiteral("repository"));
		names.insert(number_role, QByteArrayLiteral("number"));
		names.insert(bucket_role, QByteArrayLiteral("bucket"));
		names.insert(title_role, QByteArrayLiteral("title"));
		names.insert(author_role, QByteArrayLiteral("author"));
		names.insert(role_role, QByteArrayLiteral("role"));
		names.insert(group_role, QByteArrayLiteral("group"));
		names.insert(unseen_role, QByteArrayLiteral("unseen"));
		names.insert(host_role, QByteArrayLiteral("host"));
		names.insert(account_role, QByteArrayLiteral("account"));
		return names;
	}

	auto review_landing_model::position_of(
		const core::pull_request_ref& aRef) const -> std::optional<std::size_t>
	{
		const auto found = Positions.find(aRef);
		if (found == Positions.end()) {
			return std::nullopt;
		}
		return found->second;
	}

	void review_landing_model::apply(
		const std::span<const core::queue_item> aQueue)
	{
		auto identities = std::set<core::pull_request_ref>{ };
		for (const auto& item : aQueue) {
			identities.insert(item.Ref);
		}
		// Removals first, from the back, so every index stays valid while they
		// are issued. Doing them forwards would leave each subsequent index
		// pointing at the wrong row.
		for (auto index = Items.size(); index > 0U; --index) {
			const auto position = index - 1U;
			const auto present  = identities.contains(Items[position].Ref);
			if (present) {
				continue;
			}
			beginRemoveRows({ }, static_cast<int>(position), static_cast<int>(position));
			Positions.erase(Items[position].Ref);
			Items.erase(Items.begin() + static_cast<std::ptrdiff_t>(position));
			index_positions(position, Items.size());
			endRemoveRows();
		}

		// Then place each item where the core put it, matching by identity. An
		// item that changed bucket moves rather than being removed and
		// re-inserted, so its persistent index survives and a view keeps the
		// reviewer's place.
		for (auto target = std::size_t{ 0U }; target < aQueue.size(); ++target) {
			const auto& wanted = aQueue[target];
			const auto  found  = position_of(wanted.Ref);

			if (!found) {
				beginInsertRows(
					{ }, static_cast<int>(target), static_cast<int>(target));
				Items.insert(
					Items.begin() + static_cast<std::ptrdiff_t>(target), wanted);
				index_positions(target, Items.size());
				endInsertRows();
				continue;
			}

			if (*found != target) {
				beginMoveRows(
					{ },
					static_cast<int>(*found),
					static_cast<int>(*found),
					{ },
					static_cast<int>(target));
				auto moved = Items[*found];
				Items.erase(Items.begin() + static_cast<std::ptrdiff_t>(*found));
				Items.insert(
					Items.begin() + static_cast<std::ptrdiff_t>(target),
					std::move(moved));
				index_positions(target, *found + 1U);
				endMoveRows();
			}

			if (Items[target] != wanted) {
				Items[target]  = wanted;
				const auto row = index(static_cast<int>(target));
				emit       dataChanged(row, row);
			}
		}

		adopt_accounts();
	}

	void review_landing_model::index_positions(const std::size_t aFirst, const std::size_t aEnd)
	{
		for (auto row = aFirst; row < aEnd; ++row) {
			Positions.insert_or_assign(Items[row].Ref, row);
		}
	}

	auto review_landing_model::item_for(const core::pull_request_ref& aRef) const -> std::optional<core::queue_item>
	{
		const auto found = position_of(aRef);
		return found ? std::optional{ Items[*found] } : std::nullopt;
	}

	void review_landing_model::set_reviewing(std::optional<core::pull_request_ref> aRef)
	{
		if (Reviewing == aRef) {
			return;
		}
		const auto left  = Reviewing ? position_of(*Reviewing) : std::nullopt;
		Reviewing        = std::move(aRef);
		const auto came  = Reviewing ? position_of(*Reviewing) : std::nullopt;
		const auto roles = QList<int>{ home_row_role::reviewing, Qt::AccessibleDescriptionRole };
		for (const auto row : { left, came }) {
			if (row.has_value()) {
				const auto changed = index(static_cast<int>(*row), 0);
				emit       dataChanged(changed, changed, roles);
			}
		}
	}

	auto review_landing_model::reviewing() const noexcept -> const std::optional<core::pull_request_ref>&
	{
		return Reviewing;
	}

	void review_landing_model::set_now(const std::optional<std::int64_t> aSeconds)
	{
		if (Now == aSeconds) {
			return;
		}
		const auto prior = std::exchange(Now, aSeconds);
		const auto roles = QList<int>{ home_row_role::age, Qt::AccessibleDescriptionRole };
		for (std::size_t row = 0U; row < Items.size(); ++row) {
			const auto& change = Items[row].Facts.Change;
			if (days_open(change, prior) != days_open(change, Now)) {
				const auto changed = index(static_cast<int>(row), 0);
				emit       dataChanged(changed, changed, roles);
			}
		}
	}

	auto review_landing_model::now() const noexcept -> std::optional<std::int64_t>
	{
		return Now;
	}

	void review_landing_model::set_draft_placement(const core::home_draft_placement aPlacement)
	{
		if (DraftPlacement == aPlacement) {
			return;
		}
		const auto prior = std::exchange(DraftPlacement, aPlacement);
		for (std::size_t row = 0U; row < Items.size(); ++row) {
			if (core::home_section_for(Items[row], prior) != core::home_section_for(Items[row], DraftPlacement)) {
				// Every role, as `apply_item` says a row that moved section.
				const auto changed = index(static_cast<int>(row), 0);
				emit       dataChanged(changed, changed);
			}
		}
	}

	auto review_landing_model::draft_placement() const noexcept -> core::home_draft_placement
	{
		return DraftPlacement;
	}

	void review_landing_model::apply_item(const core::queue_item& aItem)
	{
		const auto found = position_of(aItem.Ref);
		if (!found || Items[*found] == aItem) {
			return;
		}
		const auto insertion = std::ranges::lower_bound(Items, aItem, core::queue_precedes);
		auto       target    = static_cast<std::size_t>(insertion - Items.begin());
		if (target > *found) {
			--target;
		}
		if (target != *found) {
			beginMoveRows({ }, static_cast<int>(*found), static_cast<int>(*found), { }, static_cast<int>(target > *found ? target + 1U : target));
			auto moved = std::move(Items[*found]);
			Items.erase(Items.begin() + static_cast<std::ptrdiff_t>(*found));
			Items.insert(Items.begin() + static_cast<std::ptrdiff_t>(target), std::move(moved));
			index_positions(std::min(target, *found), std::max(target, *found) + 1U);
			endMoveRows();
		}
		Items[target] = aItem;
		emit dataChanged(index(static_cast<int>(target)), index(static_cast<int>(target)));
	}

	void review_landing_model::clear()
	{
		if (Items.empty()) {
			return;
		}
		beginRemoveRows({ }, 0, static_cast<int>(Items.size() - 1U));
		Items.clear();
		Positions.clear();
		endRemoveRows();
		adopt_accounts();
	}

	auto review_landing_model::accounts() const noexcept -> const std::vector<home_account>&
	{
		return Accounts;
	}

	void review_landing_model::adopt_accounts()
	{
		const auto named = Accounts.size();
		Accounts.clear();
		for (const auto& item : Items) {
			auto account = home_account{ .Host = text(item.Ref.Host), .Login = text(item.Ref.Account) };
			if (!std::ranges::contains(Accounts, account)) {
				Accounts.push_back(std::move(account));
			}
		}
		std::ranges::sort(Accounts);
		// [[BPR-0783]]. Whether a chip is drawn at all is the account count, so
		// crossing one changes the chip of rows that did not otherwise change.
		// That is a data change over the existing rows, never a reset.
		if ((named > 1U) != (Accounts.size() > 1U) && !Items.empty()) {
			emit dataChanged(index(0),
							 index(static_cast<int>(Items.size()) - 1),
							 QList<int>{ home_row_role::account_chip });
		}
	}

	auto review_landing_model::item_at(const QModelIndex& aIndex) const
		-> std::optional<core::queue_item>
	{
		if (!aIndex.isValid() || aIndex.parent().isValid()) {
			return std::nullopt;
		}
		const auto row = static_cast<std::size_t>(aIndex.row());
		if (row >= Items.size()) {
			return std::nullopt;
		}
		return Items[row];
	}

	review_landing_filter_model::review_landing_filter_model(
		review_landing_model& aSource, QObject* const aParent)
		: QSortFilterProxyModel{ aParent }
		, Source{ aSource }
	{
		setDynamicSortFilter(true);
		setSourceModel(&Source);
		sort(-1);
	}

	void review_landing_filter_model::apply(
		const application::queue_presentation_preferences& aPreferences)
	{
		if (!application::valid(aPreferences) || aPreferences == Preferences) {
			return;
		}
		adopt(aPreferences, View);
	}

	void review_landing_filter_model::set_home_view(const application::home_view_state& aView)
	{
		if (!application::valid(aView) || aView == View) {
			return;
		}
		adopt(Preferences, aView);
	}

	void review_landing_filter_model::adopt(
		const application::queue_presentation_preferences& aPreferences,
		const application::home_view_state&                aView)
	{
		// [[BPR-0783]]. Home reads one set of preferences: the window's own four
		// once it owns them, otherwise the profile's, with Repository and Bucket
		// cleared because Group and the state order do their job now. The
		// profile's answer is retained unchanged for the Settings page.
		const auto effective   = application::home_preferences(aView, aPreferences);
		const auto sortChanged = effective.Sort != Effective.Sort;
		const auto filtered    = effective != Effective;
		Preferences            = aPreferences;
		View                   = aView;
		if (!filtered) {
			// Nothing Home filters by moved: a Repository or Bucket default the
			// profile keeps for its own store must not disturb Home's rows.
			return;
		}
#if QT_VERSION >= QT_VERSION_CHECK(6, 10, 0)
		beginFilterChange();
		Effective = effective;
		endFilterChange(Direction::Rows);
#else
		Effective = effective;
		invalidateFilter();
#endif
		if (sortChanged) {
			// Qt returns early when the requested column and order are unchanged,
			// even though our explicit sort vocabulary changed the comparator.
			// Disabling the proxy sort first makes that transition observable on
			// every supported Qt version.
			sort(-1);
			if (Effective.Sort
				!= application::queue_sort_order::core_priority) {
				sort(0, Qt::AscendingOrder);
			}
		}
	}

	auto review_landing_filter_model::preferences() const noexcept
		-> const application::queue_presentation_preferences&
	{
		return Preferences;
	}

	auto review_landing_filter_model::effective_preferences() const noexcept
		-> const application::queue_presentation_preferences&
	{
		return Effective;
	}

	auto review_landing_filter_model::home_view() const noexcept
		-> const application::home_view_state&
	{
		return View;
	}

	auto review_landing_filter_model::item_at(const QModelIndex& aIndex) const
		-> std::optional<core::queue_item>
	{
		return Source.item_at(mapToSource(aIndex));
	}

	auto review_landing_filter_model::accounts() const noexcept -> const std::vector<home_account>&
	{
		return Source.accounts();
	}

	auto review_landing_filter_model::has_active_filters() const noexcept -> bool
	{
		// [[BPR-0783]]. What Home is filtered by, so the queue's status sentence
		// explains the rows Home is actually hiding.
		return Effective.Role.has_value()
			|| Effective.ObserverReason.has_value()
			|| Effective.Bucket.has_value()
			|| !Effective.Repository.empty()
			|| Effective.Quiet != application::queue_quiet_filter::all;
	}

	auto review_landing_filter_model::filterAcceptsRow(
		const int aSourceRow, const QModelIndex& aSourceParent) const -> bool
	{
		const auto item = Source.item_at(Source.index(aSourceRow, 0, aSourceParent));
		if (!item) {
			return false;
		}
		if (Effective.Role.has_value() && !core::holds_role(*item, *Effective.Role)) {
			return false;
		}
		if (Effective.ObserverReason.has_value()
			&& (!item->Membership.MatchedRule
				|| item->Membership.Rule.Kind != *Effective.ObserverReason)) {
			return false;
		}
		if (Effective.Bucket.has_value()
			&& item->Bucket != *Effective.Bucket) {
			return false;
		}
		if (!Effective.Repository.empty()
			&& item->Ref.Repository != Effective.Repository) {
			return false;
		}
		// [[RFC-BPR-0098]]. Hide quiet hides only the rows that say Quiet.
		if (Effective.Quiet == application::queue_quiet_filter::attention && core::home_row_quiet(*item)) {
			return false;
		}
		if (Effective.Quiet == application::queue_quiet_filter::quiet && !core::home_row_quiet(*item)) {
			return false;
		}
		return true;
	}

	auto review_landing_filter_model::lessThan(
		const QModelIndex& aLeft, const QModelIndex& aRight) const -> bool
	{
		const auto left  = Source.item_at(aLeft);
		const auto right = Source.item_at(aRight);
		if (!left || !right) {
			return aLeft.row() < aRight.row();
		}
		const auto& leftRef  = left->Ref;
		const auto& rightRef = right->Ref;
		switch (Effective.Sort) {
		case application::queue_sort_order::repository:
			return std::tie(
					   leftRef.Repository,
					   leftRef.Number,
					   leftRef.Host,
					   leftRef.Account)
				< std::tie(
					   rightRef.Repository,
					   rightRef.Number,
					   rightRef.Host,
					   rightRef.Account);
		case application::queue_sort_order::pull_request_number:
			return std::tie(
					   leftRef.Number,
					   leftRef.Repository,
					   leftRef.Host,
					   leftRef.Account)
				< std::tie(
					   rightRef.Number,
					   rightRef.Repository,
					   rightRef.Host,
					   rightRef.Account);
		case application::queue_sort_order::core_priority:
			return aLeft.row() < aRight.row();
		}
		return aLeft.row() < aRight.row();
	}
} // namespace bpr::qt
