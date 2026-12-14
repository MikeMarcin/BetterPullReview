#include "../support/insights_observer.hpp"
#include "bpr/application/manual_executor.hpp"
#include "bpr/application/review_mutation_application_host.hpp"
#include "bpr/core/comment_edit.hpp"
#include "bpr/core/description_edit.hpp"
#include "bpr/core/reviewer_request.hpp"

#include "../../src/application/src/review_mutation_execution_authority.hpp"
#include "bpr/core/feedback_draft_edit.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <cstdlib>
#include <expected>
#include <functional>
#include <iostream>
#include <memory>
#include <mutex>
#include <optional>
#include <stop_token>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

namespace {
	using namespace bpr;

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
		auto bytes = std::array<std::uint8_t, 32U>{ };
		bytes[0]   = aSeed;
		bytes[31]  = static_cast<std::uint8_t>(aSeed ^ 0xA5U);
		return Identity{ bytes };
	}

	template <typename Oid>
	[[nodiscard]] auto oid(const std::uint8_t aSeed) -> Oid
	{
		auto bytes = std::array<std::uint8_t, 32U>{ };
		for (auto index = std::size_t{ 0U }; index < 20U; ++index) {
			bytes[index] = static_cast<std::uint8_t>(aSeed + index);
		}
		return Oid{ core::git_hash_algorithm::sha1, bytes };
	}

	[[nodiscard]] auto workbench_authority()
		-> application::workbench_pull_request_authority
	{
		return {
			.ApplicationSession    = core::application_session_id{ 3U },
			.Profile               = core::host_profile_id{ 10U },
			.ProfileRevision       = core::github_profile_revision{ 20U },
			.Host                  = core::git_host_id{ 30U },
			.HostAuthority         = opaque<core::host_authority_fingerprint>(13U),
			.Account               = core::github_account_id{ 40U },
			.Viewer                = core::github_viewer_actor_id{ 50U },
			.Repository            = core::repository_id{ 101U },
			.PullRequest           = core::pull_request_id{ 202U },
			.Number                = core::pull_request_number{ 17U },
			.Snapshot              = core::provider_snapshot_id{ 60U },
			.IdentityGeneration    = core::github_identity_generation{ 70U },
			.PullRequestGeneration = core::request_generation{ 80U },
		};
	}

	[[nodiscard]] auto selected_diff_context()
		-> application::workbench_selected_diff_context
	{
		const auto workbench = workbench_authority();
		const auto authority = core::pull_request_authority{
			.Profile         = workbench.Profile,
			.ProfileRevision = workbench.ProfileRevision,
			.Host            = workbench.Host,
			.HostAuthority   = workbench.HostAuthority,
			.Account         = workbench.Account,
			.Viewer          = workbench.Viewer,
			.Repository      = workbench.Repository,
			.Cache           = opaque<core::repository_cache_scope_id>(14U),
			.PullRequest     = workbench.PullRequest,
			.Number          = workbench.Number,
			.Scope           = opaque<core::pull_request_authority_scope_id>(15U),
		};
		const auto options = core::normalize_diff_options(core::diff_options{ });
		expect(options.has_value(), "default options normalize");
		const auto digest = core::options_digest(*options);
		expect(digest.has_value(), "default options have a digest");
		return {
			.ApplicationSession = workbench.ApplicationSession,
			.Authority          = authority,
			.Comparison         = {
				.Left = {
					.Identity = {
						.Authority   = authority.Scope,
						.Incarnation = opaque<core::epoch_catalog_incarnation_id>(16U),
						.Kind        = core::comparison_anchor_kind::epoch_base,
						.Epoch       = core::epoch_ordinal{ 1 },
					},
					.Commit       = oid<core::git_commit_oid>(20U),
					.Availability = core::anchor_availability::available,
				},
				.Right = {
					.Identity = {
						.Authority   = authority.Scope,
						.Incarnation = opaque<core::epoch_catalog_incarnation_id>(16U),
						.Kind        = core::comparison_anchor_kind::epoch_head,
						.Epoch       = core::epoch_ordinal{ 1 },
					},
					.Commit       = oid<core::git_commit_oid>(30U),
					.Availability = core::anchor_availability::available,
				},
			},
			.ComparisonRevision = core::comparison_revision{ 1U },
			.Options            = *options,
			.OptionsDigest      = *digest,
			.Algorithm          = core::supported_diff_algorithm_revision,
		};
	}

	[[nodiscard]] auto target() -> core::review_mutation_target
	{
		return {
			.Host         = core::git_host_id{ 30U },
			.Repository   = core::repository_id{ 101U },
			.PullRequest  = core::pull_request_id{ 202U },
			.ExpectedHead = oid<core::git_commit_oid>(30U),
		};
	}

	[[nodiscard]] auto live_target()
		-> application::review_mutation_target_binding
	{
		return {
			.Semantic                 = target(),
			.Hostname                 = application::github_canonical_hostname{ "github.com" },
			.ServerContract           = application::github_server_contract::github_com_2022_11_28,
			.Repository               = { .Owner = "MikeMarcin", .Name = "BPR-Test" },
			.Number                   = core::pull_request_number{ 17U },
			.RepositoryDatabaseId     = 101U,
			.RepositoryNodeId         = "R_fixture",
			.PullRequestDatabaseId    = 202U,
			.PullRequestNodeId        = "PR_fixture",
			.BaseRepositoryDatabaseId = 101U,
			.BaseOid                  = oid<core::git_commit_oid>(20U),
			.BaseRef                  = "main",
			.HeadRef                  = "fixture-head",
			.Open                     = true,
		};
	}

	[[nodiscard]] auto acting_identity()
		-> application::review_mutation_acting_identity
	{
		return {
			.Account    = core::github_account_id{ 40U },
			.DatabaseId = 41U,
			.NodeId     = "U_fixture",
			.Login      = "fixture-reviewer",
		};
	}

	[[nodiscard]] auto publication_request()
		-> application::review_mutation_publication_request
	{
		const auto context = selected_diff_context();
		const auto file    = opaque<core::file_identity>(44U);
		auto       key     = core::file_comparison_key{
			.Authority   = context.Authority,
			.Repository  = context.Authority.Repository,
			.PullRequest = context.Authority.PullRequest,
			.LeftAnchor  = context.Comparison.Left.Identity,
			.RightAnchor = context.Comparison.Right.Identity,
			.LeftBlob    = oid<core::git_blob_oid>(40U),
			.RightBlob   = oid<core::git_blob_oid>(50U),
			.File        = file,
			.Options     = context.OptionsDigest,
			.Algorithm   = context.Algorithm,
		};
		const auto comparison = core::comparison_digest(key);
		const auto anchor     = core::source_line_ref{
			.Comparison = comparison,
			.Side       = core::diff_side::right,
			.Line       = 12U,
		};
		auto result = application::review_mutation_publication_request{
			.Proposal = {
				.Draft       = core::review_draft_id{ 7U },
				.Anchor      = anchor,
				.Body        = "Please rename this.",
				.Disposition = core::review_disposition::comment,
			},
			.Selection = {
				.Comparison    = comparison,
				.Kind          = core::semantic_selection_kind::line,
				.PreferredLine = anchor,
			},
			.SelectedDiff = {
				.Request = {
					.Context = {
						.Request    = core::request_id{ 5U },
						.Session    = core::application_session_id{ 3U },
						.Generation = core::request_generation{ 8U },
					},
					.WorkbenchAuthority = workbench_authority(),
					.Diff               = context,
					.File               = {
						.File             = file,
						.PresentationPath = "display.cpp",
						.CurrentPath      = "renamed/current.cpp",
						.PreviousPath     = "previous/original.cpp",
						.Change           = application::workbench_file_change_kind::renamed,
						.ContentKind      = application::workbench_file_content_kind::text,
					},
				},
				.Key       = std::move(key),
				.LeftPath  = "previous/original.cpp",
				.RightPath = "renamed/current.cpp",
			},
		};
		result.SelectedDiff.LeftEndpoint
			= application::make_workbench_selected_diff_endpoint_for_testing(
				result.SelectedDiff.Request,
				core::diff_side::left,
				*result.SelectedDiff.Key.LeftBlob,
				*result.SelectedDiff.LeftPath);
		result.SelectedDiff.RightEndpoint
			= application::make_workbench_selected_diff_endpoint_for_testing(
				result.SelectedDiff.Request,
				core::diff_side::right,
				*result.SelectedDiff.Key.RightBlob,
				*result.SelectedDiff.RightPath);
		return result;
	}

	void bind_resolved_endpoints(
		application::review_mutation_publication_request& aRequest)
	{
		aRequest.SelectedDiff.LeftEndpoint.reset();
		if (aRequest.SelectedDiff.Key.LeftBlob.has_value()
			&& aRequest.SelectedDiff.LeftPath.has_value()) {
			aRequest.SelectedDiff.LeftEndpoint
				= application::make_workbench_selected_diff_endpoint_for_testing(
					aRequest.SelectedDiff.Request,
					core::diff_side::left,
					*aRequest.SelectedDiff.Key.LeftBlob,
					*aRequest.SelectedDiff.LeftPath);
		}
		aRequest.SelectedDiff.RightEndpoint.reset();
		if (aRequest.SelectedDiff.Key.RightBlob.has_value()
			&& aRequest.SelectedDiff.RightPath.has_value()) {
			aRequest.SelectedDiff.RightEndpoint
				= application::make_workbench_selected_diff_endpoint_for_testing(
					aRequest.SelectedDiff.Request,
					core::diff_side::right,
					*aRequest.SelectedDiff.Key.RightBlob,
					*aRequest.SelectedDiff.RightPath);
		}
	}

	class fake_provider final : public application::review_mutation_port
	{
	public:
		bool Duplicate = false;
		auto observe_target() -> std::expected<
			core::review_mutation_target,
			application::review_mutation_failure> override
		{
			return observe_target(std::stop_token{ });
		}

		auto observe_target(const std::stop_token aStop) -> std::expected<
			core::review_mutation_target,
			application::review_mutation_failure> override
		{
			++Observations;
			StopObserved.push_back(aStop.stop_requested());
			if (OnObserve) {
				OnObserve();
			}
			return aStop.stop_requested()
				? std::unexpected(application::review_mutation_failure::cancelled)
				: std::expected<core::review_mutation_target, application::review_mutation_failure>{ Reported };
		}

		auto submit(const application::review_mutation_request& aRequest)
			-> std::expected<
				application::review_mutation_receipt,
				application::review_mutation_failure> override
		{
			return submit(aRequest, std::stop_token{ });
		}

		auto submit(
			const application::review_mutation_request& aRequest,
			const std::stop_token                       aStop)
			-> std::expected<
				application::review_mutation_receipt,
				application::review_mutation_failure> override
		{
			StopObserved.push_back(aStop.stop_requested());
			if (aStop.stop_requested()) {
				return std::unexpected(application::review_mutation_failure::cancelled);
			}
			Submitted.push_back(aRequest);
			return application::review_mutation_receipt{
				.ServerCommentId = "fixture-comment",
				.Duplicate       = Duplicate,
			};
		}

		auto submit_and_reconcile(
			const application::review_mutation_request& aRequest,
			const std::stop_token                       aStop)
			-> application::review_mutation_submission override
		{
			if (NextSubmission.has_value()) {
				Submitted.push_back(aRequest);
				auto result = std::move(*NextSubmission);
				NextSubmission.reset();
				return result;
			}
			return {
				.Result            = submit(aRequest, aStop),
				.MutationAttempted = true,
			};
		}

		[[nodiscard]] auto capabilities() const
			-> application::review_provider_capabilities override
		{
			return { .ResolvesThreads = Resolves, .RecordsViewedState = false, .Reacts = Reacts, .EditsDescription = EditsDescription, .EditsComments = EditsComments, .RequestsReviewers = RequestsReviewers, .ChangesDraftState = ChangesDraftState, .ChangesAutoMerge = ChangesAutoMerge };
		}
		auto set_reaction(
			const application::review_reaction_request& aRequest,
			const std::stop_token                       aStop)
			-> std::expected<application::review_reaction_receipt, application::review_mutation_failure> override
		{
			if (aStop.stop_requested()) {
				return std::unexpected(application::review_mutation_failure::cancelled);
			}
			Reacted.push_back(aRequest);
			if (ReactionFailure) {
				return std::unexpected(*ReactionFailure);
			}
			auto reactions = core::reaction_summary{ .ViewerCanReact = true };
			if (aRequest.Add) {
				reactions.Groups.push_back(core::reaction_group{ .Content = aRequest.Content, .Count = 1U, .ViewerReacted = true });
			}
			return application::review_reaction_receipt{ .Subject = aRequest.Subject, .Content = aRequest.Content, .Reacted = aRequest.Add, .Reactions = reactions, .Written = true };
		}
		bool                                                Reacts = false;
		std::optional<application::review_mutation_failure> ReactionFailure;
		std::vector<application::review_reaction_request>   Reacted;
		auto                                                edit_description(
			const application::review_description_request& aRequest,
			const std::stop_token                          aStop)
			-> std::expected<application::review_description_receipt, application::review_mutation_failure> override
		{
			if (aStop.stop_requested()) {
				return std::unexpected(application::review_mutation_failure::cancelled);
			}
			Described.push_back(aRequest);
			return application::review_description_receipt{ .Body = aRequest.Body, .UpdatedAt = "2026-10-26T12:00:00Z", .Written = true };
		}
		bool                                                 EditsDescription = false;
		std::vector<application::review_description_request> Described;
		auto                                                 edit_comment(
			const application::review_comment_edit_request& aRequest,
			const std::stop_token                           aStop)
			-> std::expected<application::review_comment_edit_receipt, application::review_mutation_failure> override
		{
			if (aStop.stop_requested()) {
				return std::unexpected(application::review_mutation_failure::cancelled);
			}
			Edited.push_back(aRequest);
			return application::review_comment_edit_receipt{ .Body = aRequest.Body, .UpdatedAt = "2026-10-27T12:00:00Z", .Written = true };
		}
		bool                                                  EditsComments = false;
		std::vector<application::review_comment_edit_request> Edited;
		auto                                                  reviewers(
			const application::review_reviewer_request& aRequest,
			const std::stop_token                       aStop)
			-> std::expected<application::review_reviewer_receipt, application::review_mutation_failure> override
		{
			if (aStop.stop_requested()) {
				return std::unexpected(application::review_mutation_failure::cancelled);
			}
			Reviewed.push_back(aRequest);
			auto receipt = application::review_reviewer_receipt{ .Answer = { .Author = "octo-author" } };
			if (aRequest.Operation == application::review_reviewer_operation::request) {
				receipt.Answer.Requested = { aRequest.Login };
				receipt.Written          = true;
			}
			return receipt;
		}
		bool                                              RequestsReviewers = false;
		std::vector<application::review_reviewer_request> Reviewed;
		auto                                              change_draft_state(
			const application::review_draft_state_request& aRequest,
			const std::stop_token                          aStop)
			-> std::expected<application::review_draft_state_receipt, application::review_mutation_failure> override
		{
			if (aStop.stop_requested()) {
				return std::unexpected(application::review_mutation_failure::cancelled);
			}
			Drafted.push_back(aRequest);
			return application::review_draft_state_receipt{ .Draft = core::draft_after(aRequest.Change), .Written = true };
		}
		bool                                                 ChangesDraftState = false;
		std::vector<application::review_draft_state_request> Drafted;
		auto                                                 change_auto_merge(
			const application::review_auto_merge_request& aRequest,
			const std::stop_token                         aStop)
			-> std::expected<application::review_auto_merge_receipt, application::review_mutation_failure> override
		{
			if (aStop.stop_requested()) {
				return std::unexpected(application::review_mutation_failure::cancelled);
			}
			AutoMerged.push_back(aRequest);
			return application::review_auto_merge_receipt{ .Enabled = aRequest.Change == core::auto_merge_change::enable, .Method = aRequest.Method, .Written = true };
		}
		bool                                                ChangesAutoMerge = false;
		std::vector<application::review_auto_merge_request> AutoMerged;

		auto resolve_thread(
			const application::review_thread_resolution_request& aRequest,
			const std::stop_token                                aStop)
			-> std::expected<application::review_thread_resolution_receipt, application::review_mutation_failure> override
		{
			if (aStop.stop_requested()) {
				return std::unexpected(application::review_mutation_failure::cancelled);
			}
			Resolved.push_back(aRequest);
			if (ResolutionFailure) {
				return std::unexpected(*ResolutionFailure);
			}
			return application::review_thread_resolution_receipt{ .Thread = aRequest.Thread, .Resolved = aRequest.Resolve };
		}

		bool                                                       Resolves = false;
		std::optional<application::review_mutation_failure>        ResolutionFailure;
		std::vector<application::review_thread_resolution_request> Resolved;
		core::review_mutation_target                               Reported     = target();
		std::size_t                                                Observations = 0U;
		std::vector<bool>                                          StopObserved;
		std::vector<application::review_mutation_request>          Submitted;
		std::function<void()>                                      OnObserve;
		std::optional<application::review_mutation_submission>     NextSubmission;
	};

	class recording_projection final
		: public application::review_mutation_projection_port,
		  public application::review_mutation_source_port
	{
	public:
		void publish(const application::review_mutation_terminal& aTerminal) override
		{
			Published.push_back(aTerminal);
		}
		void publish_resolution(const application::review_thread_resolution_terminal& aTerminal) override
		{
			Resolutions.push_back(aTerminal);
		}
		void publish_reaction(const application::review_reaction_terminal& aTerminal) override
		{
			Reactions.push_back(aTerminal);
		}
		std::vector<application::review_reaction_terminal> Reactions;
		void                                               publish_description(const application::review_description_terminal& aTerminal) override
		{
			Descriptions.push_back(aTerminal);
		}
		std::vector<application::review_description_terminal> Descriptions;
		void                                                  publish_reviewers(const application::review_reviewer_terminal& aTerminal) override
		{
			Reviewers.push_back(aTerminal);
		}
		std::vector<application::review_reviewer_terminal> Reviewers;
		void                                               publish_draft_state(const application::review_draft_state_terminal& aTerminal) override
		{
			DraftStates.push_back(aTerminal);
		}
		std::vector<application::review_draft_state_terminal> DraftStates;
		void                                                  publish_auto_merge(const application::review_auto_merge_terminal& aTerminal) override
		{
			AutoMerges.push_back(aTerminal);
		}
		std::vector<application::review_auto_merge_terminal> AutoMerges;
		void                                                 publish_comment_edit(const application::review_comment_edit_terminal& aTerminal) override
		{
			CommentEdits.push_back(aTerminal);
		}
		std::vector<application::review_comment_edit_terminal> CommentEdits;

		std::optional<application::review_mutation_source_observation> Source = [] {
			const auto request = publication_request();
			return application::review_mutation_source_observation{
				.Authority      = request.SelectedDiff.Request.WorkbenchAuthority,
				.File           = request.SelectedDiff.Request.File,
				.Target         = live_target(),
				.ActingIdentity = acting_identity(),
				.Material       = { .Key = request.SelectedDiff.Key, .LeftLines = 100U, .RightLines = 100U },
			};
		}();
		auto                                                        observe_review_source(core::workbench_file_id) const -> std::optional<application::review_mutation_source_observation> override { return Source; }
		std::vector<application::review_mutation_terminal>          Published;
		std::vector<application::review_thread_resolution_terminal> Resolutions;
	};

	class parallel_executor final : public application::effect_executor
	{
	public:
		void post(std::function<void()> aTask) override
		{
			std::scoped_lock lock{ Mutex };
			Workers.emplace_back(std::move(aTask));
			++Posts;
		}

		void join()
		{
			auto workers = std::vector<std::jthread>{ };
			{
				std::scoped_lock lock{ Mutex };
				workers.swap(Workers);
			}
			workers.clear();
		}

		[[nodiscard]] auto posts() const -> std::size_t
		{
			std::scoped_lock lock{ Mutex };
			return Posts;
		}

	private:
		mutable std::mutex        Mutex;
		std::vector<std::jthread> Workers;
		std::size_t               Posts = 0U;
	};

	class barrier_provider final : public application::review_mutation_port
	{
	public:
		auto observe_target() -> std::expected<
			core::review_mutation_target,
			application::review_mutation_failure> override
		{
			return observe_target(std::stop_token{ });
		}

		auto observe_target(const std::stop_token aStop) -> std::expected<
			core::review_mutation_target,
			application::review_mutation_failure> override
		{
			{
				auto lock = std::unique_lock{ Mutex };
				++Active;
				MaximumActive = std::max(MaximumActive, Active);
				Entered       = true;
				Condition.notify_all();
				Condition.wait(lock, [this] { return Released; });
				--Active;
			}
			return aStop.stop_requested()
				? std::unexpected(application::review_mutation_failure::cancelled)
				: std::expected<
					  core::review_mutation_target,
					  application::review_mutation_failure>{ target() };
		}

		auto submit(const application::review_mutation_request& aRequest)
			-> std::expected<
				application::review_mutation_receipt,
				application::review_mutation_failure> override
		{
			return submit(aRequest, std::stop_token{ });
		}

		auto submit(
			const application::review_mutation_request&,
			const std::stop_token)
			-> std::expected<
				application::review_mutation_receipt,
				application::review_mutation_failure> override
		{
			++Submissions;
			return application::review_mutation_receipt{
				.ServerCommentId = "unexpected",
			};
		}

		[[nodiscard]] auto capabilities() const
			-> application::review_provider_capabilities override
		{
			return { };
		}

		void wait_until_entered()
		{
			auto lock = std::unique_lock{ Mutex };
			Condition.wait(lock, [this] { return Entered; });
		}

		void release()
		{
			{
				std::scoped_lock lock{ Mutex };
				Released = true;
			}
			Condition.notify_all();
		}

		[[nodiscard]] auto maximum_active() const -> std::size_t
		{
			std::scoped_lock lock{ Mutex };
			return MaximumActive;
		}

		std::size_t Submissions = 0U;

	private:
		mutable std::mutex      Mutex;
		std::condition_variable Condition;
		std::size_t             Active        = 0U;
		std::size_t             MaximumActive = 0U;
		bool                    Entered       = false;
		bool                    Released      = false;
	};

	[[nodiscard]] auto testing_grant()
		-> application::review_mutation_execution_grant
	{
		return application::make_review_mutation_testing_grant(
			core::application_session_id{ 3U },
			core::request_generation{ 8U },
			live_target(),
			acting_identity());
	}

	// [[BPR-0657]]. A thread resolution: refused before any effect without
	// the provider's capability, a nameless thread, or a grant that does not
	// permit it (another session; a one-shot issued for a publication); with
	// the capability and a permitting grant it reaches the provider bound to
	// the target and actor and its terminal names the thread's new state.
	// [[BPR-0657]]. A root comment drafted from a left-side selection is
	// unsupported, since it is anchored where it is published; a reply drafted
	// from the same selection is admitted, since its thread anchors it.
	void test_a_reply_may_be_drafted_from_a_left_side_selection()
	{
		auto  provider   = std::make_unique<fake_provider>();
		auto* observed   = provider.get();
		auto  effects    = application::manual_executor{ };
		auto  decisions  = application::manual_executor{ };
		auto  projection = recording_projection{ };
		auto  host       = application::review_mutation_application_host{
			std::move(provider),
			live_target(),
			acting_identity(),
			core::application_session_id{ 3U },
			core::request_generation{ 8U },
			testing_grant(),
			effects,
			decisions,
			projection,
			&projection,
		};
		auto left                         = publication_request();
		left.Selection.PreferredLine.Side = core::diff_side::left;
		left.Proposal.Anchor              = left.Selection.PreferredLine;
		static_cast<void>(host.publish(left));
		expect(effects.pending() == 0U && decisions.pending() == 1U, "a left-side root comment is refused before any effect");
		decisions.run_next();
		expect(!projection.Published.empty() && !projection.Published.back().Result.has_value()
				   && projection.Published.back().Result.error() == application::review_mutation_failure::unsupported,
			   "the left-side root comment is unsupported");
		auto reply                   = left;
		reply.Proposal.ReplyToThread = "PRRT_fixture_1";
		static_cast<void>(host.publish(reply));
		expect(effects.pending() == 1U, "a reply from the same selection is admitted");
		effects.run_next();
		decisions.run_next();
		expect(observed->Submitted.size() == 1U
				   && observed->Submitted.front().Proposal.ReplyToThread == std::optional<std::string>{ "PRRT_fixture_1" }
				   && observed->Submitted.front().LiveBinding.has_value()
				   && observed->Submitted.front().LiveBinding->Anchor.Semantic.Side == core::diff_side::left
				   && projection.Published.back().Result.has_value(),
			   "the reply reaches the provider naming its thread, bound to the left-side line it was drafted from");
		host.shutdown();
	}

	// [[BPR-1745]]. A reply to an outdated thread is held to the
	// thread: the provider is asked to write it on the thread's path and the
	// commit the thread was written on, at the thread-bound anchor, with no
	// source and no selection read. Anything else carrying that anchor, or a
	// thread written on the head, is refused before any effect.
	void test_an_outdated_threads_reply_is_held_to_its_thread()
	{
		auto  provider   = std::make_unique<fake_provider>();
		auto* observed   = provider.get();
		auto  effects    = application::manual_executor{ };
		auto  decisions  = application::manual_executor{ };
		auto  projection = recording_projection{ };
		auto  host       = application::review_mutation_application_host{
			std::move(provider),
			live_target(),
			acting_identity(),
			core::application_session_id{ 3U },
			core::request_generation{ 8U },
			testing_grant(),
			effects,
			decisions,
			projection,
			&projection,
		};
		const auto written = oid<core::git_commit_oid>(91U);
		auto       reply   = application::review_mutation_publication_request{ };
		reply.Proposal     = core::review_publication_proposal{
			.Draft         = core::review_draft_id{ 77U },
			.Anchor        = core::thread_reply_anchor(publication_request().Proposal.Anchor.Comparison),
			.Body          = "Is this still true after the change?",
			.ReplyToThread = "PRRT_outdated_1",
		};
		reply.Acknowledged = true;
		reply.ThreadReply  = application::review_mutation_thread_reply_binding{ .Path = "fixture/review.txt", .OriginalCommit = written };
		const auto refused = [&](const application::review_mutation_publication_request& aRequest, const std::string_view aWhy) {
			const auto before = observed->Submitted.size();
			static_cast<void>(host.publish(aRequest));
			expect(effects.pending() == 0U, std::string{ aWhy } + ": no effect is queued");
			decisions.drain();
			expect(observed->Submitted.size() == before && !projection.Published.empty() && !projection.Published.back().Result.has_value(),
				   std::string{ aWhy } + ": refused before the provider");
		};
		auto comment                   = reply;
		comment.Proposal.ReplyToThread = std::nullopt;
		refused(comment, "a new comment cannot be bound to a thread");
		auto unbound        = reply;
		unbound.ThreadReply = std::nullopt;
		refused(unbound, "the thread-bound anchor without the thread's binding");
		auto lined            = reply;
		lined.Proposal.Anchor = publication_request().Proposal.Anchor;
		refused(lined, "the thread's binding with a reply on a line");
		auto escaped              = reply;
		escaped.ThreadReply->Path = "../outside.txt";
		refused(escaped, "a path that leaves the repository");

		static_cast<void>(host.publish(reply));
		expect(effects.pending() == 1U, "the outdated thread's reply is admitted without a selection or a source");
		effects.run_next();
		decisions.run_next();
		expect(observed->Submitted.size() == 1U, "the provider is asked once");
		const auto& submitted = observed->Submitted.front();
		expect(submitted.Proposal.ReplyToThread == std::optional<std::string>{ "PRRT_outdated_1" } && submitted.LiveBinding.has_value()
				   && core::thread_bound_anchor(submitted.LiveBinding->Anchor.Semantic) && submitted.LiveBinding->Anchor.Commit == written
				   && submitted.LiveBinding->Anchor.Path == "fixture/review.txt" && !submitted.LiveBinding->Anchor.RemoteLine && !submitted.Source
				   && application::thread_bound_binding(submitted.LiveBinding->Anchor)
				   && submitted.IdempotencyKey == application::idempotency_key_for(reply.Proposal, submitted.Target)
				   && projection.Published.back().Result.has_value(),
			   "it reaches the provider naming its thread, on the thread's path and the commit it was written on, under its idempotency key");
		// [[BPR-2112]]. A thread written on the head is answered by the
		// thread the same way: Draft replies binds such replies too.
		auto current                        = reply;
		current.Proposal.Draft              = core::review_draft_id{ 78U };
		current.Proposal.ReplyToThread      = "PRRT_current_1";
		current.ThreadReply->OriginalCommit = live_target().Semantic.ExpectedHead;
		static_cast<void>(host.publish(current));
		expect(effects.pending() == 1U, "a thread written on the head is admitted by the thread");
		effects.run_next();
		decisions.run_next();
		expect(observed->Submitted.size() == 2U && observed->Submitted.back().LiveBinding.has_value()
				   && observed->Submitted.back().LiveBinding->Anchor.Commit == live_target().Semantic.ExpectedHead
				   && application::thread_bound_binding(observed->Submitted.back().LiveBinding->Anchor),
			   "it reaches the provider bound to its thread on the head");
		host.shutdown();
	}

	// [[BPR-1212]]. A root comment on a base line is GitHub's `side: LEFT`.
	// It is admitted only with the source's evidence that the left document
	// is numbered as GitHub's base, and it is bound to that side with the base
	// document's line count; a range on the base side keeps its first line.
	void test_a_base_line_root_needs_githubs_base_numbering()
	{
		auto  provider                        = std::make_unique<fake_provider>();
		auto* observed                        = provider.get();
		auto  effects                         = application::manual_executor{ };
		auto  decisions                       = application::manual_executor{ };
		auto  projection                      = recording_projection{ };
		projection.Source->Material.LeftLines = 60U;
		auto host                             = application::review_mutation_application_host{
			std::move(provider),
			live_target(),
			acting_identity(),
			core::application_session_id{ 3U },
			core::request_generation{ 8U },
			testing_grant(),
			effects,
			decisions,
			projection,
			&projection,
		};
		auto base                         = publication_request();
		base.Selection.PreferredLine.Side = core::diff_side::left;
		base.Proposal.Anchor              = base.Selection.PreferredLine;
		static_cast<void>(host.publish(base));
		decisions.drain();
		expect(effects.pending() == 0U && !projection.Published.empty() && !projection.Published.back().Result.has_value()
				   && projection.Published.back().Result.error() == application::review_mutation_failure::unsupported,
			   "without the evidence a base-line root is unsupported before any effect");

		projection.Source->Material.BaseNumberedAsGitHub = true;
		auto ranged                                      = base;
		ranged.Proposal.Draft                            = core::review_draft_id{ 71U };
		ranged.Proposal.StartLine                        = 10U;
		static_cast<void>(host.publish(ranged));
		expect(effects.pending() == 1U, "with the evidence a base-line range is admitted");
		effects.run_next();
		decisions.run_next();
		expect(observed->Submitted.size() == 1U && observed->Submitted.front().LiveBinding.has_value()
				   && observed->Submitted.front().LiveBinding->Anchor.Semantic.Side == core::diff_side::left
				   && observed->Submitted.front().LiveBinding->Anchor.Semantic.Line == 12U
				   && observed->Submitted.front().LiveBinding->Anchor.Path == "renamed/current.cpp"
				   && observed->Submitted.front().Proposal.StartLine == std::optional<std::uint32_t>{ 10U }
				   && observed->Submitted.front().Source.has_value() && observed->Submitted.front().Source->LineCount == 60U,
			   "it reaches the provider on the left, on the head's path, with its first line and the base document's line count");

		auto past                         = base;
		past.Proposal.Draft               = core::review_draft_id{ 72U };
		past.Selection.PreferredLine.Line = 60U;
		past.Proposal.Anchor              = past.Selection.PreferredLine;
		static_cast<void>(host.publish(past));
		decisions.drain();
		expect(effects.pending() == 0U && !projection.Published.back().Result.has_value(), "a base line past the base document is refused");
		host.shutdown();
	}

	// RFC-BPR-0089 M4 (owner decision Q1). A root comment on a commit-filtered
	// diff whose right side is C1, an earlier commit than the head, is placed
	// by the core from the source's facts: at the head's line when the line is
	// unchanged there, otherwise on C1 at its own line, natively and with no
	// file-comment fallback. A line GitHub resolves nowhere, a chain without
	// C1, missing facts and a reply off the head are refused before any effect.
	void test_filtered_diff_comments_are_placed_by_the_core()
	{
		const auto head                 = oid<core::git_commit_oid>(30U);
		const auto base                 = oid<core::git_commit_oid>(20U);
		const auto c1                   = oid<core::git_commit_oid>(25U);
		auto       request              = publication_request();
		request.SelectedDiff.Key.Filter = core::filtered_diff_endpoints{ .Left = base, .Right = c1 };
		bind_resolved_endpoints(request);
		const auto digest                          = core::comparison_digest(request.SelectedDiff.Key);
		request.Selection.Comparison               = digest;
		request.Selection.PreferredLine.Comparison = digest;
		request.Proposal.Anchor                    = request.Selection.PreferredLine;
		const auto at                              = [&request](const std::uint32_t aLine, const std::uint64_t aDraft) {
			auto line                         = request;
			line.Proposal.Draft               = core::review_draft_id{ aDraft };
			line.Selection.PreferredLine.Line = aLine;
			line.Proposal.Anchor              = line.Selection.PreferredLine;
			return line;
		};

		auto  provider                  = std::make_unique<fake_provider>();
		auto* observed                  = provider.get();
		auto  effects                   = application::manual_executor{ };
		auto  decisions                 = application::manual_executor{ };
		auto  projection                = recording_projection{ };
		projection.Source->Material.Key = request.SelectedDiff.Key;
		// C1 against the head: two lines inserted above line 10 (zero-based),
		// C1's line 10 replaced. The merge base against C1: line 10 replaced.
		const auto lines = core::filtered_comment_lines{
			.RightToHead = core::line_correspondence{ .LeftLines = 100U, .RightLines = 102U, .Unchanged = { { 0U, 0U, 10U }, { 11U, 13U, 89U } } },
			.BaseToRight = core::line_correspondence{ .LeftLines = 100U, .RightLines = 100U, .Unchanged = { { 0U, 0U, 10U }, { 11U, 11U, 89U } } },
			.LeftToBase  = std::nullopt,
			// The merge base against the head: its line 10 became three lines.
			.BaseToHead = core::line_correspondence{ .LeftLines = 100U, .RightLines = 102U, .Unchanged = { { 0U, 0U, 10U }, { 11U, 13U, 89U } } },
		};
		projection.Source->Filtered = core::filtered_comment_source{ .Head = head, .MergeBase = base, .Diff = *request.SelectedDiff.Key.Filter, .Chain = { c1, head }, .Fork = base, .Lines = lines };
		auto host                   = application::review_mutation_application_host{
			std::move(provider),
			live_target(),
			acting_identity(),
			core::application_session_id{ 3U },
			core::request_generation{ 8U },
			testing_grant(),
			effects,
			decisions,
			projection,
			&projection,
		};

		static_cast<void>(host.publish(at(12U, 81U)));
		expect(effects.pending() == 1U, "a line unchanged at the head is admitted");
		effects.run_next();
		decisions.drain();
		const auto& moved = observed->Submitted.back();
		expect(moved.LiveBinding && moved.LiveBinding->Anchor.Commit == head && moved.LiveBinding->Anchor.RemoteLine == std::optional<std::uint32_t>{ 14U }
				   && moved.LiveBinding->Anchor.Semantic.Line == 12U && moved.Source && moved.Source->Placement == core::review_placement::legacy_line,
			   "it goes to the head at the head's line, natively only");

		static_cast<void>(host.publish(at(10U, 82U)));
		expect(effects.pending() == 1U, "a line the head changed is admitted");
		effects.run_next();
		decisions.drain();
		const auto& earlier = observed->Submitted.back();
		expect(earlier.LiveBinding && earlier.LiveBinding->Anchor.Commit == c1 && earlier.LiveBinding->Anchor.RemoteLine == std::optional<std::uint32_t>{ 10U }
				   && application::valid(*earlier.LiveBinding) && earlier.Source && earlier.Source->Placement == core::review_placement::legacy_line,
			   "it goes to C1 at C1's line, a valid live binding off the head");
		expect(projection.Published.back().Result.has_value(), "both are published");

		const auto refused = [&](application::review_mutation_publication_request aRequest, const std::string_view aWhat) {
			const auto before = observed->Submitted.size();
			static_cast<void>(host.publish(std::move(aRequest)));
			expect(effects.pending() == 0U, aWhat);
			decisions.drain();
			expect(observed->Submitted.size() == before && !projection.Published.back().Result.has_value()
					   && projection.Published.back().Result.error() == application::review_mutation_failure::unsupported,
				   aWhat);
		};
		// [[BPR-1706]]. Changed at the head and outside every hunk of the merge
		// base to C1: GitHub resolves it on no commit, so it goes as a file
		// comment at the head, its permalink naming C1's line 51.
		projection.Source->Filtered->Lines->RightToHead = core::line_correspondence{ .LeftLines = 100U, .RightLines = 100U, .Unchanged = { { 0U, 0U, 50U }, { 51U, 51U, 49U } } };
		expect(host.comment_destination(at(50U, 83U)).error() == application::review_mutation_failure::unsupported,
			   "a line GitHub cannot take as a line comment is no review comment: a review's comments are line comments");
		static_cast<void>(host.publish(at(50U, 83U)));
		expect(effects.pending() == 1U, "a line GitHub resolves on no commit is admitted as a file comment");
		effects.run_next();
		decisions.drain();
		const auto& unresolvable = observed->Submitted.back();
		expect(unresolvable.LiveBinding && unresolvable.LiveBinding->Anchor.Commit == head && !unresolvable.LiveBinding->Anchor.RemoteLine
				   && unresolvable.LiveBinding->Anchor.Semantic.Line == 50U && unresolvable.Source
				   && unresolvable.Source->Placement == core::review_placement::unresolvable_line && unresolvable.Source->Endpoint == request.SelectedDiff.RightEndpoint
				   && !unresolvable.Source->LeftEndpoint && unresolvable.Representation == core::review_publication_representation::native_line,
			   "it is bound at the head with no moved line, its source the diff's right document, for the provider's direct file comment");
		projection.Source->Filtered->Lines = lines;
		projection.Source->Filtered->Chain = { head };
		refused(at(10U, 84U), "a commit outside the pull request's chain is refused before any write");
		projection.Source->Filtered->Chain = { c1, head };
		projection.Source->Filtered->Lines.reset();
		refused(at(10U, 85U), "a line placed before its lines are read is refused");
		projection.Source->Filtered.reset();
		refused(at(12U, 86U), "a filtered diff without the facts is refused");
		projection.Source->Filtered  = core::filtered_comment_source{ .Head = head, .MergeBase = base, .Diff = *request.SelectedDiff.Key.Filter, .Chain = { c1, head }, .Fork = base, .Lines = lines };
		auto reply                   = at(12U, 87U);
		reply.Proposal.ReplyToThread = "PRRT_fixture_2";
		refused(reply, "a reply from a diff whose right side is not the head is refused");

		// [[BPR-1732]]. Converted to a file comment, the line the head changed,
		// which would go outdated on C1, and the line unchanged at the head go
		// as file comments at the head, their permalinks naming C1's lines.
		const auto converted = [&at](const std::uint32_t aLine, const std::uint64_t aDraft) {
			auto file                 = at(aLine, aDraft);
			file.Proposal.FileSubject = true;
			return file;
		};
		expect(host.comment_destination(converted(10U, 88U)).error() == application::review_mutation_failure::unsupported, "a file comment is no review comment");
		for (const auto line : { 10U, 12U }) {
			static_cast<void>(host.publish(converted(line, 89U + line)));
			expect(effects.pending() == 1U, "a converted comment is admitted");
			effects.run_next();
			decisions.drain();
			const auto& file = observed->Submitted.back();
			expect(file.LiveBinding && file.LiveBinding->Anchor.Commit == head && !file.LiveBinding->Anchor.RemoteLine && file.LiveBinding->Anchor.Semantic.Line == line
					   && file.Source && file.Source->Placement == core::review_placement::unresolvable_line && file.Source->Endpoint == request.SelectedDiff.RightEndpoint
					   && file.Source->Comparison.Filter && file.Source->Comparison.Filter->Right == c1 && file.Proposal.FileSubject,
				   "it is bound at the head for the provider's direct file comment, its line C1's, never moved");
		}
		projection.Source->Filtered->Lines.reset();
		static_cast<void>(host.publish(converted(10U, 95U)));
		expect(effects.pending() == 1U, "a converted comment needs no read lines: its permalink names the line as written");
		effects.run_next();
		decisions.drain();
		expect(observed->Submitted.back().Source->Placement == core::review_placement::unresolvable_line, "and is the file comment");
		projection.Source->Filtered->Lines = lines;
		projection.Source->Filtered->Chain = { head };
		refused(converted(10U, 96U), "a converted comment on a commit outside the chain is refused");
		projection.Source->Filtered->Chain = { c1, head };
		auto convertedRange                = converted(12U, 97U);
		convertedRange.Proposal.StartLine  = 11U;
		refused(convertedRange, "a converted range is refused: a file comment links to one line");
		host.shutdown();
	}

	/// [[BPR-1706]] AC1. Only C3 shown: the left side is C2. A left line the
	/// merge base does not have unchanged (C1 changed it) goes as a file
	/// comment whose permalink names the line at C2, from the left document.
	void test_a_filtered_base_line_the_merge_base_changed_is_a_file_comment()
	{
		const auto head                 = oid<core::git_commit_oid>(30U);
		const auto base                 = oid<core::git_commit_oid>(20U);
		const auto c2                   = oid<core::git_commit_oid>(25U);
		auto       request              = publication_request();
		request.SelectedDiff.Key.Filter = core::filtered_diff_endpoints{ .Left = c2, .Right = head };
		bind_resolved_endpoints(request);
		const auto digest                          = core::comparison_digest(request.SelectedDiff.Key);
		request.Selection.Comparison               = digest;
		request.Selection.PreferredLine.Comparison = digest;
		request.Selection.PreferredLine.Side       = core::diff_side::left;
		request.Proposal.Anchor                    = request.Selection.PreferredLine;
		const auto at                              = [&request](const std::uint32_t aLine, const std::uint64_t aDraft) {
			auto line                         = request;
			line.Proposal.Draft               = core::review_draft_id{ aDraft };
			line.Selection.PreferredLine.Line = aLine;
			line.Proposal.Anchor              = line.Selection.PreferredLine;
			return line;
		};
		auto  provider                  = std::make_unique<fake_provider>();
		auto* observed                  = provider.get();
		auto  effects                   = application::manual_executor{ };
		auto  decisions                 = application::manual_executor{ };
		auto  projection                = recording_projection{ };
		projection.Source->Material.Key = request.SelectedDiff.Key;
		// C2 against the merge base: C2's line 10 replaced. The merge base
		// against the head: the same line replaced, so line 10's neighbours lie
		// in GitHub's hunk and line 60 lies in none.
		const auto lines = core::filtered_comment_lines{
			.RightToHead = std::nullopt,
			.BaseToRight = std::nullopt,
			.LeftToBase  = core::line_correspondence{ .LeftLines = 100U, .RightLines = 100U, .Unchanged = { { 0U, 0U, 10U }, { 11U, 11U, 89U } } },
			.BaseToHead  = core::line_correspondence{ .LeftLines = 100U, .RightLines = 100U, .Unchanged = { { 0U, 0U, 10U }, { 11U, 11U, 89U } } },
		};
		projection.Source->Filtered = core::filtered_comment_source{ .Head = head, .MergeBase = base, .Diff = *request.SelectedDiff.Key.Filter, .Chain = { c2, head }, .Fork = base, .Lines = lines };
		auto host                   = application::review_mutation_application_host{
			std::move(provider),
			live_target(),
			acting_identity(),
			core::application_session_id{ 3U },
			core::request_generation{ 8U },
			testing_grant(),
			effects,
			decisions,
			projection,
			&projection,
		};
		for (const auto& [line, draft] : { std::pair{ 10U, 91U }, std::pair{ 60U, 92U } }) {
			static_cast<void>(host.publish(at(line, draft)));
			expect(effects.pending() == 1U, "a base line GitHub has no LEFT line for is admitted as a file comment");
			effects.run_next();
			decisions.drain();
			const auto& sent = observed->Submitted.back();
			expect(sent.LiveBinding && sent.LiveBinding->Anchor.Commit == head && !sent.LiveBinding->Anchor.RemoteLine && sent.LiveBinding->Anchor.Semantic.Side == core::diff_side::left
					   && sent.LiveBinding->Anchor.Semantic.Line == line && sent.LiveBinding->Anchor.Path == "renamed/current.cpp" && sent.Source
					   && sent.Source->Placement == core::review_placement::unresolvable_line && sent.Source->LeftEndpoint == request.SelectedDiff.LeftEndpoint
					   && sent.Source->LineCount == 100U,
				   "it is bound at the head's path with the left document for its permalink, changed (AC1) or outside GitHub's diff");
		}
		static_cast<void>(host.publish(at(13U, 93U)));
		effects.run_next();
		decisions.drain();
		expect(observed->Submitted.back().Source->Placement == core::review_placement::unknown && !observed->Submitted.back().LiveBinding->Anchor.RemoteLine
				   && !observed->Submitted.back().Source->LeftEndpoint,
			   "a base line the merge base has unchanged, near a change, is still GitHub's LEFT line");
		host.shutdown();
	}

	/// [[BPR-1735]] (owner, 2026-10-22). On the Whole PR diff the core places
	/// a new comment by the measured hunk rule: within three lines of a change
	/// of the merge base to the head it is a line comment, as before; outside
	/// every hunk it is bound for RFC-BPR-0022's file comment with no native
	/// attempt and is no review comment; a range leaving the hunk is refused;
	/// and with the lines unread nothing is inferred.
	void test_a_whole_pr_line_outside_github_diff_is_a_file_comment()
	{
		auto request = publication_request();
		bind_resolved_endpoints(request);
		const auto head = request.SelectedDiff.Request.Diff.Comparison.Right.Commit;
		const auto base = request.SelectedDiff.Request.Diff.Comparison.Left.Commit;
		const auto at   = [&request](const core::diff_side aSide, const std::uint32_t aLine, const std::uint64_t aDraft, const std::optional<std::uint32_t> aStart = std::nullopt) {
			auto line                         = request;
			line.Proposal.Draft               = core::review_draft_id{ aDraft };
			line.Selection.PreferredLine.Side = aSide;
			line.Selection.PreferredLine.Line = aLine;
			line.Proposal.Anchor              = line.Selection.PreferredLine;
			line.Proposal.StartLine           = aStart;
			return line;
		};
		auto  provider                  = std::make_unique<fake_provider>();
		auto* observed                  = provider.get();
		auto  effects                   = application::manual_executor{ };
		auto  decisions                 = application::manual_executor{ };
		auto  projection                = recording_projection{ };
		projection.Source->Material.Key = request.SelectedDiff.Key;
		// BPR-Test #124's shape: line 10 (zero-based 9) changed.
		const auto lines             = core::line_correspondence{ .LeftLines = 100U, .RightLines = 100U, .Unchanged = { { 0U, 0U, 9U }, { 10U, 10U, 90U } } };
		projection.Source->WholeDiff = core::whole_diff_comment_source{ .Head = head, .MergeBase = base, .BaseToHead = lines };
		// [[BPR-1736]]. Where this profile learned GitHub refuses such a line.
		projection.Source->OffHunkFact = core::off_hunk_creation_capability::unsupported;
		auto host                      = application::review_mutation_application_host{
			std::move(provider),
			live_target(),
			acting_identity(),
			core::application_session_id{ 3U },
			core::request_generation{ 8U },
			testing_grant(),
			effects,
			decisions,
			projection,
			&projection,
		};
		const auto sent = [&](application::review_mutation_publication_request aRequest, const std::string_view aWhat) -> const application::review_mutation_request& {
			static_cast<void>(host.publish(std::move(aRequest)));
			expect(effects.pending() == 1U, aWhat);
			effects.run_next();
			decisions.drain();
			return observed->Submitted.back();
		};
		const auto refused = [&](application::review_mutation_publication_request aRequest, const application::review_mutation_failure aFailure, const std::string_view aWhat) {
			const auto before = observed->Submitted.size();
			static_cast<void>(host.publish(std::move(aRequest)));
			expect(effects.pending() == 0U, aWhat);
			decisions.drain();
			expect(observed->Submitted.size() == before && !projection.Published.back().Result.has_value() && projection.Published.back().Result.error() == aFailure, aWhat);
		};

		const auto& inside = sent(at(core::diff_side::right, 12U, 61U), "a line three after the change is admitted");
		expect(inside.Source && inside.Source->Placement == core::review_placement::unknown && !inside.LiveBinding->Anchor.RemoteLine && inside.LiveBinding->Anchor.Commit == head,
			   "as the line comment it always was");
		expect(host.comment_destination(at(core::diff_side::right, 12U, 62U)).has_value(), "and it can join a review");

		expect(host.comment_destination(at(core::diff_side::right, 13U, 63U)).error() == application::review_mutation_failure::unsupported,
			   "a line four after it is no review comment: a review's comments are line comments");
		const auto& outside = sent(at(core::diff_side::right, 13U, 64U), "a line four after the change is admitted");
		expect(outside.Source && outside.Source->Placement == core::review_placement::unresolvable_line && outside.LiveBinding->Anchor.Commit == head
				   && !outside.LiveBinding->Anchor.RemoteLine && outside.LiveBinding->Anchor.Semantic.Line == 13U && outside.Source->Endpoint == request.SelectedDiff.RightEndpoint
				   && !outside.Source->LeftEndpoint && outside.Representation == core::review_publication_representation::native_line,
			   "bound at the head, its source the head's document, for the provider's direct file comment");

		refused(at(core::diff_side::right, 13U, 65U, 11U), application::review_mutation_failure::unsupported, "a range leaving the hunk is refused before any write");

		// A base line: placed only when the left document is the merge base's.
		refused(at(core::diff_side::left, 50U, 66U), application::review_mutation_failure::unsupported, "a base line without that evidence is refused as before");
		projection.Source->Material.BaseNumberedAsGitHub = true;
		const auto& onBase                               = sent(at(core::diff_side::left, 50U, 67U), "a base line outside every hunk is admitted");
		expect(onBase.Source && onBase.Source->Placement == core::review_placement::unresolvable_line && onBase.Source->LeftEndpoint == request.SelectedDiff.LeftEndpoint
				   && onBase.LiveBinding->Anchor.Semantic.Side == core::diff_side::left,
			   "as a file comment whose permalink names the merge base's line, from the left document");
		const auto& nearBase = sent(at(core::diff_side::left, 7U, 68U), "a base line near the change is admitted");
		expect(nearBase.Source && nearBase.Source->Placement == core::review_placement::unknown && !nearBase.Source->LeftEndpoint, "as GitHub's LEFT line");

		// Unread lines infer nothing; another head is refused.
		projection.Source->WholeDiff->BaseToHead.reset();
		const auto& unread = sent(at(core::diff_side::right, 59U, 69U), "with the lines unread a far line is admitted");
		expect(unread.Source && unread.Source->Placement == core::review_placement::unknown, "and published natively, as before");
		// [[BPR-1732]]. Converted to a file comment, a line inside the hunk is
		// one too, with no native attempt, read lines or not.
		auto converted                 = at(core::diff_side::right, 12U, 71U);
		converted.Proposal.FileSubject = true;
		const auto& file               = sent(converted, "a converted line inside the hunk is admitted");
		expect(file.Source && file.Source->Placement == core::review_placement::unresolvable_line && !file.Source->CorePlacedOffHunk && file.LiveBinding->Anchor.Commit == head
				   && !file.LiveBinding->Anchor.RemoteLine && file.LiveBinding->Anchor.Semantic.Line == 12U,
			   "as the direct file comment at the head");
		projection.Source->WholeDiff = core::whole_diff_comment_source{ .Head = base, .MergeBase = base, .BaseToHead = lines };
		refused(at(core::diff_side::right, 59U, 70U), application::review_mutation_failure::stale_head, "a placement for another head is refused");
		host.shutdown();
	}

	/// [[BPR-1736]] (owner, 2026-10-22, D1, D3). With nothing learned, a line
	/// outside every hunk is bound `off_hunk` for one native attempt whose
	/// answer teaches the fact, and no review carries it; once GitHub accepted
	/// such a comment it is native, alone or in a review, and so is a range.
	/// The fact is the presented one; the provider checks the exact key.
	void test_a_whole_pr_line_outside_github_diff_follows_the_learned_fact()
	{
		auto request = publication_request();
		bind_resolved_endpoints(request);
		const auto head = request.SelectedDiff.Request.Diff.Comparison.Right.Commit;
		const auto base = request.SelectedDiff.Request.Diff.Comparison.Left.Commit;
		const auto at   = [&request](const core::diff_side aSide, const std::uint32_t aLine, const std::uint64_t aDraft, const std::optional<std::uint32_t> aStart = std::nullopt) {
			auto line                         = request;
			line.Proposal.Draft               = core::review_draft_id{ aDraft };
			line.Selection.PreferredLine.Side = aSide;
			line.Selection.PreferredLine.Line = aLine;
			line.Proposal.Anchor              = line.Selection.PreferredLine;
			line.Proposal.StartLine           = aStart;
			return line;
		};
		auto  provider                  = std::make_unique<fake_provider>();
		auto* observed                  = provider.get();
		auto  effects                   = application::manual_executor{ };
		auto  decisions                 = application::manual_executor{ };
		auto  projection                = recording_projection{ };
		projection.Source->Material.Key = request.SelectedDiff.Key;
		// BPR-Test #125's shape: line 10 (zero-based 9) changed.
		const auto lines             = core::line_correspondence{ .LeftLines = 100U, .RightLines = 100U, .Unchanged = { { 0U, 0U, 9U }, { 10U, 10U, 90U } } };
		projection.Source->WholeDiff = core::whole_diff_comment_source{ .Head = head, .MergeBase = base, .BaseToHead = lines };
		auto host                    = application::review_mutation_application_host{
			std::move(provider),
			live_target(),
			acting_identity(),
			core::application_session_id{ 3U },
			core::request_generation{ 8U },
			testing_grant(),
			effects,
			decisions,
			projection,
			&projection,
		};
		const auto sent = [&](application::review_mutation_publication_request aRequest, const std::string_view aWhat) -> const application::review_mutation_request& {
			static_cast<void>(host.publish(std::move(aRequest)));
			expect(effects.pending() == 1U, aWhat);
			effects.run_next();
			decisions.drain();
			return observed->Submitted.back();
		};

		expect(projection.Source->OffHunkFact == core::off_hunk_creation_capability::unknown, "nothing is learned to begin with");
		const auto& probe = sent(at(core::diff_side::right, 13U, 81U), "unknown: line 14 is admitted");
		expect(probe.Source && probe.Source->Placement == core::review_placement::off_hunk && probe.Source->CorePlacedOffHunk && !probe.LiveBinding->Anchor.RemoteLine
				   && probe.LiveBinding->Anchor.Commit == head && probe.Representation == core::review_publication_representation::native_line && !probe.Source->LeftEndpoint,
			   "for one native attempt at the line itself, whose answer teaches the fact");
		expect(host.comment_destination(at(core::diff_side::right, 13U, 82U)).error() == application::review_mutation_failure::unsupported, "and no review carries it: a review never probes");
		expect(host.comment_destination(at(core::diff_side::right, 12U, 83U)).has_value(), "a line in the hunk still joins a review");
		static_cast<void>(host.publish(at(core::diff_side::right, 13U, 84U, 11U)));
		decisions.drain();
		expect(effects.pending() == 0U && !projection.Published.back().Result && projection.Published.back().Result.error() == application::review_mutation_failure::unsupported,
			   "a range leaving the hunk is refused while nothing is learned");
		projection.Source->Material.BaseNumberedAsGitHub = true;
		const auto& baseProbe                            = sent(at(core::diff_side::left, 50U, 85U), "unknown: a base line outside every hunk is admitted");
		expect(baseProbe.Source && baseProbe.Source->Placement == core::review_placement::off_hunk && baseProbe.Source->CorePlacedOffHunk
				   && baseProbe.Source->LeftEndpoint == request.SelectedDiff.LeftEndpoint && baseProbe.LiveBinding->Anchor.Semantic.Side == core::diff_side::left,
			   "natively on GitHub's LEFT line, the merge base's document kept for a file comment after a refusal");

		projection.Source->OffHunkFact = core::off_hunk_creation_capability::supported;
		const auto& native             = sent(at(core::diff_side::right, 59U, 86U), "supported: line 60 is admitted");
		expect(native.Source && native.Source->Placement == core::review_placement::off_hunk && native.Source->CorePlacedOffHunk && !native.LiveBinding->Anchor.RemoteLine,
			   "as a native line comment");
		expect(host.comment_destination(at(core::diff_side::right, 59U, 87U)).has_value(), "and a review carries it (D3)");
		const auto& range = sent(at(core::diff_side::right, 20U, 88U, 11U), "supported: a range leaving the hunk is admitted");
		expect(range.Source && range.Source->Placement == core::review_placement::off_hunk && range.Proposal.StartLine == 11U, "natively");

		projection.Source->OffHunkFact = core::off_hunk_creation_capability::unsupported;
		const auto& file               = sent(at(core::diff_side::right, 59U, 89U), "unsupported: line 60 is admitted");
		expect(file.Source && file.Source->Placement == core::review_placement::unresolvable_line && !file.Source->CorePlacedOffHunk, "for the file comment at once");
		host.shutdown();
	}

	void test_thread_resolution_needs_the_capability_and_a_permitting_grant()
	{
		auto  provider   = std::make_unique<fake_provider>();
		auto* observed   = provider.get();
		auto  effects    = application::manual_executor{ };
		auto  decisions  = application::manual_executor{ };
		auto  projection = recording_projection{ };
		auto  observer   = std::make_shared<tests::insights_observer>();
		auto  host       = application::review_mutation_application_host{
			std::move(provider),
			live_target(),
			acting_identity(),
			core::application_session_id{ 3U },
			core::request_generation{ 8U },
			testing_grant(),
			effects,
			decisions,
			projection,
			&projection,
			{ observer, { } },
		};
		const auto request = application::review_thread_resolution_publication_request{
			.Thread = "PRRT_fixture_1", .Resolve = true
		};
		const auto refused = [&](const application::review_mutation_failure aFailure, const char* const aWhy) {
			expect(effects.pending() == 0U && decisions.pending() == 1U, aWhy);
			decisions.run_next();
			expect(!projection.Resolutions.empty() && !projection.Resolutions.back().Result.has_value()
					   && projection.Resolutions.back().Result.error() == aFailure
					   && projection.Resolutions.back().Request == request,
				   aWhy);
		};
		static_cast<void>(host.resolve(request));
		refused(application::review_mutation_failure::unsupported,
				"without the provider's capability the resolution is refused before any effect");
		observed->Resolves = true;
		static_cast<void>(host.resolve({ .Thread = "", .Resolve = true }));
		expect(decisions.pending() == 1U, "a nameless thread is refused before any effect");
		decisions.run_next();
		expect(projection.Resolutions.back().Result.error() == application::review_mutation_failure::undesignated_target,
			   "a nameless thread is an undesignated target");
		static_cast<void>(host.resolve(request, application::make_review_mutation_testing_grant(core::application_session_id{ 4U }, core::request_generation{ 8U }, live_target(), acting_identity())));
		refused(application::review_mutation_failure::unavailable, "another session's grant permits nothing");
		static_cast<void>(host.resolve(request, application::make_review_mutation_testing_grant(core::application_session_id{ 3U }, core::request_generation{ 8U }, live_target(), acting_identity(), publication_request())));
		refused(application::review_mutation_failure::unavailable, "a one-shot grant issued for a publication permits no resolution");
		expect(observed->Resolved.empty() && host.statistics().ThreadResolutions == 0U,
			   "no refusal reached the provider");

		const auto context = host.resolve(request);
		expect(context.Request.value() != 0U && effects.pending() == 1U && observed->Resolved.empty(),
			   "an admitted resolution is queued and returns immediately");
		effects.run_next();
		expect(observed->Resolved.size() == 1U && observed->Resolved.front().Thread == "PRRT_fixture_1"
				   && observed->Resolved.front().Resolve && observed->Resolved.front().Target == target()
				   && observed->Resolved.front().LiveBinding.has_value()
				   && observed->Resolved.front().LiveBinding->Target == live_target()
				   && observed->Resolved.front().LiveBinding->ActingIdentity == acting_identity(),
			   "the effect asks the provider for the exact thread, bound to the target and the actor");
		expect(decisions.pending() == 1U, "the effect posts its terminal to the decision lane");
		decisions.run_next();
		expect(projection.Resolutions.back().Context == context && projection.Resolutions.back().Result.has_value()
				   && projection.Resolutions.back().Result->Thread == "PRRT_fixture_1"
				   && projection.Resolutions.back().Result->Resolved
				   && host.statistics().ThreadResolutions == 1U,
			   "the terminal names the thread in its new state");
		auto unresolve    = request;
		unresolve.Resolve = false;
		static_cast<void>(host.resolve(unresolve));
		effects.run_next();
		decisions.run_next();
		expect(observed->Resolved.size() == 2U && !observed->Resolved.back().Resolve
				   && projection.Resolutions.back().Result.has_value() && !projection.Resolutions.back().Result->Resolved,
			   "unresolve reaches the provider and answers the open thread");
		expect(observer->reviews().size() == 1, "only a successful resolve adds a statistic; refusals and unresolve do not");
		static_cast<void>(host.resolve(request));
		effects.run_next();
		decisions.run_next();
		expect(observer->reviews().size() == 2 && observer->reviews()[0].Identity != observer->reviews()[1].Identity, "resolving again after unresolve counts a new event");
		host.shutdown();
	}

	// [[BPR-1826]]. A closed or merged pull request's binding: its identity
	// is valid, it takes a thread's resolution and nothing else, and the host
	// composed with it offers only that.
	void test_a_closed_pull_request_binding_takes_only_a_threads_resolution()
	{
		using change = core::pull_request_change;
		auto closed  = live_target();
		closed.Open  = false;
		expect(application::valid(live_target()) && application::valid_identity(live_target()), "an open binding is valid for every change");
		expect(!application::valid(closed) && application::valid_identity(closed), "a closed one keeps a valid identity but not the open-only contract");
		expect(application::valid_for(closed, change::thread_resolution), "and takes a thread's resolution");
		for (const auto other : { change::publication, change::reaction, change::description_edit, change::comment_edit, change::reviewer_request, change::draft_state, change::auto_merge }) {
			expect(!application::valid_for(closed, other) && application::valid_for(live_target(), other), "and no other change");
		}
		auto unnamed              = closed;
		unnamed.PullRequestNodeId = "";
		expect(!application::valid_identity(unnamed) && !application::valid_for(unnamed, change::thread_resolution), "a closed binding's identity is still checked in full");
		const auto all = application::review_provider_capabilities{ .ResolvesThreads = true, .RecordsViewedState = false, .Reacts = true, .EditsDescription = true, .EditsComments = true, .RequestsReviewers = true, .ChangesDraftState = true, .ChangesAutoMerge = true };
		expect(application::capabilities_for(live_target(), all) == all, "an open binding keeps every capability");
		const auto masked = application::capabilities_for(closed, all);
		expect(masked.ResolvesThreads && !masked.Reacts && !masked.EditsDescription && !masked.EditsComments && !masked.RequestsReviewers && !masked.ChangesDraftState && !masked.ChangesAutoMerge,
			   "a closed one keeps only thread resolution");
		auto noResolution            = all;
		noResolution.ResolvesThreads = false;
		expect(!application::capabilities_for(closed, noResolution).ResolvesThreads, "and never adds a capability the provider lacks");

		auto provider               = std::make_unique<fake_provider>();
		provider->Resolves          = true;
		provider->Reacts            = true;
		provider->EditsDescription  = true;
		provider->EditsComments     = true;
		provider->RequestsReviewers = true;
		provider->ChangesDraftState = true;
		auto* observed              = provider.get();
		auto  effects               = application::manual_executor{ };
		auto  decisions             = application::manual_executor{ };
		auto  projection            = recording_projection{ };
		auto  host                  = application::review_mutation_application_host{
			std::move(provider),
			closed,
			acting_identity(),
			core::application_session_id{ 3U },
			core::request_generation{ 8U },
			application::make_review_mutation_testing_grant(core::application_session_id{ 3U }, core::request_generation{ 8U }, closed, acting_identity()),
			effects,
			decisions,
			projection,
			&projection,
		};
		expect(host.capabilities() == masked, "the host composed for a closed pull request offers only thread resolution");

		static_cast<void>(host.resolve({ .Thread = "PRRT_fixture_1", .Resolve = true }));
		expect(effects.pending() == 1U, "a resolution on the closed pull request is admitted");
		effects.run_next();
		decisions.run_next();
		expect(observed->Resolved.size() == 1U && observed->Resolved.back().Resolve && observed->Resolved.back().LiveBinding.has_value()
				   && observed->Resolved.back().LiveBinding->Target == closed && !observed->Resolved.back().LiveBinding->Target.Open,
			   "and reaches the provider bound to the closed pull request");
		expect(!projection.Resolutions.empty() && projection.Resolutions.back().Result.has_value() && projection.Resolutions.back().Result->Resolved,
			   "the terminal names the thread resolved");
		static_cast<void>(host.resolve({ .Thread = "PRRT_fixture_1", .Resolve = false }));
		effects.run_next();
		decisions.run_next();
		expect(observed->Resolved.size() == 2U && !observed->Resolved.back().Resolve && projection.Resolutions.back().Result.has_value()
				   && !projection.Resolutions.back().Result->Resolved,
			   "an unresolve on the closed pull request reaches the provider and answers the open thread");

		static_cast<void>(host.react({ .Subject = "PRRC_fixture_1", .Content = core::reaction_content::heart, .Add = true }));
		static_cast<void>(host.edit_description({ .Original = "Before.", .Body = "After." }));
		static_cast<void>(host.edit_comment({ .Subject = "PRRC_fixture_1", .Original = "Before.", .Body = "After." }));
		static_cast<void>(host.change_draft_state({ .Change = core::draft_state_change::ready_for_review }));
		expect(effects.pending() == 0U, "no other change on the closed pull request is admitted to an effect");
		decisions.drain();
		expect(observed->Reacted.empty() && observed->Described.empty() && observed->Edited.empty() && observed->Drafted.empty() && observed->Submitted.empty(),
			   "and none reaches the provider");
		expect(!projection.Reactions.empty() && !projection.Reactions.back().Result.has_value() && !projection.Descriptions.empty()
				   && !projection.Descriptions.back().Result.has_value() && !projection.CommentEdits.empty() && !projection.CommentEdits.back().Result.has_value(),
			   "each is refused with a terminal");
		host.shutdown();
	}

	void test_conversation_retirement_drains_exact_terminals_and_shutdown_overrides_it()
	{
		for (const auto afterEffect : { false, true }) {
			for (const auto shutdown : { false, true }) {
				auto provider          = std::make_unique<fake_provider>();
				provider->Resolves     = true;
				provider->Reacts       = true;
				auto* const observed   = provider.get();
				auto        effects    = application::manual_executor{ };
				auto        decisions  = application::manual_executor{ };
				auto        projection = recording_projection{ };
				auto        host       = application::review_mutation_application_host{ std::move(provider), live_target(), acting_identity(),
																						core::application_session_id{ 3U }, core::request_generation{ 8U }, testing_grant(), effects, decisions, projection };
				const auto  resolution = host.resolve({ .Thread = "PRRT_fixture_1" });
				const auto  reaction   = host.react({ .Subject = "PRRC_fixture_1", .Content = core::reaction_content::heart, .Add = true });
				expect(!host.is_quiescent() && host.outstanding_requests() == 2U, "conversation effects keep their host alive");
				if (afterEffect) {
					effects.drain();
					expect(!host.is_quiescent() && decisions.pending() == 2U, "a held terminal is still owned work");
				}
				host.retire_conversation_changes();
				expect(host.resolve({ .Thread = "PRRT_fixture_2" }).Request.value() == 0U, "retirement admits no fresh write");
				if (shutdown) {
					host.shutdown();
					// A late same-context refresh cannot reopen a genuinely closed host.
					host.retire_conversation_changes();
				}
				effects.drain();
				expect(!host.is_quiescent(), "the decision lane remains required until conversation terminals drain");
				decisions.drain();
				expect(host.is_quiescent() && host.outstanding_requests() == 0U && host.statistics().Completions == 2U, "every admitted operation reaches one terminal and quiescence");
				if (shutdown) {
					expect(projection.Resolutions.empty() && projection.Reactions.empty(), "true retirement or shutdown withholds stale terminal publication");
					expect(observed->Resolved.size() == (afterEffect ? 1U : 0U) && observed->Reacted.size() == (afterEffect ? 1U : 0U), "shutdown stops queued work without replaying an already performed write");
				} else {
					expect(projection.Resolutions.size() == 1U && projection.Resolutions.front().Context == resolution && projection.Resolutions.front().Result.has_value()
							   && projection.Reactions.size() == 1U && projection.Reactions.front().Context == reaction && projection.Reactions.front().Result.has_value(),
						   "same-context retirement publishes each original successful answer exactly once");
					expect(observed->Resolved.size() == 1U && observed->Reacted.size() == 1U, "neither write is retried");
				}
			}
		}
	}

	void test_conversation_refusal_failure_and_duplicate_terminals_settle_once()
	{
		class duplicated_decisions final : public application::decision_executor
		{
		public:
			void post(std::function<void()> aTask) override
			{
				Tasks.post(aTask);
				Tasks.post(std::move(aTask));
			}
			application::manual_executor Tasks;
		};
		for (const auto failure : { std::optional<application::review_mutation_failure>{ }, std::optional{ application::review_mutation_failure::unavailable }, std::optional{ application::review_mutation_failure::cancelled }, std::optional{ application::review_mutation_failure::not_confirmed }, std::optional{ application::review_mutation_failure::unsupported } }) {
			auto provider               = std::make_unique<fake_provider>();
			provider->Resolves          = failure != std::optional{ application::review_mutation_failure::unsupported };
			provider->ResolutionFailure = failure;
			provider->Reacts            = provider->Resolves;
			provider->ReactionFailure   = failure;
			auto* const observed        = provider.get();
			auto        effects         = application::manual_executor{ };
			auto        decisions       = duplicated_decisions{ };
			auto        projection      = recording_projection{ };
			auto        host            = application::review_mutation_application_host{ std::move(provider), live_target(), acting_identity(),
																						 core::application_session_id{ 3U }, core::request_generation{ 8U }, testing_grant(), effects, decisions, projection };
			const auto  context         = host.resolve({ .Thread = "PRRT_fixture_1" });
			const auto  reaction        = host.react({ .Subject = "PRRC_fixture_1", .Content = core::reaction_content::heart, .Add = true });
			expect(!host.is_quiescent() && host.outstanding_requests() == 2U, "even refused queued conversation terminals keep the host alive");
			host.retire_conversation_changes();
			effects.drain();
			decisions.Tasks.drain();
			expect(host.is_quiescent() && projection.Resolutions.size() == 1U && projection.Resolutions.front().Context == context
					   && (failure ? !projection.Resolutions.front().Result && projection.Resolutions.front().Result.error() == *failure : projection.Resolutions.front().Result.has_value())
					   && projection.Reactions.size() == 1U && projection.Reactions.front().Context == reaction
					   && (failure ? !projection.Reactions.front().Result && projection.Reactions.front().Result.error() == *failure : projection.Reactions.front().Result.has_value())
					   && host.statistics().Completions == 2U && host.statistics().TerminalsPublished == 2U,
				   "success, failure, cancellation, unknown or refusal is delivered once despite a duplicate terminal task");
			expect(observed->Resolved.size() == (failure == std::optional{ application::review_mutation_failure::unsupported } ? 0U : 1U), "an uncertain outcome is never written again");
			expect(observed->Reacted.size() == observed->Resolved.size(), "a reaction has the same no-retry contract");
		}
	}

	/// [[BPR-1741]]. A reaction is admitted like a resolution: the
	/// provider must react, the grant must permit the exact change, and a
	/// grant issued for anything else permits none.
	void test_a_reaction_needs_the_capability_and_a_permitting_grant()
	{
		auto  provider   = std::make_unique<fake_provider>();
		auto* observed   = provider.get();
		auto  effects    = application::manual_executor{ };
		auto  decisions  = application::manual_executor{ };
		auto  projection = recording_projection{ };
		auto  host       = application::review_mutation_application_host{
			std::move(provider),
			live_target(),
			acting_identity(),
			core::application_session_id{ 3U },
			core::request_generation{ 8U },
			testing_grant(),
			effects,
			decisions,
			projection,
			&projection,
		};
		const auto request = application::review_reaction_publication_request{
			.Subject = "PRRC_fixture_1", .Content = core::reaction_content::hooray, .Add = true
		};
		const auto refused = [&](const application::review_mutation_failure aFailure, const char* const aWhy) {
			expect(effects.pending() == 0U && decisions.pending() == 1U, aWhy);
			decisions.run_next();
			expect(!projection.Reactions.empty() && !projection.Reactions.back().Result.has_value() && projection.Reactions.back().Result.error() == aFailure, aWhy);
		};
		static_cast<void>(host.react(request));
		refused(application::review_mutation_failure::unsupported, "without the provider's capability the reaction is refused before any effect");
		observed->Reacts = true;
		static_cast<void>(host.react({ .Subject = "", .Content = core::reaction_content::hooray }));
		refused(application::review_mutation_failure::undesignated_target, "a nameless comment is an undesignated target");
		static_cast<void>(host.react({ .Subject = "PRRC_fixture_1", .Content = static_cast<core::reaction_content>(8U) }));
		refused(application::review_mutation_failure::undesignated_target, "an unknown reaction is refused");
		static_cast<void>(host.react(request, application::make_review_mutation_testing_grant(core::application_session_id{ 4U }, core::request_generation{ 8U }, live_target(), acting_identity())));
		refused(application::review_mutation_failure::unavailable, "another session's grant permits nothing");
		static_cast<void>(host.react(request, application::make_review_mutation_testing_grant(core::application_session_id{ 3U }, core::request_generation{ 8U }, live_target(), acting_identity(), publication_request())));
		refused(application::review_mutation_failure::unavailable, "a one-shot grant issued for a publication permits no reaction");
		expect(observed->Reacted.empty() && host.statistics().Reactions == 0U, "no refusal reached the provider");

		const auto context = host.react(request);
		expect(context.Request.value() != 0U && effects.pending() == 1U && observed->Reacted.empty(), "an admitted reaction is queued and returns immediately");
		effects.run_next();
		expect(observed->Reacted.size() == 1U && observed->Reacted.front().Subject == "PRRC_fixture_1" && observed->Reacted.front().Content == core::reaction_content::hooray
				   && observed->Reacted.front().Add && observed->Reacted.front().Target == target() && observed->Reacted.front().LiveBinding.has_value()
				   && observed->Reacted.front().LiveBinding->Target == live_target() && observed->Reacted.front().LiveBinding->ActingIdentity == acting_identity(),
			   "the effect asks the provider for the exact comment and reaction, bound to the target and the actor");
		decisions.run_next();
		expect(projection.Reactions.back().Context == context && projection.Reactions.back().Result.has_value() && projection.Reactions.back().Result->Reacted
				   && projection.Reactions.back().Request == request && host.statistics().Reactions == 1U,
			   "the terminal carries GitHub's answer for the comment");
		host.shutdown();
	}

	/// [[BPR-1774]]. A description edit is admitted like a reaction: the
	/// provider must edit descriptions, the grant must permit the exact edit,
	/// a grant issued for anything else permits none, and nothing reaches the
	/// provider until the effect lane runs.
	void test_a_description_edit_needs_the_capability_and_a_permitting_grant()
	{
		auto  provider   = std::make_unique<fake_provider>();
		auto* observed   = provider.get();
		auto  effects    = application::manual_executor{ };
		auto  decisions  = application::manual_executor{ };
		auto  projection = recording_projection{ };
		auto  host       = application::review_mutation_application_host{
			std::move(provider),
			live_target(),
			acting_identity(),
			core::application_session_id{ 3U },
			core::request_generation{ 8U },
			testing_grant(),
			effects,
			decisions,
			projection,
			&projection,
		};
		const auto request = application::review_description_publication_request{ .Original = "Before.\r\n", .Body = "After.\r\n" };
		const auto refused = [&](const application::review_mutation_failure aFailure, const char* const aWhy) {
			expect(effects.pending() == 0U && decisions.pending() == 1U, aWhy);
			decisions.run_next();
			expect(!projection.Descriptions.empty() && !projection.Descriptions.back().Result.has_value() && projection.Descriptions.back().Result.error() == aFailure, aWhy);
		};
		static_cast<void>(host.edit_description(request));
		refused(application::review_mutation_failure::unsupported, "without the provider's capability the edit is refused before any effect");
		observed->EditsDescription = true;
		static_cast<void>(host.edit_description({ .Original = "Same.", .Body = "Same." }));
		refused(application::review_mutation_failure::incompatible_body, "an unchanged body is refused before any effect");
		static_cast<void>(host.edit_description({ .Original = "Before.", .Body = std::string(core::maximum_description_characters + 1U, 'a') }));
		refused(application::review_mutation_failure::incompatible_body, "a body longer than GitHub keeps is refused before any effect");
		static_cast<void>(host.edit_description(request, application::make_review_mutation_testing_grant(core::application_session_id{ 4U }, core::request_generation{ 8U }, live_target(), acting_identity())));
		refused(application::review_mutation_failure::unavailable, "another session's grant permits nothing");
		static_cast<void>(host.edit_description(request, application::make_review_mutation_testing_grant(core::application_session_id{ 3U }, core::request_generation{ 8U }, live_target(), acting_identity(), publication_request())));
		refused(application::review_mutation_failure::unavailable, "a one-shot grant issued for a publication permits no description edit");
		expect(observed->Described.empty() && host.statistics().DescriptionEdits == 0U, "no refusal reached the provider");

		const auto context = host.edit_description(request);
		expect(context.Request.value() != 0U && effects.pending() == 1U && observed->Described.empty(), "an admitted edit is queued and returns immediately");
		effects.run_next();
		expect(observed->Described.size() == 1U && observed->Described.front().Original == request.Original && observed->Described.front().Body == request.Body
				   && observed->Described.front().Target == target() && observed->Described.front().LiveBinding.has_value()
				   && observed->Described.front().LiveBinding->Target == live_target() && observed->Described.front().LiveBinding->ActingIdentity == acting_identity(),
			   "the effect asks the provider for exactly one edit, with the original, bound to the target and the actor");
		expect(!host.is_quiescent() && host.outstanding_requests() == 1U, "a held description edit terminal keeps the host alive");
		decisions.run_next();
		expect(projection.Descriptions.back().Context == context && projection.Descriptions.back().Result.has_value() && projection.Descriptions.back().Result->Body == request.Body
				   && projection.Descriptions.back().Request == request && host.statistics().DescriptionEdits == 1U,
			   "the terminal carries GitHub's answer for the description");

		const auto stopped = host.edit_description(request);
		host.cancel(stopped);
		host.shutdown();
		effects.run_next();
		expect(observed->Described.size() == 1U, "an edit stopped by shutdown never reaches the provider");
	}

	/// [[BPR-1852]]. A draft-state change is admitted like a description
	/// edit: the provider must change draft states, the grant must permit the
	/// exact change, a grant issued for anything else permits none, and
	/// nothing reaches the provider until the effect lane runs.
	void test_a_draft_state_change_needs_the_capability_and_a_permitting_grant()
	{
		auto  provider   = std::make_unique<fake_provider>();
		auto* observed   = provider.get();
		auto  effects    = application::manual_executor{ };
		auto  decisions  = application::manual_executor{ };
		auto  projection = recording_projection{ };
		auto  host       = application::review_mutation_application_host{
			std::move(provider),
			live_target(),
			acting_identity(),
			core::application_session_id{ 3U },
			core::request_generation{ 8U },
			testing_grant(),
			effects,
			decisions,
			projection,
			&projection,
		};
		const auto request = application::review_draft_state_publication_request{ .Change = core::draft_state_change::ready_for_review };
		const auto refused = [&](const application::review_mutation_failure aFailure, const char* const aWhy) {
			expect(effects.pending() == 0U && decisions.pending() == 1U, aWhy);
			decisions.run_next();
			expect(!projection.DraftStates.empty() && !projection.DraftStates.back().Result.has_value() && projection.DraftStates.back().Result.error() == aFailure, aWhy);
		};
		static_cast<void>(host.change_draft_state(request));
		refused(application::review_mutation_failure::unsupported, "without the provider's capability the change is refused before any effect");
		observed->ChangesDraftState = true;
		static_cast<void>(host.change_draft_state(request, application::make_review_mutation_testing_grant(core::application_session_id{ 4U }, core::request_generation{ 8U }, live_target(), acting_identity())));
		refused(application::review_mutation_failure::unavailable, "another session's grant permits nothing");
		static_cast<void>(host.change_draft_state(request, application::make_review_mutation_testing_grant(core::application_session_id{ 3U }, core::request_generation{ 8U }, live_target(), acting_identity(), publication_request())));
		refused(application::review_mutation_failure::unavailable, "a one-shot grant issued for a publication permits no draft-state change");
		expect(observed->Drafted.empty() && host.statistics().DraftStateChanges == 0U, "no refusal reached the provider");

		const auto context = host.change_draft_state(request);
		expect(context.Request.value() != 0U && effects.pending() == 1U && observed->Drafted.empty(), "an admitted change is queued and returns immediately");
		effects.run_next();
		expect(observed->Drafted.size() == 1U && observed->Drafted.front().Change == request.Change && observed->Drafted.front().Target == target()
				   && observed->Drafted.front().LiveBinding.has_value() && observed->Drafted.front().LiveBinding->Target == live_target()
				   && observed->Drafted.front().LiveBinding->ActingIdentity == acting_identity(),
			   "the effect asks the provider for exactly one change, bound to the target and the actor");
		expect(!host.is_quiescent() && host.outstanding_requests() == 1U, "a held draft-state terminal keeps the host alive");
		decisions.run_next();
		expect(projection.DraftStates.back().Context == context && projection.DraftStates.back().Result.has_value() && !projection.DraftStates.back().Result->Draft
				   && projection.DraftStates.back().Request == request && host.statistics().DraftStateChanges == 1U,
			   "the terminal carries GitHub's answer for the draft state");

		const auto stopped = host.change_draft_state({ .Change = core::draft_state_change::convert_to_draft });
		host.cancel(stopped);
		host.shutdown();
		effects.run_next();
		expect(observed->Drafted.size() == 1U, "a change stopped by shutdown never reaches the provider");
	}

	/// [[BPR-2329]]. An auto-merge change is admitted like a draft-state
	/// change: the capability, a grant that permits it, a grant issued for
	/// anything else permits none, and the terminal carries GitHub's answer.
	void test_an_auto_merge_change_needs_the_capability_and_a_permitting_grant()
	{
		auto  provider   = std::make_unique<fake_provider>();
		auto* observed   = provider.get();
		auto  effects    = application::manual_executor{ };
		auto  decisions  = application::manual_executor{ };
		auto  projection = recording_projection{ };
		auto  host       = application::review_mutation_application_host{
			std::move(provider),
			live_target(),
			acting_identity(),
			core::application_session_id{ 3U },
			core::request_generation{ 8U },
			testing_grant(),
			effects,
			decisions,
			projection,
			&projection,
		};
		const auto request = application::review_auto_merge_publication_request{ .Change = core::auto_merge_change::enable, .Method = core::merge_method::squash };
		const auto refused = [&](const application::review_mutation_failure aFailure, const char* const aWhy) {
			expect(effects.pending() == 0U && decisions.pending() == 1U, aWhy);
			decisions.run_next();
			expect(!projection.AutoMerges.empty() && !projection.AutoMerges.back().Result.has_value() && projection.AutoMerges.back().Result.error() == aFailure, aWhy);
		};
		static_cast<void>(host.change_auto_merge(request));
		refused(application::review_mutation_failure::unsupported, "without the provider's capability the change is refused before any effect");
		observed->ChangesAutoMerge = true;
		static_cast<void>(host.change_auto_merge(request, application::make_review_mutation_testing_grant(core::application_session_id{ 4U }, core::request_generation{ 8U }, live_target(), acting_identity())));
		refused(application::review_mutation_failure::unavailable, "another session's grant permits nothing");
		static_cast<void>(host.change_auto_merge(request, application::make_review_mutation_testing_grant(core::application_session_id{ 3U }, core::request_generation{ 8U }, live_target(), acting_identity(), publication_request())));
		refused(application::review_mutation_failure::unavailable, "a one-shot grant issued for a publication permits no auto-merge change");
		// RFC-BPR-0139 AC10. A babysitting grant permits its one act through
		// the babysitting host, and nothing here.
		const auto babysat = core::pull_request_ref{ .Host = "github.com", .Account = "octocat", .Repository = "octo-org/review-repository", .Number = 17 };
		for (const auto act : { core::babysat_act_kind::rerun_check, core::babysat_act_kind::merge_base }) {
			const auto grant = application::issue_babysitting_grant(babysat, act);
			expect(application::babysitting_grant_permits(grant, babysat, act), "the babysitting grant permits its act");
			static_cast<void>(host.change_auto_merge(request, grant));
			refused(application::review_mutation_failure::unavailable, "a babysitting grant permits no review mutation");
		}
		expect(observed->AutoMerged.empty() && host.statistics().AutoMergeChanges == 0U, "no refusal reached the provider");

		const auto context = host.change_auto_merge(request);
		expect(context.Request.value() != 0U && effects.pending() == 1U && observed->AutoMerged.empty(), "an admitted change is queued and returns immediately");
		effects.run_next();
		expect(observed->AutoMerged.size() == 1U && observed->AutoMerged.front().Change == core::auto_merge_change::enable && observed->AutoMerged.front().Method == core::merge_method::squash
				   && observed->AutoMerged.front().LiveBinding.has_value() && observed->AutoMerged.front().LiveBinding->Target == live_target(),
			   "the effect asks the provider for exactly one change with its method, bound to the target and the actor");
		expect(!host.is_quiescent() && host.outstanding_requests() == 1U, "a held auto-merge terminal keeps the host alive");
		decisions.run_next();
		expect(projection.AutoMerges.back().Context == context && projection.AutoMerges.back().Result.has_value() && projection.AutoMerges.back().Result->Enabled
				   && projection.AutoMerges.back().Request == request && host.statistics().AutoMergeChanges == 1U && host.is_quiescent(),
			   "the terminal carries GitHub's answer");

		const auto stopped = host.change_auto_merge({ .Change = core::auto_merge_change::disable });
		host.cancel(stopped);
		host.shutdown();
		effects.run_next();
		expect(observed->AutoMerged.size() == 1U, "a change stopped by shutdown never reaches the provider");
	}

	/// [[BPR-1804]]. A reviewer search is a read: it needs the capability but
	/// no grant, and the latest search wins (an earlier one queued is stopped
	/// and never reaches the provider). A request needs a grant that permits
	/// that exact person; a grant issued for anything else permits none.
	void test_reviewers_are_searched_freely_and_requested_under_a_grant()
	{
		auto  provider   = std::make_unique<fake_provider>();
		auto* observed   = provider.get();
		auto  effects    = application::manual_executor{ };
		auto  decisions  = application::manual_executor{ };
		auto  projection = recording_projection{ };
		auto  host       = application::review_mutation_application_host{
			std::move(provider),
			live_target(),
			acting_identity(),
			core::application_session_id{ 3U },
			core::request_generation{ 8U },
			testing_grant(),
			effects,
			decisions,
			projection,
			&projection,
		};
		using operation    = application::review_reviewer_operation;
		const auto refused = [&](const application::review_mutation_failure aFailure, const char* const aWhy) {
			expect(effects.pending() == 0U && decisions.pending() == 1U, aWhy);
			decisions.run_next();
			expect(!projection.Reviewers.empty() && !projection.Reviewers.back().Result.has_value() && projection.Reviewers.back().Result.error() == aFailure, aWhy);
		};
		static_cast<void>(host.reviewers({ .Operation = operation::search, .Query = "sa" }));
		refused(application::review_mutation_failure::unsupported, "without the provider's capability a search is refused before any effect");
		observed->RequestsReviewers = true;
		static_cast<void>(host.reviewers({ .Operation = operation::search, .Query = std::string(core::maximum_reviewer_query_bytes + 1U, 'a') }));
		refused(application::review_mutation_failure::incompatible_body, "a query longer than the core sends is refused");
		static_cast<void>(host.reviewers({ .Operation = operation::request, .User = "U_sam" }));
		refused(application::review_mutation_failure::incompatible_body, "a request without a login is refused");
		const auto ask = application::review_reviewer_publication_request{ .Operation = operation::request, .User = "U_sam", .Login = "sam" };
		static_cast<void>(host.reviewers(ask, application::make_review_mutation_testing_grant(core::application_session_id{ 3U }, core::request_generation{ 8U }, live_target(), acting_identity(), publication_request())));
		refused(application::review_mutation_failure::unavailable, "a one-shot grant issued for a publication permits no review request");
		expect(observed->Reviewed.empty(), "no refusal reached the provider");

		const auto first  = host.reviewers({ .Operation = operation::search, .Query = "s" });
		const auto second = host.reviewers({ .Operation = operation::search, .Query = "sa" });
		expect(first.Request.value() != 0U && second.Request.value() != first.Request.value() && effects.pending() == 2U, "searches are admitted without a grant");
		effects.run_next();
		expect(observed->Reviewed.size() == 1U && observed->Reviewed.front().Query == "sa" && observed->Reviewed.front().LiveBinding.has_value(),
			   "the earlier search was stopped before the provider; the latest one is asked, bound to the target");
		decisions.run_next();
		decisions.run_next();
		expect(projection.Reviewers.size() == 6U && projection.Reviewers[4].Context == first && !projection.Reviewers[4].Result.has_value()
				   && projection.Reviewers[4].Result.error() == application::review_mutation_failure::cancelled && projection.Reviewers[5].Context == second
				   && projection.Reviewers[5].Result.has_value() && host.statistics().ReviewerSearches == 1U,
			   "the stopped search ends cancelled and the latest carries GitHub's answer");
		effects.run_next();

		const auto requested = host.reviewers(ask);
		effects.run_next();
		decisions.run_next();
		expect(observed->Reviewed.size() == 2U && observed->Reviewed.back().Operation == operation::request && observed->Reviewed.back().User == "U_sam"
				   && projection.Reviewers.back().Context == requested && projection.Reviewers.back().Result.has_value() && projection.Reviewers.back().Result->Written
				   && host.statistics().ReviewerRequests == 1U,
			   "a request under a permitting grant reaches the provider once and its terminal carries GitHub's answer");
		host.shutdown();
	}

	/// [[BPR-1775]]. A comment edit is admitted like a description edit: the
	/// provider must edit comments, the grant must permit the exact edit of
	/// that comment, a grant issued for anything else permits none, and
	/// nothing reaches the provider until the effect lane runs.
	void test_a_comment_edit_needs_the_capability_and_a_permitting_grant()
	{
		auto  provider   = std::make_unique<fake_provider>();
		auto* observed   = provider.get();
		auto  effects    = application::manual_executor{ };
		auto  decisions  = application::manual_executor{ };
		auto  projection = recording_projection{ };
		auto  host       = application::review_mutation_application_host{
			std::move(provider),
			live_target(),
			acting_identity(),
			core::application_session_id{ 3U },
			core::request_generation{ 8U },
			testing_grant(),
			effects,
			decisions,
			projection,
			&projection,
		};
		const auto request = application::review_comment_edit_publication_request{
			.Kind = core::comment_edit_kind::review_body, .Subject = "PRR_kwDOreview1", .Original = "Before.\r\n", .Body = "After.\r\n"
		};
		const auto refused = [&](const application::review_mutation_failure aFailure, const char* const aWhy) {
			expect(effects.pending() == 0U && decisions.pending() == 1U, aWhy);
			decisions.run_next();
			expect(!projection.CommentEdits.empty() && !projection.CommentEdits.back().Result.has_value() && projection.CommentEdits.back().Result.error() == aFailure, aWhy);
		};
		static_cast<void>(host.edit_comment(request));
		refused(application::review_mutation_failure::unsupported, "without the provider's capability the edit is refused before any effect");
		observed->EditsComments = true;
		static_cast<void>(host.edit_comment({ .Kind = request.Kind, .Subject = request.Subject, .Original = "Same.", .Body = "Same." }));
		refused(application::review_mutation_failure::incompatible_body, "an unchanged body is refused before any effect");
		static_cast<void>(host.edit_comment({ .Kind = request.Kind, .Subject = request.Subject, .Original = "Before.", .Body = " \n" }));
		refused(application::review_mutation_failure::incompatible_body, "a blank body is refused before any effect");
		static_cast<void>(host.edit_comment({ .Kind = request.Kind, .Subject = request.Subject, .Original = "Before.", .Body = std::string(core::maximum_comment_characters + 1U, 'a') }));
		refused(application::review_mutation_failure::incompatible_body, "a body longer than GitHub keeps is refused before any effect");
		static_cast<void>(host.edit_comment({ .Kind = request.Kind, .Subject = "", .Original = "Before.", .Body = "After." }));
		refused(application::review_mutation_failure::incompatible_body, "a nameless comment is refused before any effect");
		static_cast<void>(host.edit_comment(request, application::make_review_mutation_testing_grant(core::application_session_id{ 4U }, core::request_generation{ 8U }, live_target(), acting_identity())));
		refused(application::review_mutation_failure::unavailable, "another session's grant permits nothing");
		static_cast<void>(host.edit_comment(request, application::make_review_mutation_testing_grant(core::application_session_id{ 3U }, core::request_generation{ 8U }, live_target(), acting_identity(), publication_request())));
		refused(application::review_mutation_failure::unavailable, "a one-shot grant issued for a publication permits no comment edit");
		expect(observed->Edited.empty() && host.statistics().CommentEdits == 0U, "no refusal reached the provider");

		const auto context = host.edit_comment(request);
		expect(context.Request.value() != 0U && effects.pending() == 1U && observed->Edited.empty(), "an admitted edit is queued and returns immediately");
		effects.run_next();
		expect(observed->Edited.size() == 1U && observed->Edited.front().Kind == request.Kind && observed->Edited.front().Subject == request.Subject
				   && observed->Edited.front().Original == request.Original && observed->Edited.front().Body == request.Body
				   && observed->Edited.front().Target == target() && observed->Edited.front().LiveBinding.has_value()
				   && observed->Edited.front().LiveBinding->Target == live_target() && observed->Edited.front().LiveBinding->ActingIdentity == acting_identity(),
			   "the effect asks the provider for exactly one edit of that comment, with the original, bound to the target and the actor");
		expect(!host.is_quiescent() && host.outstanding_requests() == 1U, "a held comment edit terminal keeps the host alive");
		decisions.run_next();
		expect(projection.CommentEdits.back().Context == context && projection.CommentEdits.back().Result.has_value() && projection.CommentEdits.back().Result->Body == request.Body
				   && projection.CommentEdits.back().Request == request && host.statistics().CommentEdits == 1U,
			   "the terminal carries GitHub's answer for the comment");

		const auto stopped = host.edit_comment(request);
		host.cancel(stopped);
		host.shutdown();
		effects.run_next();
		expect(observed->Edited.size() == 1U, "an edit stopped by shutdown never reaches the provider");
	}

	void test_live_binding_uses_exact_right_resolved_path_asynchronously()
	{
		auto  provider   = std::make_unique<fake_provider>();
		auto* observed   = provider.get();
		auto  effects    = application::manual_executor{ };
		auto  decisions  = application::manual_executor{ };
		auto  projection = recording_projection{ };
		auto  observer   = std::make_shared<tests::insights_observer>();
		auto  host       = application::review_mutation_application_host{
			std::move(provider),
			live_target(),
			acting_identity(),
			core::application_session_id{ 3U },
			core::request_generation{ 8U },
			testing_grant(),
			effects,
			decisions,
			projection,
			&projection,
			{ observer, { } },
		};

		const auto context = host.publish(publication_request());
		expect(context.Request.value() != 0U && effects.pending() == 1U,
			   "an admitted request is queued and returns immediately");
		expect(observed->Observations == 0U && projection.Published.empty(),
			   "no provider or projection work runs inline");
		effects.run_next();
		expect(observed->Observations == 2U && observed->Submitted.size() == 1U,
			   "the effect performs the two target checks and one submission");
		expect(decisions.pending() == 1U && projection.Published.empty(),
			   "the effect posts its terminal to the serialized decision lane");
		decisions.run_next();
		expect(projection.Published.size() == 1U
				   && projection.Published.front().Result.has_value(),
			   "one successful terminal is published");
		expect(observed->Submitted.front().LiveBinding.has_value()
				   && observed->Submitted.front().LiveBinding->Anchor.Path
					   == "renamed/current.cpp"
				   && observed->Submitted.front().LiveBinding->Anchor.Semantic.Side
					   == core::diff_side::right
				   && observed->Submitted.front().LiveBinding->Anchor.Commit
					   == target().ExpectedHead,
			   "the production-bound path uses the exact resolved right path and head");

		expect(observed->Submitted.front().Source
				   && observed->Submitted.front().Source->Endpoint == publication_request().SelectedDiff.RightEndpoint
				   && observed->Submitted.front().Source->Comparison == projection.Source->Material.Key
				   && observed->Submitted.front().Source->LineCount == *projection.Source->Material.RightLines
				   && observed->Submitted.front().Source->Placement == projection.Source->Placement,
			   "the provider receives the exact retained source and placement accepted by the host");

		expect(observer->reviews().size() == 1 && observer->reviews().front().Kind == core::insights_review_kind::comment, "successful new-thread receipt adds one comment statistic");
		observed->Duplicate = true;
		const auto retry    = host.publish(publication_request());
		effects.run_next();
		decisions.run_next();
		expect(retry != context && observed->Submitted.size() == 2U
				   && observed->Submitted[0].IdempotencyKey
					   == observed->Submitted[1].IdempotencyKey,
			   "a retry gets new host identity while preserving mutation idempotency identity");

		expect(observer->reviews().size() == 1, "a duplicate mutation receipt adds no comment or suggestion event");
		observed->Duplicate = false;
		auto copied         = publication_request();
		copied.SelectedDiff.Request.File.Change
			= application::workbench_file_change_kind::copied;
		copied.SelectedDiff.Request.File.CurrentPath  = "copied/current.cpp";
		copied.SelectedDiff.Request.File.PreviousPath = "source/original.cpp";
		copied.SelectedDiff.LeftPath                  = "copied/current.cpp";
		copied.SelectedDiff.RightPath                 = "copied/current.cpp";
		bind_resolved_endpoints(copied);
		projection.Source->File = copied.SelectedDiff.Request.File;
		static_cast<void>(host.publish(std::move(copied)));
		effects.run_next();
		decisions.run_next();
		expect(observed->Submitted.size() == 3U
				   && observed->Submitted.back().LiveBinding->Anchor.Path
					   == "copied/current.cpp",
			   "a copied file publishes only its exact epoch-resolved right endpoint");
	}

	void test_source_observations_fail_closed_before_provider_work()
	{
		auto  provider   = std::make_unique<fake_provider>();
		auto* observed   = provider.get();
		auto  effects    = application::manual_executor{ };
		auto  decisions  = application::manual_executor{ };
		auto  projection = recording_projection{ };
		auto  host       = application::review_mutation_application_host{
			std::move(provider), live_target(), acting_identity(),
			core::application_session_id{ 3U }, core::request_generation{ 8U },
			testing_grant(), effects, decisions, projection, &projection
		};
		const auto exact       = *projection.Source;
		const auto corruptions = std::vector<std::function<void(application::review_mutation_source_observation&)>>{
			[](auto& aSource) { aSource.Authority.Snapshot           = core::provider_snapshot_id{ 61U }; },
			[](auto& aSource) { aSource.Authority.IdentityGeneration = core::github_identity_generation{ 71U }; },
			[](auto& aSource) { aSource.File.File                    = opaque<core::file_identity>(45U); },
			[](auto& aSource) { aSource.File.CurrentPath             = "other.cpp"; },
			[](auto& aSource) { aSource.Material.Key.RightBlob       = oid<core::git_blob_oid>(51U); },
			[](auto& aSource) { aSource.Target.Semantic.ExpectedHead = oid<core::git_commit_oid>(31U); },
			[](auto& aSource) { aSource.ActingIdentity.NodeId        = "U_other"; },
			[](auto& aSource) { aSource.Material.RightLines.reset(); },
			[](auto& aSource) { aSource.Material.RightLines = 12U; },
			[](auto& aSource) { aSource.Material.RightLines = 0U; },
			[](auto& aSource) { aSource.Placement           = static_cast<core::review_placement>(99); },
		};
		const auto refused = [&] {
			static_cast<void>(host.publish(publication_request()));
			expect(effects.pending() == 0U && decisions.pending() == 1U,
				   "ineligible source is refused before provider work");
			decisions.run_next();
			expect(!projection.Published.back().Result, "ineligible source cannot publish");
		};
		projection.Source.reset();
		refused();
		for (const auto& corrupt : corruptions) {
			projection.Source = exact;
			corrupt(*projection.Source);
			refused();
		}
		expect(observed->Observations == 0U && observed->Submitted.empty(),
			   "absent catalogue and stale or unavailable material perform zero provider calls");
		projection.Source                      = exact;
		projection.Source->Material.RightLines = 13U;
		static_cast<void>(host.publish(publication_request()));
		expect(effects.pending() == 1U, "last valid line with unknown placement may negotiate natively");
		effects.run_next();
		decisions.run_next();
		expect(observed->Submitted.size() == 1U && projection.Published.back().Result,
			   "unknown placement is not fabricated rejection evidence");
		host.shutdown();
	}

	void test_attempted_failure_publishes_authoritative_reconciliation()
	{
		auto provider            = std::make_unique<fake_provider>();
		provider->NextSubmission = application::review_mutation_submission{
			.Result = std::unexpected(
				application::review_mutation_failure::unavailable),
			.Reconciliation = std::vector<application::review_comment_projection>{
				{ .ServerId = "PRRC_existing", .Body = "Server authority." },
			},
			.MutationAttempted = true,
		};
		auto effects    = application::manual_executor{ };
		auto decisions  = application::manual_executor{ };
		auto projection = recording_projection{ };
		auto host       = application::review_mutation_application_host{
			std::move(provider),
			live_target(),
			acting_identity(),
			core::application_session_id{ 3U },
			core::request_generation{ 8U },
			testing_grant(),
			effects,
			decisions,
			projection,
			&projection,
		};

		static_cast<void>(host.publish(publication_request()));
		effects.drain();
		decisions.drain();
		expect(projection.Published.size() == 1U
				   && projection.Published.front().MutationAttempted
				   && !projection.Published.front().Result.has_value()
				   && projection.Published.front().Reconciliation.has_value()
				   && projection.Published.front().Reconciliation->size() == 1U
				   && projection.Published.front().Reconciliation->front().ServerId
					   == "PRRC_existing",
			   "an attempted indeterminate terminal retains its real server snapshot");
	}

	void test_missing_grant_and_invalid_bindings_queue_no_effect()
	{
		auto provider   = fake_provider{ };
		auto effects    = application::manual_executor{ };
		auto decisions  = application::manual_executor{ };
		auto projection = recording_projection{ };
		auto host       = application::review_mutation_application_host{
			provider,
			live_target(),
			acting_identity(),
			core::application_session_id{ 3U },
			core::request_generation{ 8U },
			application::review_mutation_execution_grant{ },
			effects,
			decisions,
			projection,
			&projection,
		};
		static_cast<void>(host.publish(publication_request()));
		expect(effects.pending() == 0U && provider.Observations == 0U,
			   "a missing grant performs no provider work");
		decisions.run_next();
		expect(!projection.Published.front().Result.has_value()
				   && projection.Published.front().Result.error()
					   == application::review_mutation_failure::unavailable,
			   "a missing grant produces a typed unavailable terminal");

		auto grantedProvider   = fake_provider{ };
		auto grantedEffects    = application::manual_executor{ };
		auto grantedDecisions  = application::manual_executor{ };
		auto grantedProjection = recording_projection{ };
		auto granted           = application::review_mutation_application_host{
			grantedProvider,
			live_target(),
			acting_identity(),
			core::application_session_id{ 3U },
			core::request_generation{ 8U },
			testing_grant(),
			grantedEffects,
			grantedDecisions,
			grantedProjection,
			&grantedProjection,
		};
		auto left                         = publication_request();
		left.Selection.PreferredLine.Side = core::diff_side::left;
		left.Proposal.Anchor              = left.Selection.PreferredLine;
		static_cast<void>(granted.publish(left));
		auto absent = publication_request();
		absent.SelectedDiff.RightPath.reset();
		static_cast<void>(granted.publish(absent));
		auto arbitraryPath                   = publication_request();
		arbitraryPath.SelectedDiff.RightPath = "invented/third.cpp";
		static_cast<void>(granted.publish(arbitraryPath));
		auto stale = publication_request();
		stale.SelectedDiff.Request.Diff.Comparison.Right.Commit
			= oid<core::git_commit_oid>(31U);
		static_cast<void>(granted.publish(stale));
		expect(grantedEffects.pending() == 0U && grantedProvider.Observations == 0U,
			   "left, absent, arbitrary-path, and stale bindings perform no provider work");
		grantedDecisions.drain();
		expect(grantedProjection.Published.size() == 4U
				   && grantedProjection.Published[0].Result.error()
					   == application::review_mutation_failure::unsupported
				   && grantedProjection.Published[1].Result.error()
					   == application::review_mutation_failure::unsupported
				   && grantedProjection.Published[2].Result.error()
					   == application::review_mutation_failure::undesignated_target
				   && grantedProjection.Published[3].Result.error()
					   == application::review_mutation_failure::stale_head,
			   "each invalid request publishes its own typed refusal without supersession");
	}

	void test_cancellation_supersession_and_shutdown_are_quiescent()
	{
		auto provider   = fake_provider{ };
		auto effects    = application::manual_executor{ };
		auto decisions  = application::manual_executor{ };
		auto projection = recording_projection{ };
		auto host       = application::review_mutation_application_host{
			provider,
			live_target(),
			acting_identity(),
			core::application_session_id{ 3U },
			core::request_generation{ 8U },
			testing_grant(),
			effects,
			decisions,
			projection,
			&projection,
		};

		const auto first             = host.publish(publication_request());
		auto       secondRequest     = publication_request();
		secondRequest.Proposal.Draft = core::review_draft_id{ 8U };
		secondRequest.Proposal.Body  = "Second publication.";
		const auto second            = host.publish(secondRequest);
		expect(first != second && effects.pending() == 1U,
			   "accepted requests share one host-owned serialized drain");
		effects.drain();
		decisions.drain();
		expect(provider.Submitted.size() == 1U
				   && provider.Submitted.front().Proposal.Draft
					   == core::review_draft_id{ 8U }
				   && projection.Published.size() == 1U
				   && projection.Published.front().Context == second,
			   "only the current request can submit and publish a terminal");

		auto cancellation  = host.publish(publication_request());
		provider.OnObserve = [&host, cancellation] { host.cancel(cancellation); };
		effects.run_next();
		provider.OnObserve = { };
		decisions.run_next();
		expect(projection.Published.size() == 2U
				   && !projection.Published.back().Result.has_value()
				   && projection.Published.back().Result.error()
					   == application::review_mutation_failure::cancelled,
			   "cancellation between observations reaches a typed terminal");

		static_cast<void>(host.publish(publication_request()));
		host.shutdown();
		effects.drain();
		decisions.drain();
		expect(host.is_quiescent() && projection.Published.size() == 2U,
			   "shutdown stops and drains owned work without publishing stale terminals");
	}

	void test_parallel_executor_cannot_overlap_effects_and_shutdown_drains_queue()
	{
		auto provider   = barrier_provider{ };
		auto effects    = parallel_executor{ };
		auto decisions  = application::manual_executor{ };
		auto projection = recording_projection{ };
		auto host       = application::review_mutation_application_host{
			provider,
			live_target(),
			acting_identity(),
			core::application_session_id{ 3U },
			core::request_generation{ 8U },
			testing_grant(),
			effects,
			decisions,
			projection,
			&projection,
		};

		static_cast<void>(host.publish(publication_request()));
		provider.wait_until_entered();
		auto replacement           = publication_request();
		replacement.Proposal.Draft = core::review_draft_id{ 9U };
		replacement.Proposal.Body  = "Queued while the first effect is active.";
		static_cast<void>(host.publish(std::move(replacement)));
		expect(effects.posts() == 1U && host.outstanding_requests() == 2U,
			   "a parallel executor receives only one drain while replacement work queues");

		host.shutdown();
		provider.release();
		effects.join();
		decisions.drain();
		expect(provider.maximum_active() == 1U && provider.Submissions == 0U,
			   "host-owned draining keeps provider concurrency at one and stops queued work");
		expect(host.is_quiescent() && projection.Published.empty(),
			   "shutdown retires the active and queued requests without stale terminals");
	}

	void test_user_grants_bind_exact_requests_and_allow_successive_gestures()
	{
		auto  provider   = std::make_unique<fake_provider>();
		auto* observed   = provider.get();
		auto  effects    = application::manual_executor{ };
		auto  decisions  = application::manual_executor{ };
		auto  projection = recording_projection{ };
		auto  host       = application::review_mutation_application_host{
			std::move(provider), live_target(), acting_identity(), core::application_session_id{ 3U }, core::request_generation{ 8U }, { }, effects, decisions, projection, &projection
		};
		auto request = publication_request();
		auto issue   = [&](const application::review_mutation_publication_request& aRequest) {
			return application::make_review_mutation_testing_grant(
				core::application_session_id{ 3U }, core::request_generation{ 8U },
				live_target(), acting_identity(), aRequest);
		};
		expect(!application::detail::review_mutation_user_authority_issuer::issue(
				   core::application_session_id{ 3U }, core::request_generation{ 8U },
				   live_target(), acting_identity(), request),
			   "automated builds cannot issue normal production authority");
		auto grant   = issue(request);
		auto changed = request;
		changed.Proposal.Body += " substituted";
		static_cast<void>(host.publish(changed, grant));
		changed                = request;
		changed.Proposal.Draft = core::review_draft_id{ 900U };
		static_cast<void>(host.publish(changed, grant));
		changed              = request;
		changed.Acknowledged = !request.Acknowledged;
		static_cast<void>(host.publish(changed, grant));
		changed                        = request;
		changed.SelectedDiff.RightPath = "other.cpp";
		static_cast<void>(host.publish(changed, grant));
		expect(effects.pending() == 0U, "altered publication fields cannot consume the exact grant");
		decisions.drain();
		auto wrongActor = acting_identity();
		wrongActor.Login += "-other";
		auto wrongTarget = live_target();
		wrongTarget.Repository.Name += "-other";
		static_cast<void>(host.publish(request, application::make_review_mutation_testing_grant(core::application_session_id{ 3U }, core::request_generation{ 8U }, live_target(), wrongActor, request)));
		static_cast<void>(host.publish(request, application::make_review_mutation_testing_grant(core::application_session_id{ 3U }, core::request_generation{ 8U }, wrongTarget, acting_identity(), request)));
		static_cast<void>(host.publish(request, application::make_review_mutation_testing_grant(core::application_session_id{ 4U }, core::request_generation{ 8U }, live_target(), acting_identity(), request)));
		static_cast<void>(host.publish(request, application::make_review_mutation_testing_grant(core::application_session_id{ 3U }, core::request_generation{ 9U }, live_target(), acting_identity(), request)));
		expect(effects.pending() == 0U, "actor, target, session and generation cannot be substituted");
		decisions.drain();
		static_cast<void>(host.publish(request, grant));
		static_cast<void>(host.publish(request, grant));
		expect(effects.pending() == 1U, "one user grant admits exactly one request");
		effects.drain();
		decisions.drain();
		expect(observed->Submitted.size() == 1U, "replaying a user grant does not duplicate publication");
		request.Proposal.Body  = "A distinct second user comment.";
		request.Proposal.Draft = core::review_draft_id{ 8U };
		static_cast<void>(host.publish(request, issue(request)));
		effects.drain();
		decisions.drain();
		expect(observed->Submitted.size() == 2U, "another deliberate user gesture can publish another comment");
		host.shutdown();
		static_cast<void>(host.publish(request, issue(request)));
		expect(effects.pending() == 0U, "a fresh grant cannot revive a retired host");
	}

	void test_one_shot_authority_consumes_only_the_first_exact_admission()
	{
		auto  provider   = std::make_unique<fake_provider>();
		auto* observed   = provider.get();
		auto  effects    = application::manual_executor{ };
		auto  decisions  = application::manual_executor{ };
		auto  projection = recording_projection{ };
		auto  grant      = application::make_review_mutation_one_shot_testing_grant(
			live_target(),
			std::chrono::steady_clock::now() + std::chrono::minutes{ 5 });
		auto host = application::review_mutation_application_host{
			std::move(provider),
			live_target(),
			acting_identity(),
			core::application_session_id{ 3U },
			core::request_generation{ 8U },
			grant,
			effects,
			decisions,
			projection,
			&projection,
		};

		auto invalid                         = publication_request();
		invalid.Selection.PreferredLine.Side = core::diff_side::left;
		invalid.Proposal.Anchor              = invalid.Selection.PreferredLine;
		static_cast<void>(host.publish(std::move(invalid)));
		expect(effects.pending() == 0U && observed->Observations == 0U,
			   "an invalid exact binding neither consumes nor queues the one-shot authority");
		decisions.drain();

		const auto first = host.publish(publication_request());
		expect(first.Request.value() != 0U && effects.pending() == 1U,
			   "the first exact request consumes immediately before queue insertion");
		auto second           = publication_request();
		second.Proposal.Draft = core::review_draft_id{ 81U };
		second.Proposal.Body  = "A later request must not consume again.";
		static_cast<void>(host.publish(std::move(second)));
		expect(effects.pending() == 1U,
			   "a consumed authority refuses a second request without superseding the admitted effect");
		effects.drain();
		decisions.drain();
		expect(observed->Submitted.size() == 1U
				   && observed->Submitted.front().Proposal.Draft
					   == core::review_draft_id{ 7U },
			   "only the first exact request reaches the provider");
		expect(projection.Published.size() == 3U,
			   "invalid, consumed, and successful attempts each receive a typed terminal");
	}

	void test_one_shot_authority_expiry_invalidation_and_shutdown_revoke_grants()
	{
		auto expired = application::make_review_mutation_one_shot_testing_grant(
			live_target(),
			std::chrono::steady_clock::now() - std::chrono::seconds{ 1 });
		auto expiredProvider   = std::make_unique<fake_provider>();
		auto expiredEffects    = application::manual_executor{ };
		auto expiredDecisions  = application::manual_executor{ };
		auto expiredProjection = recording_projection{ };
		auto expiredHost       = application::review_mutation_application_host{
			std::move(expiredProvider),
			live_target(),
			acting_identity(),
			core::application_session_id{ 3U },
			core::request_generation{ 8U },
			expired,
			expiredEffects,
			expiredDecisions,
			expiredProjection,
			&expiredProjection,
		};
		static_cast<void>(expiredHost.publish(publication_request()));
		expect(expiredEffects.pending() == 0U,
			   "an expired one-shot authority queues no effect");

		{
			auto grant = application::make_review_mutation_one_shot_testing_grant(
				live_target(),
				std::chrono::steady_clock::now() + std::chrono::minutes{ 5 });
			auto provider   = std::make_unique<fake_provider>();
			auto effects    = application::manual_executor{ };
			auto decisions  = application::manual_executor{ };
			auto projection = recording_projection{ };
			auto host       = application::review_mutation_application_host{
				std::move(provider),
				live_target(),
				acting_identity(),
				core::application_session_id{ 3U },
				core::request_generation{ 8U },
				grant,
				effects,
				decisions,
				projection,
				&projection,
			};
			host.shutdown();

			auto replacementProvider   = std::make_unique<fake_provider>();
			auto replacementEffects    = application::manual_executor{ };
			auto replacementDecisions  = application::manual_executor{ };
			auto replacementProjection = recording_projection{ };
			auto replacementHost       = application::review_mutation_application_host{
				std::move(replacementProvider),
				live_target(),
				acting_identity(),
				core::application_session_id{ 3U },
				core::request_generation{ 8U },
				grant,
				replacementEffects,
				replacementDecisions,
				replacementProjection,
				&replacementProjection,
			};
			static_cast<void>(replacementHost.publish(publication_request()));
			expect(replacementEffects.pending() == 0U,
				   "shutdown revokes an unused one-shot authority");
		}

		{
			auto grant = application::make_review_mutation_one_shot_testing_grant(
				live_target(),
				std::chrono::steady_clock::now() + std::chrono::minutes{ 5 });
			auto provider   = std::make_unique<fake_provider>();
			auto effects    = application::manual_executor{ };
			auto decisions  = application::manual_executor{ };
			auto projection = recording_projection{ };
			auto host       = application::review_mutation_application_host{
				std::move(provider),
				live_target(),
				acting_identity(),
				core::application_session_id{ 3U },
				core::request_generation{ 8U },
				grant,
				effects,
				decisions,
				projection,
				&projection,
			};
			auto invalid                         = publication_request();
			invalid.Selection.PreferredLine.Side = core::diff_side::left;
			invalid.Proposal.Anchor              = invalid.Selection.PreferredLine;
			const auto context                   = host.publish(std::move(invalid));
			host.cancel(context);
			static_cast<void>(host.publish(publication_request()));
			expect(effects.pending() == 1U,
				   "cancelling an invalid refusal does not revoke an unused one-shot authority");
		}

		auto grant = application::make_review_mutation_one_shot_testing_grant(
			live_target(),
			std::chrono::steady_clock::now() + std::chrono::minutes{ 5 });
		auto providerOne   = std::make_unique<fake_provider>();
		auto effectsOne    = application::manual_executor{ };
		auto decisionsOne  = application::manual_executor{ };
		auto projectionOne = recording_projection{ };
		auto hostOne       = application::review_mutation_application_host{
			std::move(providerOne),
			live_target(),
			acting_identity(),
			core::application_session_id{ 3U },
			core::request_generation{ 8U },
			grant,
			effectsOne,
			decisionsOne,
			projectionOne,
			&projectionOne,
		};
		auto providerTwo   = std::make_unique<fake_provider>();
		auto effectsTwo    = application::manual_executor{ };
		auto decisionsTwo  = application::manual_executor{ };
		auto projectionTwo = recording_projection{ };
		auto hostTwo       = application::review_mutation_application_host{
			std::move(providerTwo),
			live_target(),
			acting_identity(),
			core::application_session_id{ 4U },
			core::request_generation{ 8U },
			grant,
			effectsTwo,
			decisionsTwo,
			projectionTwo,
			&projectionTwo,
		};
		static_cast<void>(hostOne.publish(publication_request()));
		expect(effectsOne.pending() == 1U && effectsTwo.pending() == 0U,
			   "a mismatched second host cannot revoke the first exact session binding");
	}

	void test_one_shot_authority_rejects_same_core_different_full_identity()
	{
		auto grant = application::make_review_mutation_one_shot_testing_grant(
			live_target(),
			std::chrono::steady_clock::now() + std::chrono::minutes{ 5 });
		auto wrongTarget = live_target();
		wrongTarget.RepositoryNodeId += "-substituted";
		auto wrongProvider   = std::make_unique<fake_provider>();
		auto wrongEffects    = application::manual_executor{ };
		auto wrongDecisions  = application::manual_executor{ };
		auto wrongProjection = recording_projection{ };
		auto wrongHost       = application::review_mutation_application_host{
			std::move(wrongProvider),
			wrongTarget,
			acting_identity(),
			core::application_session_id{ 3U },
			core::request_generation{ 8U },
			grant,
			wrongEffects,
			wrongDecisions,
			wrongProjection,
			&wrongProjection,
		};
		static_cast<void>(wrongHost.publish(publication_request()));
		expect(wrongEffects.pending() == 0U,
			   "same core identity with different provider target identity is refused");

		auto exactProvider   = std::make_unique<fake_provider>();
		auto exactEffects    = application::manual_executor{ };
		auto exactDecisions  = application::manual_executor{ };
		auto exactProjection = recording_projection{ };
		auto exactHost       = application::review_mutation_application_host{
			std::move(exactProvider),
			live_target(),
			acting_identity(),
			core::application_session_id{ 3U },
			core::request_generation{ 8U },
			grant,
			exactEffects,
			exactDecisions,
			exactProjection,
			&exactProjection,
		};

		auto wrongActor = acting_identity();
		wrongActor.NodeId += "-substituted";
		auto actorProvider   = std::make_unique<fake_provider>();
		auto actorEffects    = application::manual_executor{ };
		auto actorDecisions  = application::manual_executor{ };
		auto actorProjection = recording_projection{ };
		auto actorHost       = application::review_mutation_application_host{
			std::move(actorProvider),
			live_target(),
			wrongActor,
			core::application_session_id{ 3U },
			core::request_generation{ 8U },
			grant,
			actorEffects,
			actorDecisions,
			actorProjection,
			&actorProjection,
		};
		static_cast<void>(actorHost.publish(publication_request()));
		expect(actorEffects.pending() == 0U,
			   "the carrier seals to the first fresh authenticated actor and rejects a different full identity");
		static_cast<void>(exactHost.publish(publication_request()));
		expect(exactEffects.pending() == 1U,
			   "invalid target and later actor bind attempts do not revoke the exact sealed authority");
	}
	/// [[BPR-1082]]. RFC-BPR-0048 R42. A label chosen through the draft owner is
	/// part of the exact prepared request. While the draft is publishing the
	/// label cannot change, so a retry after a lost answer repeats the same
	/// body and key; after a definite failure a new label is a new request
	/// that the earlier grant cannot carry.
	void test_a_label_changed_after_preparation_needs_a_new_gesture()
	{
		auto  provider   = std::make_unique<fake_provider>();
		auto* observed   = provider.get();
		auto  effects    = application::manual_executor{ };
		auto  decisions  = application::manual_executor{ };
		auto  projection = recording_projection{ };
		auto  host       = application::review_mutation_application_host{
			std::move(provider), live_target(), acting_identity(), core::application_session_id{ 3U }, core::request_generation{ 8U }, { }, effects, decisions, projection, &projection
		};
		const auto issue = [](const application::review_mutation_publication_request& aRequest) {
			return application::make_review_mutation_testing_grant(core::application_session_id{ 3U }, core::request_generation{ 8U }, live_target(), acting_identity(), aRequest);
		};
		const auto step = [](const core::revisioned_review_draft& aDraft, core::review_draft_command_kind aKind) {
			const auto outcome = core::apply(aDraft, { .Command = { .Id = aDraft.Draft.Id, .Kind = aKind }, .ExpectedRevision = aDraft.Revision, .Scope = aDraft.Scope });
			expect(outcome.Changed, "the draft owner accepts the step");
			return outcome.Accepted;
		};
		const auto label = [](const core::revisioned_review_draft& aDraft, core::feedback_label aLabel) {
			const auto plan = core::plan_feedback_draft_edit(aDraft, core::feedback_draft_basis_of(aDraft), { .Change = core::feedback_label_change::set, .Label = aLabel });
			expect(plan.Command.has_value(), "the label is planned");
			const auto outcome = core::apply(aDraft, *plan.Command);
			expect(outcome.Changed, "the draft owner accepts the label");
			return outcome.Accepted;
		};
		const auto prepare = [](const core::revisioned_review_draft& aDraft) {
			auto request      = publication_request();
			auto proposal     = core::propose_publication(aDraft.Draft, core::review_disposition::comment);
			proposal->Durable = core::durable_review_publication_identity{ .Incarnation = opaque<core::private_ledger_incarnation>(9U).bytes(), .DraftRevision = aDraft.Revision };
			request.Proposal  = *proposal;
			return request;
		};

		auto draft       = core::revisioned_review_draft{ .Draft = { .Id = core::review_draft_id{ 7U }, .Anchor = publication_request().Proposal.Anchor, .Body = "Please rename this." }, .Revision = 1U, .Scope = core::review_draft_scope_id{ 1U } };
		draft            = step(label(draft, core::feedback_label::issue), core::review_draft_command_kind::begin_publish);
		const auto first = prepare(draft);
		expect(first.Proposal.Body == "issue: Please rename this.", "the prepared request carries the labelled body");

		observed->NextSubmission = application::review_mutation_submission{ .Result = std::unexpected(application::review_mutation_failure::unavailable), .MutationAttempted = true };
		static_cast<void>(host.publish(first, issue(first)));
		effects.drain();
		decisions.drain();
		expect(observed->Submitted.size() == 1U && !projection.Published.back().Result.has_value() && projection.Published.back().MutationAttempted, "the answer is lost after transmission");
		const auto held = core::plan_feedback_draft_edit(draft, core::feedback_draft_basis_of(draft), { .Change = core::feedback_label_change::set, .Label = core::feedback_label::question });
		expect(held.Refusal == core::feedback_draft_edit_refusal::not_editable && !held.Command, "the label cannot change while the outcome is unknown");
		const auto retry = prepare(draft);
		expect(retry == first, "recovery prepares the identical request");
		static_cast<void>(host.publish(retry, issue(retry)));
		effects.drain();
		decisions.drain();
		expect(observed->Submitted.size() == 2U && observed->Submitted[1].IdempotencyKey == observed->Submitted[0].IdempotencyKey && observed->Submitted[1].Proposal.Body == observed->Submitted[0].Proposal.Body, "the retry carries the same body and idempotency key");

		// A definite failure returns the draft; a new label is a new action.
		draft             = step(draft, core::review_draft_command_kind::fail_publish);
		draft             = step(label(draft, core::feedback_label::question), core::review_draft_command_kind::begin_publish);
		const auto second = prepare(draft);
		expect(second.Proposal.Body == "question: Please rename this." && second.Proposal.Durable != first.Proposal.Durable, "the relabelled request is bound to a newer draft revision");
		static_cast<void>(host.publish(second, issue(first)));
		expect(effects.pending() == 0U, "the grant for the earlier request cannot carry the relabelled body");
		decisions.drain();
		static_cast<void>(host.publish(second, issue(second)));
		effects.drain();
		decisions.drain();
		expect(observed->Submitted.size() == 3U && observed->Submitted[2].Proposal.Body == "question: Please rename this." && observed->Submitted[2].IdempotencyKey != observed->Submitted[0].IdempotencyKey, "a new gesture publishes the new body under a new key");
	}
} // namespace

auto main() -> int
{
	test_user_grants_bind_exact_requests_and_allow_successive_gestures();
	test_source_observations_fail_closed_before_provider_work();
	test_live_binding_uses_exact_right_resolved_path_asynchronously();
	test_attempted_failure_publishes_authoritative_reconciliation();
	test_missing_grant_and_invalid_bindings_queue_no_effect();
	test_cancellation_supersession_and_shutdown_are_quiescent();
	test_parallel_executor_cannot_overlap_effects_and_shutdown_drains_queue();
	test_one_shot_authority_consumes_only_the_first_exact_admission();
	test_one_shot_authority_expiry_invalidation_and_shutdown_revoke_grants();
	test_one_shot_authority_rejects_same_core_different_full_identity();
	test_thread_resolution_needs_the_capability_and_a_permitting_grant();
	test_a_closed_pull_request_binding_takes_only_a_threads_resolution();
	test_conversation_retirement_drains_exact_terminals_and_shutdown_overrides_it();
	test_conversation_refusal_failure_and_duplicate_terminals_settle_once();
	test_a_reaction_needs_the_capability_and_a_permitting_grant();
	test_a_description_edit_needs_the_capability_and_a_permitting_grant();
	test_a_draft_state_change_needs_the_capability_and_a_permitting_grant();
	test_an_auto_merge_change_needs_the_capability_and_a_permitting_grant();
	test_reviewers_are_searched_freely_and_requested_under_a_grant();
	test_a_comment_edit_needs_the_capability_and_a_permitting_grant();

	test_a_reply_may_be_drafted_from_a_left_side_selection();
	test_an_outdated_threads_reply_is_held_to_its_thread();
	test_a_base_line_root_needs_githubs_base_numbering();
	test_filtered_diff_comments_are_placed_by_the_core();
	test_a_filtered_base_line_the_merge_base_changed_is_a_file_comment();
	test_a_whole_pr_line_outside_github_diff_is_a_file_comment();
	test_a_whole_pr_line_outside_github_diff_follows_the_learned_fact();
	test_a_label_changed_after_preparation_needs_a_new_gesture();
	std::cout << "review-mutation-application-host-tests:pass\n";
	return EXIT_SUCCESS;
}
