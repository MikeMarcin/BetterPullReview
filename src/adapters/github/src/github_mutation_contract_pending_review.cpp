/// \file
/// \brief [[BPR-2457]]. The pending-review route of a review that carries a
/// file comment: its closed requests and the answers they admit.
///
/// GitHub's REST review takes line comments only, and refuses a comment with
/// `subject_type: file` in it (422, BPR-Test #124). A pending review holds a
/// file thread added through GraphQL `addPullRequestReviewThread` with
/// `subjectType: FILE` beside its line comments, and is then submitted with
/// its verdict. Every write here is compiled from the validated review
/// submission alone: the pending review it writes to is the one GitHub
/// answered `create_pending` with, and the GraphQL document is fixed.

#include "bpr/core/review_file_comment.hpp"
#include "github_json_preflight.hpp"
#include "github_mutation_contract.hpp"
#include "github_mutation_contract_support.hpp"
#include "review_comment_permalink.hpp"

#include <glaze/json.hpp>

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <variant>
#include <vector>

namespace bpr::adapters::github::detail {
	namespace {
		using step = review_submission_step;

		/// The one GraphQL write of the route. The thread names its pull
		/// request, as a reply's comment does ([[BPR-0879]]): the review node
		/// is the one free identifier the write takes, and this selection is
		/// what says on the wire which pull request the thread reached.
		constexpr auto add_file_thread_document = std::string_view{
			"mutation AddFileThread($review:ID!,$path:String!,$body:String!){"
			"addPullRequestReviewThread(input:{pullRequestReviewId:$review,path:$path,body:$body,subjectType:FILE}){"
			"thread{id subjectType path pullRequest{id databaseId number repository{id databaseId nameWithOwner}} "
			"comments(first:1){nodes{body}}}}}"
		};

		/// One line comment of the pending review, as the one review request
		/// writes it ([[BPR-1345]]), in sorted key order.
		struct pending_line_json
		{
			std::string_view                Body;
			std::uint64_t                   Line = 0U;
			std::string_view                Path;
			std::string_view                Side;
			std::optional<std::uint64_t>    StartLine;
			std::optional<std::string_view> StartSide;

			struct glaze
			{
				static constexpr auto value = glz::object(
					"body", &pending_line_json::Body,
					"line", &pending_line_json::Line,
					"path", &pending_line_json::Path,
					"side", &pending_line_json::Side,
					"start_line", &pending_line_json::StartLine,
					"start_side", &pending_line_json::StartSide);
			};
		};

		/// The pending review: no `event`, so GitHub keeps it pending.
		struct pending_review_json
		{
			std::string_view                              Body;
			std::optional<std::vector<pending_line_json>> Comments;
			std::string_view                              CommitId;

			struct glaze
			{
				static constexpr auto value = glz::object(
					"body", &pending_review_json::Body,
					"comments", &pending_review_json::Comments,
					"commit_id", &pending_review_json::CommitId);
			};
		};

		struct pending_submit_json
		{
			std::string_view Body;
			std::string_view Event;

			struct glaze
			{
				static constexpr auto value = glz::object("body", &pending_submit_json::Body, "event", &pending_submit_json::Event);
			};
		};

		struct file_thread_variables_json
		{
			std::string_view Body;
			std::string_view Path;
			std::string_view Review;

			struct glaze
			{
				static constexpr auto value = glz::object("body", &file_thread_variables_json::Body, "path", &file_thread_variables_json::Path, "review", &file_thread_variables_json::Review);
			};
		};

		struct file_thread_query_json
		{
			std::string_view           Query;
			file_thread_variables_json Variables;

			struct glaze
			{
				static constexpr auto value = glz::object("query", &file_thread_query_json::Query, "variables", &file_thread_query_json::Variables);
			};
		};

		struct file_thread_comment_json
		{
			std::string Body;
			struct glaze
			{
				static constexpr auto value = glz::object("body", &file_thread_comment_json::Body);
			};
		};

		struct file_thread_comments_json
		{
			std::vector<file_thread_comment_json> Nodes;
			struct glaze
			{
				static constexpr auto value = glz::object("nodes", &file_thread_comments_json::Nodes);
			};
		};

		struct file_thread_json
		{
			std::string               Id;
			std::string               SubjectType;
			std::string               Path;
			thread_pull_request_json  PullRequest;
			file_thread_comments_json Comments;
			struct glaze
			{
				static constexpr auto value = glz::object(
					"id", &file_thread_json::Id,
					"subjectType", &file_thread_json::SubjectType,
					"path", &file_thread_json::Path,
					"pullRequest", &file_thread_json::PullRequest,
					"comments", &file_thread_json::Comments);
			};
		};

		struct file_thread_payload_json
		{
			std::variant<file_thread_json, std::nullptr_t> Thread = nullptr;
			struct glaze
			{
				static constexpr auto value = glz::object("thread", &file_thread_payload_json::Thread);
			};
		};

		struct file_thread_data_json
		{
			std::variant<file_thread_payload_json, std::nullptr_t> Add = nullptr;
			struct glaze
			{
				static constexpr auto value = glz::object("addPullRequestReviewThread", &file_thread_data_json::Add);
			};
		};

		/// GitHub's answer: data, errors, or both. A schema without the
		/// input (an older GitHub Enterprise Server) answers errors alone.
		struct file_thread_response_json
		{
			std::optional<std::variant<file_thread_data_json, std::nullptr_t>> Data;
			std::optional<glz::raw_json>                                       Errors;
			struct glaze
			{
				static constexpr auto value = glz::object("data", &file_thread_response_json::Data, "errors", &file_thread_response_json::Errors);
			};
		};

		/// A pending review's own answer: `create` and `DELETE` both answer it.
		struct pending_review_answer_json
		{
			std::uint64_t              Id = 0U;
			std::string                NodeId;
			std::string                CommitId;
			std::string                Body;
			std::string                State;
			std::optional<std::string> SubmittedAt;
			std::string                PullRequestUrl;
			review_author_json         User;

			struct glaze
			{
				static constexpr auto value = glz::object(
					"id", &pending_review_answer_json::Id,
					"node_id", &pending_review_answer_json::NodeId,
					"commit_id", &pending_review_answer_json::CommitId,
					"body", &pending_review_answer_json::Body,
					"state", &pending_review_answer_json::State,
					"submitted_at", &pending_review_answer_json::SubmittedAt,
					"pull_request_url", &pending_review_answer_json::PullRequestUrl,
					"user", &pending_review_answer_json::User);
			};
		};

		[[nodiscard]] auto pending_identity_valid(const review_submission_request& aRequest) -> bool
		{
			const auto after = aRequest.Step == step::add_file_thread || aRequest.Step == step::submit_pending || aRequest.Step == step::discard_pending;
			if (after != (aRequest.PendingReview != 0U) || after != !aRequest.PendingReviewNode.empty()) {
				return false;
			}
			if (after && (!graphql_token(aRequest.PendingReviewNode) || aRequest.PendingReviewNode.size() > application::maximum_review_submission_node_id_bytes)) {
				return false;
			}
			if (aRequest.Step == step::add_file_thread) {
				return aRequest.FileComment < aRequest.Comments.size() && aRequest.Comments[aRequest.FileComment].FileSubject;
			}
			return aRequest.FileComment == 0U;
		}

		/// The pending review GitHub answered: mine, on this pull request, at
		/// the head, with the summary sent, in `aState`.
		[[nodiscard]] auto pending_review_answer(const review_mutation_wire_response& aResponse, const review_submission_request& aExpected, const std::string_view aState)
			-> std::optional<pending_review_answer_json>
		{
			if (aResponse.Status != 200 || !response_headers_valid(aResponse) || has_header(aResponse, "location")) {
				return std::nullopt;
			}
			auto answer = document<pending_review_answer_json>(aResponse);
			if (!answer) {
				return std::nullopt;
			}
			const auto& target    = aExpected.Target;
			const auto  authority = target.ServerContract == application::github_server_contract::github_com_2022_11_28 ? std::string{ "api.github.com" } : std::string{ target.Hostname.value() };
			const auto  commit    = core::parse_git_commit_oid(answer->CommitId);
			if (answer->Id == 0U || !bounded_text(answer->NodeId, application::maximum_review_submission_node_id_bytes) || !commit || *commit != target.Semantic.ExpectedHead
				|| answer->PullRequestUrl != "https://" + authority + pull_request_path(target, target.ServerContract) || answer->State != aState || answer->SubmittedAt
				|| answer->Body != aExpected.Body || answer->User.Id != aExpected.ActingIdentity.DatabaseId || answer->User.NodeId != aExpected.ActingIdentity.NodeId
				|| answer->User.Login != aExpected.ActingIdentity.Login) {
				return std::nullopt;
			}
			return answer;
		}
	} // namespace

	auto review_file_comment_body(const review_submission_request& aRequest, const core::review_submission_comment& aComment) -> std::optional<std::string>
	{
		if (!aComment.FileSubject || aComment.StartLine) {
			return std::nullopt;
		}
		const auto& target = aRequest.Target;
		const auto  commit = aComment.Side == core::diff_side::left ? application::comparison_base(target) : target.Semantic.ExpectedHead;
		const auto  link   = compile_tour_permalink({ .Hostname = std::string{ target.Hostname.value() }, .Repository = target.Repository },
													{ .Commit = commit, .Path = aComment.Path, .Side = aComment.Side, .FirstLine = aComment.Line, .LastLine = aComment.Line });
		if (!link) {
			return std::nullopt;
		}
		return *link + "\n\n" + aComment.Body;
	}

	auto compile_pending_review_write(const review_submission_request& aRequest, const application::github_server_contract aServer) -> review_mutation_request_result
	{
		if (core::route_review_submission(aRequest.Comments) != core::review_submission_route::pending_review || !pending_identity_valid(aRequest)) {
			return failed(review_mutation_contract_failure::invalid_request);
		}
		auto       headers = common_headers();
		const auto reviews = pull_request_path(aRequest.Target, aServer) + "/reviews";
		auto       wire    = review_mutation_wire_request{ .Semantic = aRequest, .Server = aServer };
		auto       bytes   = std::optional<std::string>{ };
		switch (aRequest.Step) {
		case step::create_pending: {
			const auto commit = core::canonical_hex(aRequest.Target.Semantic.ExpectedHead);
			auto       object = pending_review_json{ .Body = aRequest.Body, .CommitId = commit.view() };
			for (const auto& comment : aRequest.Comments) {
				if (comment.FileSubject) {
					continue;
				}
				const auto side  = comment.Side == core::diff_side::left ? std::string_view{ "LEFT" } : std::string_view{ "RIGHT" };
				auto       value = pending_line_json{ .Body = comment.Body, .Line = std::uint64_t{ comment.Line } + 1U, .Path = comment.Path, .Side = side };
				if (comment.StartLine) {
					value.StartLine = std::uint64_t{ *comment.StartLine } + 1U;
					value.StartSide = side;
				}
				if (!object.Comments) {
					object.Comments.emplace();
				}
				object.Comments->push_back(value);
			}
			if (auto written = glz::write<review_json_options{ }>(object); written) {
				bytes = std::move(*written);
			}
			wire.Operation = review_mutation_operation::create_pending_review;
			wire.Method    = http_method::post;
			wire.Path      = reviews;
			break;
		}
		case step::add_file_thread: {
			const auto& comment = aRequest.Comments[aRequest.FileComment];
			const auto  body    = review_file_comment_body(aRequest, comment);
			if (!body) {
				return failed(review_mutation_contract_failure::invalid_request);
			}
			if (auto written = glz::write<review_json_options{ }>(file_thread_query_json{ .Query = add_file_thread_document, .Variables = { .Body = *body, .Path = comment.Path, .Review = aRequest.PendingReviewNode } }); written) {
				bytes = std::move(*written);
			}
			wire.Operation = review_mutation_operation::add_review_file_thread;
			wire.Method    = http_method::post;
			wire.Path      = std::string{ graphql_path(aServer) };
			break;
		}
		case step::submit_pending:
			if (auto written = glz::write<review_json_options{ }>(pending_submit_json{ .Body = aRequest.Body, .Event = submission_names(aRequest.Disposition)->Event }); written) {
				bytes = std::move(*written);
			}
			wire.Operation = review_mutation_operation::submit_pending_review;
			wire.Method    = http_method::post;
			wire.Path      = reviews + "/" + std::to_string(aRequest.PendingReview) + "/events";
			break;
		case step::discard_pending:
			wire.Operation = review_mutation_operation::discard_pending_review;
			wire.Method    = http_method::delete_;
			wire.Path      = reviews + "/" + std::to_string(aRequest.PendingReview);
			wire.Headers   = std::move(headers);
			return wire;
		case step::review:
			return failed(review_mutation_contract_failure::invalid_request);
		}
		if (!bytes || bytes->empty() || bytes->size() > maximum_review_mutation_body_bytes) {
			return failed(review_mutation_contract_failure::invalid_request);
		}
		headers.push_back({ .Name = "Content-Type", .Value = "application/json" });
		wire.Headers = std::move(headers);
		wire.Body    = std::move(*bytes);
		return wire;
	}

	auto parse_pending_review_creation(const review_mutation_wire_response& aResponse, const review_submission_request& aExpected) -> review_mutation_parse_result<pending_review_observation>
	{
		if (aExpected.Step != step::create_pending || !compile_pending_review_write(aExpected, aExpected.Target.ServerContract)) {
			return failed(review_mutation_contract_failure::invalid_request);
		}
		if (aResponse.Status >= 300 && aResponse.Status < 400) {
			return failed(review_mutation_contract_failure::redirect);
		}
		if (aResponse.Status != 200) {
			return failed(review_mutation_contract_failure::invalid_status);
		}
		auto answer = pending_review_answer(aResponse, aExpected, "PENDING");
		if (!answer) {
			return failed(review_mutation_contract_failure::identity_mismatch);
		}
		return pending_review_observation{ .Review = answer->Id, .ReviewNode = std::move(answer->NodeId) };
	}

	auto parse_review_file_thread(const review_mutation_wire_response& aResponse, const review_submission_request& aExpected) -> core::file_thread_answer
	{
		using answer = core::file_thread_answer;
		if (aExpected.Step != step::add_file_thread || !compile_pending_review_write(aExpected, aExpected.Target.ServerContract)) {
			return answer::unclear;
		}
		if (aResponse.Status != 200 || !response_headers_valid(aResponse) || has_header(aResponse, "location")) {
			return answer::unclear;
		}
		const auto parsed = document<file_thread_response_json>(aResponse);
		if (!parsed) {
			return answer::unclear;
		}
		const auto* data    = parsed->Data ? std::get_if<file_thread_data_json>(&*parsed->Data) : nullptr;
		const auto* payload = data != nullptr ? std::get_if<file_thread_payload_json>(&data->Add) : nullptr;
		const auto* thread  = payload != nullptr ? std::get_if<file_thread_json>(&payload->Thread) : nullptr;
		if (thread == nullptr) {
			// GitHub refuses a thread it cannot place by answering none, with
			// no error (BPR-Test #125); a schema without the input answers
			// errors. Either is a fully received refusal.
			return answer::refused;
		}
		const auto& comment = aExpected.Comments[aExpected.FileComment];
		const auto  body    = review_file_comment_body(aExpected, comment);
		if (!graphql_token(thread->Id) || thread->SubjectType != "FILE" || thread->Path != comment.Path || !binds_designated_pull_request(thread->PullRequest, aExpected.Target)
			|| thread->Comments.Nodes.size() != 1U || !body || thread->Comments.Nodes.front().Body != *body) {
			return answer::unclear;
		}
		return answer::added;
	}

	auto parse_pending_review_discard(const review_mutation_wire_response& aResponse, const review_submission_request& aExpected) -> bool
	{
		if (aExpected.Step != step::discard_pending || !compile_pending_review_write(aExpected, aExpected.Target.ServerContract)) {
			return false;
		}
		const auto answer = pending_review_answer(aResponse, aExpected, "PENDING");
		return answer && answer->Id == aExpected.PendingReview && answer->NodeId == aExpected.PendingReviewNode;
	}
} // namespace bpr::adapters::github::detail
