#include "../sqlite_contract/scratch_root.hpp"
#include "live_review_mutation_provider.hpp"
#include "review_mutation_provider_admission.hpp"

#include "bpr/adapters/sqlite/review_mutation_recovery_store.hpp"
#include "bpr/adapters/sqlite/storage_root.hpp"
#include "bpr/application/review_mutation_coordinator.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <compare>
#include <cstdint>
#include <cstdlib>
#include <deque>
#include <filesystem>
#include <functional>
#include <iostream>
#include <map>
#include <memory>
#include <stdexcept>
#include <stop_token>
#include <string>
#include <string_view>
#include <system_error>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

namespace {
	using namespace bpr;
	using namespace bpr::adapters::github;
	using namespace bpr::adapters::github::detail;

	class fake_review_mutation_lease final
		: public application::review_mutation_transport_lease
	{
	};

	[[nodiscard]] auto mutation_lease()
		-> std::shared_ptr<fake_review_mutation_lease>
	{
		return std::make_shared<fake_review_mutation_lease>();
	}

	static_assert(std::is_base_of_v<
				  application::review_mutation_port,
				  live_review_mutation_provider>);

	void expect(const bool aCondition, const std::string_view aMessage)
	{
		if (!aCondition) {
			std::cerr << "FAILED: " << aMessage << '\n';
			std::exit(EXIT_FAILURE);
		}
	}

	template <typename Identity>
	[[nodiscard]] constexpr auto opaque(const std::uint8_t aSeed) -> Identity
	{
		auto bytes = std::array<std::uint8_t, 32>{ };
		bytes.fill(aSeed);
		return Identity{ bytes };
	}

	[[nodiscard]] auto commit(const std::uint8_t aSeed) -> core::git_commit_oid
	{
		auto bytes = std::array<std::uint8_t, 32>{ };
		std::fill_n(bytes.begin(), 20U, aSeed);
		return core::git_commit_oid{ core::git_hash_algorithm::sha1, bytes };
	}

	[[nodiscard]] auto target() -> application::review_mutation_target_binding
	{
		return {
			.Semantic = {
				.Host         = core::git_host_id{ 11U },
				.Repository   = core::repository_id{ 12U },
				.PullRequest  = core::pull_request_id{ 13U },
				.ExpectedHead = commit(0x11U),
			},
			.Hostname                 = application::github_canonical_hostname{ "github.com" },
			.ServerContract           = application::github_server_contract::github_com_2022_11_28,
			.Repository               = { .Owner = "MikeMarcin", .Name = "BPR-Test" },
			.Number                   = core::pull_request_number{ 1U },
			.RepositoryDatabaseId     = 1'328'277'631U,
			.RepositoryNodeId         = "R_kgDOTyvofw",
			.PullRequestDatabaseId    = 4'246'446'933U,
			.PullRequestNodeId        = "PR_kwDOTyvof879G6NV",
			.BaseRepositoryDatabaseId = 1'328'277'631U,
			.BaseOid                  = commit(0x10U),
			.BaseRef                  = "main",
			.HeadRef                  = "codex/disposable-live-review-20260810",
			.Open                     = true,
		};
	}

	[[nodiscard]] auto identity() -> application::review_mutation_acting_identity
	{
		return {
			.Account    = core::github_account_id{ 21U },
			.DatabaseId = 22U,
			.NodeId     = "MDQ6VXNlcjIy",
			.Login      = "fixture-reviewer",
		};
	}

	[[nodiscard]] auto credential_context()
		-> application::github_credential_operation_context
	{
		return {
			.Request            = core::request_id{ 31U },
			.ApplicationSession = core::application_session_id{ 32U },
			.Authority          = {
				.Profile         = core::host_profile_id{ 33U },
				.ProfileRevision = application::github_profile_revision{ 34U },
				.Host            = target().Semantic.Host,
				.Hostname        = application::github_canonical_hostname{ "github.com" },
				.Account         = identity().Account,
				.ServerContract  = application::github_server_contract::github_com_2022_11_28,
			},
			.IdentityGeneration = core::github_identity_generation{ 35U },
		};
	}

	[[nodiscard]] auto configuration() -> live_review_mutation_configuration
	{
		return {
			.CredentialContext = credential_context(),
			.Target            = target(),
			.ActingIdentity    = identity(),
		};
	}

	[[nodiscard]] auto request() -> application::review_mutation_request
	{
		const auto proposal = core::review_publication_proposal{
			.Draft  = core::review_draft_id{ 41U },
			.Anchor = {
				.Comparison = opaque<core::file_comparison_digest>(0x22U),
				.Side       = core::diff_side::right,
				.Line       = 12U,
			},
			.Body        = "Please rename this.",
			.Disposition = core::review_disposition::comment,
		};
		return {
			.Proposal       = proposal,
			.Target         = target().Semantic,
			.ActingIdentity = identity().Account,
			.IdempotencyKey = application::idempotency_key_for(proposal, target().Semantic),
			.LiveBinding    = application::review_mutation_live_binding{
				.Target         = target(),
				.ActingIdentity = identity(),
				.Anchor         = {
					.Semantic = proposal.Anchor,
					.Path     = "fixture/review.txt",
					.Commit   = target().Semantic.ExpectedHead,
				},
			},
		};
	}

	[[nodiscard]] auto request_at_path(std::string aPath)
		-> application::review_mutation_request
	{
		auto value                     = request();
		value.LiveBinding->Anchor.Path = std::move(aPath);
		return value;
	}

	[[nodiscard]] auto target_response(
		const std::uint64_t         aRepository = 1'328'277'631U,
		const core::git_commit_oid& aHead       = target().Semantic.ExpectedHead)
		-> github_mutation_wire_completion
	{
		return github_mutation_wire_success{
			.Response = {
				.Status = 200,
				.Body   = std::string{ "{\"id\":4246446933,"
									   "\"node_id\":\"PR_kwDOTyvof879G6NV\",\"number\":1,"
									   "\"state\":\"open\",\"head\":{\"sha\":\"" }
					+ std::string{ core::canonical_hex(aHead).view() }
					+ "\",\"ref\":\"codex/disposable-live-review-20260810\"},"
					  "\"base\":{\"sha\":\""
					+ std::string{ core::canonical_hex(target().BaseOid).view() }
					+ "\",\"ref\":\"main\",\"repo\":{\"id\":"
					+ std::to_string(aRepository)
					+ ",\"node_id\":\"R_kgDOTyvofw\","
					  "\"full_name\":\"MikeMarcin/BPR-Test\"}}}",
			},
		};
	}

	[[nodiscard]] auto viewer_response() -> github_mutation_wire_completion
	{
		return github_mutation_wire_success{
			.Response = {
				.Status = 200,
				.Body   = "{\"login\":\"fixture-reviewer\",\"id\":22,"
						  "\"node_id\":\"MDQ6VXNlcjIy\"}",
			},
		};
	}

	[[nodiscard]] auto comment_response(const std::size_t aId = 44U)
		-> github_mutation_wire_completion
	{
		return github_mutation_wire_success{
			.Response = {
				.Status = 201,
				.Body   = std::string{ "{\"id\":" } + std::to_string(aId)
					+ ",\"node_id\":\"PRRC_fixture_" + std::to_string(aId)
					+ "\","
					  "\"path\":\"fixture/review.txt\",\"commit_id\":\""
					+ std::string{ core::canonical_hex(target().Semantic.ExpectedHead).view() }
					+ "\",\"side\":\"RIGHT\",\"line\":13,"
					  "\"body\":\"Please rename this.\",\"user\":{"
					  "\"login\":\"fixture-reviewer\",\"id\":22,"
					  "\"node_id\":\"MDQ6VXNlcjIy\"}}",
			},
		};
	}

	[[nodiscard]] auto comment_list_response(
		const std::size_t aExactCount = 1U,
		const std::size_t aFirstId    = 44U)
		-> github_mutation_wire_completion
	{
		auto body = std::string{ "[" };
		for (auto index = std::size_t{ }; index < aExactCount; ++index) {
			if (index != 0U) {
				body.push_back(',');
			}
			body += std::string{ "{\"id\":" } + std::to_string(aFirstId + index)
				+ ",\"node_id\":\"PRRC_fixture_" + std::to_string(aFirstId + index)
				+ "\",\"path\":\"fixture/review.txt\",\"commit_id\":\""
				+ std::string{ core::canonical_hex(target().Semantic.ExpectedHead).view() }
				+ "\",\"side\":\"RIGHT\",\"line\":13,"
				  "\"body\":\"Please rename this.\",\"user\":{"
				  "\"login\":\"fixture-reviewer\",\"id\":22,"
				  "\"node_id\":\"MDQ6VXNlcjIy\"}}";
		}
		body.push_back(']');
		return github_mutation_wire_success{
			.Response = {
				.Status = 200,
				.Body   = std::move(body),
			},
		};
	}

	// [[BPR-0879]]. The pull request the server says a thread belongs to: the
	// designated one, and one that is not.
	[[nodiscard]] auto designated_pull_request_json() -> std::string
	{
		return { "\"pullRequest\":{\"id\":\"PR_kwDOTyvof879G6NV\","
				 "\"databaseId\":4246446933,\"number\":1,"
				 "\"repository\":{\"id\":\"R_kgDOTyvofw\",\"databaseId\":1328277631,"
				 "\"nameWithOwner\":\"MikeMarcin/BPR-Test\"}}" };
	}

	[[nodiscard]] auto foreign_pull_request_json() -> std::string
	{
		return { "\"pullRequest\":{\"id\":\"PR_kwDOTyvof879Gzzz\","
				 "\"databaseId\":4246446999,\"number\":7,"
				 "\"repository\":{\"id\":\"R_kgDOTyvofw\",\"databaseId\":1328277631,"
				 "\"nameWithOwner\":\"MikeMarcin/BPR-Test\"}}" };
	}

	[[nodiscard]] auto thread_observation_response(
		const bool aDesignated,
		const bool aResolved = false) -> github_mutation_wire_completion
	{
		return github_mutation_wire_success{
			.Response = {
				.Status = 200,
				.Body   = "{\"data\":{\"node\":{\"id\":\"PRRT_fixture_1\",\"isResolved\":"
					+ std::string{ aResolved ? "true" : "false" } + ","
					+ (aDesignated ? designated_pull_request_json() : foreign_pull_request_json())
					+ "}}}",
			},
		};
	}

	[[nodiscard]] auto thread_resolution_response(
		const bool         aResolve,
		const std::string& aPullRequest = designated_pull_request_json())
		-> github_mutation_wire_completion
	{
		return github_mutation_wire_success{
			.Response = {
				.Status = 200,
				.Body   = std::string{ "{\"data\":{\"" }
					+ (aResolve ? "resolveReviewThread" : "unresolveReviewThread")
					+ "\":{\"thread\":{\"id\":\"PRRT_fixture_1\",\"isResolved\":"
					+ (aResolve ? "true" : "false") + "," + aPullRequest + "}}}}",
			},
		};
	}

	// [[BPR-0896]]. A reply, the envelope its write answers with, and the
	// thread observation it is reconciled through: the root comment by
	// someone else, and our reply once it has landed.
	[[nodiscard]] auto reply_request() -> application::review_mutation_request
	{
		auto reply                   = request();
		reply.Proposal.ReplyToThread = "PRRT_fixture_1";
		reply.IdempotencyKey         = application::idempotency_key_for(reply.Proposal, reply.Target);
		return reply;
	}

	[[nodiscard]] auto reply_response() -> github_mutation_wire_completion
	{
		return github_mutation_wire_success{
			.Response = {
				.Status = 200,
				.Body   = std::string{ "{\"data\":{\"addPullRequestReviewThreadReply\":{\"comment\":{"
									   "\"id\":\"PRRC_reply_45\",\"databaseId\":45,\"body\":\"Please rename this.\","
									   "\"path\":\"fixture/review.txt\",\"line\":13,\"commit\":{\"oid\":\"" }
					+ std::string{ core::canonical_hex(target().Semantic.ExpectedHead).view() }
					+ "\"},\"author\":{\"login\":\"fixture-reviewer\"},\"viewerDidAuthor\":true,"
					+ designated_pull_request_json() + "}}}}",
			},
		};
	}

	// The ObserveThreadComments answer: the root comment by someone else,
	// then one reply of ours per identity listed, each exact to the reply the
	// request writes. The reply the write answers with is 45. An outdated
	// root has the null `line` and `commit` the schema gives a comment whose
	// position left the diff.
	[[nodiscard]] auto thread_comments_response(
		const std::vector<std::size_t>& aOurReplies,
		const bool                      aOutdatedRoot = false) -> github_mutation_wire_completion
	{
		const auto commit = "{\"oid\":\"" + std::string{ core::canonical_hex(target().Semantic.ExpectedHead).view() } + "\"}";
		auto       nodes  = "{\"id\":\"PRRC_fixture_40\",\"fullDatabaseId\":\"40\",\"body\":\"Root comment.\","
							"\"path\":\"fixture/review.txt\",\"line\":"
			+ std::string{ aOutdatedRoot ? "null" : "13" } + ",\"commit\":" + (aOutdatedRoot ? std::string{ "null" } : commit)
			+ ",\"viewerDidAuthor\":false,\"author\":{\"login\":\"someone-else\",\"databaseId\":23,\"id\":\"MDQ6VXNlcjIz\"}}";
		for (const auto reply : aOurReplies) {
			nodes += ",{\"id\":\"PRRC_reply_" + std::to_string(reply) + "\",\"fullDatabaseId\":\"" + std::to_string(reply)
				+ "\",\"body\":\"Please rename this.\",\"path\":\"fixture/review.txt\",\"line\":13,\"commit\":" + commit
				+ ",\"viewerDidAuthor\":true,\"author\":{\"login\":\"fixture-reviewer\",\"databaseId\":22,\"id\":\"MDQ6VXNlcjIy\"}}";
		}
		return github_mutation_wire_success{
			.Response = {
				.Status = 200,
				.Body   = "{\"data\":{\"node\":{\"id\":\"PRRT_fixture_1\",\"diffSide\":\"RIGHT\","
					+ designated_pull_request_json()
					+ ",\"comments\":{\"pageInfo\":{\"hasNextPage\":false},\"nodes\":[" + nodes + "]}}}}",
			},
		};
	}

	[[nodiscard]] auto resolution_request(const bool aResolve)
		-> application::review_thread_resolution_request
	{
		return {
			.Target         = target().Semantic,
			.ActingIdentity = identity().Account,
			.Thread         = "PRRT_fixture_1",
			.Resolve        = aResolve,
			.LiveBinding    = application::review_mutation_live_binding{
				.Target         = target(),
				.ActingIdentity = identity(),
			},
		};
	}

	struct fake_recovery_state
	{
		std::map<std::string, application::review_mutation_recovery_record> Records;
		bool                                                                RejectTransmissionMark = false;
	};

	class fake_recovery final : public application::review_mutation_recovery_port
	{
	public:
		explicit fake_recovery(std::shared_ptr<fake_recovery_state> aState)
			: State{ std::move(aState) }
		{
		}

		auto load(const std::string& aKey)
			-> std::expected<
				std::optional<application::review_mutation_recovery_record>,
				application::review_mutation_recovery_failure> override
		{
			if (const auto found = State->Records.find(aKey);
				found != State->Records.end()) {
				return found->second;
			}
			return std::optional<application::review_mutation_recovery_record>{ };
		}

		auto admit(const application::review_mutation_recovery_record& aRecord)
			-> std::expected<
				application::review_mutation_recovery_admission,
				application::review_mutation_recovery_failure> override
		{
			if (const auto found = State->Records.find(aRecord.IdempotencyKey);
				found != State->Records.end()) {
				return application::review_mutation_recovery_admission{
					.Record = found->second,
				};
			}
			State->Records.emplace(aRecord.IdempotencyKey, aRecord);
			return application::review_mutation_recovery_admission{
				.Record   = aRecord,
				.Inserted = true,
			};
		}

		auto mark_possibly_transmitted(
			const std::string&                  aKey,
			const std::array<std::uint8_t, 32>& aFingerprint)
			-> std::expected<
				application::review_mutation_recovery_record,
				application::review_mutation_recovery_failure> override
		{
			if (State->RejectTransmissionMark) {
				return std::unexpected(
					application::review_mutation_recovery_failure::unavailable);
			}
			const auto found = State->Records.find(aKey);
			if (found == State->Records.end()
				|| found->second.RequestFingerprint != aFingerprint
				|| !found->second.BaselineExactCommentIds.has_value()
				|| found->second.State
					!= application::review_mutation_recovery_state::unresolved) {
				return std::unexpected(
					application::review_mutation_recovery_failure::conflict);
			}
			found->second.Transmission
				= application::review_mutation_recovery_transmission::possibly_transmitted;
			return found->second;
		}

		auto resolve(
			const std::string&                          aKey,
			const std::array<std::uint8_t, 32>&         aFingerprint,
			const application::review_mutation_receipt& aReceipt)
			-> std::expected<
				application::review_mutation_recovery_record,
				application::review_mutation_recovery_failure> override
		{
			const auto found = State->Records.find(aKey);
			if (found == State->Records.end()
				|| found->second.RequestFingerprint != aFingerprint
				|| !found->second.BaselineExactCommentIds.has_value()
				|| found->second.Transmission
					!= application::review_mutation_recovery_transmission::possibly_transmitted) {
				return std::unexpected(
					application::review_mutation_recovery_failure::conflict);
			}
			if (std::ranges::binary_search(
					*found->second.BaselineExactCommentIds,
					aReceipt.ServerCommentId)) {
				return std::unexpected(
					application::review_mutation_recovery_failure::conflict);
			}
			found->second.State   = application::review_mutation_recovery_state::succeeded;
			found->second.Receipt = aReceipt;
			return found->second;
		}

	private:
		std::shared_ptr<fake_recovery_state> State;
	};

	[[nodiscard]] auto make_recovery(
		std::shared_ptr<fake_recovery_state> aState
		= std::make_shared<fake_recovery_state>())
		-> std::unique_ptr<application::review_mutation_recovery_port>
	{
		return std::make_unique<fake_recovery>(std::move(aState));
	}

	[[nodiscard]] auto open_recovery(const std::filesystem::path& aRoot)
		-> std::unique_ptr<application::review_mutation_recovery_port>
	{
		static std::uint32_t attempts = 0U;
		++attempts;
		auto opened = adapters::sqlite::make_review_mutation_recovery_store({
			.StorageRoot = aRoot,
			.Host        = "github.com",
			.Account     = std::to_string(identity().Account.value()),
			.Repository  = "MikeMarcin/BPR-Test",
			.PullRequest = 1,
		});
		if (!opened) {
			std::cerr << "RECOVERY_OPEN_FAILURE attempt=" << attempts << " failure=" << static_cast<int>(opened.error()) << '\n';
		}
		expect(opened.has_value(), "persistent recovery store opens for exact scope");
		return std::move(*opened);
	}

	// [[BPR-0904]]. The fixture transport answers by the shape of the
	// request rather than by its position in a queue: method, path, and for a
	// GraphQL root the operation name in the body. A request no row scripted
	// has no answer, and the row fails at that request, naming it. Every
	// consumed scripted answer pins the request it answers. Unused answers
	// are allowed in refusal courses; the contract suite covers every enum value.
	struct scripted_request
	{
		http_method Method = http_method::get;
		std::string Path;
		/// The GraphQL operation name, empty for a REST request.
		std::string Operation;

		auto operator<=>(const scripted_request&) const = default;
	};

	// The compiled GraphQL envelope is `{"query":"<kind> <Name>(...`; a body
	// of any other shape, including an empty one, names no operation.
	[[nodiscard]] auto graphql_operation_name(const std::string_view aBody) -> std::string
	{
		constexpr auto marker = std::string_view{ "{\"query\":\"" };
		if (!aBody.starts_with(marker)) {
			return { };
		}
		auto       document = aBody.substr(marker.size());
		const auto word     = [&document]() {
			auto length = std::size_t{ };
			while (length < document.size()
				   && (std::isalnum(static_cast<unsigned char>(document[length])) != 0
					   || document[length] == '_')) {
				++length;
			}
			auto value = std::string{ document.substr(0, length) };
			document.remove_prefix(length);
			return value;
		};
		const auto kind = word();
		if (kind != "query" && kind != "mutation") {
			return { };
		}
		while (!document.empty() && document.front() == ' ') {
			document.remove_prefix(1);
		}
		return word();
	}

	[[nodiscard]] auto scripted_key(const review_mutation_wire_request& aWire) -> scripted_request
	{
		return {
			.Method    = aWire.Method,
			.Path      = aWire.Path,
			.Operation = graphql_operation_name(aWire.Body),
		};
	}

	[[nodiscard]] auto method_name(const http_method aMethod) -> std::string_view
	{
		return aMethod == http_method::post ? "POST" : aMethod == http_method::delete_ ? "DELETE"
																					   : "GET";
	}

	[[nodiscard]] auto operation_name(const review_mutation_operation aOperation)
		-> std::string_view
	{
		switch (aOperation) {
		case review_mutation_operation::staged_list_reviews:                return "staged_list_reviews";
		case review_mutation_operation::staged_read_review:                 return "staged_read_review";
		case review_mutation_operation::staged_list_comments:               return "staged_list_comments";
		case review_mutation_operation::staged_create_pending:              return "staged_create_pending";
		case review_mutation_operation::staged_update_comment:              return "staged_update_comment";
		case review_mutation_operation::staged_update_summary:              return "staged_update_summary";
		case review_mutation_operation::staged_submit_comment:              return "staged_submit_comment";
		case review_mutation_operation::staged_discard_pending:             return "staged_discard_pending";
		case review_mutation_operation::staged_update_description:          return "staged_update_description";
		case review_mutation_operation::staged_list_issue_comments:         return "staged_list_issue_comments";
		case review_mutation_operation::staged_create_issue_comment:        return "staged_create_issue_comment";
		case review_mutation_operation::staged_update_issue_comment:        return "staged_update_issue_comment";
		case review_mutation_operation::staged_update_pending_comment:      return "staged_update_pending_comment";
		case review_mutation_operation::staged_create_file_comment:         return "staged_create_file_comment";
		case review_mutation_operation::staged_list_file_comments:          return "staged_list_file_comments";
		case review_mutation_operation::observe_merge_base:                 return "observe_merge_base";
		case review_mutation_operation::observe_recorded_merge_base:        return "observe_recorded_merge_base";
		case review_mutation_operation::observe_base_ancestry:              return "observe_base_ancestry";
		case review_mutation_operation::observe_server_meta:                return "observe_server_meta";
		case review_mutation_operation::observe_reaction_subject:           return "observe_reaction_subject";
		case review_mutation_operation::add_reaction:                       return "add_reaction";
		case review_mutation_operation::remove_reaction:                    return "remove_reaction";
		case review_mutation_operation::observe_pull_request_description:   return "observe_pull_request_description";
		case review_mutation_operation::update_pull_request_description:    return "update_pull_request_description";
		case review_mutation_operation::observe_comment_for_edit:           return "observe_comment_for_edit";
		case review_mutation_operation::edit_review_comment:                return "edit_review_comment";
		case review_mutation_operation::edit_issue_comment:                 return "edit_issue_comment";
		case review_mutation_operation::edit_review_body:                   return "edit_review_body";
		case review_mutation_operation::observe_reviewers:                  return "observe_reviewers";
		case review_mutation_operation::request_reviews:                    return "request_reviews";
		case review_mutation_operation::request_team_review:                return "request_team_review";
		case review_mutation_operation::remove_requested_reviewers:         return "remove_requested_reviewers";
		case review_mutation_operation::observe_pull_request_draft_state:   return "observe_pull_request_draft_state";
		case review_mutation_operation::mark_pull_request_ready_for_review: return "mark_pull_request_ready_for_review";
		case review_mutation_operation::convert_pull_request_to_draft:      return "convert_pull_request_to_draft";
		case review_mutation_operation::observe_pull_request_auto_merge:    return "observe_pull_request_auto_merge";
		case review_mutation_operation::enable_pull_request_auto_merge:     return "enable_pull_request_auto_merge";
		case review_mutation_operation::disable_pull_request_auto_merge:    return "disable_pull_request_auto_merge";
		case review_mutation_operation::create_pending_review:              return "create_pending_review";
		case review_mutation_operation::add_review_file_thread:             return "add_review_file_thread";
		case review_mutation_operation::submit_pending_review:              return "submit_pending_review";
		case review_mutation_operation::discard_pending_review:             return "discard_pending_review";
		case review_mutation_operation::rerun_actions_job:                  return "rerun_actions_job";
		case review_mutation_operation::update_pull_request_branch:         return "update_pull_request_branch";
		case review_mutation_operation::request_reviewers_again:            return "request_reviewers_again";

		case review_mutation_operation::observe_pull_request:
			return "observe_pull_request";
		case review_mutation_operation::observe_viewer:
			return "observe_viewer";
		case review_mutation_operation::observe_review_comments:
			return "observe_review_comments";
		case review_mutation_operation::create_review_comment:
			return "create_review_comment";
		case review_mutation_operation::create_review:
			return "create_review";
		case review_mutation_operation::observe_reviews:
			return "observe_reviews";
		case review_mutation_operation::reply_review_thread:
			return "reply_review_thread";
		case review_mutation_operation::resolve_review_thread:
			return "resolve_review_thread";
		case review_mutation_operation::unresolve_review_thread:
			return "unresolve_review_thread";
		case review_mutation_operation::observe_review_thread:
			return "observe_review_thread";
		case review_mutation_operation::observe_review_thread_comments:
			return "observe_review_thread_comments";
		}
		return "unknown";
	}

	[[nodiscard]] auto describe(const scripted_request& aRequest) -> std::string
	{
		auto text = std::string{ method_name(aRequest.Method) } + " " + aRequest.Path;
		if (!aRequest.Operation.empty()) {
			text += " " + aRequest.Operation;
		}
		return text;
	}

	// The requests the fixture answers, named by the server resource each
	// helper's answer describes. The paths are GitHub's REST paths for the
	// fixture target and the GraphQL root, not a copy of the product's
	// compiled path.
	[[nodiscard]] auto pull_request_get() -> scripted_request
	{
		return { .Method = http_method::get, .Path = "/repos/MikeMarcin/BPR-Test/pulls/1" };
	}

	[[nodiscard]] auto viewer_get() -> scripted_request
	{
		return { .Method = http_method::get, .Path = "/user" };
	}

	[[nodiscard]] auto comments_get() -> scripted_request
	{
		return {
			.Method = http_method::get,
			.Path   = "/repos/MikeMarcin/BPR-Test/pulls/1/comments?per_page=100",
		};
	}

	[[nodiscard]] auto comment_post() -> scripted_request
	{
		return { .Method = http_method::post, .Path = "/repos/MikeMarcin/BPR-Test/pulls/1/comments" };
	}

	[[nodiscard]] auto graphql(std::string aOperation) -> scripted_request
	{
		return { .Method = http_method::post, .Path = "/graphql", .Operation = std::move(aOperation) };
	}

	class fake_transport final : public github_mutation_wire_transport
	{
	public:
		[[nodiscard]] auto perform_review_mutation(
			const github_mutation_wire_request&  aRequest,
			const std::stop_token                aStop,
			github_mutation_transmission_witness aWitness)
			-> github_mutation_wire_completion override
		{
			Requests.push_back(aRequest);
			StopObserved.push_back(aStop.stop_requested());
			if (OnPerform) {
				OnPerform(Requests.size());
			}
			const auto key   = scripted_key(aRequest.Wire);
			const auto found = Answers.find(key);
			if (found == Answers.end() || found->second.empty()) {
				fail_unscripted(aRequest.Wire, key);
			}
			auto next = std::move(found->second.front());
			found->second.pop_front();
			// Both comment writes are witnessed before they may leave, as the
			// production transports witness every write POST; a reply
			// ([[BPR-0896]]) goes by GraphQL but is the same kind of write.
			if (aRequest.Wire.Operation
					== review_mutation_operation::create_review_comment
				|| aRequest.Wire.Operation
					== review_mutation_operation::reply_review_thread) {
				if (ThrowBeforePostWitness) {
					throw std::runtime_error{ "simulated admission-to-post crash" };
				}
				const auto possiblyTransmitted
					= std::holds_alternative<github_mutation_wire_success>(next)
					|| (std::holds_alternative<github_mutation_wire_error>(next)
						&& std::get<github_mutation_wire_error>(next).Transmission
							== github_mutation_transmission::indeterminate)
					|| (std::holds_alternative<github_mutation_wire_cancelled>(next)
						&& std::get<github_mutation_wire_cancelled>(next).Transmission
							== github_mutation_transmission::indeterminate);
				if (possiblyTransmitted && (!aWitness || !aWitness())) {
					return github_mutation_wire_error{
						.Failure      = application::review_mutation_failure::unavailable,
						.Transmission = github_mutation_transmission::indeterminate,
					};
				}
				if (possiblyTransmitted && RepeatWitness && aWitness()) {
					return github_mutation_wire_error{
						.Failure      = application::review_mutation_failure::unavailable,
						.Transmission = github_mutation_transmission::indeterminate,
					};
				}
			}
			return next;
		}

		void answer(scripted_request aRequest, github_mutation_wire_completion aCompletion)
		{
			Answers[std::move(aRequest)].push_back(std::move(aCompletion));
		}

		void exact_submit_course()
		{
			answer(comments_get(), comment_list_response(0U));
			answer(viewer_get(), viewer_response());
			answer(pull_request_get(), target_response());
			answer(comment_post(), comment_response());
			answer(comments_get(), comment_list_response());
		}

		// Answers keyed by the request they answer; within one key the order
		// of scripting is the order of answering, so a course may answer the
		// same read twice with different snapshots.
		std::map<scripted_request, std::deque<github_mutation_wire_completion>> Answers;
		std::vector<github_mutation_wire_request>                               Requests;
		std::vector<bool>                                                       StopObserved;
		std::function<void(std::size_t)>                                        OnPerform;
		bool                                                                    ThrowBeforePostWitness = false;
		bool                                                                    RepeatWitness          = false;

	private:
		// The row fails here, at the request the product made, with the
		// answers the row did script beside it. Exiting is what `expect`
		// does; unwinding would be caught by the session and reported as a
		// typed transport failure, which is the silence [[BPR-0904]] names.
		[[noreturn]] void fail_unscripted(
			const review_mutation_wire_request& aWire,
			const scripted_request&             aKey) const
		{
			std::cerr << "FAILED: unscripted request #" << Requests.size() << ": "
					  << describe(aKey) << " (operation " << operation_name(aWire.Operation)
					  << ", body " << (aWire.Body.empty() ? "empty" : "of " + std::to_string(aWire.Body.size()) + " bytes")
					  << ")\n  scripted answers remaining:";
			auto remaining = false;
			for (const auto& [request, completions] : Answers) {
				if (!completions.empty()) {
					remaining = true;
					std::cerr << "\n    " << describe(request) << " x" << completions.size();
				}
			}
			std::cerr << (remaining ? "\n" : " none\n");
			std::exit(EXIT_FAILURE);
		}
	};

	// [[BPR-0896]]. The keyed fake pins each request it answers, but not how
	// many requests a course made, in what order, what the product labelled
	// each one, or whether a GraphQL body is a query or a mutation. A row
	// that proves a whole course pins all of that, independently of how the
	// fake is keyed: `Document` is the start of a GraphQL document, and empty
	// for a REST request, whose body must then be empty.
	struct expected_wire
	{
		http_method               Method;
		std::string_view          Path;
		review_mutation_operation Operation;
		std::string_view          Document;
	};

	void expect_wires(
		const std::vector<github_mutation_wire_request>& aRequests,
		const std::vector<expected_wire>&                aExpected,
		const std::string_view                           aRow)
	{
		expect(aRequests.size() == aExpected.size(),
			   std::string{ aRow } + ": " + std::to_string(aExpected.size()) + " requests, not "
				   + std::to_string(aRequests.size()));
		for (auto index = std::size_t{ }; index < aExpected.size(); ++index) {
			const auto& wire     = aRequests[index].Wire;
			const auto& expected = aExpected[index];
			// A REST removal carries its JSON body; the test checks it itself.
			const auto document = expected.Document.empty()
				? wire.Body.empty() || wire.Method == http_method::delete_
				: wire.Body.starts_with("{\"query\":\"" + std::string{ expected.Document });
			expect(wire.Method == expected.Method && wire.Path == expected.Path
					   && wire.Operation == expected.Operation && document,
				   std::string{ aRow } + ": request #" + std::to_string(index + 1U) + " is "
					   + std::string{ method_name(expected.Method) } + " " + std::string{ expected.Path } + " "
					   + std::string{ expected.Document } + " (" + std::string{ operation_name(expected.Operation) }
					   + "), observed " + std::string{ method_name(wire.Method) } + " " + wire.Path + " ("
					   + std::string{ operation_name(wire.Operation) } + ")");
		}
	}

	class fake_github_review_mutation_lease final
		: public github_review_mutation_transport_lease
	{
	public:
		explicit fake_github_review_mutation_lease(
			github_mutation_wire_transport& aTransport, bool aCli = false, bool aStrict = false)
			: Profile{
				.Profile               = configuration().CredentialContext.Authority.Profile,
				.ProfileRevision       = configuration().CredentialContext.Authority.ProfileRevision,
				.Host                  = configuration().CredentialContext.Authority.Host,
				.Hostname              = configuration().CredentialContext.Authority.Hostname,
				.ServerContract        = configuration().CredentialContext.Authority.ServerContract,
				.Authentication        = aCli ? application::github_authentication_transport::github_cli : application::github_authentication_transport::native_https,
				.ProbeContractRevision = application::github_probe_contract_revision{ 1U },
			}
			, Context{ configuration().CredentialContext }
			, Transport{ &aTransport }
			, Strict{ aStrict }
		{
		}

		[[nodiscard]] auto profile() const noexcept
			-> const application::github_profile_authority& override
		{
			return Profile;
		}

		[[nodiscard]] auto credential_context() const noexcept
			-> const application::github_credential_operation_context& override
		{
			return Context;
		}

		[[nodiscard]] auto mutation_transport() noexcept
			-> github_mutation_wire_transport* override
		{
			return active() ? Transport : nullptr;
		}

		auto strict_cli() const noexcept -> bool override { return Strict; }

	private:
		application::github_profile_authority            Profile;
		application::github_credential_operation_context Context;
		github_mutation_wire_transport*                  Transport = nullptr;
		bool                                             Strict    = false;
	};

	void test_observe_then_immediate_revalidate_then_submit()
	{
		auto transport = fake_transport{ };
		transport.exact_submit_course();
		auto session = review_mutation_session{
			transport, configuration(), mutation_lease(), make_recovery()
		};
		const auto receipt = session.submit(request());
		expect(receipt.has_value() && receipt->ServerCommentId == "PRRC_fixture_44",
			   "exact publication succeeds");
		expect(transport.Requests.size() == 5U
				   && transport.Requests[0].Wire.Operation
					   == review_mutation_operation::observe_review_comments
				   && transport.Requests[1].Wire.Operation
					   == review_mutation_operation::observe_viewer
				   && transport.Requests[2].Wire.Operation
					   == review_mutation_operation::observe_pull_request
				   && transport.Requests[3].Wire.Operation
					   == review_mutation_operation::create_review_comment
				   && transport.Requests[4].Wire.Operation
					   == review_mutation_operation::observe_review_comments
				   && transport.Requests[4].Wire.Path.ends_with("/comments?per_page=100"),
			   "the baseline precedes admission while exact authority remains final before post");
		expect(std::ranges::all_of(transport.Requests, [](const auto& aWire) {
				   return aWire.Context == credential_context();
			   }),
			   "every operation carries the exact credential authority without material");
	}

	void test_invalid_bindings_submit_nothing()
	{
		for (auto variant = 0; variant < 29; ++variant) {
			auto transport = fake_transport{ };
			auto session   = review_mutation_session{
				transport, configuration(), mutation_lease(), make_recovery()
			};
			auto changed = request();
			switch (variant) {
			case 0:
				changed.LiveBinding.reset();
				break;
			case 1:
				changed.LiveBinding->Target.Semantic.Host = core::git_host_id{ 99U };
				break;
			case 2:
				changed.LiveBinding->Target.Semantic.Repository = core::repository_id{ 99U };
				break;
			case 3:
				changed.LiveBinding->Target.Semantic.PullRequest = core::pull_request_id{ 99U };
				break;
			case 4:
				changed.LiveBinding->Target.Semantic.ExpectedHead = commit(0x44U);
				break;
			case 5:
				changed.LiveBinding->Target.Repository.Owner = "Other";
				break;
			case 6:
				changed.LiveBinding->Target.Repository.Name = "Other";
				break;
			case 7:
				changed.LiveBinding->Target.Number = core::pull_request_number{ 2U };
				break;
			case 8:
				changed.LiveBinding->Target.RepositoryDatabaseId += 1U;
				break;
			case 9:
				changed.LiveBinding->Target.RepositoryNodeId = "R_other";
				break;
			case 10:
				changed.LiveBinding->Target.PullRequestDatabaseId += 1U;
				break;
			case 11:
				changed.LiveBinding->Target.PullRequestNodeId = "PR_other";
				break;
			case 12:
				changed.LiveBinding->Target.BaseRepositoryDatabaseId += 1U;
				break;
			case 13:
				changed.LiveBinding->Target.Open = false;
				break;
			case 14:
				changed.LiveBinding->ActingIdentity.Account = core::github_account_id{ 99U };
				break;
			case 15:
				changed.LiveBinding->ActingIdentity.DatabaseId += 1U;
				break;
			case 16:
				changed.LiveBinding->ActingIdentity.NodeId = "MDQ6Other";
				break;
			case 17:
				changed.LiveBinding->ActingIdentity.Login = "other";
				break;
			case 18:
				changed.LiveBinding->Anchor.Semantic.Comparison
					= opaque<core::file_comparison_digest>(0x55U);
				break;
			case 19:
				changed.LiveBinding->Anchor.Semantic.Side = core::diff_side::left;
				break;
			case 20:
				changed.LiveBinding->Anchor.Semantic.Line += 1U;
				break;
			case 21:
				changed.LiveBinding->Anchor.Path = "/absolute";
				break;
			case 22:
				changed.LiveBinding->Anchor.Commit = commit(0x66U);
				break;
			case 23:
				changed.Proposal.Anchor.Line += 1U;
				break;
			case 24:
				changed.Target.Repository = core::repository_id{ 99U };
				break;
			case 25:
				changed.ActingIdentity = core::github_account_id{ 99U };
				break;
			case 26:
				changed.IdempotencyKey.assign(64U, '0');
				break;
			case 27:
				changed.Proposal.Disposition = core::review_disposition::approve;
				break;
			case 28:
				changed.Proposal.Body.clear();
				break;
			default:
				std::abort();
			}
			const auto refused = session.submit(changed);
			expect(!refused.has_value() && transport.Requests.empty(),
				   "invalid request produces zero transport submissions");
		}
	}

	void test_revalidation_drift_and_identity_failure_stop_before_write()
	{
		auto drift = fake_transport{ };
		drift.answer(comments_get(), comment_list_response(0U));
		drift.answer(viewer_get(), viewer_response());
		drift.answer(pull_request_get(), target_response(1'328'277'632U));
		auto driftSession = review_mutation_session{
			drift, configuration(), mutation_lease(), make_recovery()
		};
		const auto refused = driftSession.submit(request());
		expect(!refused.has_value() && drift.Requests.size() == 3U,
			   "repository drift stops before write");

		auto movedHead = fake_transport{ };
		movedHead.answer(comments_get(), comment_list_response(0U));
		movedHead.answer(viewer_get(), viewer_response());
		movedHead.answer(pull_request_get(), target_response(1'328'277'631U, commit(0x77U)));
		auto movedSession = review_mutation_session{
			movedHead, configuration(), mutation_lease(), make_recovery()
		};
		const auto stale = movedSession.submit(request());
		expect(!stale.has_value()
				   && stale.error() == application::review_mutation_failure::stale_head
				   && movedHead.Requests.size() == 3U,
			   "a fresh moved-head observation stops before write");

		auto identityFailure = fake_transport{ };
		identityFailure.answer(comments_get(), comment_list_response(0U));
		identityFailure.answer(viewer_get(), github_mutation_wire_success{
												 .Response = {
													 .Status = 200,
													 .Body   = "{\"login\":\"other\",\"id\":22,"
															   "\"node_id\":\"MDQ6VXNlcjIy\"}",
												 },
											 });
		auto identitySession = review_mutation_session{
			identityFailure, configuration(), mutation_lease(), make_recovery()
		};
		const auto wrongActor = identitySession.submit(request());
		expect(!wrongActor.has_value() && identityFailure.Requests.size() == 2U,
			   "acting identity drift stops before write");
	}

	void test_idempotency_and_indeterminate_attempts_never_duplicate()
	{
		auto transport = fake_transport{ };
		transport.exact_submit_course();
		auto session = review_mutation_session{
			transport, configuration(), mutation_lease(), make_recovery()
		};
		const auto first              = session.submit(request());
		const auto requestsAfterFirst = transport.Requests.size();
		const auto duplicate          = session.submit(request());
		expect(first.has_value() && duplicate.has_value() && duplicate->Duplicate
				   && duplicate->ServerCommentId == first->ServerCommentId
				   && transport.Requests.size() == requestsAfterFirst,
			   "known success returns the same identity without a second post");
		const auto pathB = session.submit(request_at_path("fixture/other.txt"));
		expect(!pathB.has_value()
				   && transport.Requests.size() == requestsAfterFirst,
			   "a reused key with a different resolved path cannot reuse a receipt or submit");

		auto recovery  = std::make_shared<fake_recovery_state>();
		auto uncertain = fake_transport{ };
		uncertain.answer(comments_get(), comment_list_response());
		uncertain.answer(viewer_get(), viewer_response());
		uncertain.answer(pull_request_get(), target_response());
		uncertain.answer(comment_post(), github_mutation_wire_error{
											 .Failure      = application::review_mutation_failure::unavailable,
											 .Transmission = github_mutation_transmission::indeterminate,
										 });
		uncertain.answer(comments_get(), comment_list_response());
		auto uncertainSession = review_mutation_session{
			uncertain, configuration(), mutation_lease(), make_recovery(recovery)
		};
		const auto lost = uncertainSession.submit(request());
		expect(!lost.has_value() && uncertain.Requests.size() == 5U,
			   "a witnessed indeterminate POST with only C0 remains unresolved");

		auto restarted = fake_transport{ };
		restarted.answer(viewer_get(), viewer_response());
		restarted.answer(pull_request_get(), target_response());
		restarted.answer(comments_get(), comment_list_response(2U));
		auto restartedSession = review_mutation_session{
			restarted, configuration(), mutation_lease(), make_recovery(recovery)
		};
		const auto recovered = restartedSession.submit(request());
		const auto count     = restarted.Requests.size();
		const auto otherPath = restartedSession.submit(
			request_at_path("fixture/other.txt"));
		expect(recovered.has_value() && recovered->Duplicate
				   && recovered->ServerCommentId == "PRRC_fixture_45"
				   && !otherPath.has_value() && restarted.Requests.size() == count
				   && count == 3U
				   && std::ranges::none_of(restarted.Requests, [](const auto& aWire) {
						  return aWire.Wire.Operation
							  == review_mutation_operation::create_review_comment;
					  }),
			   "restart recovery selects only new C1 and conflicting reuse refuses before transport");

		auto ambiguousRecovery = std::make_shared<fake_recovery_state>();
		auto ambiguous         = fake_transport{ };
		ambiguous.answer(comments_get(), comment_list_response());
		ambiguous.answer(viewer_get(), viewer_response());
		ambiguous.answer(pull_request_get(), target_response());
		ambiguous.answer(comment_post(), github_mutation_wire_error{
											 .Failure      = application::review_mutation_failure::unavailable,
											 .Transmission = github_mutation_transmission::indeterminate,
										 });
		ambiguous.answer(comments_get(), comment_list_response(3U));
		auto ambiguousSession = review_mutation_session{
			ambiguous,
			configuration(),
			mutation_lease(),
			make_recovery(ambiguousRecovery),
		};
		const auto unresolved = ambiguousSession.submit_and_reconcile(request());
		expect(!unresolved.Result.has_value() && unresolved.MutationAttempted
				   && ambiguousRecovery->Records.at(request().IdempotencyKey).State
					   == application::review_mutation_recovery_state::unresolved,
			   "two new exact identities remain ambiguous and durably unresolved");
	}

	void test_prepared_attempts_never_reconcile_external_comments()
	{
		for (const auto crashBeforeWitness : { false, true }) {
			auto state     = std::make_shared<fake_recovery_state>();
			auto transport = fake_transport{ };
			transport.answer(comments_get(), comment_list_response(0U));
			transport.answer(viewer_get(), viewer_response());
			transport.answer(pull_request_get(), target_response());
			transport.answer(comment_post(), github_mutation_wire_error{
												 .Failure      = application::review_mutation_failure::unavailable,
												 .Transmission = github_mutation_transmission::definitely_not_sent,
											 });
			transport.ThrowBeforePostWitness = crashBeforeWitness;
			auto session                     = review_mutation_session{
				transport, configuration(), mutation_lease(), make_recovery(state)
			};
			const auto first = session.submit_and_reconcile(request());
			expect(!first.Result.has_value()
					   && state->Records.at(request().IdempotencyKey).Transmission
						   == application::review_mutation_recovery_transmission::prepared,
				   "admission-to-POST crash and definite no-send both remain prepared");

			auto restarted = fake_transport{ };
			restarted.answer(viewer_get(), viewer_response());
			restarted.answer(pull_request_get(), target_response());
			restarted.answer(comments_get(), comment_list_response());
			auto restartedSession = review_mutation_session{
				restarted, configuration(), mutation_lease(), make_recovery(state)
			};
			const auto recovery = restartedSession.submit_and_reconcile(request());
			expect(!recovery.Result.has_value() && restarted.Requests.empty(),
				   "a later external C1 cannot resolve a prepared attempt or trigger recovery transport");
		}
	}

	void test_transmission_witness_is_one_shot()
	{
		auto transport          = fake_transport{ };
		transport.RepeatWitness = true;
		transport.exact_submit_course();
		auto session = review_mutation_session{
			transport, configuration(), mutation_lease(), make_recovery()
		};
		const auto receipt = session.submit(request());
		expect(receipt.has_value() && receipt->ServerCommentId == "PRRC_fixture_44",
			   "a repeated transport witness is rejected after the first durable transition");
	}

	void test_failed_transmission_witness_stays_prepared()
	{
		auto state                    = std::make_shared<fake_recovery_state>();
		state->RejectTransmissionMark = true;
		auto transport                = fake_transport{ };
		transport.exact_submit_course();
		auto session = review_mutation_session{
			transport, configuration(), mutation_lease(), make_recovery(state)
		};
		const auto first = session.submit_and_reconcile(request());
		expect(!first.Result.has_value()
				   && state->Records.at(request().IdempotencyKey).Transmission
					   == application::review_mutation_recovery_transmission::prepared,
			   "a failed durable witness aborts the POST course and stays prepared");

		state->RejectTransmissionMark = false;
		auto restarted                = fake_transport{ };
		restarted.answer(viewer_get(), viewer_response());
		restarted.answer(pull_request_get(), target_response());
		restarted.answer(comments_get(), comment_list_response());
		auto restartedSession = review_mutation_session{
			restarted, configuration(), mutation_lease(), make_recovery(state)
		};
		const auto recovery = restartedSession.submit_and_reconcile(request());
		expect(!recovery.Result.has_value() && restarted.Requests.empty(),
			   "a failed witness cannot adopt a later external comment after restart");
	}

	void test_direct_post_receipt_must_be_new_to_the_baseline()
	{
		auto preexisting = fake_transport{ };
		preexisting.answer(comments_get(), comment_list_response());
		preexisting.answer(viewer_get(), viewer_response());
		preexisting.answer(pull_request_get(), target_response());
		preexisting.answer(comment_post(), comment_response());
		preexisting.answer(comments_get(), comment_list_response());
		auto preexistingSession = review_mutation_session{
			preexisting, configuration(), mutation_lease(), make_recovery()
		};
		const auto refused = preexistingSession.submit_and_reconcile(request());
		expect(!refused.Result.has_value() && refused.MutationAttempted,
			   "a direct 201 identity already present in C0 cannot resolve the attempt");

		auto direct = fake_transport{ };
		direct.answer(comments_get(), comment_list_response());
		direct.answer(viewer_get(), viewer_response());
		direct.answer(pull_request_get(), target_response());
		direct.answer(comment_post(), comment_response(45U));
		direct.answer(comments_get(), github_mutation_wire_error{
										  .Failure      = application::review_mutation_failure::unavailable,
										  .Transmission = github_mutation_transmission::definitely_not_sent,
									  });
		auto directSession = review_mutation_session{
			direct, configuration(), mutation_lease(), make_recovery()
		};
		const auto accepted = directSession.submit_and_reconcile(request());
		expect(accepted.Result.has_value() && !accepted.Result->Duplicate
				   && accepted.Result->ServerCommentId == "PRRC_fixture_45",
			   "a new exact direct 201 remains authoritative when reconciliation is unavailable");
	}

	void test_baseline_incomplete_attempt_never_observes_or_resolves()
	{
		auto state = std::make_shared<fake_recovery_state>();
		auto seed  = fake_transport{ };
		seed.answer(comments_get(), comment_list_response(0U));
		seed.answer(viewer_get(), viewer_response());
		seed.answer(pull_request_get(), target_response());
		seed.answer(comment_post(), github_mutation_wire_error{
										.Failure      = application::review_mutation_failure::unavailable,
										.Transmission = github_mutation_transmission::indeterminate,
									});
		seed.answer(comments_get(), comment_list_response(0U));
		auto seedSession = review_mutation_session{
			seed, configuration(), mutation_lease(), make_recovery(state)
		};
		static_cast<void>(seedSession.submit_and_reconcile(request()));
		state->Records.at(request().IdempotencyKey).BaselineExactCommentIds.reset();
		auto transport = fake_transport{ };
		auto session   = review_mutation_session{
			transport, configuration(), mutation_lease(), make_recovery(state)
		};
		const auto submission = session.submit_and_reconcile(request());
		expect(!submission.Result.has_value() && !submission.MutationAttempted
				   && transport.Requests.empty(),
			   "a migrated baseline-incomplete unresolved row remains guarded without observation or POST");
	}

	void test_reconciliation_rejects_omitted_or_ambiguous_exact_comment()
	{
		auto paginated = comment_list_response();
		std::get<github_mutation_wire_success>(paginated).Response.Headers.push_back({
			.Name  = "Link",
			.Value = "<https://api.github.com/page=2>; rel=\"next\"",
		});
		const auto incomplete = parse_review_comment_observations(
			std::get<github_mutation_wire_success>(paginated).Response, request());
		expect(!incomplete.has_value(),
			   "a paginated comment snapshot cannot omit the idempotency target");

		const auto multiple = parse_review_comment_observations(
			std::get<github_mutation_wire_success>(comment_list_response(2U)).Response,
			request());
		expect(multiple.has_value() && multiple->ExactReceipts.size() == 2U
				   && multiple->ExactReceipts[0].ServerCommentId == "PRRC_fixture_44"
				   && multiple->ExactReceipts[1].ServerCommentId == "PRRC_fixture_45",
			   "all exact matches are exposed in deterministic server-identity order");
	}

	void test_typed_transport_outcomes_propagate_without_diagnostics()
	{
		auto refusedTransport = fake_transport{ };
		refusedTransport.answer(pull_request_get(), github_mutation_wire_error{
														.Failure = application::review_mutation_failure::refused_by_server,
													});
		auto refusedSession = review_mutation_session{
			refusedTransport, configuration(), mutation_lease(), make_recovery()
		};
		const auto refused = refusedSession.observe_target();
		expect(!refused.has_value()
				   && refused.error() == application::review_mutation_failure::refused_by_server,
			   "server refusal remains typed");

		auto cancelledTransport = fake_transport{ };
		cancelledTransport.answer(pull_request_get(), github_mutation_wire_cancelled{ });
		auto cancelledSession = review_mutation_session{
			cancelledTransport, configuration(), mutation_lease(), make_recovery()
		};
		const auto cancelled = cancelledSession.observe_target();
		expect(!cancelled.has_value()
				   && cancelled.error() == application::review_mutation_failure::cancelled,
			   "cancellation remains typed");
	}

	void test_stop_token_cancels_every_session_phase_before_the_next_wire_call()
	{
		auto stopped = std::stop_source{ };
		static_cast<void>(stopped.request_stop());
		auto beforeTransport = fake_transport{ };
		auto beforeSession   = review_mutation_session{
			beforeTransport, configuration(), mutation_lease(), make_recovery()
		};
		const auto before = beforeSession.submit(request(), stopped.get_token());
		expect(!before.has_value()
				   && before.error() == application::review_mutation_failure::cancelled
				   && beforeTransport.Requests.empty(),
			   "a pre-stopped request performs no wire operation");

		auto afterBaselineStop = std::stop_source{ };
		auto afterBaseline     = fake_transport{ };
		afterBaseline.answer(comments_get(), comment_list_response(0U));
		afterBaseline.OnPerform = [&afterBaselineStop](const std::size_t aCount) {
			if (aCount == 1U) {
				static_cast<void>(afterBaselineStop.request_stop());
			}
		};
		auto afterBaselineSession = review_mutation_session{
			afterBaseline, configuration(), mutation_lease(), make_recovery()
		};
		const auto baselineCancelled = afterBaselineSession.submit(
			request(), afterBaselineStop.get_token());
		expect(!baselineCancelled.has_value()
				   && baselineCancelled.error()
					   == application::review_mutation_failure::cancelled
				   && afterBaseline.Requests.size() == 1U,
			   "stopping after baseline observation prevents durable admission and authority reads");

		auto afterViewerStop = std::stop_source{ };
		auto afterViewer     = fake_transport{ };
		afterViewer.answer(comments_get(), comment_list_response(0U));
		afterViewer.answer(viewer_get(), viewer_response());
		afterViewer.OnPerform = [&afterViewerStop](const std::size_t aCount) {
			if (aCount == 2U) {
				static_cast<void>(afterViewerStop.request_stop());
			}
		};
		auto afterViewerSession = review_mutation_session{
			afterViewer, configuration(), mutation_lease(), make_recovery()
		};
		const auto viewerCancelled = afterViewerSession.submit(
			request(), afterViewerStop.get_token());
		expect(!viewerCancelled.has_value()
				   && viewerCancelled.error()
					   == application::review_mutation_failure::cancelled
				   && afterViewer.Requests.size() == 2U,
			   "stopping after viewer observation prevents target observation");

		auto beforeWriteStop = std::stop_source{ };
		auto beforeWrite     = fake_transport{ };
		beforeWrite.answer(comments_get(), comment_list_response(0U));
		beforeWrite.answer(viewer_get(), viewer_response());
		beforeWrite.answer(pull_request_get(), target_response());
		beforeWrite.OnPerform = [&beforeWriteStop](const std::size_t aCount) {
			if (aCount == 3U) {
				static_cast<void>(beforeWriteStop.request_stop());
			}
		};
		auto beforeWriteSession = review_mutation_session{
			beforeWrite, configuration(), mutation_lease(), make_recovery()
		};
		const auto writeCancelled = beforeWriteSession.submit(
			request(), beforeWriteStop.get_token());
		expect(!writeCancelled.has_value()
				   && writeCancelled.error()
					   == application::review_mutation_failure::cancelled
				   && beforeWrite.Requests.size() == 3U
				   && std::ranges::none_of(
					   beforeWrite.Requests,
					   [](const auto& aWire) {
						   return aWire.Wire.Operation
							   == review_mutation_operation::create_review_comment;
					   }),
			   "stopping after exact target observation prevents the POST");
	}

	void test_retained_revoked_lease_refuses_every_provider_use()
	{
		auto transport = fake_transport{ };
		auto lease     = mutation_lease();
		auto session   = review_mutation_session{
			transport,
			configuration(),
			lease,
			make_recovery(),
		};
		lease->revoke();

		const auto observed  = session.observe_target();
		const auto submitted = session.submit(request());
		expect(!observed.has_value()
				   && observed.error()
					   == application::review_mutation_failure::unavailable
				   && !submitted.has_value()
				   && submitted.error()
					   == application::review_mutation_failure::unavailable
				   && transport.Requests.empty(),
			   "a retained revoked lease refuses observation and submission before transport use");
	}

	void test_retained_revoked_lease_refuses_provider_admission()
	{
		auto transport = fake_transport{ };
		auto lease     = std::make_shared<fake_github_review_mutation_lease>(transport);
		auto retained  = application::review_mutation_transport{ lease };
		expect(admit_review_mutation_provider(retained, target(), identity()).has_value(),
			   "the exact active lease is admitted by the factory gate");
		auto unsupported = admit_review_mutation_provider(std::make_shared<fake_github_review_mutation_lease>(transport, true), target(), identity());
		expect(!unsupported && unsupported.error() == application::review_mutation_failure::unsupported && transport.Requests.empty(), "non-strict CLI lease refuses before provider effects");
		expect(admit_review_mutation_provider(std::make_shared<fake_github_review_mutation_lease>(transport, true, true), target(), identity()).has_value(), "strict CLI lease retains exact provider admission");
		lease->revoke();

		auto admission = admit_review_mutation_provider(
			retained,
			target(),
			identity());
		expect(!admission.has_value()
				   && admission.error()
					   == application::review_mutation_failure::unavailable,
			   "a retained revoked lease refuses the provider factory gate");
	}

	// [[BPR-0879]]. A thread node identity is the one free identifier the
	// product hands to a write. The server is asked which pull request it
	// belongs to before the write, so a foreign thread is refused rather than
	// resolved and reported afterwards.
	void test_thread_resolution_is_bound_to_the_designated_pull_request()
	{
		for (const auto resolve : { true, false }) {
			auto transport = fake_transport{ };
			transport.answer(graphql("ObserveThread"), thread_observation_response(true, !resolve));
			transport.answer(graphql(resolve ? "ResolveThread" : "UnresolveThread"),
							 thread_resolution_response(resolve));
			auto session = review_mutation_session{
				transport, configuration(), mutation_lease(), make_recovery()
			};
			const auto receipt = session.resolve_thread(resolution_request(resolve));
			expect(receipt.has_value() && receipt->Thread == "PRRT_fixture_1"
					   && receipt->Resolved == resolve && transport.Requests.size() == 2U
					   && transport.Requests[0].Wire.Operation
						   == review_mutation_operation::observe_review_thread
					   && transport.Requests[1].Wire.Operation
						   == (resolve ? review_mutation_operation::resolve_review_thread
									   : review_mutation_operation::unresolve_review_thread),
				   "a thread inside the designated pull request is observed, then resolved or unresolved");
		}

		for (const auto resolve : { true, false }) {
			auto foreign = fake_transport{ };
			foreign.answer(graphql("ObserveThread"), thread_observation_response(false));
			foreign.answer(graphql(resolve ? "ResolveThread" : "UnresolveThread"),
						   thread_resolution_response(resolve));
			auto session = review_mutation_session{
				foreign, configuration(), mutation_lease(), make_recovery()
			};
			const auto refused = session.resolve_thread(resolution_request(resolve));
			expect(!refused.has_value()
					   && refused.error()
						   == application::review_mutation_failure::undesignated_target
					   && foreign.Requests.size() == 1U
					   && foreign.Requests.front().Wire.Operation
						   == review_mutation_operation::observe_review_thread,
				   "a thread outside the designated pull request is refused before any write");
		}

		auto answered = fake_transport{ };
		answered.answer(graphql("ObserveThread"), thread_observation_response(true));
		answered.answer(graphql("ResolveThread"),
						thread_resolution_response(true, foreign_pull_request_json()));
		auto answeredSession = review_mutation_session{
			answered, configuration(), mutation_lease(), make_recovery()
		};
		const auto mismatched = answeredSession.resolve_thread(resolution_request(true));
		expect(!mismatched.has_value()
				   && mismatched.error()
					   == application::review_mutation_failure::undesignated_target,
			   "a resolution answer naming another pull request is an undesignated target");
	}

	// [[BPR-0879]]. A reply is addressed by the same free thread identity.
	void test_a_reply_observes_its_thread_before_it_writes()
	{
		auto reply                   = request();
		reply.Proposal.ReplyToThread = "PRRT_fixture_1";
		reply.IdempotencyKey         = application::idempotency_key_for(reply.Proposal, reply.Target);
		auto transport               = fake_transport{ };
		transport.answer(graphql("ObserveThread"), thread_observation_response(false));
		auto session = review_mutation_session{
			transport, configuration(), mutation_lease(), make_recovery()
		};
		const auto refused = session.submit(reply);
		expect(!refused.has_value()
				   && refused.error()
					   == application::review_mutation_failure::undesignated_target
				   && transport.Requests.size() == 1U
				   && transport.Requests.front().Wire.Operation
					   == review_mutation_operation::observe_review_thread,
			   "a reply into a thread outside the designated pull request never reaches a write");
	}

	void test_thread_failure_diagnostics_refuse_without_writes()
	{
		using failure = application::review_mutation_failure;
		for (const auto& [body, expected] : std::array{
				 std::pair{ std::string{ R"({"data":{"node":null}})" }, failure::target_unavailable },
				 std::pair{ std::string{ "{" }, failure::malformed_response },
				 std::pair{ std::string{ R"({"data":{}})" }, failure::malformed_response },
			 }) {
			for (const auto resolve : { true, false }) {
				auto transport = fake_transport{ };
				transport.answer(graphql("ObserveThread"), github_mutation_wire_success{ .Response = { .Status = 200, .Body = body } });
				auto       session = review_mutation_session{ transport, configuration(), mutation_lease(), make_recovery() };
				const auto refused = session.resolve_thread(resolution_request(resolve));
				expect(!refused && refused.error() == expected && transport.Requests.size() == 1U
						   && transport.Requests.front().Wire.Operation == review_mutation_operation::observe_review_thread,
					   "resolve and unresolve preserve the diagnostic and send only the preflight read");
			}
			for (const auto baseline : { false, true }) {
				auto reply                   = request();
				reply.Proposal.ReplyToThread = "PRRT_fixture_1";
				reply.IdempotencyKey         = application::idempotency_key_for(reply.Proposal, reply.Target);
				auto transport               = fake_transport{ };
				if (baseline) {
					transport.answer(graphql("ObserveThread"), thread_observation_response(true));
				}
				transport.answer(graphql(baseline ? "ObserveThreadComments" : "ObserveThread"),
								 github_mutation_wire_success{ .Response = { .Status = 200, .Body = body } });
				auto        recovery         = make_recovery();
				auto* const retainedRecovery = recovery.get();
				auto        session          = review_mutation_session{ transport, configuration(), mutation_lease(), std::move(recovery) };
				const auto  refused          = session.submit_and_reconcile(reply);
				const auto  stored           = retainedRecovery->load(reply.IdempotencyKey);
				expect(!refused.Result && refused.Result.error() == expected && !refused.MutationAttempted
						   && transport.Requests.size() == (baseline ? 2U : 1U) && stored && !stored->has_value(),
					   "reply preflight and baseline preserve diagnostics without a write or recovery admission");
			}
		}
	}

	// [[BPR-0904]] acceptance probe of [[BPR-0896]]. The row above stops at
	// the [[BPR-0879]] pre-flight refusal, so nothing in this suite reached a
	// reply's baseline reconciliation. This row binds the thread to the
	// designated pull request and lets the session go on to that baseline.
	// It claims nothing about the reply succeeding: it claims that the
	// baseline is asked in a shape a real server answers, which [[BPR-0896]]
	// names as `POST /graphql` with `query ObserveThreadComments`. The answer
	// scripted here is a bare envelope; BPR-0896's own row owns its shape.
	void test_a_replys_baseline_reconciliation_is_a_request_a_server_can_answer()
	{
		auto reply                   = request();
		reply.Proposal.ReplyToThread = "PRRT_fixture_1";
		reply.IdempotencyKey         = application::idempotency_key_for(reply.Proposal, reply.Target);
		auto transport               = fake_transport{ };
		transport.answer(graphql("ObserveThread"), thread_observation_response(true));
		transport.answer(graphql("ObserveThreadComments"), github_mutation_wire_success{
															   .Response = {
																   .Status = 200,
																   .Body   = "{\"data\":{\"node\":{\"id\":\"PRRT_fixture_1\"}}}",
															   },
														   });
		auto session = review_mutation_session{
			transport, configuration(), mutation_lease(), make_recovery()
		};
		static_cast<void>(session.submit(reply));
		expect(transport.Requests.size() >= 2U
				   && transport.Requests[0].Wire.Operation
					   == review_mutation_operation::observe_review_thread
				   && transport.Requests[1].Wire.Operation
					   == review_mutation_operation::observe_review_thread_comments
				   && transport.Requests[1].Wire.Method == http_method::post
				   && transport.Requests[1].Wire.Path == "/graphql"
				   && graphql_operation_name(transport.Requests[1].Wire.Body)
					   == "ObserveThreadComments",
			   "a reply's baseline reconciliation observes its thread over GraphQL, "
			   "not the GraphQL root with a REST query string");
	}

	// [[BPR-0896]]. A reply's whole course, request by request: the
	// [[BPR-0879]] thread pre-flight, the baseline, the exact authority, the
	// write and the post-write reconciliation. Both reconciliations observe
	// the thread the reply lands in; a REST path derived from the GraphQL
	// root (`GET /graphql?per_page=100`) is no request of this course.
	[[nodiscard]] auto reply_course_wires() -> std::vector<expected_wire>
	{
		return {
			{ http_method::post, "/graphql", review_mutation_operation::observe_review_thread, "query ObserveThread(" },
			{ http_method::post, "/graphql", review_mutation_operation::observe_review_thread_comments, "query ObserveThreadComments(" },
			{ http_method::get, "/user", review_mutation_operation::observe_viewer, "" },
			{ http_method::get, "/repos/MikeMarcin/BPR-Test/pulls/1", review_mutation_operation::observe_pull_request, "" },
			{ http_method::post, "/graphql", review_mutation_operation::reply_review_thread, "mutation ReplyToThread(" },
			{ http_method::post, "/graphql", review_mutation_operation::observe_review_thread_comments, "query ObserveThreadComments(" },
		};
	}

	// What a restarted process asks before it decides an unresolved reply:
	// the exact authority, then the thread. Never the write, and never the
	// pre-flight, because the thread answer itself names its pull request.
	[[nodiscard]] auto reply_recovery_wires() -> std::vector<expected_wire>
	{
		return {
			{ http_method::get, "/user", review_mutation_operation::observe_viewer, "" },
			{ http_method::get, "/repos/MikeMarcin/BPR-Test/pulls/1", review_mutation_operation::observe_pull_request, "" },
			{ http_method::post, "/graphql", review_mutation_operation::observe_review_thread_comments, "query ObserveThreadComments(" },
		};
	}

	// The thread holds `aBaseline` of our replies before the write and
	// `aAfter` when the write is reconciled; the write answers `aWrite`.
	void script_reply_course(
		fake_transport&                 aTransport,
		const std::vector<std::size_t>& aBaseline,
		github_mutation_wire_completion aWrite,
		const std::vector<std::size_t>& aAfter,
		const bool                      aOutdatedRoot = false)
	{
		aTransport.answer(graphql("ObserveThread"), thread_observation_response(true));
		aTransport.answer(graphql("ObserveThreadComments"), thread_comments_response(aBaseline, aOutdatedRoot));
		aTransport.answer(viewer_get(), viewer_response());
		aTransport.answer(pull_request_get(), target_response());
		aTransport.answer(graphql("ReplyToThread"), std::move(aWrite));
		aTransport.answer(graphql("ObserveThreadComments"), thread_comments_response(aAfter, aOutdatedRoot));
	}

	void script_reply_recovery(fake_transport& aTransport, const std::vector<std::size_t>& aThread)
	{
		aTransport.answer(viewer_get(), viewer_response());
		aTransport.answer(pull_request_get(), target_response());
		aTransport.answer(graphql("ObserveThreadComments"), thread_comments_response(aThread));
	}

	// The write left, and its answer did not come back.
	[[nodiscard]] auto lost_answer() -> github_mutation_wire_completion
	{
		return github_mutation_wire_error{
			.Failure      = application::review_mutation_failure::unavailable,
			.Transmission = github_mutation_transmission::indeterminate,
		};
	}

	// The recovery record a course left, or a named failure when the course
	// was refused before any attempt was admitted.
	[[nodiscard]] auto admitted_record(
		const fake_recovery_state& aState,
		const std::string_view     aCourse) -> const application::review_mutation_recovery_record&
	{
		const auto found = aState.Records.find(reply_request().IdempotencyKey);
		expect(found != aState.Records.end(), std::string{ aCourse } + ": the reply attempt is admitted");
		return found->second;
	}

	struct reply_course
	{
		std::string_view         Name;
		std::vector<std::size_t> Baseline;
		bool                     OutdatedRoot = false;
	};

	// The third course is the card's open point (a): an outdated comment by
	// someone else in the thread is a tolerated non-match, so the baseline
	// the reply is admitted over is not refused as malformed.
	void test_a_reply_is_reconciled_through_its_thread()
	{
		for (const auto& [name, baseline, outdatedRoot] : {
				 reply_course{ .Name = "a reply into a live thread" },
				 reply_course{ .Name = "a reply beside an identical earlier reply of ours", .Baseline = { 44U } },
				 reply_course{ .Name = "a reply into a thread whose root is outdated", .OutdatedRoot = true },
			 }) {
			auto after = baseline;
			after.push_back(45U);
			auto transport = fake_transport{ };
			script_reply_course(transport, baseline, reply_response(), after, outdatedRoot);
			auto state   = std::make_shared<fake_recovery_state>();
			auto session = review_mutation_session{
				transport, configuration(), mutation_lease(), make_recovery(state)
			};
			const auto submission = session.submit_and_reconcile(reply_request(), { });
			expect(submission.Result.has_value() && !submission.Result->Duplicate
					   && submission.Result->ServerCommentId == "PRRC_reply_45"
					   && submission.MutationAttempted && submission.Reconciliation.has_value()
					   && submission.Reconciliation->size() == after.size() + 1U,
				   std::string{ name } + ": the reply is written once and confirmed against the thread it landed in");
			const auto& record = admitted_record(*state, name);
			expect(record.State == application::review_mutation_recovery_state::succeeded
					   && record.Receipt.has_value() && record.Receipt->ServerCommentId == "PRRC_reply_45"
					   && record.BaselineExactCommentIds
						   == (baseline.empty() ? std::vector<std::string>{ } : std::vector<std::string>{ "PRRC_reply_44" }),
				   std::string{ name } + ": the reply is recorded as the receipt, and an earlier identical reply of ours as baseline");
			expect_wires(transport.Requests, reply_course_wires(), name);
		}
	}

	// [[BPR-0896]]. Restart recovery for an interrupted reply, in the shape of
	// write_unresolved_restart_fixture and recover_unresolved_restart_fixture
	// but in one process over shared recovery state; the two-process course
	// over the SQLite store is write_unresolved_reply_restart_fixture. The
	// write's answer is lost and the thread does not show the reply yet, so
	// the record is left unresolved and possibly transmitted; a fresh session
	// decides from the thread alone and never writes again.
	void test_an_interrupted_reply_is_recovered_from_its_thread()
	{
		const auto interrupt = [](const std::vector<std::size_t>& aBaseline) {
			auto state     = std::make_shared<fake_recovery_state>();
			auto transport = fake_transport{ };
			script_reply_course(transport, aBaseline, lost_answer(), aBaseline);
			auto session = review_mutation_session{
				transport, configuration(), mutation_lease(), make_recovery(state)
			};
			const auto  submission = session.submit_and_reconcile(reply_request(), { });
			const auto& record     = admitted_record(*state, "interrupted reply");
			expect(!submission.Result.has_value() && submission.MutationAttempted
					   && submission.Reconciliation.has_value()
					   && submission.Reconciliation->size() == aBaseline.size() + 1U
					   && record.State == application::review_mutation_recovery_state::unresolved
					   && record.Transmission == application::review_mutation_recovery_transmission::possibly_transmitted
					   && record.BaselineExactCommentIds.has_value()
					   && record.BaselineExactCommentIds->size() == aBaseline.size(),
				   "an interrupted reply leaves an unresolved, possibly transmitted attempt over its exact baseline");
			expect_wires(transport.Requests, reply_course_wires(), "interrupted reply");
			return state;
		};
		const auto recover = [](const std::shared_ptr<fake_recovery_state>& aState,
								const std::vector<std::size_t>&             aThread,
								const std::string_view                      aCourse) {
			auto transport = fake_transport{ };
			script_reply_recovery(transport, aThread);
			auto session = review_mutation_session{
				transport, configuration(), mutation_lease(), make_recovery(aState)
			};
			auto submission = session.submit_and_reconcile(reply_request(), { });
			expect(!submission.MutationAttempted && submission.Reconciliation.has_value()
					   && submission.Reconciliation->size() == aThread.size() + 1U,
				   std::string{ aCourse } + ": the restarted session observes the thread and never writes");
			expect_wires(transport.Requests, reply_recovery_wires(), aCourse);
			return submission;
		};

		for (const auto& baseline : { std::vector<std::size_t>{ }, std::vector<std::size_t>{ 44U } }) {
			auto landed = interrupt(baseline);
			auto thread = baseline;
			thread.push_back(45U);
			const auto  recovered = recover(landed, thread, "landed reply after restart");
			const auto& resolved  = admitted_record(*landed, "landed reply after restart");
			expect(recovered.Result.has_value() && recovered.Result->Duplicate
					   && recovered.Result->ServerCommentId == "PRRC_reply_45"
					   && resolved.State == application::review_mutation_recovery_state::succeeded
					   && resolved.Receipt.has_value() && resolved.Receipt->ServerCommentId == "PRRC_reply_45",
				   "a reply that landed is confirmed from the thread alone, as the one exact reply new to the baseline");

			auto        unlanded = interrupt(baseline);
			const auto  absent   = recover(unlanded, baseline, "unlanded reply after restart");
			const auto& pending  = admitted_record(*unlanded, "unlanded reply after restart");
			expect(!absent.Result.has_value()
					   && pending.State == application::review_mutation_recovery_state::unresolved
					   && !pending.Receipt.has_value(),
				   "a reply the thread does not show stays unresolved, and an earlier identical reply is never adopted");
		}
	}

	// [[BPR-1745]]. A reply to an outdated thread is bound to the
	// thread, not a line: its anchor is the thread-bound one, its path and
	// commit the thread's own (the commit it was written on). GitHub answers
	// it with `line: null` on that commit, as BPR-Test#133 did live on
	// 2026-10-22, and its thread observation shows it the same way.
	[[nodiscard]] auto outdated_commit() -> core::git_commit_oid
	{
		return commit(0x5AU);
	}

	[[nodiscard]] auto thread_bound_reply_request() -> application::review_mutation_request
	{
		auto reply                = reply_request();
		reply.Proposal.Anchor     = core::thread_reply_anchor(reply.Proposal.Anchor.Comparison);
		reply.LiveBinding->Anchor = { .Semantic = reply.Proposal.Anchor, .Path = "fixture/review.txt", .Commit = outdated_commit() };
		reply.IdempotencyKey      = application::idempotency_key_for(reply.Proposal, reply.Target);
		return reply;
	}

	[[nodiscard]] auto outdated_reply_response(const bool aWithLine = false, const std::optional<core::git_commit_oid>& aOn = std::nullopt) -> github_mutation_wire_completion
	{
		return github_mutation_wire_success{
			.Response = {
				.Status = 200,
				.Body   = std::string{ "{\"data\":{\"addPullRequestReviewThreadReply\":{\"comment\":{"
									   "\"id\":\"PRRC_reply_45\",\"databaseId\":45,\"body\":\"Please rename this.\","
									   "\"path\":\"fixture/review.txt\",\"line\":" }
					+ (aWithLine ? "13" : "null") + ",\"commit\":{\"oid\":\""
					+ std::string{ core::canonical_hex(aOn.value_or(outdated_commit())).view() }
					+ "\"},\"author\":{\"login\":\"fixture-reviewer\"},\"viewerDidAuthor\":true,"
					+ designated_pull_request_json() + "}}}}",
			},
		};
	}

	// The outdated thread: its root by someone else and our replies, all
	// with no line, on the commit the thread was written on. [[BPR-2112]].
	// Or a current thread's, on line 13 of the head.
	[[nodiscard]] auto outdated_thread_comments(const std::vector<std::size_t>& aOurReplies, const std::optional<core::git_commit_oid>& aCurrentOn = std::nullopt) -> github_mutation_wire_completion
	{
		const auto commit = "{\"oid\":\"" + std::string{ core::canonical_hex(aCurrentOn.value_or(outdated_commit())).view() } + "\"}";
		const auto line   = std::string{ aCurrentOn ? "13" : "null" };
		auto       nodes  = "{\"id\":\"PRRC_fixture_40\",\"fullDatabaseId\":\"40\",\"body\":\"Root comment.\","
							"\"path\":\"fixture/review.txt\",\"line\":"
			+ line + ",\"commit\":" + commit + ",\"viewerDidAuthor\":false,\"author\":{\"login\":\"someone-else\",\"databaseId\":23,\"id\":\"MDQ6VXNlcjIz\"}}";
		for (const auto reply : aOurReplies) {
			nodes += ",{\"id\":\"PRRC_reply_" + std::to_string(reply) + "\",\"fullDatabaseId\":\"" + std::to_string(reply)
				+ "\",\"body\":\"Please rename this.\",\"path\":\"fixture/review.txt\",\"line\":" + line + ",\"commit\":" + commit
				+ ",\"viewerDidAuthor\":true,\"author\":{\"login\":\"fixture-reviewer\",\"databaseId\":22,\"id\":\"MDQ6VXNlcjIy\"}}";
		}
		return github_mutation_wire_success{
			.Response = {
				.Status = 200,
				.Body   = "{\"data\":{\"node\":{\"id\":\"PRRT_fixture_1\",\"diffSide\":\"RIGHT\","
					+ designated_pull_request_json()
					+ ",\"comments\":{\"pageInfo\":{\"hasNextPage\":false},\"nodes\":[" + nodes + "]}}}}",
			},
		};
	}

	void script_outdated_reply_course(fake_transport& aTransport, github_mutation_wire_completion aWrite, const std::vector<std::size_t>& aAfter)
	{
		aTransport.answer(graphql("ObserveThread"), thread_observation_response(true));
		aTransport.answer(graphql("ObserveThreadComments"), outdated_thread_comments({ }));
		aTransport.answer(viewer_get(), viewer_response());
		aTransport.answer(pull_request_get(), target_response());
		aTransport.answer(graphql("ReplyToThread"), std::move(aWrite));
		aTransport.answer(graphql("ObserveThreadComments"), outdated_thread_comments(aAfter));
	}

	/// An owner-private root for the SQLite journal, removed when it goes.
	struct journal_root
	{
		tests::sqlite_contract::scratch_root Root{ "outdated-reply-journal" };
		const std::filesystem::path&         Path = Root.path();
	};

	void test_an_outdated_threads_reply_is_bound_to_its_thread()
	{
		// The whole course through the SQLite journal: written once, answered
		// with no line, confirmed against the thread, recorded as the receipt.
		{
			const auto root      = journal_root{ };
			auto       transport = fake_transport{ };
			script_outdated_reply_course(transport, outdated_reply_response(), { 45U });
			auto       session    = review_mutation_session{ transport, configuration(), mutation_lease(), open_recovery(root.Path) };
			const auto submission = session.submit_and_reconcile(thread_bound_reply_request(), { });
			expect(submission.Result.has_value() && !submission.Result->Duplicate && submission.Result->ServerCommentId == "PRRC_reply_45"
					   && submission.MutationAttempted && submission.Reconciliation.has_value() && submission.Reconciliation->size() == 2U,
				   "an outdated thread's reply is written once and confirmed with no line, on the thread's own commit");
			expect_wires(transport.Requests, reply_course_wires(), "outdated thread reply");
			const auto& reply = transport.Requests[4].Wire;
			expect(reply.Body.find("PRRT_fixture_1") != std::string::npos && reply.Body.find("\"line\"") == std::string::npos,
				   "the write names the thread and no line");
			const auto stored = open_recovery(root.Path)->load(thread_bound_reply_request().IdempotencyKey);
			expect(stored && stored->has_value() && (**stored).State == application::review_mutation_recovery_state::succeeded
					   && (**stored).Receipt && (**stored).Receipt->ServerCommentId == "PRRC_reply_45"
					   && core::thread_bound_anchor((**stored).Anchor.Semantic) && (**stored).Anchor.Commit == outdated_commit(),
				   "the journal keeps the thread-bound anchor and the thread's commit with the receipt");
		}
		// An unclear outcome: the answer is lost. The journal keeps the
		// attempt, possibly sent; a restarted session decides it from the
		// thread alone and never writes again.
		{
			const auto root = journal_root{ };
			{
				auto transport = fake_transport{ };
				script_outdated_reply_course(transport, lost_answer(), { });
				auto       session    = review_mutation_session{ transport, configuration(), mutation_lease(), open_recovery(root.Path) };
				const auto submission = session.submit_and_reconcile(thread_bound_reply_request(), { });
				expect(!submission.Result.has_value() && submission.MutationAttempted, "the lost answer leaves the outcome unknown");
				const auto stored = open_recovery(root.Path)->load(thread_bound_reply_request().IdempotencyKey);
				expect(stored && stored->has_value() && (**stored).State == application::review_mutation_recovery_state::unresolved
						   && (**stored).Transmission == application::review_mutation_recovery_transmission::possibly_transmitted,
					   "the journal keeps the attempt unresolved and possibly sent");
			}
			auto transport = fake_transport{ };
			transport.answer(viewer_get(), viewer_response());
			transport.answer(pull_request_get(), target_response());
			transport.answer(graphql("ObserveThreadComments"), outdated_thread_comments({ 45U }));
			auto       session   = review_mutation_session{ transport, configuration(), mutation_lease(), open_recovery(root.Path) };
			const auto recovered = session.submit_and_reconcile(thread_bound_reply_request(), { });
			expect(recovered.Result.has_value() && recovered.Result->Duplicate && recovered.Result->ServerCommentId == "PRRC_reply_45" && !recovered.MutationAttempted,
				   "the restarted session finds the reply with no line in its thread and confirms it without writing");
			expect_wires(transport.Requests, reply_recovery_wires(), "outdated reply after restart");
		}
		// An answer with a line is not the reply asked for, and a reply on a
		// line answered with none is not either: neither is confirmed.
		{
			auto transport = fake_transport{ };
			script_outdated_reply_course(transport, outdated_reply_response(true), { });
			auto       state      = std::make_shared<fake_recovery_state>();
			auto       session    = review_mutation_session{ transport, configuration(), mutation_lease(), make_recovery(state) };
			const auto submission = session.submit_and_reconcile(thread_bound_reply_request(), { });
			const auto found      = state->Records.find(thread_bound_reply_request().IdempotencyKey);
			expect(!submission.Result.has_value() && found != state->Records.end() && found->second.State == application::review_mutation_recovery_state::unresolved,
				   "a thread-bound reply answered on a line is never confirmed");
		}
		// [[BPR-2112]]. A reply bound to a thread that is not outdated is
		// answered on the thread's line, on the head, and found there again.
		{
			const auto head      = target().Semantic.ExpectedHead;
			auto       transport = fake_transport{ };
			transport.answer(graphql("ObserveThread"), thread_observation_response(true));
			transport.answer(graphql("ObserveThreadComments"), outdated_thread_comments({ }, head));
			transport.answer(viewer_get(), viewer_response());
			transport.answer(pull_request_get(), target_response());
			transport.answer(graphql("ReplyToThread"), outdated_reply_response(true, head));
			transport.answer(graphql("ObserveThreadComments"), outdated_thread_comments({ 45U }, head));
			auto       session    = review_mutation_session{ transport, configuration(), mutation_lease(), make_recovery() };
			const auto submission = session.submit_and_reconcile(thread_bound_reply_request(), { });
			expect(submission.Result.has_value() && !submission.Result->Duplicate && submission.Result->ServerCommentId == "PRRC_reply_45" && submission.MutationAttempted,
				   "a current thread's reply answered on its line, on the head, is confirmed");
		}
		{
			auto transport = fake_transport{ };
			transport.answer(graphql("ObserveThread"), thread_observation_response(true));
			transport.answer(graphql("ObserveThreadComments"), outdated_thread_comments({ }, commit(0x77U)));
			transport.answer(viewer_get(), viewer_response());
			transport.answer(pull_request_get(), target_response());
			transport.answer(graphql("ReplyToThread"), outdated_reply_response(true, commit(0x77U)));
			transport.answer(graphql("ObserveThreadComments"), outdated_thread_comments({ 45U }, commit(0x77U)));
			auto       state      = std::make_shared<fake_recovery_state>();
			auto       session    = review_mutation_session{ transport, configuration(), mutation_lease(), make_recovery(state) };
			const auto submission = session.submit_and_reconcile(thread_bound_reply_request(), { });
			expect(!submission.Result.has_value(), "a thread-bound reply answered on a line of another commit is never confirmed");
		}
		{
			auto transport = fake_transport{ };
			script_reply_course(transport, { }, outdated_reply_response(), { });
			auto       session    = review_mutation_session{ transport, configuration(), mutation_lease(), make_recovery() };
			const auto submission = session.submit_and_reconcile(reply_request(), { });
			expect(!submission.Result.has_value(), "a reply on a line answered with no line is never confirmed");
		}
		// Only a reply may be bound to its thread.
		auto comment                   = thread_bound_reply_request();
		comment.Proposal.ReplyToThread = std::nullopt;
		comment.IdempotencyKey         = application::idempotency_key_for(comment.Proposal, comment.Target);
		expect(!compile_review_comment_request(comment, application::github_server_contract::github_com_2022_11_28).has_value(),
			   "a new comment with the thread-bound anchor compiles to nothing");
		expect(compile_review_comment_request(thread_bound_reply_request(), application::github_server_contract::github_com_2022_11_28).has_value(),
			   "the thread-bound reply compiles to the thread reply");
	}

	// [[BPR-0879]]. The coordinator needs a port. The session is the exact
	// production protocol without the concrete provider, which a test binary
	// must not link (live_mutation_isolation), so the port forwards to the
	// session rather than to make_live_review_mutation_provider.
	class session_port final : public application::review_mutation_port
	{
	public:
		explicit session_port(review_mutation_session& aSession) noexcept
			: Session{ &aSession }
		{
		}

		auto observe_target() -> std::expected<
			core::review_mutation_target,
			application::review_mutation_failure> override
		{
			return Session->observe_target();
		}

		auto observe_target(const std::stop_token aStop) -> std::expected<
			core::review_mutation_target,
			application::review_mutation_failure> override
		{
			return Session->observe_target(aStop);
		}

		auto submit(const application::review_mutation_request& aRequest)
			-> std::expected<
				application::review_mutation_receipt,
				application::review_mutation_failure> override
		{
			return Session->submit(aRequest);
		}

		auto submit(
			const application::review_mutation_request& aRequest,
			const std::stop_token                       aStop)
			-> std::expected<
				application::review_mutation_receipt,
				application::review_mutation_failure> override
		{
			return Session->submit(aRequest, aStop);
		}

		auto submit_and_reconcile(
			const application::review_mutation_request& aRequest,
			const std::stop_token                       aStop)
			-> application::review_mutation_submission override
		{
			return Session->submit_and_reconcile(aRequest, aStop);
		}

		auto resolve_thread(
			const application::review_thread_resolution_request& aRequest,
			const std::stop_token                                aStop)
			-> std::expected<
				application::review_thread_resolution_receipt,
				application::review_mutation_failure> override
		{
			return Session->resolve_thread(aRequest, aStop);
		}

		auto set_reaction(
			const application::review_reaction_request& aRequest,
			const std::stop_token                       aStop)
			-> std::expected<
				application::review_reaction_receipt,
				application::review_mutation_failure> override
		{
			return Session->set_reaction(aRequest, aStop);
		}

		auto edit_description(
			const application::review_description_request& aRequest,
			const std::stop_token                          aStop)
			-> std::expected<
				application::review_description_receipt,
				application::review_mutation_failure> override
		{
			return Session->edit_description(aRequest, aStop);
		}

		auto reviewers(
			const application::review_reviewer_request& aRequest,
			const std::stop_token                       aStop)
			-> std::expected<
				application::review_reviewer_receipt,
				application::review_mutation_failure> override
		{
			return Session->reviewers(aRequest, aStop);
		}

		auto edit_comment(
			const application::review_comment_edit_request& aRequest,
			const std::stop_token                           aStop)
			-> std::expected<
				application::review_comment_edit_receipt,
				application::review_mutation_failure> override
		{
			return Session->edit_comment(aRequest, aStop);
		}

		auto change_draft_state(
			const application::review_draft_state_request& aRequest,
			const std::stop_token                          aStop)
			-> std::expected<
				application::review_draft_state_receipt,
				application::review_mutation_failure> override
		{
			return Session->change_draft_state(aRequest, aStop);
		}

		auto change_auto_merge(
			const application::review_auto_merge_request& aRequest,
			const std::stop_token                         aStop)
			-> std::expected<
				application::review_auto_merge_receipt,
				application::review_mutation_failure> override
		{
			return Session->change_auto_merge(aRequest, aStop);
		}

		[[nodiscard]] auto capabilities() const
			-> application::review_provider_capabilities override
		{
			return { };
		}

	private:
		review_mutation_session* Session = nullptr;
	};

	/// [[BPR-1572]]. A single LEFT comment on a stacked pull request whose base
	/// branch names another merge base than the comparison base. The base
	/// branch only moved forward: GitHub still numbers LEFT in the recorded
	/// base's merge base and the comment is sent. Rewritten, a commit count
	/// other than the recorded base's, or GitHub replacing the recorded base
	/// with the branch tip while the merge-base answers are asked (the pull
	/// request read again names the tip): `target_moved`, nothing sent. The
	/// ancestry is asked of the exact tip the base branch's answer resolved.
	void test_a_left_comment_on_a_stacked_pull_request()
	{
		enum class course : std::uint8_t { forward,
										   rewritten,
										   count_differs,
										   reset,
										   agree_head_moves,
										   agree_target_fails,
										   agree_both_move };
		const auto recorded = std::string{ core::canonical_hex(target().BaseOid).view() };
		const auto head     = std::string{ core::canonical_hex(target().Semantic.ExpectedHead).view() };
		const auto tip      = std::string(40U, 'b');
		const auto base     = commit(0x5aU);
		const auto compare  = [](const std::string& aPair, const std::string& aBase, const std::string& aMergeBase, const std::string_view aAhead = "") -> github_mutation_wire_completion {
			auto body = std::string{ "{\"url\":\"https://api.github.com/repos/MikeMarcin/BPR-Test/compare/" };
			body.append(aPair).append("\",").append(aAhead).append("\"base_commit\":{\"sha\":\"").append(aBase).append("\"},\"merge_base_commit\":{\"sha\":\"").append(aMergeBase).append("\"}}");
			return github_mutation_wire_success{ .Response = { .Status = 200, .Body = std::move(body) } };
		};
		const auto counted = [](github_mutation_wire_completion aTarget, const std::string_view aReplaceBase = "") {
			auto& body = std::get<github_mutation_wire_success>(aTarget).Response.Body;
			body.insert(body.find(R"("head")"), R"("commits":2,)");
			if (!aReplaceBase.empty()) {
				const auto recordedBase = std::string{ core::canonical_hex(target().BaseOid).view() };
				body.replace(body.find(recordedBase), recordedBase.size(), aReplaceBase);
			}
			return aTarget;
		};
		for (const auto which : { course::forward, course::rewritten, course::count_differs, course::reset, course::agree_head_moves, course::agree_target_fails, course::agree_both_move }) {
			const auto agrees         = which == course::agree_head_moves || which == course::agree_target_fails || which == course::agree_both_move;
			auto       stacked        = target();
			stacked.ComparisonBaseOid = base;
			auto configured           = configuration();
			configured.Target         = stacked;
			auto left                 = request();
			left.Proposal.Anchor.Side = core::diff_side::left;
			left.Proposal.Anchor.Line = 3U;
			left.Target               = stacked.Semantic;
			left.IdempotencyKey       = application::idempotency_key_for(left.Proposal, stacked.Semantic);
			left.LiveBinding->Target  = stacked;
			// A single comment names the head as its commit; LEFT numbers the line
			// in the comparison base.
			left.LiveBinding->Anchor = { .Semantic = left.Proposal.Anchor, .Path = "fixture/review.txt", .Commit = stacked.Semantic.ExpectedHead };

			auto transport = fake_transport{ };
			transport.answer(comments_get(), comment_list_response(0U));
			transport.answer(viewer_get(), viewer_response());
			transport.answer(pull_request_get(), counted(target_response()));
			const auto pair = [](const std::string_view aFrom, const std::string_view aTo) { return std::string{ aFrom }.append("...").append(aTo); };
			const auto path = [](const std::string& aPair) { return std::string{ "/repos/MikeMarcin/BPR-Test/compare/" }.append(aPair).append("?page=2&per_page=1"); };
			transport.answer({ .Method = http_method::get, .Path = path(pair("main", head)) },
							 compare(pair("main", head), tip, agrees ? std::string{ core::canonical_hex(base).view() } : std::string(40U, 'c')));
			transport.answer({ .Method = http_method::get, .Path = path(pair(recorded, head)) },
							 compare(pair(recorded, head), recorded, std::string{ core::canonical_hex(base).view() },
									 which == course::count_differs ? R"("ahead_by":3,)" : R"("ahead_by":2,)"));
			transport.answer({ .Method = http_method::get, .Path = path(pair(recorded, tip)) },
							 compare(pair(recorded, tip), recorded, which == course::rewritten ? std::string(40U, 'e') : recorded));
			if (which == course::agree_head_moves) {
				transport.answer(pull_request_get(), target_response(1'328'277'631U, commit(0x77U)));
			} else if (which == course::agree_both_move) {
				// The recorded base and the head both moved: the pull request
				// moved, `target_moved`, as a moved recorded base alone is; a
				// moved head alone is a stale head.
				auto  both = target_response(1'328'277'631U, commit(0x77U));
				auto& body = std::get<github_mutation_wire_success>(both).Response.Body;
				body.replace(body.find(recorded), recorded.size(), tip);
				transport.answer(pull_request_get(), std::move(both));
			} else if (which == course::agree_target_fails) {
				transport.answer(pull_request_get(), github_mutation_wire_success{ .Response = { .Status = 500, .Body = R"({"message":"fixture failure"})" } });
			} else {
				transport.answer(pull_request_get(), counted(target_response(), which == course::reset ? tip : ""));
			}
			transport.answer(comment_post(), comment_response());
			transport.answer(comments_get(), comment_list_response());
			auto       session = review_mutation_session{ transport, configured, mutation_lease(), make_recovery() };
			const auto result  = session.submit(left);
			const auto sent    = std::ranges::any_of(transport.Requests, [](const auto& aRequest) { return aRequest.Wire.Operation == review_mutation_operation::create_review_comment; });
			const auto asked   = std::ranges::count_if(transport.Requests, [](const auto& aRequest) { return aRequest.Wire.Operation == review_mutation_operation::observe_pull_request; }) == 2
				&& std::ranges::count_if(transport.Requests, [](const auto& aRequest) { return aRequest.Wire.Operation == review_mutation_operation::observe_base_ancestry; }) == (agrees ? 0 : 1);
			if (agrees) {
				// The pull request is read again after an agreeing merge base
				// too, and classified as the first read is.
				expect(asked && !sent && !result
						   && result.error()
							   == (which == course::agree_head_moves      ? application::review_mutation_failure::stale_head
									   : which == course::agree_both_move ? application::review_mutation_failure::target_moved
																		  : application::review_mutation_failure::unavailable),
					   "after an agreeing merge base a moved head is a stale head and a failing read unavailable; nothing is sent");
			} else if (which == course::forward) {
				expect(asked && sent, "a base branch that only moved forward keeps a LEFT comment's line and the comment is sent");
			} else {
				expect(asked && !sent && !result && result.error() == application::review_mutation_failure::target_moved,
					   "a rewritten base branch, a differing commit count or a recorded base replaced under the reads sends nothing");
			}
		}
	}

	// [[BPR-0879]]. The coordinator applies one rule to every write it makes,
	// and a resolution POST is counted as the submission it is. Counting only
	// the attempt let diagnostics report zero submissions after a real write.
	/// [[BPR-1741]]. A reaction subject's state as GitHub answers it:
	/// a review comment of the designated pull request (or another), its
	/// permission, and the viewer's thumbs up with a count.
	[[nodiscard]] auto reaction_subject_json(const bool aDesignated, const bool aMine, const std::uint32_t aCount, const bool aCanReact = true) -> std::string
	{
		auto groups = std::string{ R"([{"content":"THUMBS_UP","viewerHasReacted":)" } + (aMine ? "true" : "false") + R"(,"reactors":{"totalCount":)"
			+ std::to_string(aCount) + R"(,"nodes":[)" + (aMine ? R"({"__typename":"User","login":"fixture-reviewer"})" : "") + R"(]}},)"
			+ R"({"content":"HEART","viewerHasReacted":false,"reactors":{"totalCount":0,"nodes":[]}}])";
		return R"({"__typename":"PullRequestReviewComment","id":"PRRC_fixture_1","viewerCanReact":)" + std::string{ aCanReact ? "true" : "false" }
		+ R"(,"reactionGroups":)" + groups + "," + (aDesignated ? designated_pull_request_json() : foreign_pull_request_json()) + "}";
	}

	[[nodiscard]] auto reaction_observation_response(const bool aDesignated, const bool aMine, const std::uint32_t aCount, const bool aCanReact = true)
		-> github_mutation_wire_completion
	{
		return github_mutation_wire_success{ .Response = { .Status = 200, .Body = R"({"data":{"node":)" + reaction_subject_json(aDesignated, aMine, aCount, aCanReact) + "}}" } };
	}

	[[nodiscard]] auto reaction_write_response(const bool aAdd, const std::uint32_t aCount, const bool aDesignated = true) -> github_mutation_wire_completion
	{
		return github_mutation_wire_success{ .Response = {
												 .Status = 200,
												 .Body   = std::string{ R"({"data":{")" } + (aAdd ? "addReaction" : "removeReaction")
													 + R"(":{"reaction":{"content":"THUMBS_UP"},"subject":)" + reaction_subject_json(aDesignated, aAdd, aCount) + "}}}",
											 } };
	}

	[[nodiscard]] auto reaction_request(const bool aAdd) -> application::review_reaction_request
	{
		return {
			.Target         = target().Semantic,
			.ActingIdentity = identity().Account,
			.Subject        = "PRRC_fixture_1",
			.Content        = core::reaction_content::thumbs_up,
			.Add            = aAdd,
			.LiveBinding    = application::review_mutation_live_binding{
				.Target         = target(),
				.ActingIdentity = identity(),
			},
		};
	}

	[[nodiscard]] auto count_operation(const fake_transport& aTransport, const review_mutation_operation aOperation) -> std::size_t
	{
		return static_cast<std::size_t>(std::ranges::count_if(aTransport.Requests, [aOperation](const auto& aWire) { return aWire.Wire.Operation == aOperation; }));
	}

	// [[BPR-1741]]. A reaction is bound to the designated pull request
	// before it is written, is not written when GitHub already shows it, and
	// takes GitHub's own answer for the counts.
	void test_a_reaction_is_observed_then_written_once()
	{
		for (const auto add : { true, false }) {
			auto transport = fake_transport{ };
			transport.answer(graphql("ObserveReactionSubject"), reaction_observation_response(true, !add, add ? 2U : 3U));
			transport.answer(graphql(add ? "AddReaction" : "RemoveReaction"), reaction_write_response(add, add ? 3U : 2U));
			auto       session = review_mutation_session{ transport, configuration(), mutation_lease(), make_recovery() };
			const auto receipt = session.set_reaction(reaction_request(add));
			expect(receipt.has_value() && receipt->Subject == "PRRC_fixture_1" && receipt->Reacted == add && receipt->Written && !receipt->ConfirmedByReadBack
					   && receipt->Reactions.Groups.size() == 1U && receipt->Reactions.Groups[0].Count == (add ? 3U : 2U)
					   && transport.Requests.size() == 2U && transport.Requests[0].Wire.Operation == review_mutation_operation::observe_reaction_subject
					   && transport.Requests[1].Wire.Operation == (add ? review_mutation_operation::add_reaction : review_mutation_operation::remove_reaction),
				   "a reaction inside the designated pull request is observed, then written once, and GitHub's counts come back");
		}

		auto already = fake_transport{ };
		already.answer(graphql("ObserveReactionSubject"), reaction_observation_response(true, true, 4U));
		auto       alreadySession = review_mutation_session{ already, configuration(), mutation_lease(), make_recovery() };
		const auto kept           = alreadySession.set_reaction(reaction_request(true));
		expect(kept.has_value() && kept->Reacted && !kept->Written && kept->Reactions.Groups[0].Count == 4U && already.Requests.size() == 1U,
			   "a reaction GitHub already shows is not written again");

		auto foreign = fake_transport{ };
		foreign.answer(graphql("ObserveReactionSubject"), reaction_observation_response(false, false, 0U));
		auto       foreignSession = review_mutation_session{ foreign, configuration(), mutation_lease(), make_recovery() };
		const auto refused        = foreignSession.set_reaction(reaction_request(true));
		expect(!refused && refused.error() == application::review_mutation_failure::undesignated_target && foreign.Requests.size() == 1U,
			   "a comment outside the designated pull request is refused before any write");

		auto forbidden = fake_transport{ };
		forbidden.answer(graphql("ObserveReactionSubject"), reaction_observation_response(true, false, 1U, false));
		auto       forbiddenSession = review_mutation_session{ forbidden, configuration(), mutation_lease(), make_recovery() };
		const auto denied           = forbiddenSession.set_reaction(reaction_request(true));
		expect(!denied && denied.error() == application::review_mutation_failure::refused_by_server && forbidden.Requests.size() == 1U,
			   "a comment GitHub says the viewer may not react to is not written");

		auto gone = fake_transport{ };
		gone.answer(graphql("ObserveReactionSubject"), github_mutation_wire_success{ .Response = { .Status = 200, .Body = R"({"data":{"node":null}})" } });
		auto       goneSession = review_mutation_session{ gone, configuration(), mutation_lease(), make_recovery() };
		const auto missing     = goneSession.set_reaction(reaction_request(true));
		expect(!missing && missing.error() == application::review_mutation_failure::target_unavailable && gone.Requests.size() == 1U,
			   "a comment GitHub no longer shows is unavailable");

		auto mismatched = fake_transport{ };
		mismatched.answer(graphql("ObserveReactionSubject"), reaction_observation_response(true, false, 0U));
		mismatched.answer(graphql("AddReaction"), reaction_write_response(true, 1U, false));
		auto       mismatchedSession = review_mutation_session{ mismatched, configuration(), mutation_lease(), make_recovery() };
		const auto other             = mismatchedSession.set_reaction(reaction_request(true));
		expect(!other && other.error() == application::review_mutation_failure::undesignated_target && mismatched.Requests.size() == 2U,
			   "an answer naming another pull request is an undesignated target, and nothing is sent twice");
	}

	// [[BPR-1741]]. An ambiguous reaction or resolution is confirmed by
	// reading its state back once, never by sending it again.
	void test_an_ambiguous_change_is_confirmed_by_reading_it_back()
	{
		const auto lost = github_mutation_wire_error{
			.Failure      = application::review_mutation_failure::unavailable,
			.Transmission = github_mutation_transmission::indeterminate,
		};
		for (const auto took : { true, false }) {
			auto transport = fake_transport{ };
			transport.answer(graphql("ObserveReactionSubject"), reaction_observation_response(true, false, 1U));
			transport.answer(graphql("AddReaction"), lost);
			transport.answer(graphql("ObserveReactionSubject"), reaction_observation_response(true, took, took ? 2U : 1U));
			auto       session = review_mutation_session{ transport, configuration(), mutation_lease(), make_recovery() };
			const auto result  = session.set_reaction(reaction_request(true));
			expect(transport.Requests.size() == 3U && count_operation(transport, review_mutation_operation::add_reaction) == 1U,
				   "an ambiguous reaction is observed once more and never sent twice");
			if (took) {
				expect(result.has_value() && result->Reacted && result->Written && result->ConfirmedByReadBack && result->Reactions.Groups[0].Count == 2U,
					   "GitHub showing the reaction after a lost answer confirms it");
			} else {
				expect(!result && result.error() == application::review_mutation_failure::not_confirmed,
					   "GitHub not showing it is named not_confirmed");
			}
		}
		auto unreadable = fake_transport{ };
		unreadable.answer(graphql("ObserveReactionSubject"), reaction_observation_response(true, true, 1U));
		unreadable.answer(graphql("RemoveReaction"), github_mutation_wire_success{ .Response = { .Status = 200, .Body = "{" } });
		unreadable.answer(graphql("ObserveReactionSubject"), reaction_observation_response(true, false, 0U));
		auto       unreadableSession = review_mutation_session{ unreadable, configuration(), mutation_lease(), make_recovery() };
		const auto removed           = unreadableSession.set_reaction(reaction_request(false));
		expect(removed.has_value() && !removed->Reacted && removed->ConfirmedByReadBack && removed->Reactions.Groups.empty(),
			   "an unreadable answer is settled by the state read back");

		for (const auto took : { true, false }) {
			auto transport = fake_transport{ };
			transport.answer(graphql("ObserveThread"), thread_observation_response(true, false));
			transport.answer(graphql("ResolveThread"), lost);
			transport.answer(graphql("ObserveThread"), thread_observation_response(true, took));
			auto       session = review_mutation_session{ transport, configuration(), mutation_lease(), make_recovery() };
			const auto result  = session.resolve_thread(resolution_request(true));
			expect(transport.Requests.size() == 3U && count_operation(transport, review_mutation_operation::resolve_review_thread) == 1U,
				   "an ambiguous resolution is observed once more and never sent twice");
			expect(took ? (result.has_value() && result->Resolved) : (!result && result.error() == application::review_mutation_failure::not_confirmed),
				   took ? "a thread GitHub shows resolved after a lost answer is resolved" : "a thread still open is named not_confirmed");
		}
		auto resolved = fake_transport{ };
		resolved.answer(graphql("ObserveThread"), thread_observation_response(true, true));
		auto       resolvedSession = review_mutation_session{ resolved, configuration(), mutation_lease(), make_recovery() };
		const auto again           = resolvedSession.resolve_thread(resolution_request(true));
		expect(again.has_value() && again->Resolved && resolved.Requests.size() == 1U, "a thread GitHub already shows resolved is not resolved again");

		auto cancelled = fake_transport{ };
		cancelled.answer(graphql("ObserveReactionSubject"), reaction_observation_response(true, false, 0U));
		cancelled.answer(graphql("AddReaction"), github_mutation_wire_cancelled{ });
		auto       cancelledSession = review_mutation_session{ cancelled, configuration(), mutation_lease(), make_recovery() };
		const auto stopped          = cancelledSession.set_reaction(reaction_request(true));
		expect(!stopped && stopped.error() == application::review_mutation_failure::cancelled && cancelled.Requests.size() == 2U,
			   "a cancelled reaction is not read back; the next read reconciles it");
	}

	void test_the_coordinator_confirms_the_target_before_a_reaction()
	{
		auto transport = fake_transport{ };
		transport.answer(pull_request_get(), target_response());
		transport.answer(viewer_get(), viewer_response());
		transport.answer(graphql("ObserveReactionSubject"), reaction_observation_response(true, false, 0U));
		transport.answer(graphql("AddReaction"), reaction_write_response(true, 1U));
		auto       session     = review_mutation_session{ transport, configuration(), mutation_lease(), make_recovery() };
		auto       port        = session_port{ session };
		auto       coordinator = application::review_mutation_coordinator{ port, target(), identity() };
		const auto receipt     = coordinator.set_reaction("PRRC_fixture_1", core::reaction_content::thumbs_up, true);
		const auto counted     = coordinator.statistics();
		expect(receipt.has_value() && receipt->Reacted && counted.TargetObservations == 1U && counted.Submissions == 1U && transport.Requests.size() == 4U,
			   "the coordinator observes the target, then the provider observes the comment and reacts");
		expect(!coordinator.set_reaction("", core::reaction_content::thumbs_up, true).has_value(), "a nameless comment is refused before any read");
	}

	/// [[BPR-1774]]. The designated pull request (or another) as a
	/// description answer gives it: its body, GitHub's permission and time.
	[[nodiscard]] auto description_json(const std::string_view aBody, const bool aCan = true, const bool aDesignated = true) -> std::string
	{
		return std::string{ R"({"id":")" } + (aDesignated ? "PR_kwDOTyvof879G6NV" : "PR_kwDOTyvof879Gzzz") + R"(","databaseId":4246446933,"number":1,"body":")" + std::string{ aBody }
		+ R"(","viewerCanUpdate":)" + (aCan ? "true" : "false")
			+ R"(,"updatedAt":"2026-10-26T12:00:00Z","repository":{"id":"R_kgDOTyvofw","databaseId":1328277631,"nameWithOwner":"MikeMarcin/BPR-Test"}})";
	}

	[[nodiscard]] auto description_observation_response(const std::string_view aBody, const bool aCan = true, const bool aDesignated = true) -> github_mutation_wire_completion
	{
		return github_mutation_wire_success{ .Response = { .Status = 200, .Body = R"({"data":{"node":)" + description_json(aBody, aCan, aDesignated) + "}}" } };
	}

	[[nodiscard]] auto description_write_response(const std::string_view aBody, const bool aDesignated = true) -> github_mutation_wire_completion
	{
		return github_mutation_wire_success{ .Response = { .Status = 200, .Body = R"({"data":{"updatePullRequest":{"pullRequest":)" + description_json(aBody, true, aDesignated) + "}}}" } };
	}

	[[nodiscard]] auto description_request(std::string aOriginal = "Before.", std::string aBody = "After.") -> application::review_description_request
	{
		return {
			.Target         = target().Semantic,
			.ActingIdentity = identity().Account,
			.Original       = std::move(aOriginal),
			.Body           = std::move(aBody),
			.LiveBinding    = application::review_mutation_live_binding{
				.Target         = target(),
				.ActingIdentity = identity(),
			},
		};
	}

	// [[BPR-1774]]. A description is bound to the designated pull request
	// and observed before it is written; it is written exactly once, and a
	// body changed on GitHub since editing began is never overwritten.
	void test_a_description_is_observed_then_written_once()
	{
		auto transport = fake_transport{ };
		transport.answer(graphql("ObserveDescription"), description_observation_response("Before."));
		transport.answer(graphql("UpdateDescription"), description_write_response("After."));
		auto       session = review_mutation_session{ transport, configuration(), mutation_lease(), make_recovery() };
		const auto receipt = session.edit_description(description_request());
		expect(receipt.has_value() && receipt->Body == "After." && receipt->Written && !receipt->ConfirmedByReadBack && !receipt->Conflict
				   && receipt->UpdatedAt == "2026-10-26T12:00:00Z" && transport.Requests.size() == 2U
				   && transport.Requests[0].Wire.Operation == review_mutation_operation::observe_pull_request_description
				   && count_operation(transport, review_mutation_operation::update_pull_request_description) == 1U,
			   "the designated pull request is observed, then written once, and GitHub's answer comes back");

		auto changed = fake_transport{ };
		changed.answer(graphql("ObserveDescription"), description_observation_response("Someone else's."));
		auto       changedSession = review_mutation_session{ changed, configuration(), mutation_lease(), make_recovery() };
		const auto conflict       = changedSession.edit_description(description_request());
		expect(conflict.has_value() && conflict->Conflict && !conflict->Written && conflict->Body == "Someone else's." && changed.Requests.size() == 1U
				   && count_operation(changed, review_mutation_operation::update_pull_request_description) == 0U,
			   "a body changed on GitHub since editing began is a conflict: nothing is sent, and the newer body comes back");

		auto already = fake_transport{ };
		already.answer(graphql("ObserveDescription"), description_observation_response("After."));
		auto       alreadySession = review_mutation_session{ already, configuration(), mutation_lease(), make_recovery() };
		const auto kept           = alreadySession.edit_description(description_request());
		expect(kept.has_value() && !kept->Written && !kept->Conflict && kept->Body == "After." && already.Requests.size() == 1U,
			   "a body GitHub already has is not written again");

		auto forbidden = fake_transport{ };
		forbidden.answer(graphql("ObserveDescription"), description_observation_response("Before.", false));
		auto       forbiddenSession = review_mutation_session{ forbidden, configuration(), mutation_lease(), make_recovery() };
		const auto denied           = forbiddenSession.edit_description(description_request());
		expect(!denied && denied.error() == application::review_mutation_failure::refused_by_server && forbidden.Requests.size() == 1U,
			   "a pull request GitHub says the viewer may not update is not written");

		auto foreign = fake_transport{ };
		foreign.answer(graphql("ObserveDescription"), description_observation_response("Before.", true, false));
		auto       foreignSession = review_mutation_session{ foreign, configuration(), mutation_lease(), make_recovery() };
		const auto refused        = foreignSession.edit_description(description_request());
		expect(!refused && refused.error() == application::review_mutation_failure::undesignated_target && foreign.Requests.size() == 1U,
			   "an answer naming another pull request is refused before any write");

		auto mismatched = fake_transport{ };
		mismatched.answer(graphql("ObserveDescription"), description_observation_response("Before."));
		mismatched.answer(graphql("UpdateDescription"), description_write_response("After.", false));
		auto       mismatchedSession = review_mutation_session{ mismatched, configuration(), mutation_lease(), make_recovery() };
		const auto other             = mismatchedSession.edit_description(description_request());
		expect(!other && other.error() == application::review_mutation_failure::undesignated_target && mismatched.Requests.size() == 2U,
			   "a write answer naming another pull request is refused, and nothing is sent twice");

		auto huge = fake_transport{ };
		huge.answer(graphql("ObserveDescription"), description_observation_response("Before."));
		auto       hugeSession = review_mutation_session{ huge, configuration(), mutation_lease(), make_recovery() };
		const auto tooLong     = hugeSession.edit_description(description_request("Before.", std::string(maximum_description_request_bytes, 'a')));
		expect(!tooLong && tooLong.error() == application::review_mutation_failure::incompatible_body && huge.Requests.size() == 1U,
			   "a body too long to send is refused after the read and never sent");

		for (const auto took : { true, false }) {
			const auto lost = github_mutation_wire_error{
				.Failure      = application::review_mutation_failure::unavailable,
				.Transmission = github_mutation_transmission::indeterminate,
			};
			auto ambiguous = fake_transport{ };
			ambiguous.answer(graphql("ObserveDescription"), description_observation_response("Before."));
			ambiguous.answer(graphql("UpdateDescription"), lost);
			ambiguous.answer(graphql("ObserveDescription"), description_observation_response(took ? "After." : "Before."));
			auto       ambiguousSession = review_mutation_session{ ambiguous, configuration(), mutation_lease(), make_recovery() };
			const auto result           = ambiguousSession.edit_description(description_request());
			expect(ambiguous.Requests.size() == 3U && count_operation(ambiguous, review_mutation_operation::update_pull_request_description) == 1U,
				   "an ambiguous description write is observed once more and never sent twice");
			expect(took ? (result.has_value() && result->Written && result->ConfirmedByReadBack && result->Body == "After.")
						: (!result && result.error() == application::review_mutation_failure::not_confirmed),
				   took ? "the body read back after a lost answer confirms it" : "a body still the original is named not_confirmed");
		}

		auto cancelled = fake_transport{ };
		cancelled.answer(graphql("ObserveDescription"), description_observation_response("Before."));
		cancelled.answer(graphql("UpdateDescription"), github_mutation_wire_cancelled{ });
		auto       cancelledSession = review_mutation_session{ cancelled, configuration(), mutation_lease(), make_recovery() };
		const auto stopped          = cancelledSession.edit_description(description_request());
		expect(!stopped && stopped.error() == application::review_mutation_failure::cancelled && cancelled.Requests.size() == 2U,
			   "a cancelled description write is not read back; the next read reconciles it");

		auto coordinated = fake_transport{ };
		coordinated.answer(pull_request_get(), target_response());
		coordinated.answer(viewer_get(), viewer_response());
		coordinated.answer(graphql("ObserveDescription"), description_observation_response("Before."));
		coordinated.answer(graphql("UpdateDescription"), description_write_response("After."));
		auto       coordinatedSession = review_mutation_session{ coordinated, configuration(), mutation_lease(), make_recovery() };
		auto       port               = session_port{ coordinatedSession };
		auto       coordinator        = application::review_mutation_coordinator{ port, target(), identity() };
		const auto viaCoordinator     = coordinator.edit_description("Before.", "After.");
		expect(viaCoordinator.has_value() && viaCoordinator->Written && coordinator.statistics().TargetObservations == 1U && coordinator.statistics().Submissions == 1U
				   && coordinated.Requests.size() == 4U,
			   "the coordinator observes the target, then the provider observes the description and writes it");
	}

	/// [[BPR-1804]]. The designated pull request's reviewer facts, with the
	/// logins GitHub has open requests for.
	[[nodiscard]] auto reviewer_facts(const std::vector<std::string>& aRequested, const bool aDesignated) -> std::string
	{
		auto requests = std::string{ };
		for (const auto& login : aRequested) {
			// NOLINTNEXTLINE(performance-inefficient-string-concatenation): a fixture body, built once per reviewer.
			requests += std::string{ requests.empty() ? "" : "," } + R"({"requestedReviewer":{"__typename":"User","id":"U_)" + login + R"(","login":")" + login + R"("}})";
		}
		return std::string{ R"("id":")" } + (aDesignated ? "PR_kwDOTyvof879G6NV" : "PR_kwDOTyvof879Gzzz")
			+ R"(","databaseId":4246446933,"number":1,"author":{"login":"octo-author"},"reviewRequests":{"totalCount":)" + std::to_string(aRequested.size()) + R"(,"nodes":[)" + requests
			+ R"(]},"latestReviews":{"nodes":[{"author":{"login":"bea"}}]})";
	}

	[[nodiscard]] auto reviewer_observation_response(const std::vector<std::string>& aRequested, const bool aDesignated = true) -> github_mutation_wire_completion
	{
		return github_mutation_wire_success{ .Response = { .Status = 200, .Body = R"({"data":{"node":{)" + reviewer_facts(aRequested, aDesignated) + R"(,"repository":{"id":"R_kgDOTyvofw","databaseId":1328277631,"nameWithOwner":"MikeMarcin/BPR-Test","assignableUsers":{"nodes":[{"id":"U_sam","login":"sam","name":"Sam"}]}},"suggestedReviewers":[]}}})" } };
	}

	[[nodiscard]] auto reviewer_write_response(const std::vector<std::string>& aRequested, const bool aDesignated = true) -> github_mutation_wire_completion
	{
		return github_mutation_wire_success{ .Response = { .Status = 200, .Body = R"({"data":{"requestReviews":{"pullRequest":{)" + reviewer_facts(aRequested, aDesignated) + R"(,"repository":{"id":"R_kgDOTyvofw","databaseId":1328277631,"nameWithOwner":"MikeMarcin/BPR-Test"}}}}})" } };
	}

	[[nodiscard]] auto reviewer_request(const application::review_reviewer_operation aOperation, std::string aLogin = "sam") -> application::review_reviewer_request
	{
		auto result = application::review_reviewer_request{
			.Target         = target().Semantic,
			.ActingIdentity = identity().Account,
			.Operation      = aOperation,
			.LiveBinding    = application::review_mutation_live_binding{
				.Target         = target(),
				.ActingIdentity = identity(),
			},
		};
		if (aOperation == application::review_reviewer_operation::search) {
			result.Query = std::move(aLogin);
		} else {
			result.User  = "U_" + aLogin;
			result.Login = std::move(aLogin);
		}
		return result;
	}

	// [[BPR-1804]]. A search is one read. A request is observed first, then
	// written once; nothing is sent for an open request or the author, and an
	// ambiguous write is read back once and never sent again.
	void test_a_review_request_is_observed_then_written_once()
	{
		auto searching = fake_transport{ };
		searching.answer(graphql("ObserveReviewers"), reviewer_observation_response({ "rui" }));
		auto       searchSession = review_mutation_session{ searching, configuration(), mutation_lease(), make_recovery() };
		const auto found         = searchSession.reviewers(reviewer_request(application::review_reviewer_operation::search, "sa"));
		expect(found.has_value() && !found->Written && found->Answer.Matches.size() == 1U && found->Answer.Requested == std::vector<std::string>{ "rui" }
				   && searching.Requests.size() == 1U && count_operation(searching, review_mutation_operation::request_reviews) == 0U,
			   "a search is one read and writes nothing");

		auto transport = fake_transport{ };
		transport.answer(graphql("ObserveReviewers"), reviewer_observation_response({ }));
		transport.answer(graphql("RequestReviews"), reviewer_write_response({ "sam" }));
		auto       session = review_mutation_session{ transport, configuration(), mutation_lease(), make_recovery() };
		const auto receipt = session.reviewers(reviewer_request(application::review_reviewer_operation::request));
		expect(receipt.has_value() && receipt->Written && !receipt->ConfirmedByReadBack && receipt->Answer.Requested == std::vector<std::string>{ "sam" }
				   && transport.Requests.size() == 2U && transport.Requests[0].Wire.Operation == review_mutation_operation::observe_reviewers
				   && transport.Requests[0].Wire.Body.find(R"("query":"sam")") != std::string::npos
				   && count_operation(transport, review_mutation_operation::request_reviews) == 1U,
			   "the pull request is observed for the person, then the request is written once");

		auto open = fake_transport{ };
		open.answer(graphql("ObserveReviewers"), reviewer_observation_response({ "sam" }));
		auto       openSession = review_mutation_session{ open, configuration(), mutation_lease(), make_recovery() };
		const auto kept        = openSession.reviewers(reviewer_request(application::review_reviewer_operation::request));
		expect(kept.has_value() && !kept->Written && open.Requests.size() == 1U, "an open request is not written again");

		auto author = fake_transport{ };
		author.answer(graphql("ObserveReviewers"), reviewer_observation_response({ }));
		auto       authorSession = review_mutation_session{ author, configuration(), mutation_lease(), make_recovery() };
		const auto refusedAuthor = authorSession.reviewers(reviewer_request(application::review_reviewer_operation::request, "octo-author"));
		expect(!refusedAuthor && refusedAuthor.error() == application::review_mutation_failure::refused_by_server && author.Requests.size() == 1U,
			   "the author is never asked");

		auto dropped = fake_transport{ };
		dropped.answer(graphql("ObserveReviewers"), reviewer_observation_response({ }));
		dropped.answer(graphql("RequestReviews"), reviewer_write_response({ }));
		auto       droppedSession = review_mutation_session{ dropped, configuration(), mutation_lease(), make_recovery() };
		const auto silent         = droppedSession.reviewers(reviewer_request(application::review_reviewer_operation::request));
		expect(silent.has_value() && silent->Written && silent->Answer.Requested.empty() && dropped.Requests.size() == 2U,
			   "GitHub answering without the person is GitHub's answer, written once, for the core to say not added");

		auto refused = fake_transport{ };
		refused.answer(graphql("ObserveReviewers"), reviewer_observation_response({ }));
		refused.answer(graphql("RequestReviews"), github_mutation_wire_success{ .Response = { .Status = 200, .Body = R"({"data":{"requestReviews":null},"errors":[{"type":"FORBIDDEN"}]})" } });
		auto       refusedSession = review_mutation_session{ refused, configuration(), mutation_lease(), make_recovery() };
		const auto forbidden      = refusedSession.reviewers(reviewer_request(application::review_reviewer_operation::request));
		expect(!forbidden && forbidden.error() == application::review_mutation_failure::refused_by_server && refused.Requests.size() == 2U,
			   "a GraphQL refusal is refused by the server, not read back");

		auto foreign = fake_transport{ };
		foreign.answer(graphql("ObserveReviewers"), reviewer_observation_response({ }, false));
		auto       foreignSession = review_mutation_session{ foreign, configuration(), mutation_lease(), make_recovery() };
		const auto elsewhere      = foreignSession.reviewers(reviewer_request(application::review_reviewer_operation::request));
		expect(!elsewhere && elsewhere.error() == application::review_mutation_failure::undesignated_target && foreign.Requests.size() == 1U,
			   "an answer naming another pull request is refused before any write");

		for (const auto took : { true, false }) {
			const auto lost = github_mutation_wire_error{
				.Failure      = application::review_mutation_failure::unavailable,
				.Transmission = github_mutation_transmission::indeterminate,
			};
			auto ambiguous = fake_transport{ };
			ambiguous.answer(graphql("ObserveReviewers"), reviewer_observation_response({ }));
			ambiguous.answer(graphql("RequestReviews"), lost);
			ambiguous.answer(graphql("ObserveReviewers"), reviewer_observation_response(took ? std::vector<std::string>{ "sam" } : std::vector<std::string>{ }));
			auto       ambiguousSession = review_mutation_session{ ambiguous, configuration(), mutation_lease(), make_recovery() };
			const auto result           = ambiguousSession.reviewers(reviewer_request(application::review_reviewer_operation::request));
			expect(ambiguous.Requests.size() == 3U && count_operation(ambiguous, review_mutation_operation::request_reviews) == 1U,
				   "an ambiguous request is observed once more and never sent twice");
			expect(took ? (result.has_value() && result->Written && result->ConfirmedByReadBack)
						: (!result && result.error() == application::review_mutation_failure::not_confirmed),
				   took ? "the request read back after a lost answer confirms it" : "a request GitHub does not show is named not_confirmed");
		}

		auto coordinated = fake_transport{ };
		coordinated.answer(pull_request_get(), target_response());
		coordinated.answer(viewer_get(), viewer_response());
		coordinated.answer(graphql("ObserveReviewers"), reviewer_observation_response({ }));
		coordinated.answer(graphql("RequestReviews"), reviewer_write_response({ "sam" }));
		auto       coordinatedSession = review_mutation_session{ coordinated, configuration(), mutation_lease(), make_recovery() };
		auto       port               = session_port{ coordinatedSession };
		auto       coordinator        = application::review_mutation_coordinator{ port, target(), identity() };
		const auto viaCoordinator     = coordinator.reviewers(application::review_reviewer_operation::request, "", "U_sam", "sam");
		expect(viaCoordinator.has_value() && viaCoordinator->Written && coordinator.statistics().TargetObservations == 1U && coordinated.Requests.size() == 4U,
			   "the coordinator confirms the target before a request");
		coordinated.answer(graphql("ObserveReviewers"), reviewer_observation_response({ "sam" }));
		const auto searchedViaCoordinator = coordinator.reviewers(application::review_reviewer_operation::search, "sa", "", "");
		expect(searchedViaCoordinator.has_value() && coordinator.statistics().TargetObservations == 1U && coordinated.Requests.size() == 5U,
			   "a search confirms no target first: typing costs one read a query");
	}

	/// [[BPR-1809]]. The REST removal, and the pull request as it answers.
	[[nodiscard]] auto requested_reviewers_delete() -> scripted_request
	{
		return { .Method = http_method::delete_, .Path = "/repos/MikeMarcin/BPR-Test/pulls/1/requested_reviewers" };
	}

	[[nodiscard]] auto reviewer_removal_response(const std::vector<std::string>& aRequested, const std::uint64_t aPullRequest = 4'246'446'933U) -> github_mutation_wire_completion
	{
		auto users = std::string{ };
		for (const auto& login : aRequested) {
			// NOLINTNEXTLINE(performance-inefficient-string-concatenation): a fixture body, built once per reviewer.
			users += std::string{ users.empty() ? "" : "," } + R"({"login":")" + login + R"("})";
		}
		return github_mutation_wire_success{ .Response = { .Status = 200, .Body = R"({"id":)" + std::to_string(aPullRequest) + R"(,"node_id":"PR_kwDOTyvof879G6NV","number":1,"user":{"login":"octo-author"},"requested_reviewers":[)" + users + R"(],"base":{"repo":{"id":1328277631,"node_id":"R_kgDOTyvofw","full_name":"MikeMarcin/BPR-Test"}}})" } };
	}

	[[nodiscard]] auto reviewer_removal(std::string aLogin = "sam") -> application::review_reviewer_request
	{
		auto result      = reviewer_request(application::review_reviewer_operation::request, std::move(aLogin));
		result.Operation = application::review_reviewer_operation::remove;
		result.User.clear();
		return result;
	}

	// [[BPR-2543]]. A synthetic organization occupies the fixture
	// repository. The bare login "tools" is a different reviewer.
	void test_team_review_requests()
	{
		const auto observe = [](const bool aListed, const bool aDirectory) {
			auto facts = reviewer_facts({ "tools" }, true);
			if (aListed) {
				const auto count = facts.find(R"("totalCount":1)");
				facts.replace(count, 14U, R"("totalCount":2)");
				facts.insert(facts.find("[") + 1U, R"({"requestedReviewer":{"__typename":"Team","id":"T_tools","slug":"tools","organization":{"login":"MikeMarcin"}}},)");
			}
			const auto repository = aDirectory
				? R"("owner":{"__typename":"Organization","login":"MikeMarcin","teams":{"nodes":[{"id":"T_tools","slug":"tools","name":"Tools"}]}}})"
				: R"("assignableUsers":{"nodes":[]}},"suggestedReviewers":[])";
			return github_mutation_wire_success{ .Response = { .Status = 200, .Body = R"({"data":{"node":{)" + facts + R"(,"repository":{"id":"R_kgDOTyvofw","databaseId":1328277631,"nameWithOwner":"MikeMarcin/BPR-Test",)" + repository + "}}}" } };
		};
		auto ask          = reviewer_request(application::review_reviewer_operation::request, "MikeMarcin/tools");
		ask.User          = "T_tools";
		const auto remove = reviewer_removal("MikeMarcin/tools");
		auto       add    = requested_reviewers_delete();
		add.Method        = http_method::post;
		for (const auto adding : { true, false }) {
			const auto& request  = adding ? ask : remove;
			const auto  endpoint = adding ? add : requested_reviewers_delete();
			auto        current  = fake_transport{ };
			current.answer(graphql("ObserveReviewers"), observe(adding, adding));
			auto       currentSession = review_mutation_session{ current, configuration(), mutation_lease(), make_recovery() };
			const auto unchanged      = currentSession.reviewers(request);
			expect(unchanged && !unchanged->Written && current.Requests.size() == 1U, "an already settled team request costs one read");
			for (const auto lost : { true, false }) {
				auto transport = fake_transport{ };
				transport.answer(graphql("ObserveReviewers"), observe(!adding, adding));
				if (lost) {
					transport.answer(endpoint, github_mutation_wire_error{ .Failure = application::review_mutation_failure::unavailable, .Transmission = github_mutation_transmission::indeterminate });
					transport.answer(graphql("ObserveReviewers"), observe(adding, adding));
				} else {
					auto reply            = std::get<github_mutation_wire_success>(reviewer_removal_response({ "tools" }));
					reply.Response.Status = adding ? 201 : 200;
					reply.Response.Body.insert(1U, adding ? R"("requested_teams":[{"slug":"tools"}],)" : R"("requested_teams":[],)");
					transport.answer(endpoint, reply);
				}
				auto       session = review_mutation_session{ transport, configuration(), mutation_lease(), make_recovery() };
				const auto receipt = session.reviewers(request);
				expect(receipt && receipt->Written && receipt->ConfirmedByReadBack == lost && receipt->Answer.Requested.size() == (adding ? 2U : 1U) && receipt->Answer.Reviewed == std::vector<std::string>{ "bea" }, "a team change preserves user requests and reviews");
				expect(transport.Requests.size() == (lost ? 3U : 2U) && transport.Requests[1].Wire.Body == R"({"reviewers":[],"team_reviewers":["tools"]})" && count_operation(transport, adding ? review_mutation_operation::request_team_review : review_mutation_operation::remove_requested_reviewers) == 1U, "ambiguous team writes read back once and never repeat");
			}
		}
		auto stale = fake_transport{ };
		stale.answer(graphql("ObserveReviewers"), observe(false, true));
		auto staleSession  = review_mutation_session{ stale, configuration(), mutation_lease(), make_recovery() };
		ask.User           = "T_previous";
		const auto refused = staleSession.reviewers(ask);
		expect(!refused && refused.error() == application::review_mutation_failure::target_unavailable && stale.Requests.size() == 1U, "a reassigned slug is refused before a write");
		auto denied = fake_transport{ };
		denied.answer(graphql("ObserveReviewers"), github_mutation_wire_success{ .Response = { .Status = 200, .Body = R"({"errors":[{"type":"INSUFFICIENT_SCOPES"}]})" } });
		auto       deniedSession = review_mutation_session{ denied, configuration(), mutation_lease(), make_recovery() };
		const auto blocked       = deniedSession.reviewers(reviewer_request(application::review_reviewer_operation::search, "MikeMarcin/"));
		expect(!blocked && blocked.error() == application::review_mutation_failure::refused_by_server && denied.Requests.size() == 1U, "the sign-in scope is raised only for a refused directory lookup");
	}

	// [[BPR-1809]]. A removal is observed first and sent once, by REST with
	// its body; nothing is sent when no request is open, a refusal is not
	// read back, and an ambiguous removal is read back once and never sent
	// again.
	void test_a_review_request_removal_is_observed_then_written_once()
	{
		auto transport = fake_transport{ };
		transport.answer(graphql("ObserveReviewers"), reviewer_observation_response({ "sam", "rui" }));
		transport.answer(requested_reviewers_delete(), reviewer_removal_response({ "rui" }));
		auto       session = review_mutation_session{ transport, configuration(), mutation_lease(), make_recovery() };
		const auto receipt = session.reviewers(reviewer_removal());
		expect(receipt.has_value() && receipt->Written && !receipt->ConfirmedByReadBack && receipt->Answer.Requested == std::vector<std::string>{ "rui" }
				   && receipt->Answer.Reviewed == std::vector<std::string>{ "bea" },
			   "the removal's answer is GitHub's requests after it, the reviews kept from the read before");
		expect_wires(transport.Requests,
					 {
						 { http_method::post, "/graphql", review_mutation_operation::observe_reviewers, "query ObserveReviewers" },
						 { http_method::delete_, "/repos/MikeMarcin/BPR-Test/pulls/1/requested_reviewers", review_mutation_operation::remove_requested_reviewers, "" },
					 },
					 "a removal");
		expect(transport.Requests[0].Wire.Body.find(R"("query":"sam")") != std::string::npos && transport.Requests[1].Wire.Body == R"({"reviewers":["sam"]})",
			   "the person is observed, then withdrawn by login in the body");

		auto closed = fake_transport{ };
		closed.answer(graphql("ObserveReviewers"), reviewer_observation_response({ "rui" }));
		auto       closedSession = review_mutation_session{ closed, configuration(), mutation_lease(), make_recovery() };
		const auto none          = closedSession.reviewers(reviewer_removal());
		expect(none.has_value() && !none->Written && closed.Requests.size() == 1U && count_operation(closed, review_mutation_operation::remove_requested_reviewers) == 0U,
			   "no open request: nothing is sent");

		for (const auto native : { true, false }) {
			auto refused = fake_transport{ };
			refused.answer(graphql("ObserveReviewers"), reviewer_observation_response({ "sam" }));
			if (native) {
				refused.answer(requested_reviewers_delete(), github_mutation_wire_error{ .Failure = application::review_mutation_failure::refused_by_server, .Transmission = github_mutation_transmission::indeterminate, .HttpStatus = 422U });
			} else {
				refused.answer(requested_reviewers_delete(), github_mutation_wire_success{ .Response = { .Status = 422, .Body = R"({"message":"Validation Failed"})" } });
			}
			auto       refusedSession = review_mutation_session{ refused, configuration(), mutation_lease(), make_recovery() };
			const auto forbidden      = refusedSession.reviewers(reviewer_removal());
			expect(!forbidden && forbidden.error() == application::review_mutation_failure::refused_by_server && refused.Requests.size() == 2U,
				   "a REST refusal, as either connection carries it, is refused by the server, not read back");
		}

		auto foreign = fake_transport{ };
		foreign.answer(graphql("ObserveReviewers"), reviewer_observation_response({ "sam" }));
		foreign.answer(requested_reviewers_delete(), reviewer_removal_response({ }, 99U));
		auto       foreignSession = review_mutation_session{ foreign, configuration(), mutation_lease(), make_recovery() };
		const auto elsewhere      = foreignSession.reviewers(reviewer_removal());
		expect(!elsewhere && elsewhere.error() == application::review_mutation_failure::undesignated_target && foreign.Requests.size() == 2U,
			   "an answer naming another pull request is refused, not read back");

		for (const auto took : { true, false }) {
			const auto lost = github_mutation_wire_error{
				.Failure      = application::review_mutation_failure::unavailable,
				.Transmission = github_mutation_transmission::indeterminate,
			};
			auto ambiguous = fake_transport{ };
			ambiguous.answer(graphql("ObserveReviewers"), reviewer_observation_response({ "sam" }));
			ambiguous.answer(requested_reviewers_delete(), lost);
			ambiguous.answer(graphql("ObserveReviewers"), reviewer_observation_response(took ? std::vector<std::string>{ } : std::vector<std::string>{ "sam" }));
			auto       ambiguousSession = review_mutation_session{ ambiguous, configuration(), mutation_lease(), make_recovery() };
			const auto result           = ambiguousSession.reviewers(reviewer_removal());
			expect(ambiguous.Requests.size() == 3U && count_operation(ambiguous, review_mutation_operation::remove_requested_reviewers) == 1U,
				   "an ambiguous removal is observed once more and never sent twice");
			expect(took ? (result.has_value() && result->Written && result->ConfirmedByReadBack)
						: (!result && result.error() == application::review_mutation_failure::not_confirmed),
				   took ? "a read back without the person confirms the removal" : "a request GitHub still shows is named not_confirmed");
		}

		auto coordinated = fake_transport{ };
		coordinated.answer(pull_request_get(), target_response());
		coordinated.answer(viewer_get(), viewer_response());
		coordinated.answer(graphql("ObserveReviewers"), reviewer_observation_response({ "sam" }));
		coordinated.answer(requested_reviewers_delete(), reviewer_removal_response({ }));
		auto       coordinatedSession = review_mutation_session{ coordinated, configuration(), mutation_lease(), make_recovery() };
		auto       port               = session_port{ coordinatedSession };
		auto       coordinator        = application::review_mutation_coordinator{ port, target(), identity() };
		const auto viaCoordinator     = coordinator.reviewers(application::review_reviewer_operation::remove, "", "", "sam");
		expect(viaCoordinator.has_value() && viaCoordinator->Written && coordinator.statistics().TargetObservations == 1U && coordinated.Requests.size() == 4U,
			   "the coordinator confirms the target before a removal");
	}

	/// [[BPR-1852]]. The pull request as a draft-state answer gives it.
	[[nodiscard]] auto draft_state_pull(const bool aDraft, const std::string_view aState = "OPEN", const bool aCan = true, const bool aDesignated = true) -> std::string
	{
		return std::string{ R"({"id":")" } + (aDesignated ? "PR_kwDOTyvof879G6NV" : "PR_kwDOTyvof879Gzzz") + R"(","databaseId":4246446933,"number":1,"isDraft":)" + (aDraft ? "true" : "false")
			+ R"(,"state":")" + std::string{ aState } + R"(","viewerCanUpdate":)" + (aCan ? "true" : "false")
			+ R"(,"repository":{"id":"R_kgDOTyvofw","databaseId":1328277631,"nameWithOwner":"MikeMarcin/BPR-Test"}})";
	}
	[[nodiscard]] auto draft_state_observation_response(const bool aDraft, const std::string_view aState = "OPEN", const bool aCan = true, const bool aDesignated = true) -> github_mutation_wire_completion
	{
		return github_mutation_wire_success{ .Response = { .Status = 200, .Body = R"({"data":{"node":)" + draft_state_pull(aDraft, aState, aCan, aDesignated) + "}}" } };
	}
	[[nodiscard]] auto ready_for_review_response(const bool aDraft) -> github_mutation_wire_completion
	{
		return github_mutation_wire_success{ .Response = { .Status = 200, .Body = R"({"data":{"markPullRequestReadyForReview":{"pullRequest":)" + draft_state_pull(aDraft) + "}}}" } };
	}
	[[nodiscard]] auto draft_state_request(const core::draft_state_change aChange = core::draft_state_change::ready_for_review) -> application::review_draft_state_request
	{
		return application::review_draft_state_request{
			.Target         = target().Semantic,
			.ActingIdentity = identity().Account,
			.Change         = aChange,
			.LiveBinding    = application::review_mutation_live_binding{
				.Target         = target(),
				.ActingIdentity = identity(),
			},
		};
	}

	// [[BPR-1852]]. A draft-state change is observed, then written once:
	// nothing is sent when GitHub already has the state asked, the pull
	// request is closed, or GitHub does not let the viewer update it; a
	// GraphQL refusal is not read back; a lost answer is read back once and
	// never sent twice; the coordinator confirms the target first.
	void test_the_draft_state_is_observed_then_written_once()
	{
		auto transport = fake_transport{ };
		transport.answer(graphql("ObserveDraftState"), draft_state_observation_response(true));
		transport.answer(graphql("MarkReadyForReview"), ready_for_review_response(false));
		auto       session = review_mutation_session{ transport, configuration(), mutation_lease(), make_recovery() };
		const auto receipt = session.change_draft_state(draft_state_request());
		expect(receipt.has_value() && receipt->Written && !receipt->Draft && !receipt->ConfirmedByReadBack && transport.Requests.size() == 2U
				   && transport.Requests[0].Wire.Operation == review_mutation_operation::observe_pull_request_draft_state
				   && count_operation(transport, review_mutation_operation::mark_pull_request_ready_for_review) == 1U,
			   "the pull request is observed, then marked ready once");

		auto already = fake_transport{ };
		already.answer(graphql("ObserveDraftState"), draft_state_observation_response(false));
		auto       alreadySession = review_mutation_session{ already, configuration(), mutation_lease(), make_recovery() };
		const auto kept           = alreadySession.change_draft_state(draft_state_request());
		expect(kept.has_value() && !kept->Written && !kept->Draft && already.Requests.size() == 1U, "a pull request already ready is not written");

		auto closed = fake_transport{ };
		closed.answer(graphql("ObserveDraftState"), draft_state_observation_response(true, "CLOSED"));
		auto       closedSession = review_mutation_session{ closed, configuration(), mutation_lease(), make_recovery() };
		const auto shut          = closedSession.change_draft_state(draft_state_request());
		expect(!shut && shut.error() == application::review_mutation_failure::target_unavailable && closed.Requests.size() == 1U, "a closed draft is not written");

		auto denied = fake_transport{ };
		denied.answer(graphql("ObserveDraftState"), draft_state_observation_response(true, "OPEN", false));
		auto       deniedSession = review_mutation_session{ denied, configuration(), mutation_lease(), make_recovery() };
		const auto refused       = deniedSession.change_draft_state(draft_state_request());
		expect(!refused && refused.error() == application::review_mutation_failure::refused_by_server && denied.Requests.size() == 1U,
			   "a viewer GitHub does not let update the pull request is refused before any write");

		auto forbidden = fake_transport{ };
		forbidden.answer(graphql("ObserveDraftState"), draft_state_observation_response(true));
		forbidden.answer(graphql("MarkReadyForReview"), github_mutation_wire_success{ .Response = { .Status = 200, .Body = R"({"data":{"markPullRequestReadyForReview":null},"errors":[{"type":"FORBIDDEN"}]})" } });
		auto       forbiddenSession = review_mutation_session{ forbidden, configuration(), mutation_lease(), make_recovery() };
		const auto refusal          = forbiddenSession.change_draft_state(draft_state_request());
		expect(!refusal && refusal.error() == application::review_mutation_failure::refused_by_server && forbidden.Requests.size() == 2U,
			   "a GraphQL refusal is refused by the server, not read back");

		auto foreign = fake_transport{ };
		foreign.answer(graphql("ObserveDraftState"), draft_state_observation_response(true, "OPEN", true, false));
		auto       foreignSession = review_mutation_session{ foreign, configuration(), mutation_lease(), make_recovery() };
		const auto elsewhere      = foreignSession.change_draft_state(draft_state_request());
		expect(!elsewhere && elsewhere.error() == application::review_mutation_failure::undesignated_target && foreign.Requests.size() == 1U,
			   "an answer naming another pull request is refused before any write");

		auto converting = fake_transport{ };
		converting.answer(graphql("ObserveDraftState"), draft_state_observation_response(false));
		converting.answer(graphql("ConvertToDraft"),
						  github_mutation_wire_success{ .Response = { .Status = 200, .Body = R"({"data":{"convertPullRequestToDraft":{"pullRequest":)" + draft_state_pull(true) + "}}}" } });
		auto       convertingSession = review_mutation_session{ converting, configuration(), mutation_lease(), make_recovery() };
		const auto converted         = convertingSession.change_draft_state(draft_state_request(core::draft_state_change::convert_to_draft));
		expect(converted.has_value() && converted->Written && converted->Draft && count_operation(converting, review_mutation_operation::convert_pull_request_to_draft) == 1U,
			   "Convert to draft is its own write");

		for (const auto took : { true, false }) {
			const auto lost = github_mutation_wire_error{
				.Failure      = application::review_mutation_failure::unavailable,
				.Transmission = github_mutation_transmission::indeterminate,
			};
			auto ambiguous = fake_transport{ };
			ambiguous.answer(graphql("ObserveDraftState"), draft_state_observation_response(true));
			ambiguous.answer(graphql("MarkReadyForReview"), lost);
			ambiguous.answer(graphql("ObserveDraftState"), draft_state_observation_response(!took));
			auto       ambiguousSession = review_mutation_session{ ambiguous, configuration(), mutation_lease(), make_recovery() };
			const auto result           = ambiguousSession.change_draft_state(draft_state_request());
			expect(ambiguous.Requests.size() == 3U && count_operation(ambiguous, review_mutation_operation::mark_pull_request_ready_for_review) == 1U,
				   "an ambiguous change is observed once more and never sent twice");
			expect(took ? (result.has_value() && result->Written && result->ConfirmedByReadBack && !result->Draft)
						: (!result && result.error() == application::review_mutation_failure::not_confirmed),
				   took ? "the state read back after a lost answer confirms it" : "a state GitHub does not show is named not_confirmed");
		}

		auto coordinated = fake_transport{ };
		coordinated.answer(pull_request_get(), target_response());
		coordinated.answer(viewer_get(), viewer_response());
		coordinated.answer(graphql("ObserveDraftState"), draft_state_observation_response(true));
		coordinated.answer(graphql("MarkReadyForReview"), ready_for_review_response(false));
		auto       coordinatedSession = review_mutation_session{ coordinated, configuration(), mutation_lease(), make_recovery() };
		auto       port               = session_port{ coordinatedSession };
		auto       coordinator        = application::review_mutation_coordinator{ port, target(), identity() };
		const auto viaCoordinator     = coordinator.change_draft_state(core::draft_state_change::ready_for_review);
		expect(viaCoordinator.has_value() && viaCoordinator->Written && coordinator.statistics().TargetObservations == 1U && coordinated.Requests.size() == 4U,
			   "the coordinator confirms the target before a change");
	}

	/// [[BPR-2329]]. The pull request as an auto-merge answer gives it.
	[[nodiscard]] auto auto_merge_pull(const std::optional<std::string_view> aMethod, const bool aAllowed = true, const bool aCan = true, const std::string_view aState = "OPEN") -> std::string
	{
		return std::string{ R"({"id":"PR_kwDOTyvof879G6NV","databaseId":4246446933,"number":1,"state":")" } + std::string{ aState } + R"(","viewerCanEnableAutoMerge":)" + (aCan ? "true" : "false")
			+ R"(,"viewerCanDisableAutoMerge":)" + (aCan ? "true" : "false") + R"(,"autoMergeRequest":)" + (aMethod ? R"({"mergeMethod":")" + std::string{ *aMethod } + R"("})" : std::string{ "null" })
			+ R"(,"baseRepository":{"autoMergeAllowed":)" + (aAllowed ? "true" : "false") + R"(,"mergeCommitAllowed":false,"squashMergeAllowed":true,"rebaseMergeAllowed":true})"
			+ R"(,"repository":{"id":"R_kgDOTyvofw","databaseId":1328277631,"nameWithOwner":"MikeMarcin/BPR-Test"}})";
	}
	[[nodiscard]] auto auto_merge_observed(const std::optional<std::string_view> aMethod, const bool aAllowed = true, const bool aCan = true, const std::string_view aState = "OPEN") -> github_mutation_wire_completion
	{
		return github_mutation_wire_success{ .Response = { .Status = 200, .Body = R"({"data":{"node":)" + auto_merge_pull(aMethod, aAllowed, aCan, aState) + "}}" } };
	}
	[[nodiscard]] auto auto_merge_written(const std::string_view aMutation, const std::optional<std::string_view> aMethod) -> github_mutation_wire_completion
	{
		return github_mutation_wire_success{ .Response = { .Status = 200, .Body = R"({"data":{")" + std::string{ aMutation } + R"(":{"pullRequest":)" + auto_merge_pull(aMethod) + "}}}" } };
	}
	[[nodiscard]] auto auto_merge_request(const core::auto_merge_change aChange, const std::optional<core::merge_method> aMethod) -> application::review_auto_merge_request
	{
		return application::review_auto_merge_request{
			.Target         = target().Semantic,
			.ActingIdentity = identity().Account,
			.Change         = aChange,
			.Method         = aMethod,
			.LiveBinding    = application::review_mutation_live_binding{ .Target = target(), .ActingIdentity = identity() },
		};
	}

	// [[BPR-2329]]. Auto-merge is observed, then enabled or disabled once:
	// nothing is sent when it is already in the state asked or GitHub would
	// refuse it; GitHub's refusal of the write (a repository that does not
	// allow auto-merge answers so, live) is not read back; a lost answer is
	// read back once; the coordinator confirms the target first.
	void test_auto_merge_is_observed_then_written_once()
	{
		using change = core::auto_merge_change;
		auto enable  = fake_transport{ };
		enable.answer(graphql("ObserveAutoMerge"), auto_merge_observed(std::nullopt));
		enable.answer(graphql("EnableAutoMerge"), auto_merge_written("enablePullRequestAutoMerge", "SQUASH"));
		auto       enableSession = review_mutation_session{ enable, configuration(), mutation_lease(), make_recovery() };
		const auto enabled       = enableSession.change_auto_merge(auto_merge_request(change::enable, core::merge_method::squash));
		expect(enabled.has_value() && enabled->Written && enabled->Enabled && enabled->Method == core::merge_method::squash && enable.Requests.size() == 2U
				   && enable.Requests[0].Wire.Operation == review_mutation_operation::observe_pull_request_auto_merge
				   && enable.Requests[1].Wire.Body.find(R"("method":"SQUASH")") != std::string::npos,
			   "observed, then enabled once with the method asked");

		auto disable = fake_transport{ };
		disable.answer(graphql("ObserveAutoMerge"), auto_merge_observed("SQUASH"));
		disable.answer(graphql("DisableAutoMerge"), auto_merge_written("disablePullRequestAutoMerge", std::nullopt));
		auto       disableSession = review_mutation_session{ disable, configuration(), mutation_lease(), make_recovery() };
		const auto disabled       = disableSession.change_auto_merge(auto_merge_request(change::disable, std::nullopt));
		expect(disabled.has_value() && disabled->Written && !disabled->Enabled && count_operation(disable, review_mutation_operation::disable_pull_request_auto_merge) == 1U
				   && disable.Requests[1].Wire.Body.find("\"method\"") == std::string::npos,
			   "Disable is its own write and carries no method");

		auto already = fake_transport{ };
		already.answer(graphql("ObserveAutoMerge"), auto_merge_observed("REBASE"));
		auto       alreadySession = review_mutation_session{ already, configuration(), mutation_lease(), make_recovery() };
		const auto kept           = alreadySession.change_auto_merge(auto_merge_request(change::enable, core::merge_method::squash));
		expect(kept.has_value() && !kept->Written && kept->Enabled && kept->Method == core::merge_method::rebase && already.Requests.size() == 1U, "already on is not written");

		for (const auto& [allowed, can, why] : { std::tuple{ false, true, "a repository that does not allow it" }, std::tuple{ true, false, "a viewer GitHub does not let enable it" } }) {
			auto refusedBefore = fake_transport{ };
			refusedBefore.answer(graphql("ObserveAutoMerge"), auto_merge_observed(std::nullopt, allowed, can));
			auto       refusedSession = review_mutation_session{ refusedBefore, configuration(), mutation_lease(), make_recovery() };
			const auto refused        = refusedSession.change_auto_merge(auto_merge_request(change::enable, core::merge_method::squash));
			expect(!refused && refused.error() == application::review_mutation_failure::refused_by_server && refusedBefore.Requests.size() == 1U, std::string{ why } + " is refused before any write");
		}
		auto method = fake_transport{ };
		method.answer(graphql("ObserveAutoMerge"), auto_merge_observed(std::nullopt));
		auto       methodSession = review_mutation_session{ method, configuration(), mutation_lease(), make_recovery() };
		const auto noMerge       = methodSession.change_auto_merge(auto_merge_request(change::enable, core::merge_method::merge));
		expect(!noMerge && noMerge.error() == application::review_mutation_failure::refused_by_server && method.Requests.size() == 1U, "a method the repository does not allow is never sent");

		auto closed = fake_transport{ };
		closed.answer(graphql("ObserveAutoMerge"), auto_merge_observed(std::nullopt, true, true, "MERGED"));
		auto       closedSession = review_mutation_session{ closed, configuration(), mutation_lease(), make_recovery() };
		const auto shut          = closedSession.change_auto_merge(auto_merge_request(change::enable, core::merge_method::squash));
		expect(!shut && shut.error() == application::review_mutation_failure::target_unavailable, "a merged pull request is not written");

		// The answer GitHub gave live for a repository that does not allow auto-merge.
		auto refusedWrite = fake_transport{ };
		refusedWrite.answer(graphql("ObserveAutoMerge"), auto_merge_observed(std::nullopt));
		refusedWrite.answer(graphql("EnableAutoMerge"), github_mutation_wire_success{ .Response = { .Status = 200, .Body = R"({"data":{"enablePullRequestAutoMerge":null},"errors":[{"type":"UNPROCESSABLE","path":["enablePullRequestAutoMerge"],"locations":[{"line":1,"column":18}],"message":"Auto merge is not allowed for this repository"}]})" } });
		auto       refusedWriteSession = review_mutation_session{ refusedWrite, configuration(), mutation_lease(), make_recovery() };
		const auto refusal             = refusedWriteSession.change_auto_merge(auto_merge_request(change::enable, core::merge_method::squash));
		expect(!refusal && refusal.error() == application::review_mutation_failure::refused_by_server && refusedWrite.Requests.size() == 2U, "GitHub's refusal is not read back");

		for (const auto took : { true, false }) {
			auto ambiguous = fake_transport{ };
			ambiguous.answer(graphql("ObserveAutoMerge"), auto_merge_observed(std::nullopt));
			ambiguous.answer(graphql("EnableAutoMerge"), github_mutation_wire_error{ .Failure = application::review_mutation_failure::unavailable, .Transmission = github_mutation_transmission::indeterminate });
			ambiguous.answer(graphql("ObserveAutoMerge"), auto_merge_observed(took ? std::optional<std::string_view>{ "SQUASH" } : std::nullopt));
			auto       ambiguousSession = review_mutation_session{ ambiguous, configuration(), mutation_lease(), make_recovery() };
			const auto result           = ambiguousSession.change_auto_merge(auto_merge_request(change::enable, core::merge_method::squash));
			expect(ambiguous.Requests.size() == 3U && count_operation(ambiguous, review_mutation_operation::enable_pull_request_auto_merge) == 1U, "an ambiguous enable is read back once, never sent twice");
			expect(took ? (result.has_value() && result->ConfirmedByReadBack && result->Enabled) : (!result && result.error() == application::review_mutation_failure::not_confirmed),
				   took ? "the read back confirms it" : "a state GitHub does not show is not_confirmed");
		}

		auto coordinated = fake_transport{ };
		coordinated.answer(pull_request_get(), target_response());
		coordinated.answer(viewer_get(), viewer_response());
		coordinated.answer(graphql("ObserveAutoMerge"), auto_merge_observed("SQUASH"));
		coordinated.answer(graphql("DisableAutoMerge"), auto_merge_written("disablePullRequestAutoMerge", std::nullopt));
		auto       coordinatedSession = review_mutation_session{ coordinated, configuration(), mutation_lease(), make_recovery() };
		auto       port               = session_port{ coordinatedSession };
		auto       coordinator        = application::review_mutation_coordinator{ port, target(), identity() };
		const auto viaCoordinator     = coordinator.change_auto_merge(change::disable, std::nullopt);
		expect(viaCoordinator.has_value() && viaCoordinator->Written && coordinator.statistics().TargetObservations == 1U && coordinated.Requests.size() == 4U,
			   "the coordinator confirms the target before a change");
	}

	/// [[BPR-1775]]. One of the viewer's comments (or another's) as an edit
	/// answer gives it.
	[[nodiscard]] auto comment_json(const std::string_view aTypename, const std::string_view aBody, const bool aCan = true, const bool aDesignated = true, const std::string_view aId = "IC_kwDOcomment1", const bool aMine = true) -> std::string
	{
		return std::string{ R"({"__typename":")" } + std::string{ aTypename } + R"(","id":")" + std::string{ aId } + R"(","body":")" + std::string{ aBody } + R"(","viewerCanUpdate":)"
			+ (aCan ? "true" : "false") + R"(,"viewerDidAuthor":)" + (aMine ? "true" : "false") + R"(,"updatedAt":"2026-10-27T12:00:00Z","pullRequest":{"id":")" + (aDesignated ? "PR_kwDOTyvof879G6NV" : "PR_kwDOTyvof879Gzzz")
			+ R"(","databaseId":4246446933,"number":1,"repository":{"id":"R_kgDOTyvofw","databaseId":1328277631,"nameWithOwner":"MikeMarcin/BPR-Test"}}})";
	}

	[[nodiscard]] auto comment_observation_response(const std::string_view aTypename, const std::string_view aBody, const bool aCan = true, const bool aDesignated = true) -> github_mutation_wire_completion
	{
		return github_mutation_wire_success{ .Response = { .Status = 200, .Body = R"({"data":{"node":)" + comment_json(aTypename, aBody, aCan, aDesignated) + "}}" } };
	}

	[[nodiscard]] auto issue_comment_write_response(const std::string_view aBody, const bool aDesignated = true) -> github_mutation_wire_completion
	{
		return github_mutation_wire_success{ .Response = { .Status = 200, .Body = R"({"data":{"updateIssueComment":{"issueComment":)" + comment_json("IssueComment", aBody, true, aDesignated) + "}}}" } };
	}

	[[nodiscard]] auto comment_edit_request(const core::comment_edit_kind aKind = core::comment_edit_kind::pull_request_comment, std::string aOriginal = "Before.", std::string aBody = "After.")
		-> application::review_comment_edit_request
	{
		return {
			.Target         = target().Semantic,
			.ActingIdentity = identity().Account,
			.Kind           = aKind,
			.Subject        = "IC_kwDOcomment1",
			.Original       = std::move(aOriginal),
			.Body           = std::move(aBody),
			.LiveBinding    = application::review_mutation_live_binding{
				.Target         = target(),
				.ActingIdentity = identity(),
			},
		};
	}

	// [[BPR-1775]]. A published comment is bound to itself, its kind and the
	// designated pull request and observed before it is written; it is
	// written exactly once by its kind's update, and a body changed on GitHub
	// since editing began is never overwritten.
	void test_a_published_comment_is_observed_then_written_once()
	{
		struct kind_row
		{
			core::comment_edit_kind   Kind;
			std::string_view          Typename;
			std::string_view          Mutation;
			std::string_view          Payload;
			review_mutation_operation Operation;
		};
		for (const auto& kind : { kind_row{ core::comment_edit_kind::review_comment, "PullRequestReviewComment", "EditReviewComment", "updatePullRequestReviewComment\":{\"pullRequestReviewComment", review_mutation_operation::edit_review_comment },
								  kind_row{ core::comment_edit_kind::pull_request_comment, "IssueComment", "EditIssueComment", "updateIssueComment\":{\"issueComment", review_mutation_operation::edit_issue_comment },
								  kind_row{ core::comment_edit_kind::review_body, "PullRequestReview", "EditReviewBody", "updatePullRequestReview\":{\"pullRequestReview", review_mutation_operation::edit_review_body } }) {
			auto transport = fake_transport{ };
			transport.answer(graphql("ObserveComment"), comment_observation_response(kind.Typename, "Before."));
			transport.answer(graphql(std::string{ kind.Mutation }), github_mutation_wire_success{ .Response = { .Status = 200, .Body = "{\"data\":{\"" + std::string{ kind.Payload } + "\":" + comment_json(kind.Typename, "After.") + "}}}" } });
			auto       session = review_mutation_session{ transport, configuration(), mutation_lease(), make_recovery() };
			const auto receipt = session.edit_comment(comment_edit_request(kind.Kind));
			expect(receipt.has_value() && receipt->Body == "After." && receipt->Written && !receipt->ConfirmedByReadBack && !receipt->Conflict
					   && receipt->UpdatedAt == "2026-10-27T12:00:00Z" && transport.Requests.size() == 2U
					   && transport.Requests[0].Wire.Operation == review_mutation_operation::observe_comment_for_edit && count_operation(transport, kind.Operation) == 1U,
				   "each kind is observed, then written once by its own update, and GitHub's answer comes back");
			auto wrongKind = fake_transport{ };
			wrongKind.answer(graphql("ObserveComment"), comment_observation_response(kind.Kind == core::comment_edit_kind::pull_request_comment ? "PullRequestReview" : "IssueComment", "Before."));
			auto       wrongSession = review_mutation_session{ wrongKind, configuration(), mutation_lease(), make_recovery() };
			const auto refusedKind  = wrongSession.edit_comment(comment_edit_request(kind.Kind));
			expect(!refusedKind && refusedKind.error() == application::review_mutation_failure::undesignated_target && wrongKind.Requests.size() == 1U,
				   "a node of another kind is refused before any write");
		}

		auto changed = fake_transport{ };
		changed.answer(graphql("ObserveComment"), comment_observation_response("IssueComment", "Someone else's."));
		auto       changedSession = review_mutation_session{ changed, configuration(), mutation_lease(), make_recovery() };
		const auto conflict       = changedSession.edit_comment(comment_edit_request());
		expect(conflict.has_value() && conflict->Conflict && !conflict->Written && conflict->Body == "Someone else's." && changed.Requests.size() == 1U,
			   "a comment changed on GitHub since editing began is a conflict: nothing is sent, and the newer body comes back");

		auto already = fake_transport{ };
		already.answer(graphql("ObserveComment"), comment_observation_response("IssueComment", "After."));
		auto       alreadySession = review_mutation_session{ already, configuration(), mutation_lease(), make_recovery() };
		const auto kept           = alreadySession.edit_comment(comment_edit_request());
		expect(kept.has_value() && !kept->Written && !kept->Conflict && already.Requests.size() == 1U, "a body GitHub already has is not written again");

		auto forbidden = fake_transport{ };
		forbidden.answer(graphql("ObserveComment"), comment_observation_response("IssueComment", "Before.", false));
		auto       forbiddenSession = review_mutation_session{ forbidden, configuration(), mutation_lease(), make_recovery() };
		const auto denied           = forbiddenSession.edit_comment(comment_edit_request());
		expect(!denied && denied.error() == application::review_mutation_failure::refused_by_server && forbidden.Requests.size() == 1U,
			   "a comment GitHub says the viewer may not update (another's) is not written");

		// Live on BPR-Test, 2026-10-27: a repository maintainer may update
		// another account's comment. The session edits only the viewer's own.
		auto maintained = fake_transport{ };
		maintained.answer(graphql("ObserveComment"), github_mutation_wire_success{ .Response = { .Status = 200, .Body = R"({"data":{"node":)" + comment_json("IssueComment", "Before.", true, true, "IC_kwDOcomment1", false) + "}}" } });
		auto       maintainedSession = review_mutation_session{ maintained, configuration(), mutation_lease(), make_recovery() };
		const auto notMine           = maintainedSession.edit_comment(comment_edit_request());
		expect(!notMine && notMine.error() == application::review_mutation_failure::refused_by_server && maintained.Requests.size() == 1U,
			   "another account's comment that a maintainer may update is refused before any write");

		auto foreign = fake_transport{ };
		foreign.answer(graphql("ObserveComment"), comment_observation_response("IssueComment", "Before.", true, false));
		auto       foreignSession = review_mutation_session{ foreign, configuration(), mutation_lease(), make_recovery() };
		const auto outside        = foreignSession.edit_comment(comment_edit_request());
		expect(!outside && outside.error() == application::review_mutation_failure::undesignated_target && foreign.Requests.size() == 1U,
			   "a comment in another pull request is refused before any write");

		auto mismatched = fake_transport{ };
		mismatched.answer(graphql("ObserveComment"), comment_observation_response("IssueComment", "Before."));
		mismatched.answer(graphql("EditIssueComment"), issue_comment_write_response("After.", false));
		auto       mismatchedSession = review_mutation_session{ mismatched, configuration(), mutation_lease(), make_recovery() };
		const auto other             = mismatchedSession.edit_comment(comment_edit_request());
		expect(!other && other.error() == application::review_mutation_failure::undesignated_target && mismatched.Requests.size() == 2U,
			   "a write answer naming another pull request is refused, and nothing is sent twice");

		for (const auto took : { true, false }) {
			auto ambiguous = fake_transport{ };
			ambiguous.answer(graphql("ObserveComment"), comment_observation_response("IssueComment", "Before."));
			ambiguous.answer(graphql("EditIssueComment"), github_mutation_wire_error{ .Failure = application::review_mutation_failure::unavailable, .Transmission = github_mutation_transmission::indeterminate });
			ambiguous.answer(graphql("ObserveComment"), comment_observation_response("IssueComment", took ? "After." : "Before."));
			auto       ambiguousSession = review_mutation_session{ ambiguous, configuration(), mutation_lease(), make_recovery() };
			const auto result           = ambiguousSession.edit_comment(comment_edit_request());
			expect(ambiguous.Requests.size() == 3U && count_operation(ambiguous, review_mutation_operation::edit_issue_comment) == 1U,
				   "an ambiguous comment write is observed once more and never sent twice");
			expect(took ? (result.has_value() && result->Written && result->ConfirmedByReadBack && result->Body == "After.")
						: (!result && result.error() == application::review_mutation_failure::not_confirmed),
				   took ? "the body read back after a lost answer confirms it" : "a body still the original is named not_confirmed");
		}

		auto coordinated = fake_transport{ };
		coordinated.answer(pull_request_get(), target_response());
		coordinated.answer(viewer_get(), viewer_response());
		coordinated.answer(graphql("ObserveComment"), comment_observation_response("IssueComment", "Before."));
		coordinated.answer(graphql("EditIssueComment"), issue_comment_write_response("After."));
		auto       coordinatedSession = review_mutation_session{ coordinated, configuration(), mutation_lease(), make_recovery() };
		auto       port               = session_port{ coordinatedSession };
		auto       coordinator        = application::review_mutation_coordinator{ port, target(), identity() };
		const auto viaCoordinator     = coordinator.edit_comment(core::comment_edit_kind::pull_request_comment, "IC_kwDOcomment1", "Before.", "After.");
		expect(viaCoordinator.has_value() && viaCoordinator->Written && coordinator.statistics().TargetObservations == 1U && coordinator.statistics().Submissions == 1U
				   && coordinated.Requests.size() == 4U,
			   "the coordinator observes the target, then the provider observes the comment and writes it");
	}

	void test_the_coordinator_confirms_the_target_and_counts_a_resolution()
	{
		auto transport = fake_transport{ };
		transport.answer(pull_request_get(), target_response());
		transport.answer(viewer_get(), viewer_response());
		transport.answer(graphql("ObserveThread"), thread_observation_response(true));
		transport.answer(graphql("ResolveThread"), thread_resolution_response(true));
		auto session = review_mutation_session{
			transport, configuration(), mutation_lease(), make_recovery()
		};
		auto port        = session_port{ session };
		auto coordinator = application::review_mutation_coordinator{
			port, target(), identity()
		};
		const auto receipt = coordinator.resolve_thread("PRRT_fixture_1", true);
		const auto counted = coordinator.statistics();
		expect(receipt.has_value() && receipt->Resolved && counted.Attempts == 1U
				   && counted.TargetObservations == 1U && counted.Submissions == 1U
				   && counted.RefusedBeforeSubmit == 0U,
			   "the coordinator observes the target, resolves, and counts the write as a submission");

		auto foreign = fake_transport{ };
		foreign.answer(pull_request_get(), target_response());
		foreign.answer(viewer_get(), viewer_response());
		foreign.answer(graphql("ObserveThread"), thread_observation_response(false));
		auto foreignSession = review_mutation_session{
			foreign, configuration(), mutation_lease(), make_recovery()
		};
		auto foreignPort        = session_port{ foreignSession };
		auto foreignCoordinator = application::review_mutation_coordinator{
			foreignPort, target(), identity()
		};
		const auto refused = foreignCoordinator.resolve_thread("PRRT_fixture_1", true);
		expect(!refused.has_value()
				   && refused.error()
					   == application::review_mutation_failure::undesignated_target
				   && foreign.Requests.size() == 3U
				   && std::ranges::none_of(foreign.Requests, [](const auto& aWire) {
						  return aWire.Wire.Operation
							  == review_mutation_operation::resolve_review_thread
							  || aWire.Wire.Operation
							  == review_mutation_operation::unresolve_review_thread;
					  }),
			   "a foreign thread is named undesignated_target at the coordinator and never written");

		for (const auto& [body, expected, diagnostic] : std::array{
				 std::tuple{ std::string{ R"({"data":{"node":null}})" }, application::review_mutation_failure::target_unavailable, "target_unavailable" },
				 std::tuple{ std::string{ "{" }, application::review_mutation_failure::malformed_response, "malformed_response" },
			 }) {
			auto unavailable = fake_transport{ };
			unavailable.answer(pull_request_get(), target_response());
			unavailable.answer(viewer_get(), viewer_response());
			unavailable.answer(graphql("ObserveThread"), github_mutation_wire_success{ .Response = { .Status = 200, .Body = body } });
			auto       unavailableSession     = review_mutation_session{ unavailable, configuration(), mutation_lease(), make_recovery() };
			auto       unavailablePort        = session_port{ unavailableSession };
			auto       unavailableCoordinator = application::review_mutation_coordinator{ unavailablePort, target(), identity() };
			const auto unavailableResult      = unavailableCoordinator.resolve_thread("PRRT_fixture_1", true);
			expect(!unavailableResult && unavailableResult.error() == expected
					   && application::name(unavailableResult.error()) == diagnostic && unavailable.Requests.size() == 3U
					   && unavailable.Requests.back().Wire.Operation == review_mutation_operation::observe_review_thread,
				   "the coordinator preserves distinct product diagnostics while each refusal sends only observations");
		}

		auto drifted = fake_transport{ };
		drifted.answer(pull_request_get(), target_response(1'328'277'632U));
		auto driftedSession = review_mutation_session{
			drifted, configuration(), mutation_lease(), make_recovery()
		};
		auto driftedPort        = session_port{ driftedSession };
		auto driftedCoordinator = application::review_mutation_coordinator{
			driftedPort, target(), identity()
		};
		const auto undesignated = driftedCoordinator.resolve_thread("PRRT_fixture_1", true);
		const auto refusedCount = driftedCoordinator.statistics();
		expect(!undesignated.has_value()
				   && undesignated.error()
					   == application::review_mutation_failure::undesignated_target
				   && drifted.Requests.size() == 1U && refusedCount.Submissions == 0U
				   && refusedCount.RefusedBeforeSubmit == 1U,
			   "a pull request the server no longer describes refuses the resolution before the provider");
	}

	void write_unresolved_restart_fixture(const std::filesystem::path& aRoot)
	{
		auto transport = fake_transport{ };
		transport.answer(comments_get(), comment_list_response());
		transport.answer(viewer_get(), viewer_response());
		transport.answer(pull_request_get(), target_response());
		transport.answer(comment_post(), github_mutation_wire_error{
											 .Failure      = application::review_mutation_failure::unavailable,
											 .Transmission = github_mutation_transmission::indeterminate,
										 });
		transport.answer(comments_get(), comment_list_response());
		auto session = review_mutation_session{
			transport, configuration(), mutation_lease(), open_recovery(aRoot)
		};
		const auto submission = session.submit_and_reconcile(request());
		expect(submission.MutationAttempted && !submission.Result.has_value()
				   && submission.Reconciliation.has_value()
				   && submission.Reconciliation->size() == 1U
				   && transport.Requests.size() == 5U,
			   "first process persists C0 and leaves a visible unresolved attempt");
		std::cout << "restart-recovery-phase-one:unresolved\n";
	}

	void recover_unresolved_restart_fixture(const std::filesystem::path& aRoot)
	{
		auto transport = fake_transport{ };
		transport.answer(viewer_get(), viewer_response());
		transport.answer(pull_request_get(), target_response());
		transport.answer(comments_get(), comment_list_response(2U));
		auto session = review_mutation_session{
			transport, configuration(), mutation_lease(), open_recovery(aRoot)
		};
		const auto submission = session.submit_and_reconcile(request());
		expect(submission.Result.has_value() && submission.Result->Duplicate
				   && submission.Result->ServerCommentId == "PRRC_fixture_45"
				   && submission.Reconciliation.has_value()
				   && submission.Reconciliation->size() == 2U
				   && !submission.MutationAttempted
				   && std::ranges::none_of(transport.Requests, [](const auto& aWire) {
						  return aWire.Wire.Operation
							  == review_mutation_operation::create_review_comment;
					  }),
			   "second process resolves only from an exact server snapshot without POST");
		std::cout << "restart-recovery-phase-two:resolved-get-only\n";
	}

	[[noreturn]] void write_prepared_crash_fixture(
		const std::filesystem::path& aRoot)
	{
		auto transport = fake_transport{ };
		transport.answer(comments_get(), comment_list_response(0U));
		transport.answer(viewer_get(), viewer_response());
		transport.answer(pull_request_get(), target_response());
		transport.answer(comment_post(), github_mutation_wire_error{
											 .Failure      = application::review_mutation_failure::unavailable,
											 .Transmission = github_mutation_transmission::definitely_not_sent,
										 });
		transport.ThrowBeforePostWitness = true;
		auto session                     = review_mutation_session{
			transport, configuration(), mutation_lease(), open_recovery(aRoot)
		};
		const auto submission = session.submit_and_reconcile(request());
		expect(!submission.Result.has_value() && transport.Requests.size() == 4U,
			   "first process crashes after durable preparation and before POST witness");
		std::cout << "restart-prepared-phase-one:crash-before-post\n"
				  << std::flush;
		std::_Exit(EXIT_SUCCESS);
	}

	void recover_prepared_restart_fixture(const std::filesystem::path& aRoot)
	{
		auto transport = fake_transport{ };
		transport.answer(viewer_get(), viewer_response());
		transport.answer(pull_request_get(), target_response());
		transport.answer(comments_get(), comment_list_response());
		auto session = review_mutation_session{
			transport, configuration(), mutation_lease(), open_recovery(aRoot)
		};
		const auto submission = session.submit_and_reconcile(request());
		expect(!submission.Result.has_value() && !submission.MutationAttempted
				   && transport.Requests.empty(),
			   "second process cannot reconcile external C1 against a prepared attempt");
		std::cout << "restart-prepared-phase-two:zero-transport\n";
	}

	// [[BPR-0896]]. A reply's restart across two processes over the SQLite
	// recovery store. The thread already holds an identical reply of ours
	// (44), so the second process must tell the new reply from the baseline.
	void write_unresolved_reply_restart_fixture(const std::filesystem::path& aRoot)
	{
		auto transport = fake_transport{ };
		script_reply_course(transport, { 44U }, lost_answer(), { 44U });
		auto session = review_mutation_session{
			transport, configuration(), mutation_lease(), open_recovery(aRoot)
		};
		const auto submission = session.submit_and_reconcile(reply_request());
		expect(submission.MutationAttempted && !submission.Result.has_value()
				   && submission.Reconciliation.has_value()
				   && submission.Reconciliation->size() == 2U,
			   "first process persists the reply's baseline and leaves a visible unresolved attempt");
		expect_wires(transport.Requests, reply_course_wires(), "first reply process");
		std::cout << "restart-reply-phase-one:unresolved\n";
	}

	void recover_unresolved_reply_restart_fixture(const std::filesystem::path& aRoot)
	{
		auto transport = fake_transport{ };
		script_reply_recovery(transport, { 44U, 45U });
		auto session = review_mutation_session{
			transport, configuration(), mutation_lease(), open_recovery(aRoot)
		};
		const auto submission = session.submit_and_reconcile(reply_request());
		expect(submission.Result.has_value() && submission.Result->Duplicate
				   && submission.Result->ServerCommentId == "PRRC_reply_45"
				   && !submission.MutationAttempted && submission.Reconciliation.has_value()
				   && submission.Reconciliation->size() == 3U,
			   "second process resolves the reply from its thread alone, past the identical earlier reply, without writing");
		expect_wires(transport.Requests, reply_recovery_wires(), "second reply process");
		const auto again = session.submit_and_reconcile(reply_request());
		expect(again.Result == submission.Result && transport.Requests.size() == 3U,
			   "the resolved reply is durable: asking again answers from the store without transport");
		std::cout << "restart-reply-phase-two:resolved-thread-only\n";
	}

	struct row
	{
		std::string_view Name;
		void (*Run)();
		bool UsesPrivateRecovery = false;
	};

	// [[BPR-0904]]. Rows by name, so one can run alone: a row fails by
	// exiting, and a measurement of which rows fail needs each in isolation.
	constexpr auto rows = std::array{
		row{ "observe_then_immediate_revalidate_then_submit",
			 &test_observe_then_immediate_revalidate_then_submit },
		row{ "invalid_bindings_submit_nothing", &test_invalid_bindings_submit_nothing },
		row{ "revalidation_drift_and_identity_failure_stop_before_write",
			 &test_revalidation_drift_and_identity_failure_stop_before_write },
		row{ "idempotency_and_indeterminate_attempts_never_duplicate",
			 &test_idempotency_and_indeterminate_attempts_never_duplicate },
		row{ "prepared_attempts_never_reconcile_external_comments",
			 &test_prepared_attempts_never_reconcile_external_comments },
		row{ "transmission_witness_is_one_shot", &test_transmission_witness_is_one_shot },
		row{ "failed_transmission_witness_stays_prepared",
			 &test_failed_transmission_witness_stays_prepared },
		row{ "direct_post_receipt_must_be_new_to_the_baseline",
			 &test_direct_post_receipt_must_be_new_to_the_baseline },
		row{ "baseline_incomplete_attempt_never_observes_or_resolves",
			 &test_baseline_incomplete_attempt_never_observes_or_resolves },
		row{ "reconciliation_rejects_omitted_or_ambiguous_exact_comment",
			 &test_reconciliation_rejects_omitted_or_ambiguous_exact_comment },
		row{ "typed_transport_outcomes_propagate_without_diagnostics",
			 &test_typed_transport_outcomes_propagate_without_diagnostics },
		row{ "stop_token_cancels_every_session_phase_before_the_next_wire_call",
			 &test_stop_token_cancels_every_session_phase_before_the_next_wire_call },
		row{ "retained_revoked_lease_refuses_every_provider_use",
			 &test_retained_revoked_lease_refuses_every_provider_use },
		row{ "retained_revoked_lease_refuses_provider_admission",
			 &test_retained_revoked_lease_refuses_provider_admission },
		row{ "thread_resolution_is_bound_to_the_designated_pull_request",
			 &test_thread_resolution_is_bound_to_the_designated_pull_request },
		row{ "thread_failure_diagnostics_refuse_without_writes", &test_thread_failure_diagnostics_refuse_without_writes },
		row{ "a_reply_observes_its_thread_before_it_writes",
			 &test_a_reply_observes_its_thread_before_it_writes },
		row{ "a_replys_baseline_reconciliation_is_a_request_a_server_can_answer",
			 &test_a_replys_baseline_reconciliation_is_a_request_a_server_can_answer },
		row{ "a_reply_is_reconciled_through_its_thread", &test_a_reply_is_reconciled_through_its_thread },
		row{ "an_interrupted_reply_is_recovered_from_its_thread",
			 &test_an_interrupted_reply_is_recovered_from_its_thread },
		row{ "an_outdated_threads_reply_is_bound_to_its_thread", &test_an_outdated_threads_reply_is_bound_to_its_thread, true },
		row{ "the_coordinator_confirms_the_target_and_counts_a_resolution",
			 &test_the_coordinator_confirms_the_target_and_counts_a_resolution },
		row{ "a_reaction_is_observed_then_written_once", &test_a_reaction_is_observed_then_written_once },
		row{ "an_ambiguous_change_is_confirmed_by_reading_it_back", &test_an_ambiguous_change_is_confirmed_by_reading_it_back },
		row{ "the_coordinator_confirms_the_target_before_a_reaction", &test_the_coordinator_confirms_the_target_before_a_reaction },
		row{ "a_description_is_observed_then_written_once", &test_a_description_is_observed_then_written_once },
		row{ "a_published_comment_is_observed_then_written_once", &test_a_published_comment_is_observed_then_written_once },
		row{ "team_review_requests", &test_team_review_requests },
		row{ "a_review_request_is_observed_then_written_once", &test_a_review_request_is_observed_then_written_once },
		row{ "a_review_request_removal_is_observed_then_written_once", &test_a_review_request_removal_is_observed_then_written_once },
		row{ "the_draft_state_is_observed_then_written_once", &test_the_draft_state_is_observed_then_written_once },
		row{ "auto_merge_is_observed_then_written_once", &test_auto_merge_is_observed_then_written_once },

		row{ "a_left_comment_on_a_stacked_pull_request", &test_a_left_comment_on_a_stacked_pull_request },
	};
} // namespace

auto main(const int aCount, char** aValues) -> int
{
	if (aCount == 2 && std::string_view{ aValues[1] } == "--list") {
		for (const auto& selected : rows) {
			std::cout << selected.Name << '\n';
		}
		return EXIT_SUCCESS;
	}
	if (aCount == 3 && std::string_view{ aValues[1] } == "--only") {
		const auto selected = std::ranges::find(rows, std::string_view{ aValues[2] }, &row::Name);
		if (selected == rows.end()) {
			std::cerr << "FAILED: no row named " << aValues[2] << '\n';
			return EXIT_FAILURE;
		}
		selected->Run();
		std::cout << selected->Name << ":pass\n";
		return EXIT_SUCCESS;
	}
	if (aCount == 3 && std::string_view{ aValues[1] } == "--write-unresolved") {
		// The recovery store refuses a root another local principal can
		// reach; the temporary root the driver hands over is private by mode
		// on POSIX and only by this call on Windows (BPR-0436).
		expect(bpr::adapters::sqlite::make_storage_root_owner_private(aValues[2]),
			   "narrow the restart fixture root to owner-private");
		write_unresolved_restart_fixture(aValues[2]);
		return EXIT_SUCCESS;
	}
	if (aCount == 3 && std::string_view{ aValues[1] } == "--recover-unresolved") {
		recover_unresolved_restart_fixture(aValues[2]);
		return EXIT_SUCCESS;
	}
	if (aCount == 3 && std::string_view{ aValues[1] } == "--write-prepared-crash") {
		expect(bpr::adapters::sqlite::make_storage_root_owner_private(aValues[2]),
			   "narrow the prepared-crash fixture root to owner-private");
		write_prepared_crash_fixture(aValues[2]);
	}
	if (aCount == 3 && std::string_view{ aValues[1] } == "--recover-prepared") {
		recover_prepared_restart_fixture(aValues[2]);
		return EXIT_SUCCESS;
	}
	if (aCount == 3 && std::string_view{ aValues[1] } == "--write-unresolved-reply") {
		expect(bpr::adapters::sqlite::make_storage_root_owner_private(aValues[2]),
			   "narrow the reply restart fixture root to owner-private");
		write_unresolved_reply_restart_fixture(aValues[2]);
		return EXIT_SUCCESS;
	}
	if (aCount == 3 && std::string_view{ aValues[1] } == "--recover-unresolved-reply") {
		recover_unresolved_reply_restart_fixture(aValues[2]);
		return EXIT_SUCCESS;
	}
	if (aCount != 1) {
		return EXIT_FAILURE;
	}
	for (const auto& selected : rows) {
		// The SQLite course has its own named registration and runs through
		// --only; the default provider suite keeps its in-memory contract.
		if (!selected.UsesPrivateRecovery) {
			selected.Run();
		}
	}
	std::cout << "live-review-mutation-provider-tests:pass\n";
	return EXIT_SUCCESS;
}
