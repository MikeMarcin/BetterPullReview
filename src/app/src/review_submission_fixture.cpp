#include "review_submission_fixture.hpp"

#include "review_submission_session.hpp"
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <algorithm>
#include <chrono>
#include <iterator>
#include <string>

namespace bpr::app::detail {
	namespace {
		/// [[BPR-1345]]. The production review session over this fixture's
		/// server, journalling in the provider's own store.
		[[nodiscard]] auto make_production_review(std::shared_ptr<review_submission_fixture_state>, application::review_submission_recovery_port&, application::review_submission_live_binding)
			-> std::unique_ptr<application::review_submission_port>;

		class fixture_provider final : public application::review_submission_port
		{
		public:
			fixture_provider(std::shared_ptr<review_submission_fixture_state>              aState,
							 std::unique_ptr<application::review_submission_recovery_port> aStore,
							 application::review_submission_live_binding                   aBinding)
				: State{ std::move(aState) }
				, Store{ std::move(aStore) }
				, Binding{ std::move(aBinding) }
				, Production{ make_production_review(State, *Store, Binding) }
			{ }
			auto last_unknown(const std::string& aKey, std::stop_token aStop) -> std::optional<core::review_submission_unknown_diagnosis> override
			{
				return Production->last_unknown(aKey, aStop);
			}
			auto admitted(const std::string& aKey, std::stop_token aStop) -> std::expected<std::optional<application::review_submission_request>, application::review_mutation_failure> override
			{
				return Production->admitted(aKey, aStop);
			}
			auto pending(std::stop_token aStop) -> application::review_submission_discovery override
			{
				if (aStop.stop_requested()) {
					return std::unexpected(application::review_mutation_failure::cancelled);
				}
				auto records = Store->pending();
				if (!records) {
					return std::unexpected(application::review_mutation_failure::unavailable);
				}
				std::vector<application::review_submission_request> result;
				for (const auto& record : *records) {
					result.push_back(record.Request);
				}
				return result;
			}
			[[nodiscard]] auto refuses_as_own() const -> bool
			{
				std::scoped_lock lock{ State->Mutex };
				return State->RefuseNextReviewAsOwn;
			}
			auto submit_and_reconcile(const application::review_submission_request& aRequest, std::stop_token aStop) -> application::review_submission_result override
			{
				// [[BPR-1345]]. A review with line comments: the exact production
				// request, journal and reconciliation, against this server.
				// [[BPR-1853]]. So is one this server refuses as GitHub refuses
				// its author's own approval: the production session reads why.
				if (State->CliStrictCourse || !aRequest.Proposal.Comments.empty() || refuses_as_own()) {
					return Production->submit_and_reconcile(aRequest, aStop);
				}
				if (aStop.stop_requested() || !aRequest.LiveBinding || *aRequest.LiveBinding != Binding) {
					return { .Request = aRequest, .Publication = application::review_submission_publication::definitely_not_published };
				}
				std::scoped_lock lock{ State->Mutex };
				if (State->RefuseBeforeSend) {
					return { .Request = aRequest, .Publication = application::review_submission_publication::definitely_not_published };
				}
				if (std::exchange(State->StaleHeadBeforeSend, false)) {
					return { .Request     = aRequest,
							 .Publication = application::review_submission_publication::definitely_not_published,
							 .Failure     = application::review_mutation_failure::stale_head,
							 .Refused     = core::review_submission_refusal{ .Check = core::review_submission_refusal_check::session, .Reason = core::review_submission_refusal_reason::stale_head } };
				}
				auto known = Store->load(aRequest.IdempotencyKey);
				if (!known) {
					return { .Request = aRequest };
				}
				if (*known) {
					return reconcile_locked(aRequest);
				}
				std::vector<application::review_database_id> baseline;
				baseline.reserve(State->Reviews.size());
				for (std::size_t index = 0; index < State->Reviews.size(); ++index) {
					baseline.emplace_back(index + 1U);
				}
				auto record = application::review_submission_recovery_record{
					.Request              = aRequest,
					.RequestFingerprint   = application::review_submission_request_fingerprint(aRequest),
					.AuthorityFingerprint = application::review_submission_authority_fingerprint(*aRequest.LiveBinding),
					.BaselineReviewIds    = std::move(baseline),
					.Transmission         = application::review_mutation_recovery_transmission::prepared
				};
				auto admitted = Store->admit(record);
				if (!admitted) {
					return { .Request = aRequest };
				}
				if (!admitted->Inserted) {
					return reconcile_locked(aRequest);
				}
				if (!Store->mark_possibly_transmitted(aRequest.IdempotencyKey, record.RequestFingerprint)) {
					return { .Request = aRequest };
				}
				State->Reviews.push_back(aRequest);
				++State->Submissions;
				if (State->LoseNextResponse) {
					State->LoseNextResponse = false;
					return { .Request = aRequest };
				}
				auto result = reconcile_locked(aRequest);
				if (State->StaleNextResult) {
					State->StaleNextResult          = false;
					result.Request.Proposal.Attempt = core::review_submission_attempt_id{ aRequest.Proposal.Attempt.value() + 1U };
				}
				return result;
			}
			auto reconcile(const application::review_submission_request& aRequest, std::stop_token aStop) -> application::review_submission_result override
			{
				if (State->CliStrictCourse || !aRequest.Proposal.Comments.empty()) {
					{
						std::scoped_lock lock{ State->Mutex };
						++State->Reconciliations;
					}
					return Production->reconcile(aRequest, aStop);
				}
				if (aStop.stop_requested()) {
					return { .Request = aRequest };
				}
				std::scoped_lock lock{ State->Mutex };
				++State->Reconciliations;
				return reconcile_locked(aRequest);
			}

		private:
			auto reconcile_locked(const application::review_submission_request& aRequest) -> application::review_submission_result
			{
				auto loaded = Store->load(aRequest.IdempotencyKey);
				if (!loaded || !*loaded || (**loaded).Request != aRequest || !aRequest.LiveBinding || !application::same_review_submission_identity(*aRequest.LiveBinding, Binding)) {
					return { .Request = aRequest };
				}
				const auto& record = **loaded;
				if (record.Receipt) {
					return { .Request = aRequest, .Publication = application::review_submission_publication::published, .Receipt = record.Receipt };
				}
				if (record.Transmission != application::review_mutation_recovery_transmission::possibly_transmitted) {
					return { .Request = aRequest };
				}
				const auto found = std::ranges::find(State->Reviews, aRequest);
				if (found == State->Reviews.end()) {
					return { .Request = aRequest };
				}
				const auto id      = static_cast<std::uint64_t>(std::distance(State->Reviews.begin(), found)) + 1U;
				auto       receipt = application::review_submission_receipt{
					.ReviewDatabaseId = application::review_database_id{ id }, .ReviewNodeId = "PRR_fixture_" + std::to_string(id), .Target = aRequest.Proposal.Target, .ActingAccount = aRequest.Proposal.ActingAccount, .Disposition = aRequest.Proposal.Disposition
				};
				auto resolved = Store->resolve(aRequest.IdempotencyKey, record.RequestFingerprint, receipt);
				return resolved ? application::review_submission_result{ .Request = aRequest, .Publication = application::review_submission_publication::published, .Receipt = receipt } : application::review_submission_result{ .Request = aRequest };
			}
			std::shared_ptr<review_submission_fixture_state>              State;
			std::unique_ptr<application::review_submission_recovery_port> Store;
			application::review_submission_live_binding                   Binding;
			std::unique_ptr<application::review_submission_port>          Production;
		};
	}
	auto make_review_submission_fixture_provider(std::shared_ptr<review_submission_fixture_state>              aState,
												 std::unique_ptr<application::review_submission_recovery_port> aStore,
												 application::review_submission_live_binding                   aBinding) -> std::unique_ptr<application::review_submission_port>
	{
		return std::make_unique<fixture_provider>(std::move(aState), std::move(aStore), std::move(aBinding));
	}
}

namespace bpr::app::detail {
	namespace {
		namespace wire = adapters::github::detail;
		auto json_text(const std::string& aText) -> std::string
		{
			const auto json = QJsonDocument{ QJsonArray{ QString::fromStdString(aText) } }.toJson(QJsonDocument::Compact).toStdString();
			return json.substr(1, json.size() - 2);
		}
		struct staged_fixture_lease final : application::review_mutation_transport_lease
		{ };
		class staged_fixture_wire final : public wire::github_mutation_wire_transport
		{
		public:
			std::shared_ptr<review_submission_fixture_state> State;
			application::review_submission_live_binding      Binding;
			std::string                                      Description;
			staged_fixture_wire(std::shared_ptr<review_submission_fixture_state> aState, application::review_submission_live_binding aBinding, std::string aDescription)
				: State{ std::move(aState) }
				, Binding{ std::move(aBinding) }
				, Description{ std::move(aDescription) }
			{ }
			auto begin_mutation_operation(std::stop_token aStop) -> wire::github_mutation_operation override
			{
				std::scoped_lock lock{ State->Mutex };
				if (!State->CliStrictCourse) {
					return std::shared_ptr<wire::github_mutation_wire_transport>{ };
				}
				++State->CliAcquisitions;
				if (aStop.stop_requested()) {
					return std::unexpected(application::review_mutation_failure::cancelled);
				}
				if (State->CliAcquisitionFailure) {
					return std::unexpected(*State->CliAcquisitionFailure);
				}
				return std::shared_ptr<wire::github_mutation_wire_transport>{ std::make_shared<staged_fixture_wire>(State, Binding, Description) };
			}
			auto actor() const -> application::staged_review_actor
			{
				const auto& a = Binding.ActingIdentity;
				return { a.DatabaseId, a.NodeId, a.Login };
			}
			auto root() const -> std::string
			{
				const auto& t = Binding.Target;
				return "https://" + std::string{ t.Hostname.value() } + "/" + t.Repository.Owner + "/" + t.Repository.Name + "/pull/" + std::to_string(t.Number.value());
			}
			auto repository() const -> std::string { return std::string{ Binding.Target.ServerContract == application::github_server_contract::github_com_2022_11_28 ? "/repos/" : "/api/v3/repos/" } + Binding.Target.Repository.Owner + "/" + Binding.Target.Repository.Name; }
			auto api() const -> std::string { return Binding.Target.ServerContract == application::github_server_contract::github_com_2022_11_28 ? "https://api.github.com" : "https://" + std::string{ Binding.Target.Hostname.value() }; }
			auto pull() const -> std::string { return repository() + "/pulls/" + std::to_string(Binding.Target.Number.value()); }
			auto graphql() const -> std::string { return Binding.Target.ServerContract == application::github_server_contract::github_com_2022_11_28 ? "/graphql" : "/api/graphql"; }
			/// [[BPR-1368]]. A comment of the review while it is pending, which
			/// GitHub's REST `/pulls/comments/{id}` does not find, to read or edit.
			auto pending_comment(const std::string& aPath) const -> bool
			{
				return State->StagedReview && State->StagedReview->State == application::staged_review_state::pending
					&& std::ranges::any_of(State->StagedComments, [&](const application::staged_review_comment& aComment) { return aPath == repository() + "/pulls/comments/" + std::to_string(aComment.Id); });
			}
			static auto not_found() -> wire::github_mutation_wire_completion
			{
				return wire::github_mutation_wire_error{ .Failure = application::review_mutation_failure::unavailable, .Transmission = wire::github_mutation_transmission::indeterminate, .HttpStatus = 404U };
			}
			/// [[BPR-1368]]. GitHub's answer to the review comment edit.
			auto edit_json(const application::staged_review_comment& aComment) const -> std::string
			{
				const auto& t       = Binding.Target;
				const auto  pending = State->StagedReview && State->StagedReview->Id == aComment.Review && State->StagedReview->State == application::staged_review_state::pending;
				const auto  a       = actor();
				return "{\"data\":{\"updatePullRequestReviewComment\":{\"pullRequestReviewComment\":{\"id\":" + json_text(aComment.NodeId) + ",\"fullDatabaseId\":\"" + std::to_string(aComment.Id) + "\",\"url\":" + json_text(aComment.WebUrl) + ",\"body\":" + json_text(aComment.Body) + ",\"state\":\"" + (pending ? "PENDING" : "SUBMITTED") + "\",\"viewerDidAuthor\":true,\"author\":{\"login\":" + json_text(a.Login) + ",\"databaseId\":" + std::to_string(a.DatabaseId) + ",\"id\":" + json_text(a.NodeId) + "},\"pullRequestReview\":{\"id\":\"PRR_" + std::to_string(aComment.Review.value()) + "\",\"fullDatabaseId\":\"" + std::to_string(aComment.Review.value()) + "\"},\"pullRequest\":{\"id\":" + json_text(t.PullRequestNodeId) + ",\"databaseId\":" + std::to_string(t.PullRequestDatabaseId) + ",\"number\":" + std::to_string(t.Number.value()) + ",\"repository\":{\"id\":" + json_text(t.RepositoryNodeId) + ",\"databaseId\":" + std::to_string(t.RepositoryDatabaseId) + ",\"nameWithOwner\":" + json_text(t.Repository.Owner + "/" + t.Repository.Name) + "}}}}}}";
			}
			auto user_json() const -> std::string
			{
				const auto a = actor();
				return "{\"id\":" + std::to_string(a.DatabaseId) + ",\"node_id\":" + json_text(a.NodeId) + ",\"login\":" + json_text(a.Login) + "}";
			}
			auto review_json(const application::staged_review_entity& aR) const -> std::string
			{
				return "{\"id\":" + std::to_string(aR.Id.value()) + ",\"node_id\":" + json_text(aR.NodeId) + ",\"html_url\":" + json_text(aR.WebUrl) + ",\"pull_request_url\":" + json_text(api() + pull()) + ",\"user\":" + user_json() + ",\"commit_id\":" + json_text(std::string{ core::canonical_hex(aR.Commit).view() }) + ",\"body\":" + json_text(aR.Body) + ",\"state\":\"" + std::string{ state_name(aR.State) } + "\"" + (aR.State == application::staged_review_state::pending ? "" : ",\"submitted_at\":\"2026-09-26T12:34:56Z\"") + "}";
			}
			static auto state_name(const application::staged_review_state aState) -> std::string_view
			{
				switch (aState) {
				case application::staged_review_state::pending:           return "PENDING";
				case application::staged_review_state::commented:         return "COMMENTED";
				case application::staged_review_state::approved:          return "APPROVED";
				case application::staged_review_state::changes_requested: return "CHANGES_REQUESTED";
				case application::staged_review_state::dismissed:         return "DISMISSED";
				}
				return "COMMENTED";
			}
			/// [[BPR-2680]]. The account's own review left pending before the
			/// tour, and its comments as its own list gives them.
			auto leftover() const -> application::staged_review_entity
			{
				return { application::review_database_id{ 99 }, "PRR_99", root() + "#pullrequestreview-99", actor(), Binding.Target.Semantic.ExpectedHead, State->LeftoverSummary, State->LeftoverSubmitted ? application::staged_review_state::commented : application::staged_review_state::pending };
			}
			auto leftover_comments() const -> std::vector<application::staged_review_comment>
			{
				auto result = std::vector<application::staged_review_comment>{ };
				for (std::size_t i = 0U; i < State->LeftoverComments.size(); ++i) {
					const auto id   = std::uint64_t{ 9901U } + i;
					const auto line = static_cast<std::uint32_t>(i);
					result.push_back({ id, "PRRC_" + std::to_string(id), root() + "#discussion_r" + std::to_string(id), actor(), application::review_database_id{ 99 }, core::tour_code_destination{ .Commit = Binding.Target.Semantic.ExpectedHead, .Path = "review.cpp", .Side = core::diff_side::right, .FirstLine = line, .LastLine = line }, State->LeftoverComments[i], false });
				}
				return result;
			}
			/// [[BPR-1552]]. The head \p aReview was submitted at; the bound head
			/// for a review this server does not hold.
			auto written_head(const application::review_database_id aReview) const -> core::git_commit_oid
			{
				if (State->StagedReview && State->StagedReview->Id == aReview) {
					return State->StagedReview->Commit;
				}
				const auto review = std::ranges::find(State->PreviousReviews, aReview, &application::staged_review_entity::Id);
				return review == State->PreviousReviews.end() ? Binding.Target.Semantic.ExpectedHead : review->Commit;
			}
			/// [[BPR-1367]]. As GitHub answers: a review's own comment list
			/// (`aLines` false) carries no `line`, `side`, `start_line`,
			/// `start_side` or `subject_type`, pending or submitted; only the
			/// pull request's collection does (probed on MikeMarcin/BPR-Test#45).
			auto comments_json(const std::vector<application::staged_review_comment>& aComments, const bool aLines = false) const -> std::string
			{
				std::string result = "[";
				for (auto i = aComments.rbegin(); i != aComments.rend(); ++i) {
					const auto& c = *i;
					if (result.size() > 1) {
						result += ",";
					}
					result += "{\"id\":" + std::to_string(c.Id) + ",\"node_id\":" + json_text(c.NodeId) + ",\"html_url\":" + json_text(c.WebUrl) + ",\"user\":" + user_json() + ",\"body\":" + json_text(c.Body);
					if (c.Source) {
						const auto& source = *c.Source;
						const auto  side   = source.Side == core::diff_side::left ? "LEFT" : "RIGHT";
						const auto  pushed = State->PushedComments.find(c.Id);
						const auto  stale  = aLines && pushed != State->PushedComments.end() && pushed->second.Outdated;
						const auto  shift  = aLines && pushed != State->PushedComments.end() && !stale ? std::int64_t{ pushed->second.Shift } : std::int64_t{ 0 };
						result += ",\"pull_request_url\":" + json_text(api() + pull()) + ",\"pull_request_review_id\":" + std::to_string(c.Review.value()) + ",\"commit_id\":" + json_text(std::string{ core::canonical_hex(stale ? written_head(c.Review) : Binding.Target.Semantic.ExpectedHead).view() }) + ",\"path\":" + json_text(source.Path);
						if (aLines && (c.Review.value() == 901 || std::ranges::find(State->FileSubjectCommentIds, c.Id) != State->FileSubjectCommentIds.end())) {
							result += ",\"subject_type\":\"file\",\"line\":null,\"side\":null";
						} else if (aLines) {
							// [[BPR-2676]]. Outdated, GitHub nulls the lines and keeps the sides.
							result += ",\"subject_type\":\"line\",\"side\":" + json_text(side) + ",\"line\":" + (stale ? std::string{ "null" } : std::to_string(static_cast<std::int64_t>(source.LastLine) + 1 + shift));
							if (source.FirstLine != source.LastLine) {
								result += ",\"start_line\":" + (stale ? std::string{ "null" } : std::to_string(static_cast<std::int64_t>(source.FirstLine) + 1 + shift)) + ",\"start_side\":" + json_text(side);
							}
							// [[BPR-1552]]. As GitHub answers after a push: `commit_id`
							// follows the head, and where the comment was written
							// stays on `original_commit_id`, the head its review was
							// submitted at, and `original_line` (BPR-1538 matches it).
							result += ",\"original_commit_id\":" + json_text(std::string{ core::canonical_hex(written_head(c.Review)).view() }) + ",\"original_line\":" + std::to_string(std::uint64_t{ source.LastLine } + 1);
							if (source.FirstLine != source.LastLine) {
								result += ",\"original_start_line\":" + std::to_string(std::uint64_t{ source.FirstLine } + 1);
							}
						}
					} else {
						result += ",\"issue_url\":" + json_text(api() + repository() + "/issues/" + std::to_string(Binding.Target.Number.value()));
					}
					if (c.Reply) {
						result += ",\"in_reply_to_id\":601";
					}
					result += "}";
				}
				return result + "]";
			}
			/// [[BPR-2457]]. The pending-review route of a review carrying a
			/// file comment, as GitHub.com answers it (BPR-Test #124): the
			/// pending review, a file thread added to it by GraphQL, its
			/// submit with the verdict, and its deletion. None for any other
			/// write. Called with the state locked, after the witness.
			auto pending_review_write(const wire::review_mutation_wire_request& aWire, const QJsonObject& aObject, const std::string& aBody) -> std::optional<wire::github_mutation_wire_completion>
			{
				using operation     = wire::review_mutation_operation;
				const auto  success = [](std::string aAnswer) { return wire::github_mutation_wire_completion{ wire::github_mutation_wire_success{ .Response = { .Status = 200, .Body = std::move(aAnswer) } } }; };
				const auto  refusal = [](std::string aAnswer) { return wire::github_mutation_wire_completion{ wire::github_mutation_wire_success{ .Response = { .Status = 422, .Body = std::move(aAnswer) } } }; };
				const auto& t       = Binding.Target;
				const auto  pending = State->SubmissionPending ? pull() + "/reviews/" + std::to_string(State->SubmissionPending->Id.value()) : std::string{ };
				const auto  lineOf  = [this](const QJsonObject& aComment, const std::uint64_t aReview) {
					const auto left  = aComment["side"] == "LEFT";
					const auto last  = static_cast<std::uint32_t>(aComment["line"].toInt() - 1);
					const auto first = aComment.contains("start_line") ? static_cast<std::uint32_t>(aComment["start_line"].toInt() - 1) : last;
					return application::staged_review_comment{ 0U, { }, { }, actor(), application::review_database_id{ aReview }, core::tour_code_destination{ .Commit = left ? application::comparison_base(Binding.Target) : Binding.Target.Semantic.ExpectedHead, .Path = aComment["path"].toString().toStdString(), .Side = left ? core::diff_side::left : core::diff_side::right, .FirstLine = first, .LastLine = last }, aComment["body"].toString().toStdString(), false };
				};
				switch (aWire.Operation) {
				case operation::create_pending_review: {
					State->PendingReviewPosts.push_back(aWire.Body);
					if (std::exchange(State->RefuseNextReviewAsAnswer, false)) {
						return refusal(R"({"message":"Unprocessable Entity","errors":["Line could not be resolved"],"documentation_url":"https://docs.github.com/rest/pulls/reviews#create-a-review-for-a-pull-request","status":"422"})");
					}
					if (State->SubmissionPending) {
						return refusal(R"({"message":"Unprocessable Entity","errors":["User can only have one pending review per pull request"],"status":"422"})");
					}
					const auto id            = 1801U + State->PendingReviewPosts.size();
					State->SubmissionPending = application::staged_review_entity{ application::review_database_id{ id }, "PRR_" + std::to_string(id), root() + "#pullrequestreview-" + std::to_string(id), actor(), t.Semantic.ExpectedHead, aBody, application::staged_review_state::pending };
					State->SubmissionPendingComments.clear();
					for (const auto& entry : aObject["comments"].toArray()) {
						State->SubmissionPendingComments.push_back(lineOf(entry.toObject(), id));
					}
					State->SubmissionPendingLines = State->SubmissionPendingComments.size();
					return success(review_json(*State->SubmissionPending));
				}
				case operation::add_review_file_thread: {
					State->FileThreadPosts.push_back(aWire.Body);
					const auto variables = aObject["variables"].toObject();
					if (State->RefuseFileThreads) {
						return success(R"({"errors":[{"message":"InputObject 'AddPullRequestReviewThreadInput' doesn't accept argument 'subjectType'"}]})");
					}
					if (!State->SubmissionPending || variables["review"].toString().toStdString() != State->SubmissionPending->NodeId) {
						return success(R"({"data":{"addPullRequestReviewThread":{"thread":null}}})");
					}
					const auto path   = variables["path"].toString().toStdString();
					const auto words  = variables["body"].toString().toStdString();
					auto       thread = application::staged_review_comment{ 0U, { }, { }, actor(), State->SubmissionPending->Id, core::tour_code_destination{ .Commit = t.Semantic.ExpectedHead, .Path = path }, words, false };
					State->SubmissionPendingComments.push_back(std::move(thread));
					const auto bound = "{\"id\":" + json_text(t.PullRequestNodeId) + ",\"databaseId\":" + std::to_string(t.PullRequestDatabaseId) + ",\"number\":" + std::to_string(t.Number.value()) + ",\"repository\":{\"id\":" + json_text(t.RepositoryNodeId)
						+ ",\"databaseId\":" + std::to_string(t.RepositoryDatabaseId) + ",\"nameWithOwner\":" + json_text(t.Repository.Owner + "/" + t.Repository.Name) + "}}";
					return success("{\"data\":{\"addPullRequestReviewThread\":{\"thread\":{\"id\":\"PRRT_file_" + std::to_string(State->FileThreadPosts.size()) + "\",\"subjectType\":\"FILE\",\"path\":" + json_text(path) + ",\"pullRequest\":" + bound
								   + ",\"comments\":{\"nodes\":[{\"body\":" + json_text(words) + "}]}}}}}");
				}
				case operation::submit_pending_review: {
					if (!State->SubmissionPending || aWire.Path != pending + "/events") {
						return wire::github_mutation_wire_completion{ not_found() };
					}
					if (std::exchange(State->RefuseNextReviewAsOwn, false)) {
						return refusal(R"({"message":"Unprocessable Entity","errors":["Review Can not approve your own pull request"],"status":"422"})");
					}
					const auto event = aObject["event"].toString();
					auto       state = application::staged_review_state::commented;
					if (event == QStringLiteral("APPROVE")) {
						state = application::staged_review_state::approved;
					} else if (event == QStringLiteral("REQUEST_CHANGES")) {
						state = application::staged_review_state::changes_requested;
					}
					auto review  = *std::exchange(State->SubmissionPending, std::nullopt);
					review.State = state;
					review.Body  = aBody;
					// The line comments came with the pending review; every
					// comment after them is a file thread.
					auto comments = std::exchange(State->SubmissionPendingComments, { });
					for (std::size_t index = 0U; index < comments.size(); ++index) {
						auto&      comment = comments[index];
						const auto cid     = 901U + State->PreviousComments.size();
						comment.Id         = cid;
						comment.NodeId     = "PRRC_" + std::to_string(cid);
						comment.WebUrl     = root() + "#discussion_r" + std::to_string(cid);
						if (index >= State->SubmissionPendingLines) {
							State->FileSubjectCommentIds.push_back(cid);
						}
						State->PreviousComments.push_back(std::move(comment));
					}
					State->PreviousReviews.push_back(review);
					++State->PendingSubmits;
					if (std::exchange(State->LoseNextPendingSubmit, false)) {
						return wire::github_mutation_wire_completion{ wire::github_mutation_wire_error{ .Failure = application::review_mutation_failure::unavailable, .Transmission = wire::github_mutation_transmission::indeterminate } };
					}
					return success(review_json(review));
				}
				case operation::discard_pending_review: {
					if (!State->SubmissionPending || aWire.Path != pending) {
						return wire::github_mutation_wire_completion{ not_found() };
					}
					const auto deleted = review_json(*State->SubmissionPending);
					State->SubmissionPending.reset();
					State->SubmissionPendingComments.clear();
					++State->PendingDiscards;
					return success(deleted);
				}
				default:
					return std::nullopt;
				}
			}
			auto perform_review_mutation(const wire::github_mutation_wire_request& aRequest, std::stop_token aStop, wire::github_mutation_transmission_witness aWitness) -> wire::github_mutation_wire_completion override
			{
				std::unique_lock lock{ State->Mutex };
				const auto&      w         = aRequest.Wire;
				const auto       success   = [](std::string aBody) { return wire::github_mutation_wire_success{ .Response = { .Status = 200, .Body = std::move(aBody) } }; };
				const auto       issuePath = repository() + "/issues/" + std::to_string(Binding.Target.Number.value()) + "/comments";
				if (w.Method == wire::http_method::get) {
					if (w.Path == (Binding.Target.ServerContract == application::github_server_contract::github_com_2022_11_28 ? "/user" : "/api/v3/user")) {
						if (std::exchange(State->StagedHoldIdentity, false)) {
							++State->StagedHolds;
							State->StagedBlocked = true;
							State->StagedWait.wait(lock, aStop, [&] { return !State->StagedBlocked; });
							State->StagedBlocked = false;
						}
						return success(user_json());
					}
					if (w.Operation == wire::review_mutation_operation::observe_merge_base) {
						// [[BPR-1560]]. The fixture's base branch has not moved.
						const auto& t    = Binding.Target;
						const auto  head = std::string{ core::canonical_hex(t.Semantic.ExpectedHead).view() };
						return success("{\"url\":" + json_text("https://api.github.com/repos/" + t.Repository.Owner + "/" + t.Repository.Name + "/compare/" + t.BaseRef + "..." + head)
									   + ",\"base_commit\":{\"sha\":" + json_text(std::string{ core::canonical_hex(t.BaseOid).view() }) + "},\"merge_base_commit\":{\"sha\":"
									   + json_text(std::string{ core::canonical_hex(application::comparison_base(t)).view() }) + "}}");
					}
					if (w.Path == pull()) {
						const auto& t = Binding.Target;
						return success("{\"id\":" + std::to_string(t.PullRequestDatabaseId) + ",\"node_id\":" + json_text(t.PullRequestNodeId) + ",\"number\":" + std::to_string(t.Number.value()) + ",\"state\":\"open\",\"body\":" + json_text(State->StagedDescription.value_or(Description)) + ",\"head\":{\"sha\":" + json_text(std::string{ core::canonical_hex(t.Semantic.ExpectedHead).view() }) + ",\"ref\":" + json_text(t.HeadRef) + "},\"base\":{\"sha\":" + json_text(std::string{ core::canonical_hex(t.BaseOid).view() }) + ",\"ref\":" + json_text(t.BaseRef) + ",\"repo\":{\"id\":" + std::to_string(t.BaseRepositoryDatabaseId) + ",\"node_id\":" + json_text(t.RepositoryNodeId) + ",\"full_name\":" + json_text(t.Repository.Owner + "/" + t.Repository.Name) + "}}}");
					}
					// [[BPR-1345]]. The ordinary review list the submission
					// session reads before and after its POST.
					if (w.Path == pull() + "/reviews?per_page=100") {
						// [[BPR-1541]]. Held until released, or until the
						// operation is stopped.
						while (State->StallReviewReads && !aStop.stop_requested()) {
							State->ReadGate.wait_for(lock, std::chrono::milliseconds{ 20 });
						}
						if (State->HideReviewReads) {
							if (State->ReviewReadStatus != 0) {
								return wire::github_mutation_wire_success{ .Response = { .Status = State->ReviewReadStatus, .Body = "{}" } };
							}
							return wire::github_mutation_wire_error{ };
						}
						std::string all = "[";
						for (const auto& review : State->PreviousReviews) {
							if (all.size() > 1) {
								all += ",";
							}
							all += review_json(review);
						}
						// [[BPR-2457]]. GitHub lists a pending review to its author.
						if (State->SubmissionPending) {
							if (all.size() > 1) {
								all += ",";
							}
							all += review_json(*State->SubmissionPending);
						}
						return success(all + "]");
					}
					if (w.Path == pull() + "/reviews?per_page=100&page=1") {
						std::string all = "[";
						// [[BPR-2680]]. The account's own review, pending or,
						// once submitted here, as any earlier review.
						if (State->StagedConflict || State->LeftoverSubmitted) {
							all += review_json(leftover());
						}
						for (const auto& review : State->PreviousReviews) {
							if (all.size() > 1) {
								all += ",";
							}
							all += review_json(review);
						}
						if (State->StagedReview) {
							if (all.size() > 1) {
								all += ",";
							}
							all += review_json(*State->StagedReview);
						}
						if (!State->FileComments.empty()) {
							const application::staged_review_entity standalone{ application::review_database_id{ 901 }, "PRR_901", root() + "#pullrequestreview-901", actor(), Binding.Target.Semantic.ExpectedHead, "", application::staged_review_state::commented };
							if (all.size() > 1) {
								all += ",";
							}
							all += review_json(standalone);
						}
						return success(all + "]");
					}
					if (State->StagedConflict || State->LeftoverSubmitted) {
						const auto r = pull() + "/reviews/99";
						if (w.Path == r) {
							return success(review_json(leftover()));
						}
						if (w.Path == r + "/comments?per_page=100&page=1") {
							return success(comments_json(leftover_comments()));
						}
					}
					if (State->StagedReview) {
						const auto r = pull() + "/reviews/" + std::to_string(State->StagedReview->Id.value());
						if (w.Path == r) {
							return success(review_json(*State->StagedReview));
						}
						if (w.Path == r + "/comments?per_page=100&page=1") {
							return success(comments_json(State->StagedComments));
						}
					}
					for (const auto& review : State->PreviousReviews) {
						const auto path = pull() + "/reviews/" + std::to_string(review.Id.value());
						if (w.Path == path) {
							return success(review_json(review));
						}
						if (w.Path == path + "/comments?per_page=100&page=1") {
							std::vector<application::staged_review_comment> comments;
							for (const auto& c : State->PreviousComments) {
								if (c.Review == review.Id) {
									comments.push_back(c);
								}
							}
							return success(comments_json(comments));
						}
					}
					if (w.Path == issuePath + "?per_page=100&page=1") {
						const auto fault = ++State->StagedBaselineReads == State->StagedFaultAtRead || State->StagedFaultAtRead == 0U;
						if (fault && State->StagedBaselineStatus != 0) {
							return wire::github_mutation_wire_success{ .Response = { .Status = State->StagedBaselineStatus, .Body = "{}" } };
						}
						if (fault && State->StagedMalformedBaseline) {
							return success("[not valid JSON]");
						}
						auto comments = State->CompatibilityComments;
						if (State->StagedLargeBaseline) {
							for (std::uint64_t index = 0; index < 96U; ++index) {
								const auto id = 9000U + index;
								comments.push_back({ .Id = id, .NodeId = "IC_baseline_" + std::to_string(id), .WebUrl = root() + "#issuecomment-" + std::to_string(id), .Actor = actor(), .Body = std::string(4000U, 'x') });
							}
						}
						return success(comments_json(comments));
					}
					if (pending_comment(w.Path)) {
						return not_found();
					}
					// [[BPR-1345]] [[BPR-1367]]. The pull request's collection, as
					// the submission session and the tour read it: every
					// submitted review's comments, each naming its review, with
					// lines, 100 to a page. It lists no comment of a pending
					// review, not even to its author.
					if (const auto collection = pull() + "/comments?per_page=100&page="; w.Path.starts_with(collection)) {
						std::vector<application::staged_review_comment> listed;
						const auto                                      submitted = [](const application::staged_review_entity& aReview) { return aReview.State != application::staged_review_state::pending; };
						for (const auto& review : State->PreviousReviews) {
							if (submitted(review)) {
								std::ranges::copy_if(State->PreviousComments, std::back_inserter(listed), [&review](const application::staged_review_comment& aComment) { return aComment.Review == review.Id; });
							}
						}
						if (State->StagedReview && submitted(*State->StagedReview)) {
							listed.insert(listed.end(), State->StagedComments.begin(), State->StagedComments.end());
						}
						listed.insert(listed.end(), State->FileComments.begin(), State->FileComments.end());
						if (State->LeftoverSubmitted) {
							const auto mine = leftover_comments();
							listed.insert(listed.end(), mine.begin(), mine.end());
						}
						const auto page  = static_cast<std::size_t>(std::stoul(w.Path.substr(collection.size())));
						const auto first = std::min(listed.size(), (page - 1U) * 100U);
						const auto last  = std::min(listed.size(), first + 100U);
						auto       slice = std::vector<application::staged_review_comment>(listed.begin() + static_cast<std::ptrdiff_t>(first), listed.begin() + static_cast<std::ptrdiff_t>(last));
						auto       reply = success(comments_json(slice, true));
						if (last < listed.size()) {
							reply.Response.Headers.push_back({ .Name = "Link", .Value = "<" + api() + collection + std::to_string(page + 1U) + ">; rel=\"next\"" });
						}
						return reply;
					}
					return wire::github_mutation_wire_error{ };
				}
				if (State->Boundary) {
					State->Boundary(State->StagedWrites, "prepared");
				}
				if (!aWitness || !aWitness()) {
					return wire::github_mutation_wire_error{ };
				}
				if (State->Boundary) {
					State->Boundary(State->StagedWrites, "witnessed");
				}
				if (w.Path == pull() && State->StagedRejectDescription) {
					return wire::github_mutation_wire_success{ .Response = { .Status = 403, .Body = "{}" } };
				}
				const auto  object = QJsonDocument::fromJson(QByteArray::fromStdString(w.Body)).object();
				const auto  body   = object["body"].toString().toStdString();
				std::string answer = "{}";
				// [[BPR-2680]]. The account's own leftover review, submitted as
				// a comment review with its own summary, or deleted.
				if (State->StagedConflict && (w.Path == pull() + "/reviews/99/events" || w.Path == pull() + "/reviews/99")) {
					const auto submit = w.Method == wire::http_method::post && w.Path.ends_with("/events");
					if (!submit && w.Method != wire::http_method::delete_) {
						return wire::github_mutation_wire_error{ };
					}
					if (std::exchange(State->RefuseLeftover, false)) {
						return wire::github_mutation_wire_success{ .Response = { .Status = 422, .Body = R"({"message":"Validation Failed","errors":["Could not comment pull request review."],"status":"422"})" } };
					}
					if (submit) {
						// GitHub refuses a review with no comment and no summary.
						if (object["event"] != "COMMENT" || object.size() != 2 || body != State->LeftoverSummary || (State->LeftoverComments.empty() && State->LeftoverSummary.empty())) {
							return wire::github_mutation_wire_success{ .Response = { .Status = 422, .Body = R"({"message":"Validation Failed","errors":["Could not comment for pull request review. You need to leave a comment indicating the requested changes."],"status":"422"})" } };
						}
						State->StagedConflict    = false;
						State->LeftoverSubmitted = true;
						++State->LeftoverSubmits;
						return success(review_json(leftover()));
					}
					// GitHub answers a deletion with the review as it was.
					auto deleted          = review_json(leftover());
					State->StagedConflict = false;
					++State->LeftoverDiscards;
					return success(std::move(deleted));
				}
				if (auto pending = pending_review_write(w, object, body)) {
					return std::move(*pending);
				}
				if (pending_comment(w.Path)) {
					// [[BPR-1368]]. GitHub answers a REST edit of a pending
					// review's comment 404 (MikeMarcin/BPR-Test#45).
					return not_found();
				}
				if (w.Method == wire::http_method::post && w.Path == pull() + "/reviews" && object.contains("event")) {
					// [[BPR-1345]]. An ordinary review that carries line comments:
					// created whole, its comments in it, or refused whole.
					State->ReviewPosts.push_back(w.Body);
					++State->Submissions;
					if (std::exchange(State->RefuseNextReview, false)) {
						return wire::github_mutation_wire_error{ .Failure = application::review_mutation_failure::unavailable, .Transmission = wire::github_mutation_transmission::indeterminate, .HttpStatus = 422U };
					}
					if (std::exchange(State->RefuseNextReviewAsAnswer, false)) {
						// GitHub's answer to a review with a comment on a line
						// outside the diff: its words, and no comment named.
						return wire::github_mutation_wire_success{ .Response = { .Status = 422, .Body = R"({"message":"Unprocessable Entity","errors":["Pull request review thread line must be part of the diff and Pull request review thread diff hunk can't be blank"],"documentation_url":"https://docs.github.com/rest/pulls/reviews#create-a-review-for-a-pull-request","status":"422"})" } };
					}
					if (std::exchange(State->RefuseNextReviewAsOwn, false)) {
						// GitHub's answer to its author's own approval (MikeMarcin/BPR-Test#43).
						return wire::github_mutation_wire_success{ .Response = { .Status = 422, .Body = R"({"message":"Unprocessable Entity","errors":["Review Can not approve your own pull request"],"documentation_url":"https://docs.github.com/rest/pulls/reviews#create-a-review-for-a-pull-request","status":"422"})" } };
					}
					if (std::exchange(State->DropNextReview, false)) {
						return wire::github_mutation_wire_error{ .Failure = application::review_mutation_failure::unavailable, .Transmission = wire::github_mutation_transmission::indeterminate };
					}
					const auto event = object["event"].toString();
					const auto id    = 801 + State->PreviousReviews.size();
					auto       state = application::staged_review_state::commented;
					if (event == QStringLiteral("APPROVE")) {
						state = application::staged_review_state::approved;
					} else if (event == QStringLiteral("REQUEST_CHANGES")) {
						state = application::staged_review_state::changes_requested;
					}
					State->PreviousReviews.push_back(application::staged_review_entity{ application::review_database_id{ id }, "PRR_" + std::to_string(id), root() + "#pullrequestreview-" + std::to_string(id), actor(), Binding.Target.Semantic.ExpectedHead, body, state });
					for (const auto& entry : object["comments"].toArray()) {
						const auto c     = entry.toObject();
						const auto cid   = 901 + State->PreviousComments.size();
						const auto left  = c["side"] == "LEFT";
						const auto last  = static_cast<std::uint32_t>(c["line"].toInt() - 1);
						const auto first = c.contains("start_line") ? static_cast<std::uint32_t>(c["start_line"].toInt() - 1) : last;
						State->PreviousComments.push_back({ static_cast<std::uint64_t>(cid), "PRRC_" + std::to_string(cid), root() + "#discussion_r" + std::to_string(cid), actor(), application::review_database_id{ id }, core::tour_code_destination{ .Commit = left ? application::comparison_base(Binding.Target) : Binding.Target.Semantic.ExpectedHead, .Path = c["path"].toString().toStdString(), .Side = left ? core::diff_side::left : core::diff_side::right, .FirstLine = first, .LastLine = last }, c["body"].toString().toStdString(), false });
					}
					if (std::exchange(State->LoseNextReview, false)) {
						State->HideReviewReads = true;
						return wire::github_mutation_wire_error{ .Failure = application::review_mutation_failure::unavailable, .Transmission = wire::github_mutation_transmission::indeterminate };
					}
					return success(review_json(State->PreviousReviews.back()));
				}
				if (w.Method == wire::http_method::post && w.Path == pull() + "/reviews" && !object.contains("event")) {
					if (State->StagedReview) {
						State->PreviousReviews.push_back(*State->StagedReview);
						State->PreviousComments.insert(State->PreviousComments.end(), State->StagedComments.begin(), State->StagedComments.end());
					}
					const auto id       = 501 + State->StagedCreates;
					State->StagedReview = application::staged_review_entity{ application::review_database_id{ id }, "PRR_" + std::to_string(id), root() + "#pullrequestreview-" + std::to_string(id), actor(), Binding.Target.Semantic.ExpectedHead, body, application::staged_review_state::pending };
					State->StagedComments.clear();
					for (const auto& entry : object["comments"].toArray()) {
						const auto c     = entry.toObject();
						const auto cid   = 601 + State->PreviousComments.size() + State->StagedComments.size();
						const auto left  = c["side"] == "LEFT";
						const auto last  = static_cast<std::uint32_t>(c["line"].toInt() - 1);
						const auto first = c.contains("start_line") ? static_cast<std::uint32_t>(c["start_line"].toInt() - 1) : last;
						State->StagedComments.push_back({ cid, "PRRC_" + std::to_string(cid), root() + "#discussion_r" + std::to_string(cid), actor(), application::review_database_id{ id }, core::tour_code_destination{ .Commit = left ? application::comparison_base(Binding.Target) : Binding.Target.Semantic.ExpectedHead, .Path = c["path"].toString().toStdString(), .Side = left ? core::diff_side::left : core::diff_side::right, .FirstLine = first, .LastLine = last }, c["body"].toString().toStdString(), false });
					}
					++State->StagedCreates;
				} else if (w.Method == wire::http_method::post && State->StagedReview && w.Path == pull() + "/reviews/" + std::to_string(State->StagedReview->Id.value()) + "/events" && object["event"] == "COMMENT") {
					State->StagedReview->Body  = body;
					State->StagedReview->State = application::staged_review_state::commented;
					++State->StagedSubmits;
				} else if (w.Method == wire::http_method::put) {
					bool found = false;
					if (State->StagedReview && w.Path == pull() + "/reviews/" + std::to_string(State->StagedReview->Id.value())) {
						State->StagedReview->Body = body;
						found                     = true;
					}
					for (auto& review : State->PreviousReviews) {
						if (w.Path == pull() + "/reviews/" + std::to_string(review.Id.value())) {
							review.Body = body;
							found       = true;
						}
					}
					if (!found) {
						return wire::github_mutation_wire_error{ };
					}
				} else if (w.Method == wire::http_method::post && w.Path == pull() + "/comments") {
					if (!State->StagedFileQualified || object.size() != 4 || object["subject_type"] != "file" || object["path"] != "secondary.cpp" || object["commit_id"].toString().toStdString() != core::canonical_hex(Binding.Target.Semantic.ExpectedHead).view()) {
						return wire::github_mutation_wire_error{ };
					}
					const auto id = 801 + State->FileComments.size();
					State->FileComments.push_back({ id, "FILE_" + std::to_string(id), root() + "#discussion_r" + std::to_string(id), actor(), application::review_database_id{ 901 }, core::tour_code_destination{ .Commit = Binding.Target.Semantic.ExpectedHead, .Path = "secondary.cpp" }, body, false });
				} else if (w.Method == wire::http_method::post && w.Path == issuePath) {
					const auto id = 701 + State->CompatibilityComments.size();
					State->CompatibilityComments.push_back({ id, "IC_" + std::to_string(id), root() + "#issuecomment-" + std::to_string(id), actor(), { }, { }, body, false });
				} else if (w.Method == wire::http_method::post && w.Path == graphql()) {
					// [[BPR-1368]]. The fixed mutation that edits a review
					// comment by its node ID, pending or submitted.
					const auto variables = object["variables"].toObject();
					const auto node      = variables["comment"].toString().toStdString();
					if (!object["query"].toString().startsWith(QStringLiteral("mutation UpdateReviewComment(")) || object.size() != 2 || variables.size() != 2) {
						return wire::github_mutation_wire_error{ };
					}
					application::staged_review_comment* edited = nullptr;
					for (auto* comments : { &State->StagedComments, &State->PreviousComments }) {
						for (auto& c : *comments) {
							if (c.NodeId == node) {
								edited = &c;
							}
						}
					}
					if (edited == nullptr) {
						return wire::github_mutation_wire_error{ };
					}
					edited->Body = variables["body"].toString().toStdString();
					answer       = edit_json(*edited);
				} else if (w.Method == wire::http_method::patch && w.Path == pull()) {
					State->StagedDescription = body;
				} else if (w.Method == wire::http_method::patch) {
					bool found = false;
					for (auto& c : State->StagedComments) {
						if (w.Path == repository() + "/pulls/comments/" + std::to_string(c.Id)) {
							c.Body = body;
							found  = true;
						}
					}
					for (auto& c : State->PreviousComments) {
						if (w.Path == repository() + "/pulls/comments/" + std::to_string(c.Id)) {
							c.Body = body;
							found  = true;
						}
					}
					for (auto& c : State->FileComments) {
						if (w.Path == repository() + "/pulls/comments/" + std::to_string(c.Id)) {
							c.Body = body;
							found  = true;
						}
					}
					for (auto& c : State->CompatibilityComments) {
						if (w.Path == repository() + "/issues/comments/" + std::to_string(c.Id)) {
							c.Body = body;
							found  = true;
						}
					}
					if (!found) {
						return wire::github_mutation_wire_error{ };
					}
				} else {
					return wire::github_mutation_wire_error{ };
				}
				State->StagedWritePaths.push_back(w.Path);
				++State->StagedWrites;
				if (State->Boundary) {
					State->Boundary(State->StagedWrites - 1, "applied");
				}
				if (State->StagedBlockNext) {
					State->StagedBlockNext = false;
					++State->StagedHolds;
					State->StagedBlocked = true;
					State->StagedWait.wait(lock, aStop, [&] { return !State->StagedBlocked; });
					State->StagedBlocked = false;
				}
				return success(answer);
			}
		};
		class staged_fixture_provider final : public application::review_submission_port
		{
		public:
			staged_fixture_wire             Wire;
			wire::review_submission_session Session;
			staged_fixture_provider(std::shared_ptr<review_submission_fixture_state> aState, std::unique_ptr<application::review_submission_recovery_port> aStore, application::review_submission_live_binding aBinding, std::string aDescription, std::shared_ptr<application::diagnostic_log_port> aLog, application::review_mutation_transport aLease)
				: Wire{ std::move(aState), aBinding, std::move(aDescription) }
				, Session{ Wire, { .CredentialContext = { .Request = core::request_id{ 1 }, .ApplicationSession = core::application_session_id{ 1 }, .Authority = { .Profile = core::host_profile_id{ 1 }, .ProfileRevision = application::github_profile_revision{ 1 }, .Host = aBinding.Target.Semantic.Host, .Hostname = aBinding.Target.Hostname, .Account = aBinding.ActingIdentity.Account, .ServerContract = aBinding.Target.ServerContract }, .IdentityGeneration = core::github_identity_generation{ 1 } }, .Target = aBinding.Target, .ActingIdentity = aBinding.ActingIdentity }, aLease ? std::move(aLease) : std::make_shared<staged_fixture_lease>(), std::move(aStore), std::move(aLog) }
			{ }
			auto tour_destinations(const core::review_tour& aTour, std::stop_token aStop) -> application::tour_destination_observations override
			{
				if (aStop.stop_requested()) {
					return std::unexpected(application::review_mutation_failure::cancelled);
				}
				const auto lock = std::scoped_lock{ Wire.State->Mutex };
				if (aTour.Owner.Host != Wire.Binding.Target.Semantic.Host || aTour.Owner.Account != Wire.Binding.ActingIdentity.Account || aTour.Owner.Repository != Wire.Binding.Target.Semantic.Repository || aTour.Owner.PullRequest != Wire.Binding.Target.Semantic.PullRequest || aTour.ObservedHead.value_or(aTour.Head) != Wire.Binding.Target.Semantic.ExpectedHead) {
					return std::unexpected(application::review_mutation_failure::target_moved);
				}
				application::tour_destination_facts facts{ aTour.Owner, aTour.Id, aTour.Revision, aTour.ObservedHead.value_or(aTour.Head), { } };
				for (const auto& stop : aTour.Stops) {
					const auto source = core::publication_source(stop);
					if (!source) {
						continue;
					}
					auto observed = core::publication_observation(*source, facts.Head, aTour.Base, stop.Body, false, Wire.State->StagedQualified);
					if (Wire.State->StagedFileQualified && source->Commit == facts.Head && source->Side == core::diff_side::right && source->Path == "secondary.cpp" && source->FirstLine == 1 && source->LastLine == 1) {
						observed.PendingOffHunkBatch = core::tour_operation_support::unsupported;
						observed.PendingFileThread   = core::tour_operation_support::unsupported;
						observed.StandaloneFile      = core::tour_operation_support::supported;
					}
					facts.Observations.push_back(observed);
				}
				return facts;
			}
			auto pending(std::stop_token) -> application::review_submission_discovery override { return std::vector<application::review_submission_request>{ }; }
			auto submit_and_reconcile(const application::review_submission_request& aRequest, std::stop_token) -> application::review_submission_result override { return { .Request = aRequest }; }
			auto reconcile(const application::review_submission_request& aRequest, std::stop_token) -> application::review_submission_result override { return { .Request = aRequest }; }
			auto save_conversation_reply(const application::staged_review_plan& aPlan) -> application::staged_publication_result override { return Session.save_conversation_reply(aPlan); }
			auto conversation_replies() -> std::expected<std::vector<application::staged_review_plan>, application::review_mutation_failure> override { return Session.conversation_replies(); }
			auto pending_tours(std::stop_token aStop) -> std::expected<std::vector<application::staged_review_plan>, application::review_mutation_failure> override { return Session.pending_tours(aStop); }
			auto publish_tour(const application::staged_review_plan& aPlan, std::stop_token aStop, application::staged_child_authorizer aUthorize) -> application::staged_publication_result override { return Session.publish_tour(aPlan, aStop, std::move(aUthorize)); }
			auto reconcile_tour(const application::staged_review_plan& aPlan, std::stop_token aStop) -> application::staged_publication_result override { return Session.reconcile_tour(aPlan, aStop); }
			auto settle_leftover_review(const application::staged_review_plan& aPlan, const application::staged_leftover_review& aReview, const core::leftover_review_choice aChoice, std::stop_token aStop, std::function<bool()> aUthorize) -> application::staged_leftover_result override { return Session.settle_leftover_review(aPlan, aReview, aChoice, aStop, std::move(aUthorize)); }
		};
	}
	auto make_staged_review_fixture_provider(std::shared_ptr<review_submission_fixture_state> aState, std::unique_ptr<application::review_submission_recovery_port> aStore, application::review_submission_live_binding aBinding, std::string aDescription, std::shared_ptr<application::diagnostic_log_port> aLog, application::review_mutation_transport aLease) -> std::unique_ptr<application::review_submission_port> { return std::make_unique<staged_fixture_provider>(std::move(aState), std::move(aStore), std::move(aBinding), std::move(aDescription), std::move(aLog), std::move(aLease)); }
	namespace {
		/// [[BPR-1345]]. The ordinary provider's store, lent to the session.
		class borrowed_recovery final : public application::review_submission_recovery_port
		{
		public:
			explicit borrowed_recovery(application::review_submission_recovery_port& aStore)
				: Store{ aStore }
			{ }
			auto pending() -> std::expected<std::vector<application::review_submission_recovery_record>, application::review_mutation_recovery_failure> override { return Store.pending(); }
			auto load(const std::string& aKey) -> std::expected<std::optional<application::review_submission_recovery_record>, application::review_mutation_recovery_failure> override { return Store.load(aKey); }
			auto admit(const application::review_submission_recovery_record& aRecord) -> std::expected<application::review_submission_recovery_admission, application::review_mutation_recovery_failure> override { return Store.admit(aRecord); }
			auto mark_possibly_transmitted(const std::string& aKey, const std::array<std::uint8_t, 32>& aFingerprint) -> std::expected<application::review_submission_recovery_record, application::review_mutation_recovery_failure> override { return Store.mark_possibly_transmitted(aKey, aFingerprint); }
			auto resolve(const std::string& aKey, const std::array<std::uint8_t, 32>& aFingerprint, const application::review_submission_receipt& aReceipt) -> std::expected<application::review_submission_recovery_record, application::review_mutation_recovery_failure> override { return Store.resolve(aKey, aFingerprint, aReceipt); }
			auto withdraw(const std::string& aKey, const std::array<std::uint8_t, 32>& aFingerprint) -> std::expected<void, application::review_mutation_recovery_failure> override { return Store.withdraw(aKey, aFingerprint); }
			/// [[BPR-1540]]. Why an attempt is still unknown, kept in the same store.
			auto note_unknown(const std::string& aKey, const std::array<std::uint8_t, 32>& aFingerprint, const core::review_submission_unknown_diagnosis& aDiagnosis) -> std::expected<void, application::review_mutation_recovery_failure> override { return Store.note_unknown(aKey, aFingerprint, aDiagnosis); }
			/// [[BPR-1715]]. What GitHub answered the POST, kept in the same store.
			auto note_post(const std::string& aKey, const std::array<std::uint8_t, 32>& aFingerprint, const core::review_submission_post_record& aPost) -> std::expected<void, application::review_mutation_recovery_failure> override { return Store.note_post(aKey, aFingerprint, aPost); }

		private:
			application::review_submission_recovery_port& Store;
		};
		class production_review final : public application::review_submission_port
		{
		public:
			production_review(std::shared_ptr<review_submission_fixture_state> aState, application::review_submission_recovery_port& aStore, const application::review_submission_live_binding& aBinding)
				: Wire{ std::move(aState), aBinding, std::string{ } }
				, Session{ Wire, { .CredentialContext = { .Request = core::request_id{ 1 }, .ApplicationSession = core::application_session_id{ 1 }, .Authority = { .Profile = core::host_profile_id{ 1 }, .ProfileRevision = application::github_profile_revision{ 1 }, .Host = aBinding.Target.Semantic.Host, .Hostname = aBinding.Target.Hostname, .Account = aBinding.ActingIdentity.Account, .ServerContract = aBinding.Target.ServerContract }, .IdentityGeneration = core::github_identity_generation{ 1 } }, .Target = aBinding.Target, .ActingIdentity = aBinding.ActingIdentity }, std::make_shared<staged_fixture_lease>(), std::make_unique<borrowed_recovery>(aStore) }
			{ }
			auto pending(std::stop_token aStop) -> application::review_submission_discovery override { return Session.pending(aStop); }
			auto submit_and_reconcile(const application::review_submission_request& aRequest, std::stop_token aStop) -> application::review_submission_result override { return Session.submit_and_reconcile(aRequest, aStop); }
			auto reconcile(const application::review_submission_request& aRequest, std::stop_token aStop) -> application::review_submission_result override { return Session.reconcile(aRequest, aStop); }
			auto admitted(const std::string& aKey, std::stop_token aStop) -> std::expected<std::optional<application::review_submission_request>, application::review_mutation_failure> override { return Session.admitted(aKey, aStop); }
			auto last_unknown(const std::string& aKey, std::stop_token aStop) -> std::optional<core::review_submission_unknown_diagnosis> override { return Session.last_unknown(aKey, aStop); }

		private:
			staged_fixture_wire             Wire;
			wire::review_submission_session Session;
		};
		auto make_production_review(std::shared_ptr<review_submission_fixture_state> aState, application::review_submission_recovery_port& aStore, application::review_submission_live_binding aBinding)
			-> std::unique_ptr<application::review_submission_port>
		{
			return std::make_unique<production_review>(std::move(aState), aStore, aBinding);
		}
	}
}
