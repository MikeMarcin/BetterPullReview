#include "github_babysat_read.hpp"

#include "github_http_helpers.hpp"
#include "github_json_preflight.hpp"
#include "github_notifications_read.hpp"
#include "github_paged_read.hpp"

#include <glaze/glaze.hpp>

#include <algorithm>
#include <map>
#include <optional>
#include <string>
#include <utility>

namespace bpr::adapters::github::detail {
	namespace {
		struct actor_json
		{
			std::string Typename;
			std::string Login;
			struct glaze
			{
				static constexpr auto value = glz::object("__typename", &actor_json::Typename, "login", &actor_json::Login);
			};
		};

		struct context_json
		{
			std::string                Typename;
			std::optional<std::string> Name;
			std::optional<std::string> Status;
			std::optional<std::string> Conclusion;
			std::optional<std::string> Context;
			std::optional<std::string> State;
			std::optional<bool>        IsRequired;
			struct glaze
			{
				static constexpr auto value = glz::object("__typename", &context_json::Typename, "name", &context_json::Name, "status", &context_json::Status,
														  "conclusion", &context_json::Conclusion, "context", &context_json::Context, "state", &context_json::State,
														  "isRequired", &context_json::IsRequired);
			};
		};

		struct contexts_json
		{
			std::vector<context_json> Nodes;
			struct glaze
			{
				static constexpr auto value = glz::object("nodes", &contexts_json::Nodes);
			};
		};

		struct rollup_json
		{
			contexts_json Contexts;
			struct glaze
			{
				static constexpr auto value = glz::object("contexts", &rollup_json::Contexts);
			};
		};

		struct commit_json
		{
			std::optional<std::string> Oid;
			std::optional<std::string> CommittedDate;
			std::optional<rollup_json> StatusCheckRollup;
			struct glaze
			{
				static constexpr auto value = glz::object("oid", &commit_json::Oid, "committedDate", &commit_json::CommittedDate, "statusCheckRollup", &commit_json::StatusCheckRollup);
			};
		};

		struct commit_node_json
		{
			commit_json Commit;
			struct glaze
			{
				static constexpr auto value = glz::object("commit", &commit_node_json::Commit);
			};
		};

		struct commits_json
		{
			std::vector<commit_node_json> Nodes;
			struct glaze
			{
				static constexpr auto value = glz::object("nodes", &commits_json::Nodes);
			};
		};

		struct base_ref_json
		{
			std::optional<commit_json> Target;
			struct glaze
			{
				static constexpr auto value = glz::object("target", &base_ref_json::Target);
			};
		};

		struct activity_json
		{
			std::string                Id;
			std::optional<std::string> State;
			std::optional<std::string> SubmittedAt;
			std::optional<std::string> CreatedAt;
			std::optional<actor_json>  Author;
			struct glaze
			{
				static constexpr auto value = glz::object("id", &activity_json::Id, "state", &activity_json::State, "submittedAt", &activity_json::SubmittedAt,
														  "createdAt", &activity_json::CreatedAt, "author", &activity_json::Author);
			};
		};

		struct activities_json
		{
			std::vector<activity_json> Nodes;
			struct glaze
			{
				static constexpr auto value = glz::object("nodes", &activities_json::Nodes);
			};
		};

		struct thread_json
		{
			bool            IsResolved = false;
			activities_json Comments;
			struct glaze
			{
				static constexpr auto value = glz::object("isResolved", &thread_json::IsResolved, "comments", &thread_json::Comments);
			};
		};

		struct threads_json
		{
			std::vector<thread_json> Nodes;
			struct glaze
			{
				static constexpr auto value = glz::object("nodes", &threads_json::Nodes);
			};
		};

		struct reviewer_json
		{
			std::string                Typename;
			std::optional<std::string> Login;
			std::optional<std::string> Slug;
			struct glaze
			{
				static constexpr auto value = glz::object("__typename", &reviewer_json::Typename, "login", &reviewer_json::Login, "slug", &reviewer_json::Slug);
			};
		};

		struct review_request_json
		{
			std::optional<reviewer_json> RequestedReviewer;
			struct glaze
			{
				static constexpr auto value = glz::object("requestedReviewer", &review_request_json::RequestedReviewer);
			};
		};

		struct review_requests_json
		{
			std::vector<review_request_json> Nodes;
			struct glaze
			{
				static constexpr auto value = glz::object("nodes", &review_requests_json::Nodes);
			};
		};

		struct auto_merge_json
		{
			std::optional<std::string> EnabledAt;
			struct glaze
			{
				static constexpr auto value = glz::object("enabledAt", &auto_merge_json::EnabledAt);
			};
		};

		struct pull_request_json
		{
			std::uint32_t                  Number = 0U;
			std::string                    State;
			std::string                    HeadRefOid;
			std::string                    BaseRefName;
			std::optional<std::string>     MergeStateStatus;
			std::optional<std::string>     ReviewDecision;
			std::optional<auto_merge_json> AutoMergeRequest;
			commits_json                   Commits;
			std::optional<base_ref_json>   BaseRef;
			activities_json                Reviews;
			activities_json                Comments;
			threads_json                   ReviewThreads;
			review_requests_json           ReviewRequests;
			struct glaze
			{
				static constexpr auto value = glz::object("number", &pull_request_json::Number, "state", &pull_request_json::State, "headRefOid", &pull_request_json::HeadRefOid,
														  "baseRefName", &pull_request_json::BaseRefName, "mergeStateStatus", &pull_request_json::MergeStateStatus,
														  "reviewDecision", &pull_request_json::ReviewDecision, "autoMergeRequest", &pull_request_json::AutoMergeRequest,
														  "commits", &pull_request_json::Commits, "baseRef", &pull_request_json::BaseRef, "reviews", &pull_request_json::Reviews,
														  "comments", &pull_request_json::Comments, "reviewThreads", &pull_request_json::ReviewThreads,
														  "reviewRequests", &pull_request_json::ReviewRequests);
			};
		};

		struct repository_json
		{
			std::optional<pull_request_json> PullRequest;
			struct glaze
			{
				static constexpr auto value = glz::object("pullRequest", &repository_json::PullRequest);
			};
		};

		struct error_extensions_json
		{
			std::optional<std::string> Code;
			struct glaze
			{
				static constexpr auto value = glz::object("code", &error_extensions_json::Code);
			};
		};

		struct error_json
		{
			std::optional<std::string>           Type;
			std::optional<error_extensions_json> Extensions;
			struct glaze
			{
				static constexpr auto value = glz::object("type", &error_json::Type, "extensions", &error_json::Extensions);
			};
		};

		struct response_json
		{
			std::optional<std::map<std::string, std::optional<repository_json>>> Data;
			std::optional<std::vector<error_json>>                               Errors;
			struct glaze
			{
				static constexpr auto value = glz::object("data", &response_json::Data, "errors", &response_json::Errors);
			};
		};

		struct babysat_json_options : glz::opts
		{
			// Glaze discovers these overrides by their exact library-defined names.
			// NOLINTNEXTLINE(readability-identifier-naming)
			bool validate_skipped = true;
			// NOLINTNEXTLINE(readability-identifier-naming)
			bool validate_trailing_whitespace = true;

			constexpr babysat_json_options()
			{
				error_on_unknown_keys = false;
				error_on_missing_keys = false;
				partial_read          = false;
			}
		};

		using conclusion = core::babysat_check_conclusion;

		[[nodiscard]] auto conclusion_of(const context_json& aContext) -> std::optional<conclusion>
		{
			if (aContext.Typename == "CheckRun") {
				const auto status = aContext.Status.value_or("");
				if (status == "IN_PROGRESS") {
					return conclusion::running;
				}
				if (status != "COMPLETED") {
					return conclusion::pending;
				}
				const auto value = aContext.Conclusion.value_or("");
				if (value == "SUCCESS") {
					return conclusion::passed;
				}
				if (value == "NEUTRAL" || value == "SKIPPED") {
					return conclusion::skipped;
				}
				if (value == "TIMED_OUT" || value == "CANCELLED" || value == "STALE") {
					return conclusion::did_not_finish;
				}
				return conclusion::failed;
			}
			if (aContext.Typename == "StatusContext") {
				const auto state = aContext.State.value_or("");
				if (state == "SUCCESS") {
					return conclusion::passed;
				}
				if (state == "FAILURE") {
					return conclusion::failed;
				}
				if (state == "ERROR") {
					return conclusion::did_not_finish;
				}
				return conclusion::pending;
			}
			return std::nullopt;
		}

		[[nodiscard]] auto name_of(const context_json& aContext) -> std::string
		{
			return aContext.Typename == "CheckRun" ? aContext.Name.value_or("") : aContext.Context.value_or("");
		}

		[[nodiscard]] auto merge_of(const std::optional<std::string>& aValue) -> core::queue_merge_state
		{
			using state      = core::queue_merge_state;
			const auto value = aValue.value_or("");
			return value == "CLEAN"    ? state::clean
				: value == "BLOCKED"   ? state::blocked
				: value == "BEHIND"    ? state::behind
				: value == "DIRTY"     ? state::conflicts
				: value == "DRAFT"     ? state::draft
				: value == "HAS_HOOKS" ? state::hooks
				: value == "UNSTABLE"  ? state::unstable
									   : state::unknown;
		}

		[[nodiscard]] auto decision_of(const std::optional<std::string>& aValue) -> std::optional<core::queue_review_decision>
		{
			using decision = core::queue_review_decision;
			if (!aValue) {
				return decision::none;
			}
			if (*aValue == "APPROVED") {
				return decision::approved;
			}
			if (*aValue == "CHANGES_REQUESTED") {
				return decision::changes_requested;
			}
			if (*aValue == "REVIEW_REQUIRED") {
				return decision::review_required;
			}
			return std::nullopt;
		}

		[[nodiscard]] auto same_login(const std::string_view aLeft, const std::string_view aRight) -> bool
		{
			return !aLeft.empty() && aLeft.size() == aRight.size() && std::ranges::equal(aLeft, aRight, [](const unsigned char aA, const unsigned char aB) {
				return std::tolower(aA) == std::tolower(aB);
			});
		}

		[[nodiscard]] auto activity_of(const activity_json& aNode, const core::babysat_activity_kind aKind, const std::optional<std::string>& aAt, const std::string_view aViewer)
			-> std::optional<core::babysat_activity>
		{
			const auto at = aAt ? notification_timestamp(*aAt) : std::nullopt;
			if (aNode.Id.empty() || aNode.Id.size() > 128U || !at) {
				return std::nullopt;
			}
			const auto login = aNode.Author ? aNode.Author->Login : std::string{ };
			return core::babysat_activity{
				.Id    = aNode.Id,
				.Login = login,
				.Kind  = aKind,
				.Mine  = same_login(login, aViewer),
				.Bot   = aNode.Author && aNode.Author->Typename == "Bot",
				.At    = *at,
			};
		}

		[[nodiscard]] auto read_of(const pull_request_json& aPull, const std::string_view aViewer) -> core::babysat_read
		{
			auto read      = core::babysat_read{ };
			read.State     = aPull.State == "MERGED" ? core::babysat_pull_request_state::merged
				: aPull.State == "CLOSED"            ? core::babysat_pull_request_state::closed
													 : core::babysat_pull_request_state::open;
			read.Head      = aPull.HeadRefOid;
			read.Base      = aPull.BaseRefName;
			read.Merge     = merge_of(aPull.MergeStateStatus);
			read.Decision  = decision_of(aPull.ReviewDecision);
			read.AutoMerge = aPull.AutoMergeRequest.has_value();
			// The base branch head's checks, by name; none when not read.
			auto onBase = std::map<std::string, conclusion>{ };
			if (aPull.BaseRef && aPull.BaseRef->Target && aPull.BaseRef->Target->StatusCheckRollup) {
				for (const auto& context : aPull.BaseRef->Target->StatusCheckRollup->Contexts.Nodes) {
					if (const auto value = conclusion_of(context); value && onBase.size() < core::maximum_babysat_read_items) {
						onBase.emplace(name_of(context), *value);
					}
				}
			}
			if (!aPull.Commits.Nodes.empty()) {
				const auto& commit = aPull.Commits.Nodes.back().Commit;
				if (commit.CommittedDate) {
					read.HeadPushedAt = notification_timestamp(*commit.CommittedDate);
				}
				if (commit.StatusCheckRollup) {
					for (const auto& context : commit.StatusCheckRollup->Contexts.Nodes) {
						const auto value = conclusion_of(context);
						auto       name  = name_of(context);
						if (!value || name.empty() || read.Checks.size() >= core::maximum_babysat_read_items) {
							continue;
						}
						const auto base = onBase.find(name);
						read.Checks.push_back({
							.Name       = std::move(name),
							.Required   = context.IsRequired,
							.Conclusion = *value,
							.OnBase     = base == onBase.end() ? std::nullopt : std::optional<conclusion>{ base->second },
						});
					}
				}
			}
			for (const auto& review : aPull.Reviews.Nodes) {
				const auto state = review.State.value_or("");
				const auto kind  = state == "APPROVED" ? core::babysat_activity_kind::approval
					: state == "CHANGES_REQUESTED"     ? core::babysat_activity_kind::changes_requested
					: state == "DISMISSED"             ? core::babysat_activity_kind::dismissal
													   : core::babysat_activity_kind::review;
				if (state == "PENDING") {
					continue;
				}
				if (auto activity = activity_of(review, kind, review.SubmittedAt, aViewer)) {
					read.Activity.push_back(std::move(*activity));
				}
			}
			for (const auto& comment : aPull.Comments.Nodes) {
				if (auto activity = activity_of(comment, core::babysat_activity_kind::comment, comment.CreatedAt, aViewer)) {
					read.Activity.push_back(std::move(*activity));
				}
			}
			auto awaiting = std::uint32_t{ 0U };
			for (const auto& thread : aPull.ReviewThreads.Nodes) {
				for (const auto& comment : thread.Comments.Nodes) {
					if (auto activity = activity_of(comment, core::babysat_activity_kind::conversation_comment, comment.CreatedAt, aViewer)) {
						read.Activity.push_back(std::move(*activity));
					}
				}
				if (!thread.IsResolved && !thread.Comments.Nodes.empty()) {
					const auto& last = thread.Comments.Nodes.back();
					if (!last.Author || !same_login(last.Author->Login, aViewer)) {
						++awaiting;
					}
				}
			}
			read.AwaitingReply = awaiting;
			for (const auto& request : aPull.ReviewRequests.Nodes) {
				if (!request.RequestedReviewer) {
					continue;
				}
				const auto& reviewer = *request.RequestedReviewer;
				auto        name     = reviewer.Typename == "Team" ? reviewer.Slug.value_or("") : reviewer.Login.value_or("");
				if (!name.empty()) {
					read.AwaitedReviewers.push_back(std::move(name));
				}
			}
			return read;
		}
	} // namespace

	auto read_babysat_response(const wire_response& aResponse, const std::vector<core::pull_request_ref>& aPullRequests, const std::string_view aViewer) -> babysat_wire_read
	{
		auto  result    = babysat_wire_read{ };
		auto& answer    = result.Answer;
		answer.Requests = 1U;
		if (const auto metadata = parse_github_response_metadata(aResponse); metadata) {
			if (metadata->RateLimit) {
				answer.RateRemaining = static_cast<std::uint32_t>(std::min<std::uint64_t>(metadata->RateLimit->Remaining, UINT32_MAX));
				answer.RateReset     = static_cast<std::int64_t>(metadata->RateLimit->ResetUnixSeconds);
			}
			answer.RetryAfter = metadata->RetryAfterSeconds;
		}
		const auto limited = (aResponse.Status == 403 || aResponse.Status == 429)
			&& (aResponse.Status == 429 || answer.RetryAfter || answer.RateRemaining == 0U || github_error_body_is_secondary_rate_limit(aResponse.Body, 65536U));
		if (limited) {
			answer.Failure = core::babysat_read_failure::rate_limited;
			return result;
		}
		if (aResponse.Status == 401 || aResponse.Status == 404) {
			answer.Failure = core::babysat_read_failure::no_access;
			return result;
		}
		auto document = response_json{ };
		if (aResponse.Status != 200 || aResponse.Body.size() > maximum_babysat_body_bytes
			|| !json_preflight{ aResponse.Body, { .Depth = 16U, .Elements = 4'096U, .Values = 256U * 1024U } }.run()
			|| glz::read<babysat_json_options{ }>(document, aResponse.Body)) {
			answer.Failure = core::babysat_read_failure::unreachable;
			return result;
		}
		if (!document.Data) {
			// GitHub refused the query: an older server that does not know a
			// field it asks for is asked again without them.
			result.Refused = document.Errors && std::ranges::any_of(*document.Errors, [](const error_json& aError) {
								 const auto code = aError.Extensions && aError.Extensions->Code ? *aError.Extensions->Code : std::string{ };
								 return code == "undefinedField" || code == "argumentNotAccepted";
							 });
			answer.Failure = core::babysat_read_failure::unreachable;
			return result;
		}
		for (std::size_t index = 0U; index < aPullRequests.size(); ++index) {
			const auto& ref   = aPullRequests[index];
			auto        entry = application::babysat_read_result{ .Ref = ref, .Read = std::nullopt, .Failure = core::babysat_read_failure::no_access };
			const auto  alias = document.Data->find("b" + std::to_string(index));
			if (alias == document.Data->end()) {
				entry.Failure = core::babysat_read_failure::unreachable;
			} else if (alias->second && alias->second->PullRequest && alias->second->PullRequest->Number == static_cast<std::uint32_t>(ref.Number)
					   && !alias->second->PullRequest->HeadRefOid.empty()) {
				entry.Read = read_of(*alias->second->PullRequest, aViewer);
			}
			answer.Results.push_back(std::move(entry));
		}
		return result;
	}
} // namespace bpr::adapters::github::detail
