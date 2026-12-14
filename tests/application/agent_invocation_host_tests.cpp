/// \file
/// \brief Focused legality, effect-ordering, stale-result, and cleanup proofs.

#include "bpr/application/agent_invocation_host.hpp"
#include "bpr/application/agent_queue_host.hpp"
#include "bpr/application/agent_runtime_steer.hpp"
#include "bpr/application/operation_diagnostics.hpp"
#include "bpr/application/writing_hooks.hpp"

#include "../support/scratch_directory.hpp"
#include "../support/sparse_file.hpp"

#include <algorithm>
#include <array>
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <cstdlib>
#include <deque>
#include <filesystem>
#include <fstream>
#include <functional>
#include <future>
#include <iostream>
#include <iterator>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <ranges>
#include <stdexcept>
#include <string>
#include <string_view>
#include <thread>
#include <tuple>
#include <utility>
#include <vector>

namespace {
	using namespace bpr;

	/// \brief The fake workspace root. On Windows `/tmp` is the current
	/// drive's root, where a contained test may not make the checkout a
	/// launch names; the temporary folder it is granted stands in.
	[[nodiscard]] auto owned_root() -> std::string
	{
#if defined(_WIN32)
		static const auto root = (std::filesystem::temp_directory_path() / "bpr-agent-owned").generic_string();
		return root;
#else
		return "/tmp/bpr-agent-owned";
#endif
	}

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
		bytes.fill(aSeed);
		return Identity{ bytes };
	}

	[[nodiscard]] auto commit(const std::uint8_t aSeed) -> core::git_commit_oid
	{
		auto bytes = std::array<std::uint8_t, 32U>{ };
		for (auto index = std::size_t{ 0U }; index < 20U; ++index) {
			bytes[index] = static_cast<std::uint8_t>(aSeed + index);
		}
		return core::git_commit_oid{ core::git_hash_algorithm::sha1, bytes };
	}

	[[nodiscard]] auto authority(const core::git_host_id aHost)
		-> core::pull_request_authority
	{
		return {
			.Profile         = core::host_profile_id{ 10U },
			.ProfileRevision = core::github_profile_revision{ 20U },
			.Host            = aHost,
			.HostAuthority   = opaque<core::host_authority_fingerprint>(1U),
			.Account         = core::github_account_id{ 40U },
			.Viewer          = core::github_viewer_actor_id{ 50U },
			.Repository      = core::repository_id{ 101U },
			.Cache           = opaque<core::repository_cache_scope_id>(2U),
			.PullRequest     = core::pull_request_id{ 202U },
			.Number          = core::pull_request_number{ 17U },
			.Scope           = opaque<core::pull_request_authority_scope_id>(3U),
		};
	}

	[[nodiscard]] auto binding(const core::git_host_id aHost)
		-> core::agent_revision_binding
	{
		return {
			.Host        = aHost,
			.Repository  = core::repository_id{ 101U },
			.PullRequest = core::pull_request_id{ 202U },
			.BaseOid     = commit(1U),
			.HeadOid     = commit(2U),
			.LeftEpoch   = core::epoch_ordinal{ 1U },
			.RightEpoch  = core::epoch_ordinal{ 2U },
		};
	}

	[[nodiscard]] auto request(
		const core::git_host_id      aHost,
		const core::agent_profile_id aProfile) -> application::agent_invocation_request
	{
		return {
			.ApplicationSession = core::application_session_id{ 1U },
			.Authority          = authority(aHost),
			.Profile            = aProfile,
			.Context            = {
				.ApplicationSession = core::application_session_id{ 1U },
				.Binding            = binding(aHost),
				.PullRequestUrl     = "https://github.example/octo/review/pull/17",
			},
		};
	}

	class session_catalog_spy final
		: public application::agent_session_catalog_port
	{
	public:
		/// [[BPR-1211]]. Answers on `aLane` when one is given, as the durable
		/// catalog does; inline otherwise.
		explicit session_catalog_spy(application::decision_executor* aLane = nullptr)
			: Lane{ aLane }
		{
		}

		void admit(
			const application::agent_session_admission&                                                aAdmission,
			std::function<void(std::expected<core::agent_session, application::ledger_store_failure>)> aDone) override
		{
			++AdmissionAttempts;
			auto answer = std::expected<core::agent_session, application::ledger_store_failure>{ };
			if (AdmissionFailure.has_value()) {
				answer = std::unexpected(*AdmissionFailure);
			} else {
				Latest = core::agent_session{
					.Id      = core::agent_session_id{ Next++ },
					.Profile = aAdmission.Profile,
					.Binding = aAdmission.Binding,
				};
				answer = *Latest;
			}
			deliver([done = std::move(aDone), answer] { done(answer); });
		}

		void session_catalog(
			std::function<void(std::expected<application::agent_session_catalog_state, application::ledger_store_failure>)> aDone) override
		{
			++Loads;
			const auto answer = application::agent_session_catalog_state{
				.Latest = Latest, .Next = core::agent_session_id{ Next }
			};
			deliver([done = std::move(aDone), answer] { done(answer); });
		}

		std::uint64_t                                    Next              = 41U;
		std::size_t                                      AdmissionAttempts = 0U;
		std::size_t                                      Loads             = 0U;
		std::optional<application::ledger_store_failure> AdmissionFailure;
		std::optional<core::agent_session>               Latest;

	private:
		void deliver(std::function<void()> aAnswer)
		{
			if (Lane != nullptr) {
				Lane->post(std::move(aAnswer));
			} else {
				aAnswer();
			}
		}

		application::decision_executor* Lane = nullptr;
	};

	class queued_executor final
		: public application::effect_executor,
		  public application::decision_executor
	{
	public:
		void post(std::function<void()> aTask) override
		{
			Tasks.push_back(std::move(aTask));
		}

		void drain()
		{
			while (!Tasks.empty()) {
				auto task = std::move(Tasks.front());
				Tasks.pop_front();
				task();
			}
		}

		[[nodiscard]] auto empty() const noexcept -> bool
		{
			return Tasks.empty();
		}

		/// Runs the oldest task, if any; false when there was none.
		auto run_one() -> bool
		{
			if (Tasks.empty()) {
				return false;
			}
			auto task = std::move(Tasks.front());
			Tasks.pop_front();
			task();
			return true;
		}

	private:
		std::deque<std::function<void()>> Tasks;
	};

	class threaded_effect_executor final : public application::effect_executor
	{
	public:
		void post(std::function<void()> aTask) override
		{
			Threads.emplace_back(std::move(aTask));
		}

		void join()
		{
			Threads.clear();
		}

	private:
		std::vector<std::jthread> Threads;
	};

	class workspace_spy final : public application::agent_workspace_port
	{
	public:
		[[nodiscard]] auto materialize_agent_workspace(
			const application::agent_workspace_materialization_request& aRequest,
			const std::stop_token                                       aStop)
			-> std::expected<application::owned_agent_workspace,
							 application::agent_workspace_error> override
		{
			++Starts;
			LastRequest = aRequest;
			if (MaterializationFailure.has_value()) {
				return std::unexpected{ *MaterializationFailure };
			}
			if (aStop.stop_requested()) {
				return std::unexpected{ application::agent_workspace_failure::cancelled };
			}
			// RFC-BPR-0104 fourth review: a launch names the checkout by
			// every spelling, so the made checkout exists, as a real one does.
			if (MakeWorkspace) {
				auto ignored = std::error_code{ };
				std::filesystem::create_directories(WorkspacePath, ignored);
			}
			// [[BPR-1262]]. The nested workspace names its type: braced without
			// it, an aggregate holding a std::string is the shape GCC 15
			// destroys twice when a later member throws ([[BPR-0816]]).
			auto result = application::owned_agent_workspace{
				.Workspace = application::prepared_workspace{
					.Policy         = core::agent_workspace_policy::disposable_review_workspace,
					.PinnedHead     = aRequest.Session.Binding.HeadOid,
					.Path           = WorkspacePath,
					.BorrowsHistory = BorrowsHistory,
					.Shallow        = Shallow,
				},
				.ApplicationSession = aRequest.ApplicationSession,
				.Authority          = aRequest.Authority,
				.Session            = aRequest.Session.Id,
				.ParentDirectory    = aRequest.ParentDirectory,
				.OwnershipMarker    = "owned",
				.DirectoryIdentity  = { .Opaque = { 2U, 1U, 0U, 1U } },
				.LifetimeGuard      = Guard,
			};
			if (AfterMaterialization) {
				AfterMaterialization();
			}
			return result;
		}

		std::size_t Inspections  = 0U;
		bool        InspectFails = false;
		/// [[BPR-2118]]. When set, an inspection hands back this guard, as the
		/// Git adapter does after a remount changed the journal's identity form.
		std::optional<application::agent_workspace_lifetime_guard> ReattachedGuard;
		auto                                                       inspect_agent_workspace(const application::owned_agent_workspace& aWorkspace, std::stop_token)
			-> std::expected<application::owned_agent_workspace, application::agent_workspace_error> override
		{
			++Inspections;
			if (InspectFails) {
				return std::unexpected(application::agent_workspace_error{ application::agent_workspace_failure::unavailable, "PRIVATE_CANARY /private/path", InspectReason });
			}
			auto reattached = aWorkspace;
			if (ReattachedGuard) {
				reattached.LifetimeGuard = ReattachedGuard;
			}
			// One move ahead of the conversation, as the journal can be.
			if (JournalHead) {
				reattached.Workspace.PinnedHead = *std::exchange(JournalHead, std::nullopt);
			}
			return reattached;
		}

		/// RFC-BPR-0096, owner continue-at-latest amendment. As the Git
		/// adapter moves: nothing over work without a reconcile, a rebase
		/// that conflicts is put back, otherwise the workspace is at the head.
		std::size_t                                            Moves = 0U;
		std::vector<application::agent_workspace_move_request> MoveRequests;
		core::conversation_workspace_state                     MoveObserved = core::conversation_workspace_state::clean;
		std::vector<std::string>                               RebaseConflicts;
		std::optional<application::agent_workspace_error>      MoveFailure;
		std::optional<core::git_commit_oid>                    JournalHead;
		[[nodiscard]] auto                                     move_agent_workspace(const application::agent_workspace_move_request& aRequest, std::stop_token)
			-> std::expected<application::agent_workspace_move_result, application::agent_workspace_error> override
		{
			using reconcile = core::conversation_reconcile;
			++Moves;
			MoveRequests.push_back(aRequest);
			if (MoveFailure) {
				return std::unexpected(*MoveFailure);
			}
			auto result      = application::agent_workspace_move_result{ };
			result.Workspace = aRequest.Workspace;
			result.Observed  = MoveObserved;
			const auto work  = MoveObserved != core::conversation_workspace_state::clean;
			if (MoveObserved == core::conversation_workspace_state::busy || (work && aRequest.Reconcile == reconcile::none)) {
				return result;
			}
			if (work && aRequest.Reconcile == reconcile::rebase && !RebaseConflicts.empty()) {
				result.History.Conflicts = RebaseConflicts;
				return result;
			}
			result.Moved                          = true;
			result.Workspace.Workspace.PinnedHead = aRequest.Head;
			result.Workspace.RequiredBase         = aRequest.Base;
			result.History.Listed                 = true;
			result.History.Commits                = { { "aaaaaaa", "First change" }, { "bbbbbbb", "Second change" } };
			result.History.CommitCount            = 2U;
			result.History.Files                  = { "src/moved.cpp" };
			result.History.FileCount              = 1U;
			result.History.Rebased                = work && aRequest.Reconcile == reconcile::rebase;
			if (work && (aRequest.Reconcile == reconcile::save_and_move || aRequest.Reconcile == reconcile::ask_agent)) {
				result.History.SavedBranch = aRequest.SavedBranch;
			}
			return result;
		}

		[[nodiscard]] auto cleanup_agent_workspace(
			const application::owned_agent_workspace& aWorkspace,
			const std::stop_token)
			-> std::expected<void, application::agent_workspace_error> override
		{
			++Cleanups;
			LastCleanup = aWorkspace;
			CleanupAttempts.push_back(aWorkspace);
			if (FailNextCleanup) {
				FailNextCleanup = false;
				return std::unexpected{
					application::agent_workspace_failure::cleanup_failed
				};
			}
			return { };
		}

		std::size_t                                                         Starts   = 0U;
		std::size_t                                                         Cleanups = 0U;
		std::optional<application::agent_workspace_lifetime_guard>          Guard;
		std::optional<application::agent_workspace_materialization_request> LastRequest;
		std::optional<application::owned_agent_workspace>                   LastCleanup;
		std::vector<application::owned_agent_workspace>                     CleanupAttempts;
		std::function<void()>                                               AfterMaterialization;
		std::optional<application::agent_workspace_error>                   MaterializationFailure;
		std::string                                                         WorkspacePath   = owned_root() + "/exact-head";
		bool                                                                MakeWorkspace   = true;
		bool                                                                FailNextCleanup = false;
		bool                                                                BorrowsHistory  = false;
		application::agent_workspace_unavailable_reason                     InspectReason   = application::agent_workspace_unavailable_reason::retained_unavailable;
		bool                                                                Shallow         = false;
	};

	class process_spy final : public application::agent_process_port
	{
	public:
		[[nodiscard]] auto run(
			const application::agent_launch_request& aRequest,
			const int                                aTimeout,
			const application::agent_output_sink&    aSink,
			const std::stop_token                    aStop)
			-> application::agent_run_result override
		{
			++Starts;
			LastTimeout       = aTimeout;
			LastRequest       = aRequest;
			LastStopRequested = aStop.stop_requested();
			if (AfterStart) {
				AfterStart();
				LastStopRequested = aStop.stop_requested();
			}
			// [[BPR-2261]]. A run that ends as the shared loop said it ended.
			if (Returned) {
				auto result    = *Returned;
				result.Session = aRequest.Session;
				return result;
			}
			if (LastStopRequested) {
				return {
					.Session = aRequest.Session,
					.Outcome = application::agent_run_outcome::cancelled,
				};
			}
			auto event = application::agent_stream_event{
				.Session = aRequest.Session,
				.Text    = "bounded result",
			};
			if (aSink) {
				aSink(event);
			}
			StopAfterEvent = aStop.stop_requested();
			auto result    = application::agent_run_result{
				.Session        = aRequest.Session,
				.Outcome        = application::agent_run_outcome::success,
				.Events         = { event },
				.ExitCode       = 0,
				.Findings       = Payload,
				.AssistantItems = AssistantItems,
				.NativeHandle   = aRequest.NativeConversation.empty() ? std::string{ } : "native-test-handle",
			};
			result.Steers               = Steers;
			result.SteerDeliveryUnknown = Steers.Unknown > 0U;
			result.SteeredInputs        = SteeredInputs;
			return result;
		}

		void cancel() noexcept override
		{
			++Cancels;
		}

		/// [[BPR-2153]]. A correction is recorded and answered as sent.
		void steer(application::agent_steer_request aRequest, application::agent_steer_answer aAnswer) override
		{
			Steered.push_back(std::move(aRequest));
			if (aAnswer) {
				aAnswer(SteerAnswer);
			}
		}

		/// [[BPR-2153]]. What the kept connection says of steering the turn
		/// now, and the corrections the run reports as settled.
		[[nodiscard]] auto steer_support(const application::agent_steer_request& aRequest) const -> core::agent_steer_support override
		{
			SupportAsked.push_back(aRequest);
			return SteerSupport;
		}
		core::agent_steer_support                             SteerSupport = core::agent_steer_support::available;
		application::agent_steer_receipt                      SteerAnswer  = { .Identity = "steer-identity", .Disposition = core::agent_steer_disposition::sent, .Support = core::agent_steer_support::available };
		core::agent_steer_tally                               Steers;
		std::vector<application::agent_steered_input>         SteeredInputs;
		mutable std::vector<application::agent_steer_request> SupportAsked;
		std::vector<application::agent_steer_request>         Steered;
		std::vector<std::string>                              AssistantItems;
		std::optional<application::agent_run_result>          Returned;
		std::size_t                                           Starts            = 0U;
		std::size_t                                           Cancels           = 0U;
		int                                                   LastTimeout       = 0;
		bool                                                  LastStopRequested = false;
		bool                                                  StopAfterEvent    = false;
		std::optional<application::agent_launch_request>      LastRequest;
		std::function<void()>                                 AfterStart;
		/// What a completed turn returned, as the shared loop decoded it.
		std::optional<application::agent_finding_payload> Payload;
	};

	/// \brief Records every durable authority agent output could try to reach.
	class ledger_store_spy final : public application::review_ledger_store_port
	{
	public:
		[[nodiscard]] auto commit(const application::receipt_persistence_request&)
			-> std::expected<void, application::ledger_store_failure> override
		{
			Touched.emplace_back("commit");
			return { };
		}

		[[nodiscard]] auto load(const core::file_identity&) -> std::expected<
			std::optional<core::file_receipt>,
			application::ledger_store_failure> override
		{
			Touched.emplace_back("load");
			return std::optional<core::file_receipt>{ };
		}

		[[nodiscard]] auto store_conversation_receipt(const core::conversation_receipt&)
			-> std::expected<void, application::ledger_store_failure> override
		{
			Touched.emplace_back("store_conversation_receipt");
			return { };
		}

		[[nodiscard]] auto store_conversation_receipts(std::span<const core::conversation_receipt>)
			-> std::expected<void, application::ledger_store_failure> override
		{
			Touched.emplace_back("store_conversation_receipts");
			return { };
		}

		[[nodiscard]] auto load_conversation_receipts() -> std::expected<
			std::vector<core::conversation_receipt>,
			application::ledger_store_failure> override
		{
			Touched.emplace_back("load_conversation_receipts");
			return std::vector<core::conversation_receipt>{ };
		}

		[[nodiscard]] auto store_local_comment(const application::local_comment_record&           aNote,
											   std::optional<application::local_comment_revision> aExpectedRevision = std::nullopt)
			-> std::expected<application::local_comment_record, application::local_comment_failure> override
		{
			Touched.emplace_back("store_local_comment");
			if (Refusal.has_value()) {
				return std::unexpected(application::local_comment_failure{ .Reason = *Refusal });
			}
			const auto found = std::ranges::find(Notes, aNote.Id, &application::local_comment_record::Id);
			if ((found == Notes.end() && aExpectedRevision) || (found != Notes.end() && (!aExpectedRevision || found->Revision != *aExpectedRevision))) {
				return std::unexpected(application::local_comment_failure{ .Reason  = application::ledger_store_failure::conflict,
																		   .Current = found == Notes.end() ? std::nullopt : std::optional{ *found } });
			}
			auto accepted     = aNote;
			accepted.Revision = application::local_comment_revision{ NextNoteRevision++ };
			// As the durable store ([[BPR-2183]]): a new note without an
			// identity takes the next free one.
			if (!aExpectedRevision && accepted.Id.value() == 0U) {
				auto last = std::uint64_t{ 0U };
				for (const auto& note : Notes) {
					last = std::max(last, note.Id.value());
				}
				accepted.Id = application::local_comment_id{ last + 1U };
			}
			if (found == Notes.end()) {
				Notes.push_back(accepted);
			} else {
				*found = accepted;
			}
			return accepted;
		}

		[[nodiscard]] auto erase_local_comment(application::local_comment_id aNote, application::local_comment_revision aExpectedRevision)
			-> std::expected<void, application::local_comment_failure> override
		{
			Touched.emplace_back("erase_local_comment");
			const auto found = std::ranges::find(Notes, aNote, &application::local_comment_record::Id);
			if (found == Notes.end() || found->Revision != aExpectedRevision) {
				return std::unexpected(application::local_comment_failure{ .Reason  = application::ledger_store_failure::conflict,
																		   .Current = found == Notes.end() ? std::nullopt : std::optional{ *found } });
			}
			Notes.erase(found);
			return { };
		}

		[[nodiscard]] auto store_last_reviewed_head(const core::git_commit_oid&)
			-> std::expected<void, application::ledger_store_failure> override
		{
			Touched.emplace_back("store_last_reviewed_head");
			return { };
		}

		[[nodiscard]] auto erase_last_reviewed_head()
			-> std::expected<void, application::ledger_store_failure> override
		{
			Touched.emplace_back("erase_last_reviewed_head");
			return { };
		}

		[[nodiscard]] auto store_defect(const application::durable_defect_record&)
			-> std::expected<void, application::ledger_store_failure> override
		{
			Touched.emplace_back("store_defect");
			return { };
		}

		[[nodiscard]] auto erase_defect(core::defect_id)
			-> std::expected<void, application::ledger_store_failure> override
		{
			Touched.emplace_back("erase_defect");
			return { };
		}

		[[nodiscard]] auto store_generated_mark(const core::generated_file_mark&)
			-> std::expected<void, application::ledger_store_failure> override
		{
			Touched.emplace_back("store_generated_mark");
			return { };
		}

		[[nodiscard]] auto erase_generated_mark(const core::file_identity&)
			-> std::expected<void, application::ledger_store_failure> override
		{
			Touched.emplace_back("erase_generated_mark");
			return { };
		}

		[[nodiscard]] auto load_private() -> std::expected<
			application::private_ledger_observation,
			application::ledger_store_failure> override
		{
			Touched.emplace_back("load_private");
			return application::private_ledger_observation{ };
		}

		[[nodiscard]] auto admit_agent_session(
			const application::agent_session_admission&)
			-> std::expected<core::agent_session, application::ledger_store_failure> override
		{
			Touched.emplace_back("admit_agent_session");
			return std::unexpected(
				application::ledger_store_failure::unavailable);
		}

		[[nodiscard]] auto load_agent_session_catalog() -> std::expected<
			application::agent_session_catalog_state,
			application::ledger_store_failure> override
		{
			Touched.emplace_back("load_agent_session_catalog");
			return application::agent_session_catalog_state{ };
		}

		std::vector<std::string>                         Touched;
		std::vector<application::local_comment_record>   Notes;
		std::uint64_t                                    NextNoteRevision = 1U;
		std::optional<application::ledger_store_failure> Refusal;
	};

	class blocking_process_spy final : public application::agent_process_port
	{
	public:
		[[nodiscard]] auto run(
			const application::agent_launch_request& aRequest,
			const int,
			const application::agent_output_sink&,
			const std::stop_token aStop)
			-> application::agent_run_result override
		{
			auto lock = std::unique_lock{ Mutex };
			Started   = true;
			Changed.notify_all();
			auto wake = std::stop_callback{ aStop, [this] {
											   Changed.notify_all();
										   } };
			Changed.wait(lock, [aStop] {
				return aStop.stop_requested();
			});
			return {
				.Session = aRequest.Session,
				.Outcome = application::agent_run_outcome::cancelled,
			};
		}

		void cancel() noexcept override
		{
			Changed.notify_all();
		}

		void wait_started()
		{
			auto lock = std::unique_lock{ Mutex };
			Changed.wait(lock, [this] {
				return Started;
			});
		}

	private:
		std::mutex              Mutex;
		std::condition_variable Changed;
		bool                    Started = false;
	};

	class projection_spy final
		: public application::agent_invocation_projection_port
	{
	public:
		void offer(const std::span<const core::agent_profile> aProfiles) override
		{
			if (ThrowOffer) {
				throw std::runtime_error{ "offer" };
			}
			Offered.assign(aProfiles.begin(), aProfiles.end());
		}

		void refuse(const std::string_view aReason) override
		{
			if (ThrowRefuse) {
				throw std::runtime_error{ "refuse" };
			}
			Refusals.emplace_back(aReason);
		}

		void admit(
			const application::agent_invocation_projection_identity& aIdentity) override
		{
			if (ThrowAdmit) {
				throw std::runtime_error{ "admit" };
			}
			AdmittedIdentities.push_back(aIdentity);
		}

		void start(
			const application::agent_invocation_projection_identity& aIdentity,
			const application::prepared_workspace&                   aWorkspace) override
		{
			if (ThrowStart) {
				throw std::runtime_error{ "start" };
			}
			StartedIdentity = aIdentity;
			Started         = aWorkspace;
		}

		void stream(
			const application::agent_invocation_projection_identity& aIdentity,
			const application::agent_stream_event&                   aEvent) override
		{
			if (ThrowStream) {
				throw std::runtime_error{ "stream" };
			}
			StreamIdentities.push_back(aIdentity);
			Streamed.push_back(aEvent);
		}

		void finish(
			const application::agent_invocation_projection_identity& aIdentity,
			const application::agent_run_result&                     aResult) override
		{
			if (ThrowFinish) {
				throw std::runtime_error{ "finish" };
			}
			FinishIdentities.push_back(aIdentity);
			Finished.push_back(aResult);
			if (AfterFinish) {
				AfterFinish();
			}
		}

		void deliver_findings(
			const application::agent_invocation_projection_identity& aIdentity,
			const application::agent_finding_delivery&               aDelivery) override
		{
			DeliveryIdentities.push_back(aIdentity);
			Deliveries.push_back(aDelivery);
		}

		void present_session_catalog(
			const application::agent_session_catalog_projection& aProjection)
			override
		{
			SessionCatalogs.push_back(aProjection);
		}

		void pin_native_conversation(const core::agent_profile_id aProfile, const core::agent_revision_binding& aBinding) override
		{
			Pins.emplace_back(aProfile, aBinding);
		}

		std::vector<std::pair<core::agent_profile_id, core::agent_revision_binding>> Pins;
		std::vector<core::agent_profile>                                             Offered;
		std::vector<std::string>                                                     Refusals;
		std::vector<application::agent_invocation_projection_identity>
													   AdmittedIdentities;
		std::optional<application::prepared_workspace> Started;
		std::optional<application::agent_invocation_projection_identity>
			StartedIdentity;
		std::vector<application::agent_invocation_projection_identity>
			StreamIdentities;
		std::vector<application::agent_invocation_projection_identity>
													 FinishIdentities;
		std::vector<application::agent_stream_event> Streamed;
		std::vector<application::agent_run_result>   Finished;
		std::vector<application::agent_invocation_projection_identity>
														 DeliveryIdentities;
		std::vector<application::agent_finding_delivery> Deliveries;
		std::vector<application::agent_session_catalog_projection>
							  SessionCatalogs;
		std::function<void()> AfterFinish;
		bool                  ThrowOffer  = false;
		bool                  ThrowRefuse = false;
		bool                  ThrowAdmit  = false;
		bool                  ThrowStart  = false;
		bool                  ThrowStream = false;
		bool                  ThrowFinish = false;
	};

	class native_store_spy final : public application::native_agent_session_store_port
	{
	public:
		std::map<std::string, application::native_agent_session> Records;
		bool                                                     FailStore  = false;
		bool                                                     FailSelect = false;
		bool                                                     FailAppend = false;
		std::size_t                                              Created    = 0U;
		auto                                                     select(const std::string& aScope, const std::string& aConfiguration, const core::agent_revision_binding& aBinding, const bool aStartAtCurrentRevision = false)
			-> std::expected<application::native_agent_session, application::native_agent_storage_failure> override
		{
			if (FailSelect) {
				return std::unexpected(application::native_agent_storage_failure::unavailable);
			}
			// As the store does: a start at the current revision replaces a
			// selected conversation pinned elsewhere with a new one.
			if (aStartAtCurrentRevision && Records.contains(aScope) && Records.at(aScope).Binding != aBinding) {
				if (Records.at(aScope).Pending) {
					return std::unexpected(application::native_agent_storage_failure::conflict);
				}
				Records.erase(aScope);
			}
			if (!Records.contains(aScope)) {
				auto value          = application::native_agent_session{ };
				value.Id            = "native-" + std::to_string(Created++);
				value.Scope         = aScope;
				value.Configuration = aConfiguration;
				value.Binding       = aBinding;
				value.Revision      = 1U;
				Records.emplace(aScope, value);
			}
			return Records.at(aScope);
		}
		std::map<std::string, application::owned_agent_workspace> SharedWorkspaces;
		auto                                                      shared_workspace(const std::string& aKey, const application::native_agent_session& aSession)
			-> std::expected<std::optional<application::owned_agent_workspace>, application::native_agent_storage_failure> override
		{
			if (!SharedWorkspaces.contains(aKey)) {
				if (!aSession.Workspace && Kept.contains(aKey)) {
					return std::optional{ Kept.at(aKey) };
				}
				return aSession.Workspace;
			}
			const auto& saved = SharedWorkspaces.at(aKey);
			if (aSession.Workspace && aSession.Workspace->Workspace.Path != saved.Workspace.Path) {
				return std::unexpected(application::native_agent_storage_failure::conflict);
			}
			return std::optional{ saved };
		}
		auto find(const std::string& aScope, const std::string&, const core::agent_revision_binding&)
			-> std::expected<std::optional<application::native_agent_session>, application::native_agent_storage_failure> override
		{
			return Records.contains(aScope) ? std::optional{ Records.at(aScope) } : std::nullopt;
		}
		auto history(const std::string& aScope, const std::string&, const std::string&) -> std::expected<application::native_agent_history_projection, application::native_agent_storage_failure> override
		{
			auto view = application::native_agent_history_projection{ };
			if (Records.contains(aScope)) {
				view.Selected = Records.at(aScope).Id;
				view.Replay   = Records.at(aScope).Replay;
			}
			return view;
		}
		std::vector<application::agent_conversation_turn> Appended;
		auto                                              append(const std::string&, const application::agent_conversation_turn& aTurn) -> bool override
		{
			Appended.push_back(aTurn);
			return !FailAppend && !FailStore;
		}
		/// [[BPR-2345]]. What Agent setup's check kept, by its key.
		std::map<std::string, application::owned_agent_workspace> Kept;
		bool                                                      FailKeep = false;
		auto                                                      keep_workspace(const std::string& aKey, const core::agent_revision_binding& aBinding, const application::owned_agent_workspace& aWorkspace) -> bool override
		{
			if (FailKeep || SharedWorkspaces.contains(aKey) || aWorkspace.Workspace.PinnedHead != aBinding.HeadOid) {
				return false;
			}
			return Kept.try_emplace(aKey, aWorkspace).second;
		}
		/// RFC-BPR-0096, owner continue-at-latest amendment. As the store
		/// records a move: the binding, the workspace and its key at once.
		/// Owner, 2026-11-24: "a session in the same PR? yes single
		/// checkout". Every other conversation on the checkout is rebound and
		/// keeps the head it was at.
		std::size_t Moved        = 0U;
		std::size_t KeptHolders  = 0U;
		std::size_t Acknowledged = 0U;
		auto        move_conversation(application::native_agent_session& aSession) -> bool override
		{
			auto& stored = Records.at(aSession.Scope);
			if (FailStore || stored.Revision != aSession.Revision || !aSession.Workspace) {
				return false;
			}
			for (auto& [scope, other] : Records) {
				if (scope != aSession.Scope && other.Workspace && other.Workspace->Workspace.Path == aSession.Workspace->Workspace.Path) {
					if (!other.MovedFrom && other.Binding.HeadOid != aSession.Binding.HeadOid) {
						other.MovedFrom = other.Binding.HeadOid;
					}
					other.Binding   = aSession.Binding;
					other.Workspace = aSession.Workspace;
					++other.Revision;
				}
			}
			std::erase_if(SharedWorkspaces, [&](const auto& aEntry) { return aEntry.second.Workspace.Path == aSession.Workspace->Workspace.Path; });
			SharedWorkspaces.insert_or_assign(aSession.WorkspaceKey, *aSession.Workspace);
			++Moved;
			++aSession.Revision;
			stored = aSession;
			return true;
		}
		auto removal(const std::string& aScope, const std::string& aId) -> std::expected<application::native_agent_session_removal, application::native_agent_storage_failure> override
		{
			auto found         = application::native_agent_session_removal{ };
			found.Found        = Records.contains(aScope) && Records.at(aScope).Id == aId;
			found.KeptHolders  = KeptHolders;
			found.OtherHolders = KeptHolders;
			return found;
		}
		auto acknowledge_move(const std::string& aId) -> bool override
		{
			for (auto& [scope, record] : Records) {
				if (record.Id == aId) {
					record.MovedFrom.reset();
				}
			}
			++Acknowledged;
			return !FailStore;
		}
		auto store(application::native_agent_session& aSession) -> bool override
		{
			auto& stored = Records.at(aSession.Scope);
			if (FailStore || stored.Revision != aSession.Revision) {
				return false;
			}
			if (!aSession.WorkspaceKey.empty() && aSession.Workspace) {
				SharedWorkspaces.try_emplace(aSession.WorkspaceKey, *aSession.Workspace);
				if (Kept.contains(aSession.WorkspaceKey) && Kept.at(aSession.WorkspaceKey).Workspace.Path == aSession.Workspace->Workspace.Path) {
					Kept.erase(aSession.WorkspaceKey);
				}
			}
			++aSession.Revision;
			stored = aSession;
			return true;
		}
	};

	class recording_log final : public application::diagnostic_log_port
	{
	public:
		auto record(const application::diagnostic_event& aEvent) noexcept -> application::diagnostic_log_status override
		{
			Events.push_back(aEvent);
			return application::diagnostic_log_status::available;
		}
		auto                                       status() const noexcept -> application::diagnostic_log_status override { return application::diagnostic_log_status::available; }
		std::vector<application::diagnostic_event> Events;
	};

	struct harness
	{
		explicit harness(std::filesystem::path aWorkspaceRoot = owned_root(), application::native_agent_session_store_port* aNative = nullptr)
			: WorkspaceRoot{ std::move(aWorkspaceRoot) }
			, SharedNativeSessions{ aNative ? aNative : &NativeSessions }
		{
		}

		queued_executor                               Effects;
		queued_executor                               Decisions;
		workspace_spy                                 Workspaces;
		process_spy                                   Processes;
		projection_spy                                Projection;
		session_catalog_spy                           Sessions{ &Decisions };
		native_store_spy                              NativeSessions;
		recording_log                                 Log;
		std::size_t                                   EnvironmentReads = 0U;
		std::filesystem::path                         WorkspaceRoot;
		application::native_agent_session_store_port* SharedNativeSessions;
		application::agent_invocation_host            Host{
			core::built_in_agent_profiles(),
			{
				core::built_in_agent_policy(
					core::git_host_id{ 1U },
					core::built_in_agent_host_kind::github_com),
				core::built_in_agent_policy(
					core::git_host_id{ 2U },
					core::built_in_agent_host_kind::explicit_ghes),
				// A host that maps a policy without Codex.
				core::agent_host_policy{ .Host = core::git_host_id{ 3U }, .Allowed = { core::claude_stream_json_profile_id } },
			},
			WorkspaceRoot,
			Sessions,
			Workspaces,
			Processes,
			[this](const std::string& aName) -> std::optional<std::string> {
				++EnvironmentReads;
				if (aName == "PATH") {
					return "/usr/bin:/bin";
				}
				if (aName == "GITHUB_TOKEN") {
					return "must-not-cross";
				}
				return std::nullopt;
			},
			Effects,
			Decisions,
			Projection,
			nullptr,
			SharedNativeSessions,
			&Log,
		};

		void settle()
		{
			for (auto turn = 0; turn < 4; ++turn) {
				Decisions.drain();
				Effects.drain();
			}
			expect(Effects.empty() && Decisions.empty(), "the test host settles");
		}
	};

	void test_reopened_replay_uncertainty_is_visible_without_native_workspace()
	{
		auto       test = harness{ };
		const auto host = core::git_host_id{ 1U };
		test.Host.observe(core::application_session_id{ 1U }, authority(host), binding(host));
		const auto scope = application::native_scope_key(authority(host), "incarnation", "agent-tab");
		auto       saved = test.NativeSessions.select(scope, "claude", binding(host));
		saved->Replay    = true;
		saved->Pending   = true;
		expect(test.NativeSessions.store(*saved), "seed crash-uncertain replay without native handle or workspace");
		test.Host.restore_native(core::claude_stream_json_profile_id, "incarnation", "agent-tab");
		test.settle();
		expect(!test.Projection.Refusals.empty() && test.Projection.Refusals.back().find("It was not resent") != std::string::npos && test.Processes.Starts == 0U && test.Workspaces.Starts == 0U, "reopened replay exposes uncertain send before native-only restoration and performs no inference");
	}

	void test_explicit_settings_cross_the_existing_invocation_host()
	{
		const auto hostId = core::git_host_id{ 1 };
		// [[BPR-1753]]: Codex exec now takes a model and an effort too,
		// so the plain-text harness is the profile that takes neither.
		for (const auto profileId : { core::codex_app_server_profile_id, core::codex_jsonl_profile_id, core::external_terminal_profile_id }) {
			auto test = harness{ };
			test.Host.observe(core::application_session_id{ 1 }, authority(hostId), binding(hostId));
			auto input              = request(hostId, profileId);
			input.RequestedSettings = { "requested-model", "high" };
			test.Host.dispatch(input);
			test.settle();
			if (profileId != core::external_terminal_profile_id) {
				expect(test.Processes.Starts == 1 && test.Processes.LastRequest->Metadata.Requested == input.RequestedSettings,
					   "production invocation host passes explicitly requested settings to its existing launcher");
			} else {
				expect(test.Processes.Starts == 0 && !test.Projection.Finished.empty(), "unsupported setting reaches a refusal with no process start");
			}
			expect(test.Host.is_quiescent(), "settings refusal/success finishes owned work");
		}
	}

	/// [[BPR-2305]] (owner, 2026-11-19). Explicit GHES launches Codex; a host
	/// whose policy leaves a profile out still refuses it in core, before any
	/// workspace or process effect.
	void test_ghes_policy_permits_codex_and_a_refusal_precedes_effects()
	{
		for (const auto profileId : { core::codex_app_server_profile_id, core::codex_jsonl_profile_id }) {
			auto test = harness{ };
			test.Host.observe(core::application_session_id{ 1U }, authority(core::git_host_id{ 2U }), binding(core::git_host_id{ 2U }));
			test.Host.dispatch(request(core::git_host_id{ 2U }, profileId));
			test.settle();
			expect(test.Projection.Refusals.empty() && test.Processes.Starts == 1U, "explicit GHES launches Codex");
			expect(test.Host.is_quiescent(), "the GHES Codex run finishes its owned work");
		}
		auto test = harness{ };
		test.Host.observe(
			core::application_session_id{ 1U },
			authority(core::git_host_id{ 3U }),
			binding(core::git_host_id{ 3U }));
		test.Host.dispatch(request(
			core::git_host_id{ 3U }, core::codex_jsonl_profile_id));
		expect(
			!test.Projection.Refusals.empty()
				&& test.Workspaces.Starts == 0U && test.Processes.Starts == 0U
				&& test.Sessions.AdmissionAttempts == 0U
				&& test.Host.statistics().CoreDecisions == 1U,
			"a host policy that forbids Codex is decided by core before any workspace or process effect");
	}

	void test_context_refusal_precedes_durable_admission()
	{
		auto test = harness{ };
		test.Host.observe(
			core::application_session_id{ 1U },
			authority(core::git_host_id{ 1U }),
			binding(core::git_host_id{ 1U }));
		auto invalid = request(
			core::git_host_id{ 1U }, core::external_terminal_profile_id);
		invalid.Context.IncludedNotes = { application::local_comment_id{ 99U } };
		test.Host.dispatch(std::move(invalid));
		expect(
			test.Sessions.AdmissionAttempts == 0U
				&& test.Workspaces.Starts == 0U && test.Processes.Starts == 0U
				&& test.EnvironmentReads == 0U
				&& test.Projection.Refusals.back() == "invalid_agent_context",
			"exact context refusal performs zero durable writes and zero downstream effects");
	}

	void test_durable_admission_refusal_precedes_every_downstream_effect()
	{
		auto test = harness{ };
		test.Sessions.AdmissionFailure
			= application::ledger_store_failure::quota_exceeded;
		test.Host.observe(
			core::application_session_id{ 1U },
			authority(core::git_host_id{ 1U }),
			binding(core::git_host_id{ 1U }));
		test.Host.dispatch(request(
			core::git_host_id{ 1U }, core::external_terminal_profile_id));
		expect(test.Projection.Refusals.empty() && test.Sessions.AdmissionAttempts == 1U,
			   "[[BPR-1211]] durable admission answers on the decision lane, never inside the dispatch");
		test.Decisions.drain();
		expect(
			test.Sessions.AdmissionAttempts == 1U
				&& test.Workspaces.Starts == 0U && test.Processes.Starts == 0U
				&& test.EnvironmentReads == 0U
				&& test.Projection.Refusals.back()
					== "agent_session_admission_quota_exceeded"
				&& test.Host.statistics().SessionAdmissionFailures == 1U,
			"typed durable admission refusal is visible before workspace, environment, executable, or process work");
	}

	void test_latest_retained_session_uses_every_core_classification_without_retargeting()
	{
		auto       test            = harness{ };
		const auto retainedBinding = binding(core::git_host_id{ 1U });
		test.Sessions.Latest       = core::agent_session{
			.Id      = core::agent_session_id{ 40U },
			.Profile = core::external_terminal_profile_id,
			.Binding = retainedBinding,
		};
		auto observations = std::array{
			retainedBinding,
			retainedBinding,
			retainedBinding,
			retainedBinding,
		};
		observations[1].HeadOid    = commit(9U);
		observations[2].RightEpoch = core::epoch_ordinal{ 9U };
		observations[3].Repository = core::repository_id{ 999U };
		const auto expected        = std::array{
			core::agent_session_staleness::current,
			core::agent_session_staleness::head_moved,
			core::agent_session_staleness::epoch_pair_changed,
			core::agent_session_staleness::different_review,
		};
		for (auto index = std::size_t{ 0U }; index < expected.size(); ++index) {
			test.Host.observe(
				core::application_session_id{ 1U },
				authority(core::git_host_id{ 1U }),
				observations[index]);
			test.Decisions.drain();
			const auto& projected = test.Projection.SessionCatalogs.back();
			expect(
				projected.LatestStatus.has_value()
					&& projected.LatestStatus->Staleness == expected[index]
					&& projected.Latest->Binding == retainedBinding,
				"catalog presentation classifies current state without changing stored binding");
		}
	}

	void test_valid_dispatch_materializes_before_process_and_cleans_after_terminal()
	{
		auto test             = harness{ };
		test.Workspaces.Guard = application::agent_workspace_lifetime_guard{ .Path = "/tmp/fixture-ownership.jsonl", .FileIdentity = { 1U, 2U, 0U, 3U } };
		test.Host.observe(
			core::application_session_id{ 1U },
			authority(core::git_host_id{ 1U }),
			binding(core::git_host_id{ 1U }));
		test.Host.dispatch(request(
			core::git_host_id{ 1U }, core::external_terminal_profile_id));
		test.settle();
		expect(
			test.Workspaces.Starts == 1U && test.Processes.Starts == 1U
				&& test.Workspaces.Cleanups == 1U
				&& test.Projection.Finished.size() == 1U
				&& test.Projection.Finished.front().Outcome
					== application::agent_run_outcome::success,
			"one permitted gesture has one materialization, launch, terminal, and cleanup");
		expect(
			test.Sessions.AdmissionAttempts == 1U
				&& test.Workspaces.LastRequest->Session.Id
					== core::agent_session_id{ 41U }
				&& test.Processes.LastRequest->Session
					== core::agent_session_id{ 41U },
			"the durable allocator identity is reused by every later effect");
		const auto& launch = *test.Processes.LastRequest;
		expect(launch.WorkspaceLifetimeGuard == test.Workspaces.Guard
				   && test.Workspaces.LastCleanup->LifetimeGuard == test.Workspaces.Guard,
			   "exact lifetime guard survives materialization, launch and cleanup unchanged");
		expect(
			launch.WorkingDirectory == owned_root() + "/exact-head"
				&& launch.Input.find("github.example/octo/review/pull/17")
					!= std::string::npos
				&& std::ranges::none_of(launch.Arguments, [](const std::string& aArgument) {
					   return aArgument.find("github.example") != std::string::npos;
				   })
				&& std::ranges::none_of(launch.Environment, [](const auto& aEntry) {
					   return aEntry.first == "GITHUB_TOKEN";
				   }),
			"working directory is assigned after materialization while context stays on stdin and secrets stay out");
	}

	void test_revision_movement_discards_result_and_still_cleans()
	{
		auto       test            = harness{ };
		const auto activeAuthority = authority(core::git_host_id{ 1U });
		test.Host.observe(
			core::application_session_id{ 1U },
			activeAuthority,
			binding(core::git_host_id{ 1U }));
		test.Host.dispatch(request(
			core::git_host_id{ 1U }, core::external_terminal_profile_id));
		test.Decisions.drain();
		test.Effects.drain();
		auto moved    = binding(core::git_host_id{ 1U });
		moved.HeadOid = commit(9U);
		test.Host.observe(core::application_session_id{ 1U }, activeAuthority, moved);
		test.settle();
		expect(
			test.Projection.Finished.size() == 1U
				&& test.Projection.Finished.front().Outcome
					== application::agent_run_outcome::stale_result
				&& test.Projection.Finished.front().Events.empty()
				&& test.Workspaces.Cleanups == 1U && test.Host.is_quiescent(),
			"revision movement clears the old answer but does not leak its owned workspace");
		expect(
			!test.Projection.SessionCatalogs.empty()
				&& test.Projection.SessionCatalogs.back().Latest->Id
					== core::agent_session_id{ 41U }
				&& test.Projection.SessionCatalogs.back().LatestStatus->Staleness
					== core::agent_session_staleness::head_moved,
			"latest retained metadata is presented as stale without retargeting its binding");
	}

	void test_superseded_dominates_mixed_cancellation_and_head_movement()
	{
		auto       test            = harness{ };
		const auto activeAuthority = authority(core::git_host_id{ 1U });
		test.Host.observe(
			core::application_session_id{ 1U },
			activeAuthority,
			binding(core::git_host_id{ 1U }));
		test.Workspaces.AfterMaterialization = [&test, activeAuthority] {
			test.Host.cancel();
			auto moved    = binding(core::git_host_id{ 1U });
			moved.HeadOid = commit(9U);
			test.Host.observe(
				core::application_session_id{ 1U },
				activeAuthority,
				moved);
		};
		test.Host.dispatch(request(
			core::git_host_id{ 1U }, core::external_terminal_profile_id));
		test.settle();
		expect(
			test.Projection.Finished.size() == 1U
				&& test.Projection.Finished.front().Outcome
					== application::agent_run_outcome::stale_result
				&& test.Workspaces.Cleanups == 1U && test.Host.is_quiescent(),
			"head movement dominates mixed cancellation so an old answer is always stale");
	}

	void test_prestart_workspace_failure_is_an_admitted_typed_terminal()
	{
		auto       test       = harness{ };
		const auto diagnostic = std::string{
			"fatal: could not materialize /tmp/bpr-agent-workspace from "
			"<redacted-url>\n"
		};
		test.Workspaces.MaterializationFailure = application::agent_workspace_error{
			application::agent_workspace_failure::unavailable,
			diagnostic,
			application::agent_workspace_unavailable_reason::connection_failed,
		};
		test.Host.observe(
			core::application_session_id{ 1U },
			authority(core::git_host_id{ 1U }),
			binding(core::git_host_id{ 1U }));
		test.Host.dispatch(request(
			core::git_host_id{ 1U }, core::external_terminal_profile_id));
		test.settle();
		expect(
			test.Projection.AdmittedIdentities.size() == 1U
				&& test.Projection.StartedIdentity == std::nullopt
				&& test.Projection.Finished.size() == 1U
				&& test.Projection.Finished.front().Outcome
					== application::agent_run_outcome::workspace_unavailable
				&& test.Projection.Finished.front().StandardError == diagnostic
				&& test.Processes.Starts == 0U && test.Host.is_quiescent(),
			"workspace failure retains identity and diagnostic through its typed terminal");
		// [[BPR-1738]]. The reason reaches the presentation with the
		// outcome, so it can say what happened instead of the outcome's name.
		expect(
			test.Projection.Finished.front().WorkspaceReason
				== std::optional{ application::agent_workspace_unavailable_reason::connection_failed },
			"workspace failure carries its reason through its typed terminal");
		// BPR-0348. `Starts == 0U` above already says no executable was reached,
		// and the terminal must say the same thing. It used to answer
		// `failed_to_start`, which sends whoever reads it to look at the agent
		// for a failure that happened in the cache several layers earlier.
		expect(
			test.Projection.Finished.front().Outcome
				!= application::agent_run_outcome::failed_to_start,
			"a workspace that could not be materialized is not a launch failure");
	}

	void test_projection_exceptions_never_escape_or_skip_cleanup()
	{
		{
			auto test                  = harness{ };
			test.Projection.ThrowOffer = true;
			test.Host.observe(
				core::application_session_id{ 1U },
				authority(core::git_host_id{ 1U }),
				binding(core::git_host_id{ 1U }));
		}
		{
			auto test                   = harness{ };
			test.Projection.ThrowRefuse = true;
			// Host 3's policy forbids Codex ([[BPR-2305]]: explicit GHES no
			// longer does).
			test.Host.observe(
				core::application_session_id{ 1U },
				authority(core::git_host_id{ 3U }),
				binding(core::git_host_id{ 3U }));
			test.Host.dispatch(request(
				core::git_host_id{ 3U }, core::codex_jsonl_profile_id));
			expect(
				test.Workspaces.Starts == 0U && test.Processes.Starts == 0U
					&& test.Host.is_quiescent(),
				"throwing refusal is contained before effects");
		}

		for (const auto phase : { 0, 1, 2, 3 }) {
			auto test                   = harness{ };
			test.Projection.ThrowAdmit  = phase == 0;
			test.Projection.ThrowStart  = phase == 1;
			test.Projection.ThrowStream = phase == 2;
			test.Projection.ThrowFinish = phase == 3;
			test.Host.observe(
				core::application_session_id{ 1U },
				authority(core::git_host_id{ 1U }),
				binding(core::git_host_id{ 1U }));
			test.Host.dispatch(request(
				core::git_host_id{ 1U }, core::external_terminal_profile_id));
			test.settle();
			expect(
				test.Workspaces.Cleanups == 1U && test.Host.is_quiescent(),
				"throwing admitted/start/stream/finish projection cannot skip exact cleanup");
		}
	}

	void test_cancel_and_shutdown_before_effect_create_no_workspace_or_process()
	{
		for (const auto shutdown : { false, true }) {
			auto test = harness{ };
			test.Host.observe(
				core::application_session_id{ 1U },
				authority(core::git_host_id{ 1U }),
				binding(core::git_host_id{ 1U }));
			test.Host.dispatch(request(
				core::git_host_id{ 1U }, core::external_terminal_profile_id));
			shutdown ? test.Host.shutdown() : test.Host.cancel();
			test.settle();
			expect(
				test.Processes.Starts == 0U && test.Workspaces.Cleanups == 0U
					&& test.Projection.Finished.size() == 1U
					&& test.Projection.Finished.front().Outcome
						== application::agent_run_outcome::cancelled
					&& test.Host.is_quiescent(),
				"pre-effect cancellation and shutdown create no child or workspace to leak");
		}
	}

	void test_cancellation_is_unlosable_at_each_prelaunch_boundary_and_recovers()
	{
		auto test = harness{ };
		test.Host.observe(
			core::application_session_id{ 1U },
			authority(core::git_host_id{ 1U }),
			binding(core::git_host_id{ 1U }));

		auto existing = request(
			core::git_host_id{ 1U }, core::external_terminal_profile_id);
		existing.ExistingCheckoutChosen = true;
		existing.ExistingCheckout       = application::checkout_observation{
			.Path        = "/tmp/reviewer-explicit-checkout",
			.Cleanliness = application::checkout_cleanliness::unknown,
		};
		test.Host.dispatch(existing);
		test.Host.cancel();
		test.settle();
		expect(
			test.Processes.Starts == 0U
				&& test.Projection.Finished.back().Outcome
					== application::agent_run_outcome::cancelled,
			"existing-checkout cancellation before its queued launch is retained");

		test.Workspaces.AfterMaterialization = [&test] {
			test.Host.cancel();
		};
		test.Host.dispatch(request(
			core::git_host_id{ 1U }, core::external_terminal_profile_id));
		test.settle();
		expect(
			test.Processes.Starts == 0U && test.Workspaces.Cleanups == 1U
				&& test.Projection.Finished.back().Outcome
					== application::agent_run_outcome::cancelled,
			"post-materialization cancellation cleans before process launch");

		test.Workspaces.AfterMaterialization = { };
		test.Host.dispatch(request(
			core::git_host_id{ 1U }, core::external_terminal_profile_id));
		test.settle();
		expect(
			test.Processes.Starts == 1U
				&& test.Projection.Finished.back().Outcome
					== application::agent_run_outcome::success,
			"a later invocation is not poisoned by an earlier cancellation");
	}

	void test_process_cancellation_uses_the_exact_invocation_token_and_recovers()
	{
		auto test = harness{ };
		test.Host.observe(
			core::application_session_id{ 1U },
			authority(core::git_host_id{ 1U }),
			binding(core::git_host_id{ 1U }));
		test.Processes.AfterStart = [&test] {
			test.Host.cancel();
		};
		test.Host.dispatch(request(
			core::git_host_id{ 1U }, core::external_terminal_profile_id));
		test.settle();
		expect(
			test.Processes.LastStopRequested
				&& test.Projection.Finished.back().Outcome
					== application::agent_run_outcome::cancelled
				&& test.Workspaces.Cleanups == 1U,
			"running process observes the stop token for its own invocation");

		test.Processes.AfterStart = { };
		test.Host.dispatch(request(
			core::git_host_id{ 1U }, core::external_terminal_profile_id));
		test.settle();
		expect(
			!test.Processes.LastStopRequested
				&& test.Projection.Finished.back().Outcome
					== application::agent_run_outcome::success,
			"process cancellation generation permits a later recovery run");
	}

	void test_projection_identity_and_queued_destruction_are_safe()
	{
		auto effects    = queued_executor{ };
		auto decisions  = queued_executor{ };
		auto workspaces = workspace_spy{ };
		auto processes  = process_spy{ };
		auto projection = projection_spy{ };
		auto sessions   = session_catalog_spy{ };
		{
			auto host = std::make_unique<application::agent_invocation_host>(
				core::built_in_agent_profiles(),
				std::vector{
					core::built_in_agent_policy(
						core::git_host_id{ 1U },
						core::built_in_agent_host_kind::github_com),
				},
				owned_root(),
				sessions,
				workspaces,
				processes,
				[](const std::string&) -> std::optional<std::string> {
					return std::nullopt;
				},
				effects,
				decisions,
				projection);
			host->observe(
				core::application_session_id{ 1U },
				authority(core::git_host_id{ 1U }),
				binding(core::git_host_id{ 1U }));
			host->dispatch(request(
				core::git_host_id{ 1U }, core::external_terminal_profile_id));
		}
		effects.drain();
		decisions.drain();
		expect(
			workspaces.Starts == 0U && processes.Starts == 0U
				&& projection.Finished.empty(),
			"queued callbacks weak-no-op after host destruction without touching dead ports");

		auto live = harness{ };
		live.Host.observe(
			core::application_session_id{ 1U },
			authority(core::git_host_id{ 1U }),
			binding(core::git_host_id{ 1U }));
		live.Host.dispatch(request(
			core::git_host_id{ 1U }, core::external_terminal_profile_id));
		live.settle();
		expect(
			live.Projection.StartedIdentity.has_value()
				&& live.Projection.StreamIdentities
					== std::vector{ *live.Projection.StartedIdentity }
				&& live.Projection.FinishIdentities
					== std::vector{ *live.Projection.StartedIdentity },
			"start, stream, and finish share one exact serialized invocation identity");
	}

	void test_destruction_cancels_running_work_before_ports_can_die()
	{
		auto effects    = threaded_effect_executor{ };
		auto decisions  = queued_executor{ };
		auto workspaces = workspace_spy{ };
		auto processes  = blocking_process_spy{ };
		auto projection = projection_spy{ };
		auto sessions   = session_catalog_spy{ };
		auto host       = std::make_unique<application::agent_invocation_host>(
			core::built_in_agent_profiles(),
			std::vector{
				core::built_in_agent_policy(
					core::git_host_id{ 1U },
					core::built_in_agent_host_kind::github_com),
			},
			owned_root(),
			sessions,
			workspaces,
			processes,
			[](const std::string&) -> std::optional<std::string> {
				return std::nullopt;
			},
			effects,
			decisions,
			projection);
		host->observe(
			core::application_session_id{ 1U },
			authority(core::git_host_id{ 1U }),
			binding(core::git_host_id{ 1U }));
		host->dispatch(request(
			core::git_host_id{ 1U }, core::external_terminal_profile_id));
		decisions.drain();
		processes.wait_started();
		host.reset();
		effects.join();
		decisions.drain();
		expect(
			workspaces.Starts == 1U && workspaces.Cleanups == 1U
				&& projection.Finished.empty(),
			"destruction waits for running callback exit and exact-cleans before ports die");
	}

	void test_reentrant_projection_destruction_never_waits_on_itself()
	{
		auto effects    = queued_executor{ };
		auto decisions  = queued_executor{ };
		auto workspaces = workspace_spy{ };
		auto processes  = process_spy{ };
		auto projection = projection_spy{ };
		auto sessions   = session_catalog_spy{ };
		auto host       = std::make_unique<application::agent_invocation_host>(
			core::built_in_agent_profiles(),
			std::vector{
				core::built_in_agent_policy(
					core::git_host_id{ 1U },
					core::built_in_agent_host_kind::github_com),
			},
			owned_root(),
			sessions,
			workspaces,
			processes,
			[](const std::string&) -> std::optional<std::string> {
				return std::nullopt;
			},
			effects,
			decisions,
			projection);
		projection.AfterFinish = [&host] {
			host.reset();
		};
		host->observe(
			core::application_session_id{ 1U },
			authority(core::git_host_id{ 1U }),
			binding(core::git_host_id{ 1U }));
		host->dispatch(request(
			core::git_host_id{ 1U }, core::external_terminal_profile_id));
		decisions.drain();
		effects.drain();
		decisions.drain();
		effects.drain();
		expect(
			!host && workspaces.Cleanups == 1U && effects.empty()
				&& projection.Finished.size() == 1U,
			"finish projection may destroy its host without self-wait or post-destroy effects");
	}

	/// The host under test with its spies, for the BPR-2534 courses.
	struct cleanup_refusal_fixture final
	{
		queued_executor                                     Effects;
		queued_executor                                     Decisions;
		workspace_spy                                       Workspaces;
		process_spy                                         Processes;
		projection_spy                                      Projection;
		session_catalog_spy                                 Sessions;
		std::unique_ptr<application::agent_invocation_host> Host;

		cleanup_refusal_fixture()
			: Host{ std::make_unique<application::agent_invocation_host>(
				  core::built_in_agent_profiles(),
				  std::vector{
					  core::built_in_agent_policy(
						  core::git_host_id{ 1U },
						  core::built_in_agent_host_kind::github_com),
				  },
				  owned_root(),
				  Sessions,
				  Workspaces,
				  Processes,
				  [](const std::string&) -> std::optional<std::string> {
					  return std::nullopt;
				  },
				  Effects,
				  Decisions,
				  Projection) }
		{
			Host->observe(
				core::application_session_id{ 1U },
				authority(core::git_host_id{ 1U }),
				binding(core::git_host_id{ 1U }));
		}

		/// Dispatches one turn and runs it to its cleanup.
		void run_turn()
		{
			Host->dispatch(request(
				core::git_host_id{ 1U }, core::external_terminal_profile_id));
			Decisions.drain();
			Effects.drain();
			Decisions.drain();
			Effects.drain();
		}
	};

	void test_cleanup_refusal_sets_aside_exact_authority_and_releases_host()
	{
		auto test                       = cleanup_refusal_fixture{ };
		test.Workspaces.FailNextCleanup = true;
		test.Host->dispatch(request(
			core::git_host_id{ 1U }, core::external_terminal_profile_id));
		test.Decisions.drain();
		test.Host->retry_cleanup();
		test.Host->retry_cleanup();
		test.Effects.drain();
		test.Decisions.drain();
		test.Effects.drain();
		expect(
			test.Host->statistics().WorkspaceCleanupFailures == 1U
				&& test.Workspaces.CleanupAttempts.size() == 1U,
			"pre-terminal retry requests cannot clean while the process phase is pending");
		// [[BPR-2534]]. The refusal no longer holds the host until shutdown.
		expect(
			test.Host->is_quiescent()
				&& test.Host->statistics().WorkspacesSetAside == 1U
				&& test.Host->statistics().WorkspaceCleanups == 0U,
			"a refused cleanup sets the workspace aside and releases the host");
		const auto authorityCapability = test.Workspaces.CleanupAttempts.front();
		test.Host->retry_cleanup();
		test.Host->retry_cleanup();
		expect(
			test.Workspaces.CleanupAttempts.size() == 1U,
			"multiple retry requests enqueue no concurrent cleanup effect");
		test.Effects.drain();
		expect(
			test.Host->is_quiescent() && test.Workspaces.CleanupAttempts.size() == 2U
				&& test.Workspaces.CleanupAttempts.back() == authorityCapability
				&& test.Host->statistics().WorkspaceCleanups == 1U
				&& test.Host->statistics().WorkspacesSetAside == 0U,
			"one actor-confined retry exact-cleans with the retained capability");
	}

	/// [[BPR-2534]]. A turn after a refused cleanup runs, and its own end is
	/// the later point the set-aside workspace is retried at.
	void test_a_turn_after_a_refused_cleanup_runs_and_retries_it()
	{
		auto test                       = cleanup_refusal_fixture{ };
		test.Workspaces.FailNextCleanup = true;
		test.run_turn();
		const auto refused = test.Workspaces.CleanupAttempts;
		expect(
			refused.size() == 1U && test.Host->is_quiescent()
				&& test.Host->statistics().WorkspacesSetAside == 1U
				&& test.Host->statistics().ProcessStarts == 1U,
			"the first turn's cleanup is refused and its workspace set aside");
		test.run_turn();
		const auto statistics = test.Host->statistics();
		expect(
			statistics.ProcessStarts == 2U && statistics.WorkspaceStarts == 2U
				&& test.Projection.Finished.size() == 2U,
			"the next agent request runs after a refused cleanup");
		expect(
			test.Workspaces.CleanupAttempts.size() == 3U
				&& test.Workspaces.CleanupAttempts.back() == refused.front()
				&& statistics.WorkspaceCleanups == 2U
				&& statistics.WorkspaceCleanupFailures == 1U
				&& statistics.WorkspacesSetAside == 0U
				&& test.Host->is_quiescent(),
			"the next turn's end retries the set-aside workspace with its exact capability");
	}

	/// [[BPR-2534]]. Shutdown remains the last retry, and waits for it.
	void test_shutdown_waits_for_a_set_aside_workspace()
	{
		auto test                       = cleanup_refusal_fixture{ };
		test.Workspaces.FailNextCleanup = true;
		test.run_turn();
		expect(
			test.Host->is_quiescent()
				&& test.Host->statistics().WorkspacesSetAside == 1U,
			"before shutdown a set-aside workspace keeps no turn out");
		test.Host->shutdown();
		test.Decisions.drain();
		test.Effects.drain();
		expect(
			!test.Host->is_quiescent()
				&& test.Workspaces.CleanupAttempts.size() == 1U,
			"once shut down the host is not quiescent until the set-aside workspace is removed");
		test.Host->retry_cleanup();
		test.Effects.drain();
		test.Decisions.drain();
		expect(
			test.Host->is_quiescent()
				&& test.Workspaces.CleanupAttempts.size() == 2U
				&& test.Host->statistics().WorkspaceCleanups == 1U
				&& test.Host->statistics().WorkspacesSetAside == 0U,
			"the shutdown retry removes the set-aside workspace");
	}

	[[nodiscard]] auto snapshot_files()
		-> std::vector<core::agent_finding_snapshot_file>
	{
		return { {
			.Path           = "src/canary.cpp",
			.Comparison     = opaque<core::file_comparison_digest>(5U),
			.LeftLineCount  = 40U,
			.RightLineCount = 40U,
		} };
	}

	[[nodiscard]] auto returned_finding(std::string aPath) -> core::agent_finding
	{
		return {
			.Provider        = core::agent_profile_id{ 1U },
			.Severity        = core::defect_severity::major,
			.Confidence      = core::agent_finding_confidence::high,
			.Category        = core::defect_category::correctness,
			.Path            = std::move(aPath),
			.Lines           = { .Begin = 10U, .End = 12U },
			.Anchor          = { .Line = core::source_line_ref{
									 .Comparison
									 = opaque<core::file_comparison_digest>(5U),
									 .Side = core::diff_side::right,
									 .Line = 11U,
								 } },
			.Claim           = "the retry loop never terminates",
			.Evidence        = "while (true) with no bound",
			.Consequence     = "the worker hangs",
			.RequiredContext = "the caller's timeout",
			.AnalyzedBaseOid = commit(1U),
			.AnalyzedHeadOid = commit(2U),
			.AnalyzedCommits = { commit(2U) },
		};
	}

	[[nodiscard]] auto finding_request(
		const core::git_host_id                 aHost,
		const std::vector<core::agent_finding>& aFindings)
		-> application::agent_invocation_request
	{
		auto built        = request(aHost, core::external_terminal_profile_id);
		built.FrozenFiles = snapshot_files();
		static_cast<void>(aFindings);
		return built;
	}

	[[nodiscard]] auto payload_of(const std::vector<core::agent_finding>& aFindings)
		-> application::agent_finding_payload
	{
		return {
			.Session  = core::agent_session_id{ 41U },
			.Findings = aFindings,
		};
	}

	void expect_binding_field_for_field(
		const core::agent_revision_binding& aDelivered,
		const core::agent_revision_binding& aExpected)
	{
		expect(
			aDelivered.Host == aExpected.Host
				&& aDelivered.Repository == aExpected.Repository
				&& aDelivered.PullRequest == aExpected.PullRequest
				&& aDelivered.BaseOid == aExpected.BaseOid
				&& aDelivered.HeadOid == aExpected.HeadOid
				&& aDelivered.LeftEpoch == aExpected.LeftEpoch
				&& aDelivered.RightEpoch == aExpected.RightEpoch,
			"the delivered binding is the session's own, field for field");
	}

	void test_findings_reenter_once_with_the_sessions_own_binding()
	{
		auto test              = harness{ };
		test.Processes.Payload = payload_of({ returned_finding("src/canary.cpp") });
		test.Host.observe(
			core::application_session_id{ 1U },
			authority(core::git_host_id{ 1U }),
			binding(core::git_host_id{ 1U }));
		test.Host.dispatch(
			finding_request(core::git_host_id{ 1U }, { }));
		test.settle();
		expect(
			test.Projection.Deliveries.size() == 1U
				&& test.Projection.DeliveryIdentities.size() == 1U
				&& test.Projection.DeliveryIdentities.front().Session.Id
					== core::agent_session_id{ 41U },
			"one run's payload re-enters exactly once, on the completion lane");
		const auto& delivered = test.Projection.Deliveries.front();
		expect(
			delivered.Session == core::agent_session_id{ 41U }
				&& delivered.Staleness == core::agent_session_staleness::current,
			"the delivery names its own session and reports it current");
		expect_binding_field_for_field(
			delivered.Binding, binding(core::git_host_id{ 1U }));
		expect(
			delivered.Findings.size() == 1U
				&& delivered.Findings.front().Verdict.State
					== core::agent_finding_anchor_state::anchored
				&& delivered.Findings.front().Verdict.Refusal
					== core::agent_finding_refusal::none
				&& delivered.Findings.front().Finding
					== returned_finding("src/canary.cpp"),
			"a finding the frozen snapshot contains arrives anchored and intact");
		expect(
			test.Projection.Finished.size() == 1U
				&& !test.Projection.Finished.front().Findings.has_value(),
			"no undecoded payload reaches a presentation beside the verdicts");
	}

	void test_an_invalid_anchor_reenters_unanchored_rather_than_dropped()
	{
		auto test              = harness{ };
		test.Processes.Payload = payload_of({
			returned_finding("src/canary.cpp"),
			returned_finding("src/nobody-named-this.cpp"),
		});
		test.Host.observe(
			core::application_session_id{ 1U },
			authority(core::git_host_id{ 1U }),
			binding(core::git_host_id{ 1U }));
		test.Host.dispatch(finding_request(core::git_host_id{ 1U }, { }));
		test.settle();
		expect(
			test.Projection.Deliveries.size() == 1U
				&& test.Projection.Deliveries.front().Findings.size() == 2U,
			"a finding the snapshot cannot place is delivered, not discarded");
		const auto& refused = test.Projection.Deliveries.front().Findings.back();
		expect(
			refused.Verdict.State == core::agent_finding_anchor_state::unanchored
				&& refused.Verdict.Refusal
					== core::agent_finding_refusal::unknown_path
				&& refused.Finding.Path == "src/nobody-named-this.cpp"
				&& refused.Verdict.AnalyzedBaseOid == commit(1U)
				&& refused.Verdict.AnalyzedHeadOid == commit(2U),
			"the verdict names the refusal and keeps the finding's own revisions");
		expect(
			test.Projection.Deliveries.front().Findings.front().Verdict.State
				== core::agent_finding_anchor_state::anchored,
			"one refused anchor does not refuse the finding beside it");
	}

	/// \brief The continued session one turn is dispatched under.
	///
	/// \details Bound to the revision the reviewer kept, which is the same
	/// revision `request` names, because the host refuses a turn whose two
	/// answers about one revision differ.
	[[nodiscard]] auto continued_request(const core::git_host_id aHost)
		-> application::agent_invocation_request
	{
		auto built             = finding_request(aHost, { });
		built.ContinuedSession = core::agent_session{
			.Id      = core::agent_session_id{ 41U },
			.Profile = core::external_terminal_profile_id,
			.Binding = binding(aHost),
		};
		return built;
	}

	void test_a_continued_turn_survives_the_binding_moving_under_it()
	{
		auto       test            = harness{ };
		const auto activeAuthority = authority(core::git_host_id{ 1U });
		test.Processes.Payload     = payload_of({ returned_finding("src/canary.cpp") });
		test.Host.observe(
			core::application_session_id{ 1U },
			activeAuthority,
			binding(core::git_host_id{ 1U }));
		// The revision under review moves while the turn is running, which is
		// what an epoch acceptance arriving behind a refresh does. The process
		// spy re-reads its stop token after this, so a superseded turn comes
		// back cancelled and a surviving one comes back with its answer.
		test.Processes.AfterStart = [&test, activeAuthority] {
			auto moved    = binding(core::git_host_id{ 1U });
			moved.HeadOid = commit(9U);
			test.Host.observe(
				core::application_session_id{ 1U }, activeAuthority, moved);
		};
		test.Host.dispatch(continued_request(core::git_host_id{ 1U }));
		test.settle();
		expect(
			test.Processes.Starts == 1U && !test.Processes.LastStopRequested
				&& test.Processes.Cancels == 0U,
			"a binding change does not stop a turn asked about the older revision");
		expect(
			test.Projection.Finished.size() == 1U
				&& test.Projection.Finished.front().Outcome
					== application::agent_run_outcome::success
				&& !test.Projection.Finished.front().Events.empty(),
			"the continued turn completes and keeps the answer it produced");
		expect(
			test.Sessions.AdmissionAttempts == 0U
				&& test.Workspaces.Cleanups == 1U && test.Host.is_quiescent(),
			"continuing admits no session and still cleans the workspace it owned");
		expect(
			test.Projection.Deliveries.size() == 1U
				&& test.Projection.Deliveries.front().Staleness
					== core::agent_session_staleness::head_moved
				&& test.Projection.Deliveries.front().Findings.size() == 1U
				&& test.Projection.Deliveries.front().Findings.front().Verdict.State
					== core::agent_finding_anchor_state::anchored,
			"the delivery still states how far the review moved and anchors against the frozen snapshot");
		expect_binding_field_for_field(
			test.Projection.Deliveries.front().Binding,
			binding(core::git_host_id{ 1U }));
	}

	void test_a_fresh_turn_under_the_same_binding_change_is_superseded()
	{
		auto       test            = harness{ };
		const auto activeAuthority = authority(core::git_host_id{ 1U });
		test.Processes.Payload     = payload_of({ returned_finding("src/canary.cpp") });
		test.Host.observe(
			core::application_session_id{ 1U },
			activeAuthority,
			binding(core::git_host_id{ 1U }));
		test.Processes.AfterStart = [&test, activeAuthority] {
			auto moved    = binding(core::git_host_id{ 1U });
			moved.HeadOid = commit(9U);
			test.Host.observe(
				core::application_session_id{ 1U }, activeAuthority, moved);
		};
		// The same movement, under a turn asked about the revision that moved.
		// Nothing here is continued, so the guard does not apply and this is
		// the behaviour every fresh turn has always had.
		test.Host.dispatch(finding_request(core::git_host_id{ 1U }, { }));
		test.settle();
		expect(
			test.Processes.LastStopRequested && test.Processes.Cancels == 1U,
			"a fresh turn is stopped when the revision it was asked about moves");
		expect(
			test.Projection.Finished.size() == 1U
				&& test.Projection.Finished.front().Outcome
					== application::agent_run_outcome::stale_result
				&& test.Projection.Finished.front().Events.empty()
				&& test.Workspaces.Cleanups == 1U && test.Host.is_quiescent(),
			"the superseded fresh turn reports stale and leaks no workspace");
	}

	void test_a_payload_after_an_accepted_head_move_arrives_stale()
	{
		auto       test            = harness{ };
		const auto activeAuthority = authority(core::git_host_id{ 1U });
		test.Processes.Payload     = payload_of({ returned_finding("src/canary.cpp") });
		test.Host.observe(
			core::application_session_id{ 1U },
			activeAuthority,
			binding(core::git_host_id{ 1U }));
		test.Host.dispatch(finding_request(core::git_host_id{ 1U }, { }));
		test.Decisions.drain();
		test.Effects.drain();
		auto moved    = binding(core::git_host_id{ 1U });
		moved.HeadOid = commit(9U);
		test.Host.observe(core::application_session_id{ 1U }, activeAuthority, moved);
		test.settle();
		expect(
			test.Projection.Finished.size() == 1U
				&& test.Projection.Finished.front().Outcome
					== application::agent_run_outcome::stale_result,
			"the terminal still reports the accepted head move as stale");
		expect(
			test.Projection.Deliveries.size() == 1U
				&& test.Projection.Deliveries.front().Staleness
					== core::agent_session_staleness::head_moved,
			"the payload survives supersession and arrives stale by name");
		const auto& delivered = test.Projection.Deliveries.front();
		expect_binding_field_for_field(
			delivered.Binding, binding(core::git_host_id{ 1U }));
		expect(
			delivered.Binding.HeadOid == commit(2U)
				&& delivered.Binding.HeadOid != moved.HeadOid,
			"the delivery keeps the head the run started with, not the new one");
		expect(
			delivered.Findings.size() == 1U
				&& delivered.Findings.front().Finding.AnalyzedBaseOid == commit(1U)
				&& delivered.Findings.front().Finding.AnalyzedHeadOid == commit(2U)
				&& delivered.Findings.front().Verdict.AnalyzedHeadOid == commit(2U),
			"the analyzed revisions survive the move intact");
	}

	/// [[BPR-1211]]. The session identity is allocated off the decision lane.
	/// While it is, no second turn starts; an answer for a review this host
	/// has left starts nothing.
	void test_session_admission_answers_later_and_admits_one_turn()
	{
		auto test = harness{ };
		test.Host.observe(core::application_session_id{ 1U }, authority(core::git_host_id{ 1U }), binding(core::git_host_id{ 1U }));
		test.Decisions.drain();
		test.Host.dispatch(request(core::git_host_id{ 1U }, core::external_terminal_profile_id));
		test.Host.dispatch(request(core::git_host_id{ 1U }, core::external_terminal_profile_id));
		expect(test.Sessions.AdmissionAttempts == 1U && test.Projection.Refusals == std::vector<std::string>{ "agent_invocation_already_running" }
				   && !test.Host.is_quiescent() && test.Workspaces.Starts == 0U,
			   "a second turn is refused while the first one's identity is allocated");
		test.settle();
		expect(test.Processes.Starts == 1U && test.Host.is_quiescent(), "the admitted turn then runs once");

		auto stale = harness{ };
		stale.Host.observe(core::application_session_id{ 1U }, authority(core::git_host_id{ 1U }), binding(core::git_host_id{ 1U }));
		stale.Decisions.drain();
		stale.Host.dispatch(request(core::git_host_id{ 1U }, core::external_terminal_profile_id));
		auto moved    = binding(core::git_host_id{ 1U });
		moved.HeadOid = commit(9U);
		stale.Host.observe(core::application_session_id{ 1U }, authority(core::git_host_id{ 1U }), moved);
		stale.settle();
		expect(stale.Sessions.AdmissionAttempts == 1U && stale.Workspaces.Starts == 0U && stale.Processes.Starts == 0U
				   && !stale.Projection.Refusals.empty() && stale.Projection.Refusals.back() == "stale_or_mismatched_agent_context"
				   && stale.Host.is_quiescent(),
			   "an identity answered after the binding moved starts nothing and is refused by name");
	}

	void test_a_promoted_finding_reaches_only_the_note_authority()
	{
		auto       store    = ledger_store_spy{ };
		const auto finding  = returned_finding("src/canary.cpp");
		const auto snapshot = core::agent_finding_snapshot{
			.Binding = binding(core::git_host_id{ 1U }),
			.Files   = snapshot_files(),
		};
		const auto verdict = core::validate_agent_finding(finding, snapshot);
		expect(
			verdict.State == core::agent_finding_anchor_state::anchored,
			"the promoted finding is one the frozen snapshot anchors");
		const auto stored = application::store_promoted_finding(
			store,
			application::local_comment_id{ 7U },
			application::local_comment_attachment{
				.File       = opaque<core::file_identity>(4U),
				.Comparison = opaque<core::file_comparison_digest>(5U),
			},
			core::agent_finding_promotion_request{
				.Finding = finding,
				.Verdict = verdict,
				.Choice  = core::agent_finding_promotion_choice::private_note,
			});
		expect(
			stored.has_value() && stored->Id == application::local_comment_id{ 7U }
				&& stored->Revision == application::local_comment_revision{ 1U }
				&& stored->Body == finding.Claim,
			"a promoted note carries the claim verbatim into the durable record");
		expect(
			store.Touched.size() == 1U && store.Touched.front() == "store_local_comment"
				&& store.Notes.size() == 1U,
			"agent output reaches store_local_comment and no other durable authority");

		// [[BPR-2187]]. Promotion names no identity: the store chooses the
		// next free one, not a window's snapshot.
		const auto unnamed = application::store_promoted_finding(
			store,
			application::local_comment_id{ },
			std::nullopt,
			core::agent_finding_promotion_request{
				.Finding = finding,
				.Verdict = verdict,
				.Choice  = core::agent_finding_promotion_choice::private_note,
			});
		expect(
			unnamed.has_value() && unnamed->Id == application::local_comment_id{ 8U }
				&& store.Notes.size() == 2U,
			"an unnamed promoted note takes the store's next identity");

		auto       elsewhere = ledger_store_spy{ };
		const auto refused   = application::store_promoted_finding(
			elsewhere,
			application::local_comment_id{ 8U },
			std::nullopt,
			core::agent_finding_promotion_request{
				.Finding = finding,
				.Verdict = verdict,
				.Choice  = core::agent_finding_promotion_choice::defect,
			});
		expect(
			!refused.has_value() && refused.error().WrongArtifact
				&& elsewhere.Touched.empty(),
			"a promotion into another artifact writes nothing through this path");

		auto       unanchored = ledger_store_spy{ };
		const auto missing    = returned_finding("src/nobody-named-this.cpp");
		const auto refusal    = application::store_promoted_finding(
			unanchored,
			application::local_comment_id{ 9U },
			std::nullopt,
			core::agent_finding_promotion_request{
				.Finding = missing,
				.Verdict = core::validate_agent_finding(missing, snapshot),
				.Choice  = core::agent_finding_promotion_choice::private_note,
			});
		expect(
			!refusal.has_value()
				&& refusal.error().Refusal
					== core::agent_finding_promotion_refusal::unanchored
				&& unanchored.Touched.empty(),
			"an unanchored finding is refused before the store is touched");
	}

} // namespace

namespace {
	/// [[BPR-1752]], RFC-BPR-0092. The brief names the workspace that
	/// was actually made: borrowed history, the private copy or a snapshot.
	void test_the_brief_names_the_workspace_that_was_made()
	{
		const auto kinds = std::array{
			std::tuple{ false, false, std::string_view{ "brief.workspace\tprivate_copy\n" } },
			std::tuple{ true, false, std::string_view{ "brief.workspace\tlinked_clone_history\n" } },
			std::tuple{ true, true, std::string_view{ "brief.workspace\tprivate_snapshot\n" } },
		};
		for (const auto& [borrows, shallow, expected] : kinds) {
			auto test                      = harness{ };
			test.Workspaces.BorrowsHistory = borrows;
			test.Workspaces.Shallow        = shallow;
			const auto hostId              = core::git_host_id{ 1U };
			test.Host.observe(core::application_session_id{ 1U }, authority(hostId), binding(hostId));
			auto asked          = request(hostId, core::external_terminal_profile_id);
			asked.Context.Brief = core::bound_review_brief({ .Title = "Bound the retry" });
			test.Host.dispatch(std::move(asked));
			test.settle();
			expect(test.Processes.LastRequest && test.Processes.LastRequest->Input.find(expected) != std::string::npos
					   && test.Processes.LastRequest->Input.find("brief.title\tBound the retry\n") != std::string::npos,
				   "the launched brief names the workspace that was made");
		}
	}

	/// [[BPR-1935]]. A read-only tour run whose prompt is past the typed
	/// message's 16 KiB reaches the agent with the prompt exactly once; one
	/// past the tour prompt's bound is refused as too large before any
	/// effect; a tour prompt on another launch is refused by name.
	/// RFC-BPR-0121 ([[BPR-2084]]) AC01, AC03. A run counts once when it
	/// starts and once when it ends, in the row its launch path names, and
	/// each finding card its answer offers is offered once, in AI review's.
	void test_a_run_is_counted_for_insights_where_it_ran()
	{
		class recorder final : public application::insights_observer
		{
		public:
			void record(core::insights_event) noexcept override { }
			void select(core::insights_scope) noexcept override { }
			void record_agent(core::insights_agent_event aEvent) noexcept override
			{
				std::scoped_lock lock{ Mutex };
				Events.push_back(std::move(aEvent));
			}
			std::mutex                              Mutex;
			std::vector<core::insights_agent_event> Events;
		};
		auto test    = harness{ };
		auto counted = std::make_shared<recorder>();
		test.Host.set_insights_observer(counted);
		test.Processes.AssistantItems = { "Two findings.\n\n```bpr-findings\n{\"findings\": [{\"path\": \"src/canary.cpp\", \"startLine\": 11, \"claim\": \"The loop never ends.\"}, "
										  "{\"path\": \"src/canary.cpp\", \"startLine\": 12, \"claim\": \"The bound is unused.\"}]}\n```\n" };
		test.Host.observe(core::application_session_id{ 1U }, authority(core::git_host_id{ 1U }), binding(core::git_host_id{ 1U }));
		test.Host.dispatch(request(core::git_host_id{ 1U }, core::external_terminal_profile_id));
		test.settle();
		std::scoped_lock lock{ counted->Mutex };
		const auto       count = [&](const core::insights_agent_event_kind aKind, const core::insights_agent_feature aFeature) {
			return std::ranges::count_if(counted->Events, [&](const core::insights_agent_event& aEvent) { return aEvent.Kind == aKind && aEvent.Feature == aFeature; });
		};
		using kind    = core::insights_agent_event_kind;
		using feature = core::insights_agent_feature;
		expect(count(kind::started, feature::agent_tab) == 1 && count(kind::ended, feature::agent_tab) == 1, "an Agent tab run is counted once started and once ended");
		const auto ended = std::ranges::find(counted->Events, kind::ended, &core::insights_agent_event::Kind);
		expect(ended != counted->Events.end() && ended->Ending == core::insights_agent_ending::answered && !ended->Cost, "it answered, and its agent reported no cost");
		expect(count(kind::offered, feature::ai_review) == 2, "each finding card the answer offers is counted once in AI review");
		const auto offered = std::ranges::find(counted->Events, kind::offered, &core::insights_agent_event::Kind);
		expect(offered != counted->Events.end() && offered->Identity.ends_with("/0") && counted->Events.size() == 4U, "by the identity its kept disposition is remembered under; nothing else is counted");
	}

	void test_a_tour_prompt_past_the_chat_bound_reaches_the_agent_once()
	{
		const auto hostId = core::git_host_id{ 1U };
		const auto prompt = "TOUR_PROMPT_CANARY " + std::string(core::maximum_chat_message_bytes * 3U, 'p');
		{
			auto test = harness{ };
			test.Host.observe(core::application_session_id{ 1U }, authority(hostId), binding(hostId));
			auto asked               = request(hostId, core::codex_jsonl_profile_id);
			asked.ReadOnlyTools      = true;
			asked.Context.TourPrompt = prompt;
			test.Host.dispatch(std::move(asked));
			test.settle();
			auto count = std::size_t{ 0U };
			if (test.Processes.LastRequest) {
				const auto& input = test.Processes.LastRequest->Input;
				for (auto at = input.find("TOUR_PROMPT_CANARY"); at != std::string::npos; at = input.find("TOUR_PROMPT_CANARY", at + 1U)) {
					++count;
				}
			}
			expect(test.Projection.Refusals.empty() && test.Processes.Starts == 1U && count == 1U && test.Processes.LastRequest->ReadOnlyTools && !test.Projection.Finished.empty()
					   && test.Projection.Finished.back().Outcome == application::agent_run_outcome::success,
				   "AC1 a tour prompt three times the typed bound reaches the agent once, and its answer comes back");
		}
		const auto refused = [&](const bool aReadOnly, std::string aPrompt, const std::string_view aName) {
			auto test = harness{ };
			test.Host.observe(core::application_session_id{ 1U }, authority(hostId), binding(hostId));
			auto asked               = request(hostId, core::codex_jsonl_profile_id);
			asked.ReadOnlyTools      = aReadOnly;
			asked.Context.TourPrompt = std::move(aPrompt);
			test.Host.dispatch(std::move(asked));
			test.settle();
			return !test.Projection.Refusals.empty() && test.Projection.Refusals.back() == aName && test.Processes.Starts == 0U && test.Workspaces.Starts == 0U && test.Sessions.AdmissionAttempts == 0U;
		};
		expect(refused(true, std::string(core::maximum_tour_prompt_bytes + 1U, 'p'), "agent_context_too_large"), "AC2 AC6 one past the bound is refused as too large, before any effect");
		expect(refused(false, prompt, "tour_prompt_outside_tour_run"), "AC5 a tour prompt on a launch that is not a read-only tour run is refused by name");
		expect(refused(true, { }, "tour_prompt_missing"), "a read-only tour run without its prompt is refused by name");
	}

	/// [[BPR-1753]], owner decision 2026-10-23 ("I guess we can keep a
	/// timeout as an option, but i wouldnt want it on by default for my
	/// work"). A run is given no time limit unless the request names one.
	void test_a_run_has_no_time_limit_unless_one_is_set()
	{
		for (const auto limit : { std::optional<int>{ }, std::optional<int>{ 600'000 } }) {
			auto       test   = harness{ };
			const auto hostId = core::git_host_id{ 1U };
			test.Host.observe(core::application_session_id{ 1U }, authority(hostId), binding(hostId));
			auto asked                 = request(hostId, core::external_terminal_profile_id);
			asked.RunLimitMilliseconds = limit;
			test.Host.dispatch(std::move(asked));
			test.settle();
			expect(test.Processes.Starts == 1U && test.Processes.LastTimeout == limit.value_or(application::agent_run_without_limit),
				   limit ? "a limit the reviewer set is the launcher's" : "with none set the launcher waits as long as it can: no limit");
		}
	}

	/// [[BPR-1751]], RFC-BPR-0092 Check it works. The workspace probe
	/// makes the workspace an Ask would make, admits no session, starts no
	/// process, answers on the decision lane and holds quiescence until it
	/// does; a failure comes back with its reason. [[BPR-2345]]: the
	/// workspace is kept as the pull request's, and removed only when the
	/// store will not keep it.
	void test_workspace_probe_makes_and_removes_a_workspace_without_a_session()
	{
		auto       test              = harness{ };
		const auto hostId            = core::git_host_id{ 1U };
		test.NativeSessions.FailKeep = true;
		auto answer                  = std::optional<std::expected<application::prepared_workspace, application::agent_workspace_error>>{ };
		test.Host.probe_workspace(core::application_session_id{ 1U }, authority(hostId), binding(hostId), std::filesystem::path{ "/tmp/reviewer-clone" }, true,
								  [&answer](auto aProbed) { answer = std::move(aProbed); });
		expect(!test.Host.is_quiescent() && !answer, "a posted probe holds quiescence");
		test.Effects.drain();
		expect(!answer, "the probe answers on the decision lane, not the effect lane");
		test.Decisions.drain();
		expect(answer && answer->has_value() && test.Workspaces.Starts == 1U && test.Workspaces.Cleanups == 1U && test.Processes.Starts == 0U && test.Host.is_quiescent(),
			   "the probe makes the workspace, removes it and runs nothing");
		expect(test.Workspaces.LastRequest && test.Workspaces.LastRequest->HistoryClone == std::filesystem::path{ "/tmp/reviewer-clone" }
				   && test.Workspaces.LastRequest->Session.Id.value() >= (std::uint64_t{ 1U } << 63U) && test.Workspaces.LastRequest->ParentDirectory == test.Workspaces.LastCleanup->ParentDirectory
				   && test.Workspaces.LastRequest->HistoryCloneManaged && test.Workspaces.LastRequest->RetainForSession,
			   "it carries the linked clone, whether it is the managed one, a reserved session identity, and asks for a retained workspace as a turn does");
		expect(test.Projection.Finished.empty(), "no session finishes: none was admitted");
		auto cancellation = std::stop_source{ };
		answer.reset();
		test.Host.probe_workspace(core::application_session_id{ 1U }, authority(hostId), binding(hostId), std::nullopt, false, [&answer](auto aProbed) { answer = std::move(aProbed); }, cancellation.get_token());
		cancellation.request_stop();
		test.settle();
		expect(answer && !answer->has_value() && answer->error().Code == application::agent_workspace_failure::cancelled && test.Workspaces.Cleanups == 1U && test.Host.is_quiescent(), "Stop reaches a pending workspace probe's own token and settles it without leaking a workspace");

		test.Workspaces.MaterializationFailure = application::agent_workspace_error{ application::agent_workspace_failure::unavailable, "no head",
																					 application::agent_workspace_unavailable_reason::download_failed };
		answer.reset();
		test.Host.probe_workspace(core::application_session_id{ 1U }, authority(hostId), binding(hostId), std::nullopt, false, [&answer](auto aProbed) { answer = std::move(aProbed); });
		test.settle();
		expect(answer && !answer->has_value() && answer->error().Reason == application::agent_workspace_unavailable_reason::download_failed && test.Workspaces.Cleanups == 1U
				   && test.Host.is_quiescent(),
			   "a workspace that cannot be made answers with its reason and leaves nothing to clean");
	}

	/// [[BPR-2541]]. Product race found under the hostile profile's jitter: a
	/// run retired while a probe (here a workspace check; in the side chat,
	/// the history read its finished round asked for) still held the host,
	/// so the retirement found it busy and was never told again. A round
	/// waiting on it never started. The probe's answer tells it now.
	void test_a_retirement_held_by_a_probe_is_told_when_the_probe_answers()
	{
		auto       test    = harness{ };
		const auto hostId  = core::git_host_id{ 1U };
		auto       retired = 0U;
		test.Host.set_retired_observer([&retired] { ++retired; });
		test.Host.observe(core::application_session_id{ 1U }, authority(hostId), binding(hostId));
		test.Host.dispatch(request(hostId, core::external_terminal_profile_id));
		// Run the turn task by task up to its retirement, whose announcement
		// is then waiting on the decision lane.
		while (!test.Host.is_quiescent()) {
			expect(test.Effects.run_one() || test.Decisions.run_one(), "the turn runs to its retirement");
		}
		expect(retired == 0U && test.Projection.Finished.size() == 1U, "the turn retired and its announcement is still to come");
		auto answer = std::optional<std::expected<application::prepared_workspace, application::agent_workspace_error>>{ };
		test.Host.probe_workspace(core::application_session_id{ 1U }, authority(hostId), binding(hostId), std::nullopt, false, [&answer](auto aProbed) { answer = std::move(aProbed); });
		test.Decisions.drain();
		expect(retired == 0U && !test.Host.is_quiescent(), "the announcement finds the probe holding the host and tells nobody yet");
		test.settle();
		expect(answer.has_value() && test.Host.is_quiescent(), "the probe answers and the host is quiescent");
		expect(retired == 1U, "the probe's answer tells the retirement it held back, once");
		test.Host.probe_workspace(core::application_session_id{ 1U }, authority(hostId), binding(hostId), std::nullopt, false, [](auto) { });
		test.settle();
		expect(retired == 1U, "a probe with no retirement held back tells nothing");
	}
}

namespace {
	/// [[BPR-2261]]. An Agent tab turn on a native session, as the tab asks.
	[[nodiscard]] auto agent_tab_turn() -> application::agent_invocation_request
	{
		auto input                = request(core::git_host_id{ 1U }, core::claude_stream_json_profile_id);
		input.NativeAgentIdentity = "incarnation";
		input.NativeScope         = "agent-tab";
		return input;
	}

	/// Owner, 2026-11-24: "There doesn't appear to be an option anywhere to
	/// continue like it suggests". A native conversation pinned to an earlier
	/// revision refuses the turn with the core's offer, words naming exactly
	/// what it offers, and the session a continuation runs under; each way
	/// back then runs.
	void test_a_pinned_conversation_offers_its_ways_back()
	{
		const auto hostId  = core::git_host_id{ 1U };
		auto       earlier = binding(hostId);
		earlier.HeadOid    = commit(9U);
		const auto scope   = application::native_scope_key(authority(hostId), "incarnation", "agent-tab");
		const auto seed    = [&](native_store_spy& aStore, const bool aUsed) {
			auto saved = aStore.select(scope, std::to_string(static_cast<unsigned>(core::agent_protocol::claude_stream_json)) + ":incarnation", earlier);
			expect(saved.has_value(), "seed a conversation at the earlier head");
			if (aUsed) {
				saved->Turn   = 3U;
				saved->Handle = "native-earlier-handle";
			}
			expect(aStore.store(*saved), "seed is kept");
			return saved->Id;
		};
		const auto refused = [](harness& aTest) -> const application::agent_run_result& {
			expect(aTest.Projection.Finished.size() == 1U && aTest.Processes.Starts == 0U && aTest.Workspaces.Starts == 0U,
				   "the pinned conversation refuses the turn before any workspace or process");
			return aTest.Projection.Finished.back();
		};
		const auto earlierHead = std::string{ core::canonical_hex(earlier.HeadOid).view().substr(0U, 7U) };
		const auto currentHead = std::string{ core::canonical_hex(binding(hostId).HeadOid).view().substr(0U, 7U) };
		{
			auto       test            = harness{ };
			const auto selected        = seed(test.NativeSessions, true);
			auto       input           = agent_tab_turn();
			input.SelectedConversation = selected;
			test.Host.observe(input.ApplicationSession, input.Authority, input.Context.Binding);
			test.settle();
			test.Host.dispatch(input);
			test.settle();
			const auto& result = refused(test);
			expect(result.PinnedConversation && result.PinnedConversation->Pinned && result.PinnedConversation->ContinueOffered && result.PinnedConversation->NewSessionOffered
					   && result.PinnedConversation->PinnedHead == earlier.HeadOid && result.PinnedConversation->ObservedHead == binding(hostId).HeadOid,
				   "a used conversation offers both ways back");
			expect(result.RefusalReason.find("Choose Continue at " + earlierHead) != std::string::npos && result.RefusalReason.find("or New session to ask at " + currentHead) != std::string::npos
					   && result.RefusalReason.find("tart a new session") == std::string::npos,
				   "and its reason names both, as the buttons say them: " + result.RefusalReason);
			expect(result.PinnedSession && result.PinnedSession->Binding == earlier && result.PinnedSession->Profile == core::claude_stream_json_profile_id && core::valid_agent_session(*result.PinnedSession),
				   "the session a continuation runs under is the conversation's own, at its own revision");

			// Continue at the earlier head: the turn is composed from it.
			auto continued                 = agent_tab_turn();
			continued.SelectedConversation = selected;
			continued.ContinuedSession     = *result.PinnedSession;
			continued.Context.Binding      = earlier;
			const auto streamedBefore      = test.Projection.Streamed.size();
			test.Host.dispatch(continued);
			test.settle();
			expect(std::ranges::any_of(test.Projection.Streamed.begin() + static_cast<std::ptrdiff_t>(streamedBefore), test.Projection.Streamed.end(),
									   [](const application::agent_stream_event& aEvent) { return aEvent.Text == "bounded result"; }),
				   "the continued turn's answer streams though the review is at a later head (it was dropped before)");
			expect(test.Projection.Finished.size() == 2U && test.Projection.Finished.back().Outcome == application::agent_run_outcome::success && test.Processes.Starts == 1U
					   && !test.Projection.Finished.back().PinnedConversation,
				   "Continue runs the turn on the pinned conversation");
			expect(test.Processes.LastRequest && test.Processes.LastRequest->NativeHandle == "native-earlier-handle" && test.NativeSessions.Records.at(scope).Id == selected
					   && test.NativeSessions.Records.at(scope).Binding == earlier,
				   "it resumes the conversation's own session and keeps it at its revision");

			// New session at the current head instead.
			auto fresh                         = agent_tab_turn();
			fresh.SelectedConversation         = selected;
			fresh.NativeStartAtCurrentRevision = true;
			test.Host.dispatch(fresh);
			test.settle();
			expect(test.Projection.Finished.size() == 3U && test.Projection.Finished.back().Outcome == application::agent_run_outcome::success && test.Processes.Starts == 2U,
				   "New session runs the turn though History last showed the pinned conversation");
			expect(test.NativeSessions.Records.at(scope).Id != selected && test.NativeSessions.Records.at(scope).Binding == binding(hostId)
					   && test.Projection.Finished.back().Conversation == test.NativeSessions.Records.at(scope).Id,
				   "in a new conversation at the current revision, which the result names");
		}
		{
			auto       test            = harness{ };
			const auto selected        = seed(test.NativeSessions, false);
			auto       input           = agent_tab_turn();
			input.SelectedConversation = selected;
			test.Host.observe(input.ApplicationSession, input.Authority, input.Context.Binding);
			test.settle();
			test.Host.dispatch(input);
			test.settle();
			// Owner, 2026-11-24: a conversation never used moves to the head
			// under review without asking.
			expect(test.Projection.Finished.size() == 1U && test.Projection.Finished.back().Outcome == application::agent_run_outcome::success
					   && !test.Projection.Finished.back().PinnedConversation && test.Processes.Starts == 1U,
				   "a conversation never used is not refused: the turn runs");
			expect(test.NativeSessions.Records.at(scope).Id != selected && test.NativeSessions.Records.at(scope).Binding == binding(hostId)
					   && test.Projection.Finished.back().Conversation == test.NativeSessions.Records.at(scope).Id,
				   "in a new conversation at the head under review, which the result names");
		}
		{
			// Owner, 2026-11-24: with the head moved, the choice comes before
			// a question. A used conversation with no runtime session to
			// restore tells the chat its pinned revision when history loads;
			// one never used does not.
			for (const auto used : { true, false }) {
				auto       test     = harness{ };
				const auto selected = seed(test.NativeSessions, used);
				static_cast<void>(selected);
				const auto input = agent_tab_turn();
				test.Host.observe(input.ApplicationSession, input.Authority, input.Context.Binding);
				test.settle();
				test.Host.restore_native(core::claude_stream_json_profile_id, "incarnation", "agent-tab");
				test.settle();
				expect(used ? test.Projection.Pins.size() == 1U && test.Projection.Pins.front().first == core::claude_stream_json_profile_id && test.Projection.Pins.front().second == earlier
							: test.Projection.Pins.empty(),
					   used ? "a used conversation pinned elsewhere is said to the chat when history loads" : "a conversation never used is not said as pinned");
				expect(test.Processes.Starts == 0U, "loading history runs nothing");
			}
		}
	}

	/// RFC-BPR-0096, owner continue-at-latest amendment, 2026-11-24: "i want
	/// it to work like a normal claude code session where ... I git pull in
	/// another terminal in the same repo and continue chatting". A resumable
	/// conversation whose complete workspace is retained moves it to the head
	/// under review on send and runs the turn there with the note; work in
	/// the way refuses with the reconcile actions, each of which then moves.
	void test_a_conversation_moves_to_the_latest_head()
	{
		using reconcile    = core::conversation_reconcile;
		using state        = core::conversation_workspace_state;
		const auto hostId  = core::git_host_id{ 1U };
		auto       earlier = binding(hostId);
		earlier.HeadOid    = commit(9U);
		const auto current = binding(hostId);
		const auto scope   = application::native_scope_key(authority(hostId), "incarnation", "agent-tab");
		// The directory the workspace spy makes for every turn's checkout.
		const auto path = owned_root() + "/exact-head";
		auto       made = std::error_code{ };
		std::filesystem::create_directories(path, made);
		const auto retained = [&](const core::git_commit_oid& aHead) {
			auto workspace                 = application::owned_agent_workspace{ };
			workspace.Workspace.Policy     = core::agent_workspace_policy::disposable_review_workspace;
			workspace.Workspace.PinnedHead = aHead;
			workspace.Workspace.Path       = path;
			workspace.Session              = core::agent_session_id{ 7U };
			workspace.OwnershipMarker      = "owned";
			workspace.DirectoryIdentity    = { .Opaque = { 2U, 1U, 0U, 1U } };
			return workspace;
		};
		const auto seed = [&](harness& aTest, const core::agent_revision_binding& aAt) {
			auto saved = aTest.NativeSessions.select(scope, std::to_string(static_cast<unsigned>(core::agent_protocol::claude_stream_json)) + ":incarnation", aAt);
			expect(saved.has_value(), "seed a used conversation");
			saved->Turn      = 3U;
			saved->Handle    = "native-earlier-handle";
			saved->Workspace = retained(aAt.HeadOid);
			expect(aTest.NativeSessions.store(*saved), "seed is kept");
			aTest.NativeSessions.SharedWorkspaces.emplace(application::agent_workspace_key(authority(hostId), aAt), *saved->Workspace);
			return saved->Id;
		};
		const auto send = [&](harness& aTest, const std::string& aSelected, const reconcile aReconcile = reconcile::none, std::string aPrompt = { }) {
			auto input                 = agent_tab_turn();
			input.SelectedConversation = aSelected;
			input.Reconcile            = aReconcile;
			input.ReconcilePrompt      = std::move(aPrompt);
			input.Context.ChatMessage  = "MOVE_QUESTION_CANARY";
			aTest.Host.dispatch(input);
			aTest.settle();
			return aTest.Projection.Finished.back();
		};
		const auto observe = [&](harness& aTest) {
			aTest.Host.observe(core::application_session_id{ 1U }, authority(hostId), current);
			aTest.settle();
		};
		const auto from = std::string{ core::canonical_hex(earlier.HeadOid).view().substr(0U, 7U) };
		const auto to   = std::string{ core::canonical_hex(current.HeadOid).view().substr(0U, 7U) };
		{
			// A plain send moves, and the turn resumes the same session there.
			auto       test     = harness{ };
			const auto selected = seed(test, earlier);
			observe(test);
			const auto result = send(test, selected);
			expect(test.Workspaces.Moves == 1U && test.Workspaces.MoveRequests.front().Head == current.HeadOid && test.Workspaces.MoveRequests.front().Reconcile == reconcile::none
					   && test.Workspaces.MoveRequests.front().Workspace.Workspace.PinnedHead == earlier.HeadOid,
				   "a plain send moves the conversation's workspace from its head to the one under review");
			const auto& stored = test.NativeSessions.Records.at(scope);
			expect(test.NativeSessions.Moved == 1U && stored.Id == selected && stored.Binding == current && stored.Workspace && stored.Workspace->Workspace.PinnedHead == current.HeadOid
					   && test.NativeSessions.SharedWorkspaces.contains(application::agent_workspace_key(authority(hostId), current))
					   && !test.NativeSessions.SharedWorkspaces.contains(application::agent_workspace_key(authority(hostId), earlier)),
				   "the store records the same conversation at the new head, under the new key only");
			expect(result.Outcome == application::agent_run_outcome::success && !result.PinnedConversation && test.Processes.Starts == 1U && test.Processes.LastRequest
					   && test.Processes.LastRequest->NativeHandle == "native-earlier-handle",
				   "the turn runs and resumes the agent's own session");
			const auto& input = test.Processes.LastRequest->Input;
			const auto  note  = input.find("Note from BetterPullReview: the pull request moved from");
			expect(note != std::string::npos && input.find("- aaaaaaa First change") != std::string::npos && input.find("MOVE_QUESTION_CANARY") > note,
				   "the agent is told of the move, with the commits between, before the question");
			expect(result.ConversationMove && result.ConversationMove->From == earlier.HeadOid && result.ConversationMove->To == current.HeadOid && result.ConversationMove->Commits == 2U
					   && result.ConversationMove->Reconcile == reconcile::none,
				   "the result carries the move for the transcript's notice");
			// The next send is at the head: nothing moves again.
			const auto again = send(test, selected);
			expect(test.Workspaces.Moves == 1U && again.Outcome == application::agent_run_outcome::success && !again.ConversationMove, "a conversation at the head moves no more");
		}
		{
			// Edits stop the plain move; the refusal offers every reconcile.
			auto       test              = harness{ };
			const auto selected          = seed(test, earlier);
			test.Workspaces.MoveObserved = state::local_edits;
			observe(test);
			const auto refused = send(test, selected);
			expect(test.Processes.Starts == 0U && refused.MoveRefusal && refused.MoveRefusal->Blocked == state::local_edits && refused.MoveRefusal->RebaseOffered
					   && refused.MoveRefusal->SaveAndMoveOffered && refused.MoveRefusal->AskAgentOffered && refused.PinnedConversation && refused.PinnedConversation->ContinueOffered
					   && refused.PinnedConversation->NewSessionOffered && refused.PinnedSession && refused.PinnedSession->Binding == earlier,
				   "edits refuse the turn with the reconcile actions, Continue and a new session");
			expect(refused.RefusalReason.find("uncommitted edits") != std::string::npos && refused.RefusalReason.find("Rebase onto " + to) != std::string::npos
					   && refused.RefusalReason.find("Keep my changes on a branch and move") != std::string::npos && refused.RefusalReason.find("Continue at " + from) != std::string::npos
					   && refused.RefusalReason.find(", or New session. No question was sent.") != std::string::npos && refused.RefusalReason.find("tart a new session") == std::string::npos,
				   "its reason names what is in the way and every way on: " + refused.RefusalReason);
			expect(test.NativeSessions.Moved == 0U && test.NativeSessions.Records.at(scope).Binding == earlier, "nothing is recorded as moved");

			// A rebase that conflicts is put back, and names the files.
			test.Workspaces.RebaseConflicts = { "src/conflicted.cpp" };
			const auto conflicted           = send(test, selected, reconcile::rebase);
			expect(test.Processes.Starts == 0U && conflicted.MoveRefusal && !conflicted.MoveRefusal->RebaseOffered && conflicted.MoveRefusal->SaveAndMoveOffered
					   && conflicted.MoveConflicts == std::vector<std::string>{ "src/conflicted.cpp" } && conflicted.RefusalReason.find("src/conflicted.cpp") != std::string::npos,
				   "a conflicted rebase refuses with the files and does not offer itself again");

			// Rebase that succeeds.
			test.Workspaces.RebaseConflicts.clear();
			const auto rebased = send(test, selected, reconcile::rebase);
			expect(rebased.Outcome == application::agent_run_outcome::success && rebased.ConversationMove && rebased.ConversationMove->Reconcile == reconcile::rebase
					   && test.Workspaces.MoveRequests.back().Reconcile == reconcile::rebase,
				   "Rebase onto the new head moves and runs the turn");
		}
		for (const auto chosen : { reconcile::save_and_move, reconcile::ask_agent }) {
			auto       test              = harness{ };
			const auto selected          = seed(test, earlier);
			test.Workspaces.MoveObserved = state::edits_and_commits;
			observe(test);
			const auto prompt = std::string{ application::default_reconcile_prompt() };
			const auto result = send(test, selected, chosen, chosen == reconcile::ask_agent ? prompt : std::string{ });
			expect(result.Outcome == application::agent_run_outcome::success && result.ConversationMove && result.ConversationMove->Reconcile == chosen
					   && result.ConversationMove->SavedBranch == "bpr/saved/7/" + from && test.Workspaces.MoveRequests.back().SavedBranch == "bpr/saved/7/" + from,
				   "the work is kept on the saved branch, and the workspace moves");
			const auto& input = test.Processes.LastRequest->Input;
			const auto  asked = input.find(prompt.substr(0U, 60U));
			expect(chosen == reconcile::ask_agent ? asked != std::string::npos && asked > input.find("Note from BetterPullReview") && asked < input.find("MOVE_QUESTION_CANARY")
												  : asked == std::string::npos,
				   chosen == reconcile::ask_agent ? "Ask the agent sends the built-in reconcile prompt after the note" : "Keep on a branch asks nothing more");
		}
		{
			// Owner, 2026-11-24: "a session in the same PR? yes single
			// checkout", and "The other sessions, we dont wake them up and
			// send them messages". Another conversation on the checkout moves
			// with it: it is rebound, and nothing runs in it.
			auto       test        = harness{ };
			const auto selected    = seed(test, earlier);
			const auto otherScope  = application::native_scope_key(authority(hostId), "incarnation-two", "agent-tab");
			auto       other       = test.NativeSessions.select(otherScope, std::to_string(static_cast<unsigned>(core::agent_protocol::claude_stream_json)) + ":incarnation-two", earlier);
			other->Turn            = 3U;
			other->Handle          = "native-other-handle";
			other->Workspace       = retained(earlier.HeadOid);
			const auto otherId     = other->Id;
			const auto otherStored = test.NativeSessions.store(*other);
			observe(test);
			const auto  moved   = send(test, selected);
			const auto& rebound = test.NativeSessions.Records.at(otherScope);
			expect(otherStored && moved.Outcome == application::agent_run_outcome::success && test.Workspaces.Moves == 1U && test.Processes.Starts == 1U
					   && test.Processes.LastRequest->NativeHandle == "native-earlier-handle",
				   "a checkout another conversation of the pull request shares moves, and only the asking conversation's turn runs");
			expect(rebound.Binding == current && rebound.Workspace && rebound.Workspace->Workspace.PinnedHead == current.HeadOid && rebound.MovedFrom == std::optional{ earlier.HeadOid }
					   && test.NativeSessions.Acknowledged == 0U,
				   "the other conversation is rebound to the new head and keeps the head it was at");
			// Its own next question is told, once, and moves nothing more.
			auto input                 = agent_tab_turn();
			input.NativeAgentIdentity  = "incarnation-two";
			input.SelectedConversation = otherId;
			input.Context.ChatMessage  = "OTHER_QUESTION_CANARY";
			test.Host.dispatch(input);
			test.settle();
			const auto  told = test.Projection.Finished.back();
			const auto& sent = test.Processes.LastRequest->Input;
			const auto  note = sent.find("Note from BetterPullReview: the pull request moved from " + std::string{ core::canonical_hex(earlier.HeadOid).view() });
			expect(told.Outcome == application::agent_run_outcome::success && test.Workspaces.Moves == 1U && test.Processes.Starts == 2U
					   && test.Processes.LastRequest->NativeHandle == "native-other-handle" && note != std::string::npos && sent.find("OTHER_QUESTION_CANARY") > note,
				   "the other conversation's next question carries the note before it");
			expect(told.ConversationMove && told.ConversationMove->From == earlier.HeadOid && told.ConversationMove->To == current.HeadOid
					   && !test.NativeSessions.Records.at(otherScope).MovedFrom && test.NativeSessions.Acknowledged == 1U,
				   "its transcript says the move, and the store forgets it once told");
			const auto again = [&] {
				test.Host.dispatch(input);
				test.settle();
				return test.Projection.Finished.back();
			}();
			expect(!again.ConversationMove && test.Processes.LastRequest->Input.find("Note from BetterPullReview") == std::string::npos, "the note is said once");
		}
		{
			// The pull request's kept workspace on the same tree, or a turn
			// using it: never moved.
			auto       test                 = harness{ };
			const auto selected             = seed(test, earlier);
			test.NativeSessions.KeptHolders = 1U;
			observe(test);
			const auto shared = send(test, selected);
			expect(test.Workspaces.Moves == 0U && test.Processes.Starts == 0U && shared.MoveRefusal && shared.MoveRefusal->Blocked == state::busy && shared.MoveRefusal->ContinueOffered
					   && !shared.MoveRefusal->RebaseOffered && shared.RefusalReason.find("kept workspace is the same checkout") != std::string::npos,
				   "a checkout the pull request's kept workspace records is not moved");
			// The card's two choices, by the names on its chips and no other.
			expect(shared.RefusalReason.ends_with(" Choose Continue at " + from + " or New session. No question was sent."),
				   "the refusal names Continue at the head it read and New session, as the card's chips do: " + shared.RefusalReason);
			test.NativeSessions.KeptHolders = 0U;
			test.Workspaces.MoveFailure     = application::agent_workspace_error{ application::agent_workspace_failure::unavailable, { }, application::agent_workspace_unavailable_reason::retained_objects_missing };
			const auto missing              = send(test, selected);
			expect(missing.MoveRefusal && missing.MoveRefusal->Blocked == state::objects_unavailable && missing.PinnedConversation && missing.PinnedConversation->ContinueOffered
					   && test.Processes.Starts == 0U,
				   "a head whose commits cannot be brought in refuses with Continue and a new session");
		}
		{
			// One move behind: the journal moved and the store did not.
			auto       test             = harness{ };
			const auto selected         = seed(test, current);
			test.Workspaces.JournalHead = earlier.HeadOid;
			observe(test);
			const auto result = send(test, selected);
			expect(test.Workspaces.Moves == 1U && test.Workspaces.MoveRequests.front().Workspace.Workspace.PinnedHead == earlier.HeadOid
					   && test.Workspaces.MoveRequests.front().Head == current.HeadOid && result.Outcome == application::agent_run_outcome::success && result.ConversationMove
					   && result.ConversationMove->From == earlier.HeadOid && test.NativeSessions.Moved == 1U,
				   "a workspace found at another head is moved to the conversation's, and the agent told");
		}
		{
			// Loading history: a conversation a send would move is not pinned,
			// and the chat holds it at the head under review.
			auto test = harness{ };
			static_cast<void>(seed(test, earlier));
			observe(test);
			test.Host.restore_native(core::claude_stream_json_profile_id, "incarnation", "agent-tab");
			test.settle();
			expect(test.Projection.Pins.empty() && test.Processes.Starts == 0U && test.Workspaces.Moves == 0U, "a conversation that follows the head offers no choice first and moves nothing yet");
			expect(!test.Projection.SessionCatalogs.empty() && test.Projection.SessionCatalogs.back().Latest && test.Projection.SessionCatalogs.back().Latest->Binding == current,
				   "the chat holds it at the head under review");
		}
	}

	[[nodiscard]] auto kept_turn(application::agent_run_result aReturned, const bool aQuit) -> application::agent_conversation_turn
	{
		auto       test         = harness{ };
		const auto input        = agent_tab_turn();
		test.Processes.Returned = std::move(aReturned);
		if (aQuit) {
			test.Processes.AfterStart = [&test] { test.Host.shutdown(); };
		}
		test.Host.observe(input.ApplicationSession, input.Authority, input.Context.Binding);
		test.settle();
		test.Host.dispatch(input);
		test.settle();
		expect(test.Processes.Starts == 1U && test.NativeSessions.Appended.size() == 1U, "the turn ran and was kept");
		return test.NativeSessions.Appended.front();
	}

	/// [[BPR-2261]], AC2, AC3. A turn is kept as it ended: one that received
	/// its answer is answered whatever stopped its run later; one the app's
	/// closing stopped before is kept as that, with its words; the
	/// narration and the report are separate paragraphs, as the live turn
	/// showed them.
	void test_a_turn_is_kept_as_it_ended()
	{
		const auto items    = std::vector<std::string>{ "I asked a helper about the loop.", "# Review of the loop\n\nIt ends." };
		const auto answered = kept_turn({ .Outcome = application::agent_run_outcome::success, .AssistantItems = items }, false);
		expect(answered.Outcome == core::agent_turn_outcome::answered && answered.Answered == "I asked a helper about the loop.\n\n# Review of the loop\n\nIt ends.",
			   "the report starts its own paragraph: " + answered.Answered);

		auto stopped               = application::agent_run_result{ .Outcome = application::agent_run_outcome::success, .AssistantItems = items };
		stopped.StoppedAfterAnswer = true;
		const auto quitAnswered    = kept_turn(stopped, true);
		expect(quitAnswered.Outcome == core::agent_turn_outcome::answered && quitAnswered.Ending == "success", "quitting after the answer arrived keeps it answered");

		const auto quitWorking = kept_turn({ .Outcome = application::agent_run_outcome::cancelled, .AssistantItems = items }, true);
		expect(quitWorking.Outcome == core::agent_turn_outcome::closed_with_app && quitWorking.Answered.find("# Review of the loop") != std::string::npos,
			   "quitting with a helper still out keeps the turn as closed with the app, and its words");

		const auto reviewerStopped = kept_turn({ .Outcome = application::agent_run_outcome::cancelled, .AssistantItems = items }, false);
		expect(reviewerStopped.Outcome == core::agent_turn_outcome::ended_without_answer, "Stop before the answer is still a stop");
	}

	/// [[BPR-2261]], AC4. With the pull request's retained workspace kept,
	/// Check it works checks it as a reattaching turn does: nothing is
	/// cloned or removed.
	void test_workspace_probe_checks_a_retained_workspace_without_cloning()
	{
		auto       test   = harness{ };
		const auto hostId = core::git_host_id{ 1U };
		auto       kept   = application::owned_agent_workspace{
			.Workspace         = application::prepared_workspace{ .Policy = core::agent_workspace_policy::disposable_review_workspace, .PinnedHead = binding(hostId).HeadOid, .Path = owned_root() + "/retained" },
			.OwnershipMarker   = "owned",
			.DirectoryIdentity = { .Opaque = { 2U, 1U, 0U, 1U } },
		};
		test.NativeSessions.SharedWorkspaces.emplace(application::agent_workspace_key(authority(hostId), binding(hostId)), kept);
		auto answer = std::optional<std::expected<application::prepared_workspace, application::agent_workspace_error>>{ };
		test.Host.probe_workspace(core::application_session_id{ 1U }, authority(hostId), binding(hostId), std::nullopt, false, [&answer](auto aProbed) { answer = std::move(aProbed); });
		test.settle();
		expect(answer && answer->has_value() && (*answer)->Path == owned_root() + "/retained", "the check passes on the retained workspace");
		expect(test.Workspaces.Starts == 0U && test.Workspaces.Cleanups == 0U && test.Workspaces.Inspections == 1U, "it is checked, never cloned again or removed");

		test.Workspaces.InspectFails = true;
		answer.reset();
		test.Host.probe_workspace(core::application_session_id{ 1U }, authority(hostId), binding(hostId), std::nullopt, false, [&answer](auto aProbed) { answer = std::move(aProbed); });
		test.settle();
		expect(answer && !answer->has_value() && test.Workspaces.Starts == 0U, "a retained workspace that fails its check fails the row");
	}

	/// [[BPR-2345]], AC3. With no retained workspace, Check it works makes
	/// the one the first turn would make and keeps it as the pull request's:
	/// the first turn reattaches it, so one workspace is made and none is
	/// removed.
	void test_workspace_probe_keeps_the_workspace_for_the_first_turn()
	{
		auto       test   = harness{ };
		const auto input  = agent_tab_turn();
		const auto key    = application::agent_workspace_key(input.Authority, input.Context.Binding);
		auto       answer = std::optional<std::expected<application::prepared_workspace, application::agent_workspace_error>>{ };
		test.Host.probe_workspace(input.ApplicationSession, input.Authority, input.Context.Binding, std::nullopt, false, [&answer](auto aProbed) { answer = std::move(aProbed); });
		test.settle();
		expect(answer && answer->has_value() && test.Workspaces.Starts == 1U && test.Workspaces.Cleanups == 0U && test.NativeSessions.Kept.contains(key),
			   "the check makes the workspace and keeps it under the pull request's key");
		expect(test.Workspaces.LastRequest && test.Workspaces.LastRequest->RetainForSession && !test.Workspaces.LastRequest->HistoryCloneManaged, "as a retained workspace, the one a turn asks for");
		test.Host.observe(input.ApplicationSession, input.Authority, input.Context.Binding);
		test.settle();
		test.Host.dispatch(input);
		test.settle();
		expect(test.Processes.Starts == 1U && test.Workspaces.Starts == 1U && test.Workspaces.Inspections == 1U && test.Workspaces.Cleanups == 0U,
			   "the first turn reattaches it: one workspace made, none removed");
		expect(test.Processes.LastRequest && test.Processes.LastRequest->WorkingDirectory == (*answer)->Path, "the turn runs in the workspace the check made");
		expect(!test.NativeSessions.Kept.contains(key) && test.NativeSessions.SharedWorkspaces.contains(key), "it is now the conversation's");

		// A second check finds the retained workspace and makes nothing.
		answer.reset();
		test.Host.probe_workspace(input.ApplicationSession, input.Authority, input.Context.Binding, std::nullopt, false, [&answer](auto aProbed) { answer = std::move(aProbed); });
		test.settle();
		expect(answer && answer->has_value() && test.Workspaces.Starts == 1U && test.Workspaces.Cleanups == 0U, "a later check makes nothing");
	}
}

namespace {
	/// [[BPR-2007]], [[BPR-2008]], RFC-BPR-0104 AC01, AC03, AC04, AC06. The
	/// host makes the turn's scratch folder, launches with its grant, reports
	/// what the turn wrote there and removes a turn's own folder; builds are
	/// granted only in the disposable checkout; a tour run takes nothing.
	/// [[BPR-2215]]. A grant names its folders in POSIX rules, which a
	/// Windows path cannot be (`valid_agent_grant_path`), so on Windows the
	/// same request launches with no grant and reads only, and a checkout that
	/// cannot be resolved still refuses the launch.
	[[maybe_unused]] void test_a_windows_launch_carries_no_grant()
	{
		const auto root    = tests::make_scratch_directory("bpr-agent-scratch-host");
		auto       cleanup = tests::scratch_guard{ root };
		auto       test    = harness{ };
		test.Host.set_scratch_root(root / "scratch");
		auto input           = request(core::git_host_id{ 1U }, core::claude_stream_json_profile_id);
		input.ScratchFolder  = true;
		input.BuildsAndTests = true;
		test.Host.observe(input.ApplicationSession, input.Authority, input.Context.Binding);
		test.settle();
		test.Host.dispatch(input);
		test.settle();
		expect(test.Processes.Starts == 1U && !test.Processes.LastRequest->Grant && !std::ranges::contains(test.Processes.LastRequest->Arguments, std::string{ "--add-dir" })
				   && !std::ranges::contains(test.Processes.LastRequest->Arguments, std::string{ "Bash(cmake:*)" }),
			   "a Windows launch asked for a scratch folder and builds carries no grant");
		test.Workspaces.WorkspacePath = (root / "never-made").string();
		test.Workspaces.MakeWorkspace = false;
		test.Host.dispatch(input);
		test.settle();
		expect(test.Processes.Starts == 1U && !test.Projection.Finished.empty() && test.Projection.Finished.back().Outcome == application::agent_run_outcome::failed_to_start,
			   "a checkout that cannot be resolved refuses the launch");
	}

	[[maybe_unused]] void test_the_grant_reaches_the_launch_and_the_folder_goes_with_the_turn()
	{
		const auto root    = tests::make_scratch_directory("bpr-agent-scratch-host");
		auto       cleanup = tests::scratch_guard{ root };
		auto       test    = harness{ };
		test.Host.set_scratch_root(root / "scratch");
		auto input                = request(core::git_host_id{ 1U }, core::claude_stream_json_profile_id);
		input.ScratchFolder       = true;
		input.BuildsAndTests      = true;
		auto folder               = std::filesystem::path{ };
		test.Processes.AfterStart = [&] {
			const auto& launch = *test.Processes.LastRequest;
			if (launch.Grant) {
				folder = launch.Grant->ScratchFolder;
				std::ofstream{ folder / "count.py" } << "print(3)\n";
			}
		};
		test.Host.observe(input.ApplicationSession, input.Authority, input.Context.Binding);
		test.settle();
		test.Host.dispatch(input);
		test.settle();
		const auto& launch = *test.Processes.LastRequest;
		expect(launch.Grant && launch.Grant->ScratchFolder.starts_with((root / "scratch").string()) && launch.Grant->BuildWorkspace == launch.WorkingDirectory,
			   "the launch carries the folder under the root and the disposable checkout to build in");
		expect(std::ranges::contains(launch.Arguments, application::claude_folder_option("--add-dir", launch.Grant->ScratchFolder)) && !std::ranges::contains(launch.Arguments, std::string{ "--add-dir" })
				   && std::ranges::contains(launch.Arguments, std::string{ "Bash(cmake:*)" }),
			   "as Claude's arguments, the folder one --add-dir=PATH argument ([[BPR-2467]])");
		const auto& finished = test.Projection.Finished.back();
		expect(finished.ScratchFiles == std::vector<std::string>{ "count.py" } && finished.Grant == launch.Grant, "the result lists what the turn wrote there");
		expect(!folder.empty() && !std::filesystem::exists(folder), "a turn's own folder goes when the turn ends");
		// Third review round F1 (2026-11-11): the pull request's own
		// `.claude` settings are never loaded in the checkout BPR made.
		expect(!std::ranges::search(launch.Arguments, std::vector<std::string>{ "--setting-sources", "user" }).empty(), "Claude reads only the user's settings in the pull request's checkout");

		// F1: Codex there is told the checkout, by its path and its canonical
		// path, is an untrusted project; and builds there with it.
		auto codexBuild    = input;
		codexBuild.Profile = core::codex_jsonl_profile_id;
		test.Host.dispatch(codexBuild);
		test.settle();
		{
			const auto& codex = *test.Processes.LastRequest;
			// The fake workspace may not exist on disk: then its path is all.
			auto       failed    = std::error_code{ };
			const auto resolved  = std::filesystem::canonical(std::filesystem::path{ codex.WorkingDirectory }, failed);
			const auto canonical = failed ? codex.WorkingDirectory : resolved.string();
			const auto untrusted = std::ranges::find_if(codex.Arguments, [](const std::string& aArgument) { return aArgument.starts_with("projects={"); });
			expect(untrusted != codex.Arguments.end() && untrusted->find("\"" + codex.WorkingDirectory + "\"={trust_level=\"untrusted\"}") != std::string::npos
					   && untrusted->find("\"" + canonical + "\"={trust_level=\"untrusted\"}") != std::string::npos && codex.Grant && codex.Grant->BuildWorkspace == codex.WorkingDirectory,
				   "Codex in the pull request's checkout: untrusted by both paths, and the build grant names it");
		}

		// Fourth review, item 1 (2026-11-11): a made checkout that cannot be
		// resolved is never launched in (it failed open: only its path was
		// named).
		{
			const auto starts             = test.Processes.Starts;
			test.Workspaces.WorkspacePath = (root / "never-made").string();
			test.Workspaces.MakeWorkspace = false;
			test.Host.dispatch(codexBuild);
			test.settle();
			expect(test.Processes.Starts == starts && !test.Projection.Finished.empty() && test.Projection.Finished.back().Outcome == application::agent_run_outcome::failed_to_start,
				   "a checkout that cannot be resolved refuses the launch");
			test.Workspaces.WorkspacePath = owned_root() + "/exact-head";
			test.Workspaces.MakeWorkspace = true;
		}

		// The reviewer's own checkout: no build allowance, whatever was asked.
		auto own                   = input;
		own.ExistingCheckoutChosen = true;
		own.ExistingCheckout       = application::checkout_observation{ .Path = (root / "mine").string(), .Cleanliness = application::checkout_cleanliness::clean };
		std::filesystem::create_directories(root / "mine");
		test.Host.dispatch(own);
		test.settle();
		expect(test.Processes.LastRequest->Grant && test.Processes.LastRequest->Grant->BuildWorkspace.empty() && !std::ranges::contains(test.Processes.LastRequest->Arguments, std::string{ "Bash(cmake:*)" }),
			   "AC04: never in the reviewer's own checkout");
		expect(!std::ranges::contains(test.Processes.LastRequest->Arguments, std::string{ "--setting-sources" }), "the reviewer's own checkout keeps their project settings");

		// Re-review N1a (2026-11-11): Codex in the reviewer's own checkout
		// reads that checkout's trusted settings, which BPR's would replace;
		// the host passes it nothing there, whatever was asked.
		auto codexOwn     = own;
		codexOwn.Profile  = core::codex_jsonl_profile_id;
		const auto starts = test.Processes.Starts;
		test.Host.dispatch(codexOwn);
		test.settle();
		expect(test.Processes.Starts == starts + 1U && std::ranges::contains(test.Processes.LastRequest->Arguments, std::string{ "--json" }) && !test.Processes.LastRequest->Grant
				   && !std::ranges::contains(test.Processes.LastRequest->Arguments, std::string{ "default_permissions=\"betterpullreview_grant\"" }),
			   "Codex in the reviewer's own checkout: no grant");
		expect(std::ranges::none_of(test.Processes.LastRequest->Arguments, [](const std::string& aArgument) { return aArgument.starts_with("projects="); }), "and their own project trust");

		// Off: exactly as before.
		auto off           = input;
		off.ScratchFolder  = false;
		off.BuildsAndTests = false;
		test.Host.dispatch(off);
		test.settle();
		expect(!test.Processes.LastRequest->Grant && !std::ranges::contains(test.Processes.LastRequest->Arguments, std::string{ "--add-dir" }), "off: no allowance");

		// Owner look e97c6a3d (2026-11-11): the limit is a setting, and a
		// turn that passes it during the turn is stopped after that step.
		auto bounded              = input;
		bounded.BuildsAndTests    = false;
		bounded.ScratchLimitMiB   = 16U;
		test.Processes.AfterStart = [&] {
			const auto& started = *test.Processes.LastRequest;
			if (started.Grant) {
				auto big = std::ofstream{ std::filesystem::path{ started.Grant->ScratchFolder } / "big.bin", std::ios::binary };
				big.seekp(static_cast<std::streamoff>(core::agent_scratch_limit_bytes(16U)));
				big.put('\0');
			}
		};
		test.Host.dispatch(bounded);
		test.settle();
		expect(test.Processes.LastRequest->Grant && test.Processes.LastRequest->Grant->ScratchLimitMiB == 16U && !test.Processes.LastRequest->Grant->ScratchFull, "the turn starts below its 16 MiB limit");
		expect(test.Processes.StopAfterEvent, "the step that passed it stops the turn");
		expect(test.Projection.Finished.back().ScratchOverflowed && test.Projection.Finished.back().ScratchFull, "and the result says why");
		test.Processes.AfterStart     = { };
		test.Processes.StopAfterEvent = false;
		test.Host.dispatch(off);
		test.settle();
		expect(!test.Processes.StopAfterEvent, "a turn without a folder is never stopped for one");

		// Re-review N3: a folder that cannot be made is said in the result,
		// so the picker does not show it as granted.
		auto unmade           = input;
		unmade.BuildsAndTests = false;
		std::ofstream{ root / "not-a-folder" } << "x";
		test.Host.set_scratch_root(root / "not-a-folder");
		test.Host.dispatch(unmade);
		test.settle();
		expect(!test.Processes.LastRequest->Grant && test.Projection.Finished.back().ScratchUnmade, "an unmade folder: no grant, and the result says so");
		test.Host.set_scratch_root(root / "scratch");
		test.Host.dispatch(unmade);
		test.settle();
		expect(test.Processes.LastRequest->Grant && !test.Projection.Finished.back().ScratchUnmade, "the next turn makes it");
	}

	void test_tour_history_keeps_the_terminal_answer_item()
	{
		auto test                 = harness{ };
		auto input                = request(core::git_host_id{ 1U }, core::claude_stream_json_profile_id);
		input.ReadOnlyTools       = true;
		input.NativeAgentIdentity = "incarnation";
		input.NativeScope         = "tour:1:0:0:0";
		input.Context.TourPrompt  = "full tour prompt";
		input.Context.ChatMessage.clear();
		input.Context.IncludedNotes.clear();
		input.Context.Private = { };
		input.Context.CurrentDraft.reset();
		input.Context.Selection.reset();
		input.Context.Brief.reset();
		input.Context.Files.clear();
		test.Processes.AssistantItems = { "progress commentary", R"({"schema":"bpr.tour-ask.v2","reply":"terminal","stops":[],"stop_texts":[]})" };
		test.Host.observe(input.ApplicationSession, input.Authority, input.Context.Binding);
		test.settle();
		test.Host.dispatch(input);
		test.settle();
		expect(test.Processes.Starts == 1U && test.NativeSessions.Appended.size() == 1U && test.NativeSessions.Appended.front().Answered == test.Processes.AssistantItems.back(), "durable tour history stores the same terminal item the public tour consumes, excluding preliminary narration");
	}

	// [[BPR-2582]]. The 512 disjoint trees share neither seeds nor names.
	// Join every task before inspecting the result or removing the root.
	auto native_project_groups(const std::filesystem::path& aRoot, const bool aRemove) -> std::uintmax_t
	{
		const auto started = std::chrono::steady_clock::now();
		// Parallel hard-link metadata updates cost more than creating
		// separate empty files on APFS. Windows benefits from disjoint
		// workers and short lists of links to a shared empty file.
#if defined(__APPLE__)
		constexpr auto workers      = 1U;
		constexpr auto namesPerFile = 1U;
#else
		constexpr auto workers      = 4U;
		constexpr auto namesPerFile = 64U;
#endif
		auto jobs = std::array<std::future<std::uintmax_t>, workers>{ };
		for (auto lane = 0U; lane < workers; ++lane) {
			jobs[lane] = std::async(std::launch::async, [&aRoot, lane, aRemove] {
				auto entries = std::uintmax_t{ };
				for (auto group = lane; group < 512U; group += workers) {
					const auto directory = aRoot / ("group-" + std::to_string(group));
					if (aRemove) {
						entries += std::filesystem::remove_all(directory);
						continue;
					}
					if (!std::filesystem::create_directory(directory)) {
						throw std::runtime_error{ "could not create a private entry group" };
					}
					++entries;
					// Keep each file's list of links short. The directory still
					// has 513 real names, independent of how they share data.
					auto seed = std::filesystem::path{ };
					for (auto item = 0U; item < 513U; ++item) {
						const auto path = directory / ("entry-" + std::to_string(item));
						if (item % namesPerFile == 0U) {
							if (!tests::create_sparse_file(path, 0U)) {
								throw std::runtime_error{ "could not create an empty entry seed" };
							}
							seed = path;
						} else {
							std::filesystem::create_hard_link(seed, path);
						}
						++entries;
					}
				}
				return entries;
			});
		}
		auto total = std::uintmax_t{ };
		for (auto& job : jobs) {
			total += job.get();
		}
		const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - started);
		std::cout << (aRemove ? "native-entry-fixture:cleanup_ms=" : "native-entry-fixture:setup_ms=") << elapsed.count() << '\n'
				  << std::flush;
		return total;
	}

	void native_project_size_does_not_gate_first_or_continued_turns(const bool aManyEntries = false)
	{
		const auto root    = tests::make_scratch_directory("bpr-native-large-project");
		auto       cleanup = tests::scratch_guard{ root };
		const auto check   = [&](const bool aCondition, const std::string_view aMessage) {
			if (!aCondition) {
				auto error = std::error_code{ };
				std::filesystem::remove_all(root, error);
				cleanup.release();
			}
			expect(aCondition, aMessage);
		};
		const auto pressure = root / "owned-large-project-file";
		const auto length   = aManyEntries ? 0ULL : 16ULL * 1024ULL * 1024ULL * 1024ULL + 1ULL;
		check(tests::create_sparse_file(pressure, length), "make an owned project file without filling the disk");
		if (aManyEntries) {
			// Count successful directory and empty-file creation calls,
			// including every link to a shared file on Windows and Linux.
			const auto entries = 1U + native_project_groups(root, false);
			check(entries == 263169U && entries > 262144U, "the entry fixture actually exceeds the former profile limit");
			std::cout << "native-entry-fixture:created_entries=" << entries << " logical_bytes=0\n"
					  << std::flush;
		}
		auto test                 = harness{ root };
		auto input                = request(core::git_host_id{ 1 }, core::claude_stream_json_profile_id);
		input.NativeAgentIdentity = "large-project-incarnation";
		input.NativeScope         = "tour:1:0:0:0";
		test.Host.observe(input.ApplicationSession, input.Authority, input.Context.Binding);
		test.settle();
		test.Host.dispatch(input);
		test.settle();
		check(test.Processes.Starts == 1U && test.Workspaces.Starts == 1U && test.Projection.Finished.back().Outcome == application::agent_run_outcome::success,
			  "a first native turn admits a workspace neighbourhood beyond the former project-size bounds");
		test.Host.dispatch(input);
		test.settle();
		check(test.Processes.Starts == 2U && test.Workspaces.Starts == 1U && test.Workspaces.Inspections == 1U,
			  "the continued turn validates its exact workspace without scanning or replacing the project");
		input.NativeScope = "tour:1:0:1:0";
		test.Host.dispatch(input);
		test.settle();
		check(test.Processes.Starts == 3U && test.Workspaces.Starts == 1U && test.Workspaces.Cleanups == 0U
				  && std::filesystem::file_size(pressure) == length,
			  "another native scope still starts, with existing large work preserved and no project-size cap");
#if !defined(_WIN32)
		std::filesystem::remove(pressure);
		const auto unrelated = root / "unrelated-session-directory";
		std::filesystem::create_directory(unrelated);
		std::filesystem::permissions(unrelated, std::filesystem::perms::none);
		test.Host.dispatch(input);
		test.settle();
		std::filesystem::permissions(unrelated, std::filesystem::perms::owner_all);
		check(test.Processes.Starts == 4U && test.Workspaces.Starts == 1U && test.Workspaces.Inspections == 3U,
			  "an unrelated unreadable directory is not scanned before continuing the selected valid workspace");
#endif
		if (aManyEntries) {
			check(native_project_groups(root, true) == 263168U, "all 512 real groups and their entries survived the native turns and were removed");
			std::cout << "native-entry-fixture:removed_groups=512\n";
		}
	}

	/// [[BPR-2118]]. A continued native turn launches with the guard the
	/// inspection hands back, not the copy the conversation stored: after a
	/// remount only the journal's durable identity still matches the file.
	void continued_turn_launches_with_the_reattached_guard()
	{
		auto test                 = harness{ };
		test.Workspaces.Guard     = application::agent_workspace_lifetime_guard{ .Path = "/tmp/fixture-ownership.jsonl", .FileIdentity = { 1U, 16777229U, 0U, 3U } };
		auto input                = request(core::git_host_id{ 1 }, core::claude_stream_json_profile_id);
		input.NativeAgentIdentity = "reattach-incarnation";
		input.NativeScope         = "agent-tab";
		test.Host.observe(input.ApplicationSession, input.Authority, input.Context.Binding);
		test.settle();
		test.Host.dispatch(input);
		test.settle();
		expect(test.Processes.Starts == 1U && test.Processes.LastRequest->WorkspaceLifetimeGuard == test.Workspaces.Guard,
			   "the first native turn launches with the guard materialization made");
		const auto reattached           = application::agent_workspace_lifetime_guard{ .Path = "/tmp/fixture-ownership.jsonl", .FileIdentity = { 1U, 0x1122334455667788U, 0x99AABBCCDDEEFF00U, 3U } };
		test.Workspaces.ReattachedGuard = reattached;
		test.Host.dispatch(input);
		test.settle();
		expect(test.Processes.Starts == 2U && test.Workspaces.Inspections == 1U && test.Processes.LastRequest->WorkspaceLifetimeGuard == reattached,
			   "the continued turn launches with the inspected guard identity, not the stored one");
	}

	/// [[BPR-2153]], RFC-BPR-0126 AC05. A running native turn takes a
	/// correction on its own connection; nothing else does, and each says why.
	/// [[BPR-2153]], RFC-BPR-0126 AC05. A running native turn takes a
	/// correction for its own run on its own connection; nothing else does,
	/// and each refusal says why.
	void a_running_native_turn_takes_a_correction_and_others_say_why()
	{
		auto test                 = harness{ };
		auto input                = request(core::git_host_id{ 1U }, core::claude_stream_json_profile_id);
		input.NativeAgentIdentity = "agent-a";
		input.NativeScope         = "agent-tab";
		test.Host.observe(input.ApplicationSession, input.Authority, input.Context.Binding);
		test.settle();
		const auto none = application::agent_invocation_projection_identity{ };
		expect(test.Host.steer_support(none) == core::agent_steer_support::not_running, "with nothing running there is nothing to steer");
		auto       receipts = std::vector<application::agent_steer_receipt>{ };
		const auto answer   = [&receipts](const application::agent_steer_receipt& aReceipt) { receipts.push_back(aReceipt); };
		test.Host.steer(none, "too early", answer);
		test.settle();
		expect(receipts.size() == 1U && receipts.back().Disposition == core::agent_steer_disposition::unsent && receipts.back().Support == core::agent_steer_support::not_running && test.Processes.Steered.empty(),
			   "a correction with no running turn is answered unsent, and starts nothing");
		receipts.clear();

		auto supports             = std::vector<core::agent_steer_support>{ };
		auto ran                  = application::agent_invocation_projection_identity{ };
		test.Processes.AfterStart = [&] {
			expect(!test.Projection.AdmittedIdentities.empty(), "the run was admitted before it started");
			ran        = test.Projection.AdmittedIdentities.back();
			auto other = ran;
			other.InvocationGeneration += 1U;
			// Claude has not said its version yet: unknown, never assumed.
			test.Processes.SteerSupport = core::agent_steer_support::version_unknown;
			supports.push_back(test.Host.steer_support(ran));
			test.Host.steer(ran, "too soon", answer);
			test.Processes.SteerSupport = core::agent_steer_support::available;
			supports.push_back(test.Host.steer_support(ran));
			supports.push_back(test.Host.steer_support(other));
			test.Host.steer(other, "for an ended run", answer);
			test.Host.steer(ran, "   ", answer);
			test.Host.steer(ran, std::string(core::maximum_chat_message_bytes + 1U, 'x'), answer);
			test.Host.steer(ran, "Look at b.cpp instead", answer);
		};
		// The connection could not correlate the correction: the run says so.
		test.Processes.Steers = core::agent_steer_tally{ .Unknown = 1U };
		// [[BPR-2153]]: and the run's result keeps the steered message.
		test.Processes.AssistantItems = { "First part. ", "Second part." };
		test.Processes.SteeredInputs  = { { .Identity = "steer-identity", .Text = "Look at b.cpp instead", .AfterItems = 1U, .AfterSteps = 3U, .Disposition = core::agent_steer_disposition::unknown } };
		test.Host.dispatch(input);
		test.settle();
		expect(supports == std::vector<core::agent_steer_support>{ core::agent_steer_support::version_unknown, core::agent_steer_support::available, core::agent_steer_support::other_run },
			   "support is the active run's, by the version its runtime reported");
		expect(!test.Processes.SupportAsked.empty() && test.Processes.SupportAsked.back().Conversation == test.Processes.LastRequest->NativeConversation, "the port is asked about the run's own connection");
		using core::agent_steer_disposition;
		using core::agent_steer_support;
		const auto refused = [&receipts](const std::size_t aIndex, const agent_steer_support aWhy) {
			return receipts.size() > aIndex && receipts[aIndex].Disposition == agent_steer_disposition::unsent && receipts[aIndex].Support == aWhy && !core::agent_steer_unavailable_words(aWhy).empty();
		};
		expect(refused(0U, agent_steer_support::version_unknown), "before the version is known it is refused with words");
		expect(refused(1U, agent_steer_support::other_run), "a correction for another run is refused, never sent into this one");
		expect(refused(2U, agent_steer_support::empty_text) && refused(3U, agent_steer_support::text_too_long), "empty and over-long text are refused by name");
		expect(receipts.size() == 5U && receipts[4].Disposition == agent_steer_disposition::sent && receipts[4].Identity == "steer-identity", "the run's own correction is answered on the decision lane");
		expect(test.Processes.Steered.size() == 1U && test.Processes.Steered.front().Text == "Look at b.cpp instead" && test.Processes.Steered.front().Conversation == test.Processes.LastRequest->NativeConversation
				   && test.Processes.Steered.front().NativeTurn == test.Processes.LastRequest->NativeTurn,
			   "only that one reaches the process port: the exact run's connection and native turn, text only");
		expect(!test.Projection.Finished.empty() && test.Projection.Finished.back().SteerDeliveryUnknown && test.Projection.Finished.back().Steers.Unknown == 1U,
			   "an uncorrelated correction reaches the presentation with the run's result, for the queue to pause on");
		expect(test.Host.steer_support(ran) == agent_steer_support::not_running, "once the turn ended, nothing is steerable");
		// Named: GCC 15 misreads a braced temporary inside a && chain as dangling (BPR-2215).
		const auto steered = std::vector<application::agent_steered_message>{ { .Text = "Look at b.cpp instead", .At = std::string{ "First part. " }.size(), .AfterSteps = 3U, .Disposition = core::agent_steer_disposition::unknown } };
		expect(!test.NativeSessions.Appended.empty() && test.NativeSessions.Appended.back().Steered == steered,
			   "the native history keeps the steered message, where it went in, with its state");

		auto terminal = harness{ };
		terminal.Host.observe(core::application_session_id{ 1U }, authority(core::git_host_id{ 1U }), binding(core::git_host_id{ 1U }));
		terminal.settle();
		auto support                  = agent_steer_support::not_running;
		auto other                    = std::vector<application::agent_steer_receipt>{ };
		terminal.Processes.AfterStart = [&] {
			const auto run = terminal.Projection.AdmittedIdentities.back();
			support        = terminal.Host.steer_support(run);
			terminal.Host.steer(run, "a correction", [&other](const application::agent_steer_receipt& aReceipt) { other.push_back(aReceipt); });
		};
		terminal.Host.dispatch(request(core::git_host_id{ 1U }, core::external_terminal_profile_id));
		terminal.settle();
		expect(support == agent_steer_support::protocol && other.size() == 1U && other.front().Support == agent_steer_support::protocol && terminal.Processes.Steered.empty() && terminal.Processes.SupportAsked.empty(),
			   "a driver with no steering channel keeps Queue and says why, and its port is not even asked");
	}

	/// [[BPR-2153]]. An agent runtime's Steer on the session queue host: a
	/// message handed to the shown run leaves the queue; one the connection
	/// later finds it cannot write comes back first in line, with why; one
	/// the shown run can't take goes next with the words.
	void a_runtime_steer_hands_off_or_gives_the_message_back()
	{
		for (const auto late : { false, true }) {
			auto test                 = harness{ };
			auto input                = request(core::git_host_id{ 1U }, core::claude_stream_json_profile_id);
			input.NativeAgentIdentity = "agent-a";
			input.NativeScope         = "agent-tab";
			test.Host.observe(input.ApplicationSession, input.Authority, input.Context.Binding);
			test.settle();
			// [[BPR-2152]]. The queue host claims the message and stores it
			// before its runner hands it to the runtime's Steer.
			struct steering_runner final : public application::agent_turn_runner_port
			{
				auto                                                                                     state(const std::string&) -> core::queue_agent override { return core::queue_agent::busy; }
				auto                                                                                     start(const std::string&, const core::queued_entry&) -> application::queued_admission override { return { }; }
				auto                                                                                     steer(const std::string& aSession, const core::queued_entry& aEntry) -> std::optional<std::string> override { return Steer(aSession, aEntry); }
				std::function<std::optional<std::string>(const std::string&, const core::queued_entry&)> Steer;
			};
			auto runner   = steering_runner{ };
			auto queue    = application::agent_queue_host{ { .Runner = &runner } };
			auto shown    = std::optional<application::agent_invocation_projection_identity>{ };
			auto returned = std::vector<std::string>{ };
			auto steer    = application::agent_runtime_steer({
				.Support  = [&test](const application::agent_invocation_projection_identity& aRun) { return test.Host.steer_support(aRun); },
				.Steer    = [&test](const application::agent_invocation_projection_identity& aRun, std::string aText, application::agent_invocation_host::steer_answer aAnswer) { test.Host.steer(aRun, std::move(aText), std::move(aAnswer)); },
				.Queue    = &queue,
				.Shown    = [&shown] { return shown; },
				.Returned = [&returned](const std::string&, const std::string& aWhy) { returned.push_back(aWhy); },
			});
			runner.Steer  = steer;
			auto answers  = std::vector<std::optional<std::string>>{ };
			expect(queue.enqueue("s", core::queued_input{ .Scope = "message", .Label = "first", .Text = "Look at b.cpp instead" }) == core::queue_refusal::none
					   && queue.enqueue("s", core::queued_input{ .Scope = "message", .Label = "other", .Text = "Then the tests" }) == core::queue_refusal::none,
				   "two messages wait");
			const auto first = queue.queue("s")->Entries.front();
			answers.push_back(steer("s", first));
			if (late) {
				test.Processes.SteerAnswer = { .Disposition = core::agent_steer_disposition::unsent, .Support = core::agent_steer_support::not_running };
			}
			test.Processes.AfterStart = [&] {
				shown       = test.Projection.AdmittedIdentities.back();
				auto handed = std::optional<application::agent_queue_steer_result>{ };
				expect(queue.steer("s", first.Id, std::nullopt, [&handed](const application::agent_queue_steer_result& aResult) { handed = aResult; }) == core::queue_refusal::none, "Steer is pressed");
				answers.push_back(handed && handed->Sent ? std::nullopt : std::optional{ handed ? handed->Why : std::string{ "not told" } });
				answers.push_back(steer("s", core::queued_entry{ .Id = 99U, .Input = core::queued_input{ .QuickAsk = "explain" } }));
			};
			test.Host.dispatch(input);
			test.settle();
			expect(answers.size() == 3U && answers[0] && answers[0]->starts_with(core::agent_steer_unavailable_words(core::agent_steer_support::not_running)) && answers[0]->ends_with("The message goes next, right after this answer."),
				   "with no run shown, the words say why and that it goes next");
			expect(!answers[1], "the shown run takes it");
			expect(answers[2] && answers[2]->starts_with("A quick ask is written when it is sent"), "a quick ask can't steer");
			expect(test.Processes.Steered.size() == 1U && test.Processes.Steered.front().Text == "Look at b.cpp instead", "only the typed message reached the turn, once");
			if (late) {
				const auto& entries = queue.queue("s")->Entries;
				expect(returned.size() == 1U && returned.front().starts_with(core::agent_steer_unavailable_words(core::agent_steer_support::not_running)), "an unsent hand-off says why");
				expect(entries.size() == 2U && entries.front().Id == first.Id && entries.front().State == core::queued_state::queued, "and the same message is back, first in line, never lost or duplicated");
			} else {
				const auto& entries = queue.queue("s")->Entries;
				expect(returned.empty() && entries.size() == 2U && entries.front().State == core::queued_state::sent && entries.front().Claim && !entries.front().Claim->Receipt.empty(),
					   "a written hand-off is Sent under its input identity until its run settles it ([[BPR-2152]])");
			}
		}
	}

	void pr_workspace_is_shared_across_scopes_agents_and_windows()
	{
		auto test                 = harness{ };
		auto other                = harness{ owned_root(), &test.NativeSessions };
		auto input                = request(core::git_host_id{ 1U }, core::claude_stream_json_profile_id);
		input.NativeAgentIdentity = "agent-a";
		input.NativeScope         = "agent-tab";
		test.Host.observe(input.ApplicationSession, input.Authority, input.Context.Binding);
		other.Host.observe(input.ApplicationSession, input.Authority, input.Context.Binding);
		test.settle();
		other.settle();
		test.Processes.AfterStart = [&] {
			auto competing                = input;
			competing.NativeScope         = "tour:1:0:4:0";
			competing.NativeAgentIdentity = "agent-b";
			other.Host.dispatch(competing);
			other.settle();
			expect(other.Processes.Starts == 0U && other.Workspaces.Starts == 0U
					   && other.Projection.Finished.back().RefusalReason.find("Another agent") != std::string::npos,
				   "another window/provider cannot start or materialize while this shared workspace has a turn");
			test.Host.cancel();
		};
		test.Host.dispatch(input);
		test.settle();
		test.Processes.AfterStart = { };
		const auto initial        = test.Processes.LastRequest->NativeConversation;
		const auto path           = test.Processes.LastRequest->WorkingDirectory;
		for (const auto& scope : { "tour:1:0:1:0", "tour:1:0:4:10", "tour:1:0:4:11" }) {
			input.NativeScope         = scope;
			input.NativeAgentIdentity = "agent-b";
			test.Host.dispatch(input);
			test.settle();
			expect(test.Workspaces.Starts == 1U && test.Workspaces.Cleanups == 0U
					   && test.Processes.LastRequest->WorkingDirectory == path
					   && test.Processes.LastRequest->NativeConversation != initial
					   && test.Processes.LastRequest->NativeHandle.empty(),
				   "distinct stops and agents get separate native conversations in the same files/Git directory");
		}
		other.Host.dispatch(input);
		other.settle();
		expect(other.Processes.Starts == 1U && other.Workspaces.Starts == 0U && other.Processes.LastRequest->WorkingDirectory == path,
			   "the next explicit turn in another window reuses the tree after turn ownership releases");
		const auto scope                 = application::native_scope_key(input.Authority, input.NativeAgentIdentity, input.NativeScope);
		auto&      legacy                = test.NativeSessions.Records.at(scope);
		legacy.Workspace->Workspace.Path = "/different-legacy-tree";
		test.Host.dispatch(input);
		test.settle();
		expect(test.Processes.Starts == 4U && test.Workspaces.Cleanups == 0U
				   && test.Projection.Finished.back().RefusalReason.find("Choose New session") != std::string::npos
				   && legacy.Workspace->Workspace.Path == "/different-legacy-tree",
			   "legacy conflict preserves both trees and refuses silent native working-directory retargeting");
		legacy.Workspace.reset();
		legacy.Handle.clear();
		legacy.Replay          = true;
		input.TranscriptReplay = true;
		test.Host.dispatch(input);
		test.settle();
		expect(test.Processes.Starts == 5U && test.Workspaces.Starts == 1U && test.Workspaces.Cleanups == 0U
				   && test.Processes.LastRequest->WorkingDirectory == path && test.Processes.LastRequest->NativeHandle.empty(),
			   "explicit prose replay shares PR files without acquiring source native memory");
	}

	void shared_workspace_identity_isolates_authority_and_source()
	{
		for (auto dimension = 0U; dimension < 11U; ++dimension) {
			auto test                 = harness{ };
			auto input                = request(core::git_host_id{ 1U }, core::claude_stream_json_profile_id);
			input.NativeScope         = "agent-tab";
			input.NativeAgentIdentity = "original-agent";
			test.Host.observe(input.ApplicationSession, input.Authority, input.Context.Binding);
			test.settle();
			test.Host.dispatch(input);
			test.settle();
			switch (dimension) {
			case 0U: input.Authority.Profile = core::host_profile_id{ 11U }; break;
			case 1U: input.Authority.Account = core::github_account_id{ 41U }; break;
			case 2U: input.Authority.Viewer = core::github_viewer_actor_id{ 51U }; break;
			case 3U: input.Authority.ProfileRevision = core::github_profile_revision{ 21U }; break;
			case 4U:
				input.Authority.Repository       = core::repository_id{ 102U };
				input.Context.Binding.Repository = input.Authority.Repository;
				break;
			case 5U:
				input.Authority.PullRequest       = core::pull_request_id{ 203U };
				input.Context.Binding.PullRequest = input.Authority.PullRequest;
				break;
			case 6U:  input.Authority.HostAuthority = opaque<core::host_authority_fingerprint>(4U); break;
			case 7U:  input.Authority.Cache = opaque<core::repository_cache_scope_id>(4U); break;
			case 8U:  input.Authority.Scope = opaque<core::pull_request_authority_scope_id>(4U); break;
			case 9U:  input.Context.Binding.BaseOid = commit(3U); break;
			case 10U: input.Context.Binding.HeadOid = commit(3U); break;
			default:  break;
			}
			// A new conversation cannot acquire another authority or source's tree.
			input.NativeAgentIdentity = "new-agent";
			test.Host.observe(input.ApplicationSession, input.Authority, input.Context.Binding);
			test.settle();
			test.Host.dispatch(input);
			test.settle();
			expect(test.Processes.Starts == 2U && test.Workspaces.Starts == 2U && test.NativeSessions.SharedWorkspaces.size() == 2U,
				   "separate profile/account/repository/PR/source and authority fingerprints never share a source tree");
		}
	}

	void native_storage_failures_remain_private()
	{
		for (const auto mode : { 0, 1, 2, 3 }) {
			auto test                      = harness{ };
			auto input                     = request(core::git_host_id{ 1 }, core::claude_stream_json_profile_id);
			input.NativeAgentIdentity      = "storage-incarnation";
			input.NativeScope              = "agent-tab";
			test.NativeSessions.FailSelect = mode == 0;
			test.NativeSessions.FailStore  = mode == 1;
			test.NativeSessions.FailAppend = mode == 2;
			if (mode == 3) {
				test.Processes.AfterStart = [&test] { test.NativeSessions.FailStore = true; };
			}
			test.Host.observe(input.ApplicationSession, input.Authority, input.Context.Binding);
			test.settle();
			test.Host.dispatch(input);
			test.settle();
			expect(test.Projection.Finished.size() == 1U && test.Projection.Finished.back().Outcome == application::agent_run_outcome::private_storage_failure,
				   "native select, pre-send store, append and post-send store failures retain private_storage_failure");
			expect(test.Processes.Starts == (mode < 2 ? 0U : 1U), "storage fault's submission boundary stays truthful");
		}
	}

	void native_workspace_and_identity_survive_window_activation()
	{
		auto       test           = harness{ };
		const auto hostId         = core::git_host_id{ 1 };
		auto       input          = request(hostId, core::claude_stream_json_profile_id);
		input.NativeAgentIdentity = "incarnation-a";
		input.NativeScope         = "agent-tab";
		test.Host.observe(input.ApplicationSession, input.Authority, input.Context.Binding);
		test.settle();
		expect(test.Processes.Starts == 0U, "observing a review submits no native question");
		test.Host.dispatch(input);
		test.settle();
		if (test.Processes.Starts != 1U || test.Workspaces.Starts != 1U) {
			std::cerr << "native-workspace: processes=" << test.Processes.Starts << " workspaces=" << test.Workspaces.Starts << " refusals=";
			for (const auto& refusal : test.Projection.Refusals) {
				std::cerr << refusal << " | ";
			}
			std::cerr << " finished=";
			for (const auto& finished : test.Projection.Finished) {
				std::cerr << static_cast<int>(finished.Outcome) << " [" << finished.StandardError << "] ";
			}
			std::cerr << '\n';
		}
		expect(test.Processes.Starts == 1U && test.Workspaces.Starts == 1U && test.Workspaces.LastRequest->RetainForSession,
			   "first native question makes a session-owned workspace");
		expect(test.Workspaces.Cleanups == 0U && test.Host.is_quiescent(), "turn completion retains workspace while invocation quiesces");
		const auto identity = test.Processes.LastRequest->NativeConversation;
		test.Host.clear();
		input.ApplicationSession         = core::application_session_id{ 2 };
		input.Context.ApplicationSession = input.ApplicationSession;
		test.Host.observe(input.ApplicationSession, input.Authority, input.Context.Binding);
		test.settle();
		test.Host.dispatch(input);
		test.settle();
		expect(test.Processes.Starts == 2U && test.Workspaces.Starts == 1U && test.Workspaces.Inspections == 1U
				   && test.Processes.LastRequest->NativeConversation == identity && test.Processes.LastRequest->NativeHandle == "native-test-handle",
			   "new window activation reuses exact durable identity, handle and validated workspace");
		auto& saved       = test.NativeSessions.Records.begin()->second;
		saved.Pending     = true;
		const auto starts = test.Processes.Starts;
		test.Host.dispatch(input);
		test.settle();
		expect(test.Processes.Starts == starts && test.Projection.Finished.back().Outcome == application::agent_run_outcome::private_storage_failure,
			   "uncertain send is visible and never automatically retransmitted");
		saved.Pending                = false;
		test.Workspaces.InspectFails = true;
		for (const auto why : { application::agent_workspace_unavailable_reason::retained_unavailable,
								application::agent_workspace_unavailable_reason::retained_objects_missing,
								application::agent_workspace_unavailable_reason::inspection_output_limit,
								application::agent_workspace_unavailable_reason::inspection_timed_out }) {
			test.Workspaces.InspectReason = why;
			test.Log.Events.clear();
			test.Host.dispatch(input);
			test.settle();
			const auto& result = test.Projection.Finished.back();
			expect(test.Processes.Starts == starts && test.Workspaces.Starts == 1U && test.Workspaces.Cleanups == 0U,
				   "missing retained objects refuse without replacing or deleting changed workspace state");
			expect(result.Outcome == application::agent_run_outcome::workspace_unavailable && result.WorkspaceReason == why
					   && result.RefusalReason == result.StandardError && result.RefusalReason.find("workspace") != std::string::npos
					   && result.RefusalReason.find("PRIVATE_CANARY") == std::string::npos
					   && result.RefusalReason.find("tart a new session") == std::string::npos && result.RefusalReason.find("New session") == std::string::npos,
				   "retained inspection refuses with a safe visible workspace explanation, never private storage or raw Git text");
			expect(test.Log.Events.size() == 1U && test.Log.Events.front().Operation == application::diagnostic_operation::agent_workspace
					   && test.Log.Events.front().Outcome == application::diagnostic_outcome::failed
					   && test.Log.Events.front().Summary.State == application::diagnostic_summary_state::sanitized,
				   "every refused continuation leaves exactly one sanitized workspace terminal diagnostic");
			const auto diagnosis = core::parse_operation_diagnosis(test.Log.Events.front().Summary.text());
			expect(diagnosis && diagnosis->Action == core::operation_action::native_continuation
					   && diagnosis->Failure == application::operation_failure_of(application::agent_workspace_error{ application::agent_workspace_failure::unavailable, { }, why }),
				   "exportable stable diagnostic distinguishes missing objects, output limits and time limits");
		}
	}
}

namespace {
	/// RFC-BPR-0131 ([[BPR-2427]]). An Antigravity review runs only under a
	/// scope a recorded qualification admits here. With none nothing is made,
	/// started or sent. Review context only makes no checkout: an empty folder
	/// of BetterPullReview's own, the brief's patches as text and the
	/// record's launch arguments after `acp`. A conversation keeps the scope
	/// its first turn bound it to, so one whose scope is no longer qualified
	/// is refused with its history kept, and a deferred mode or the agent's
	/// own MCP configuration is refused before anything starts.
	void test_antigravity_review_scope()
	{
		const auto root     = tests::make_scratch_directory("bpr-antigravity-scope");
		auto       cleanup  = tests::scratch_guard{ root };
		const auto platform = application::current_agent_host_platform();
		const auto record   = [platform](const core::agent_review_scope aScope) {
			auto made            = core::antigravity_qualification{ };
			made.Platform        = platform;
			made.Scope           = aScope;
			made.Versions        = { "1.5.20-fixture" };
			made.LaunchArguments = { "--fixture-no-customizations" };
			return made;
		};
		const auto turn = [] {
			auto input                = request(core::git_host_id{ 1U }, core::antigravity_acp_profile_id);
			input.NativeAgentIdentity = "incarnation";
			input.NativeScope         = "agent-tab";
			auto brief                = core::review_brief_input{ .Title = "Bound the retry" };
			auto file                 = core::brief_changed_file{ };
			file.Path                 = "src/retry.cpp";
			file.Patch                = "@@ -1,2 +1,3 @@\n int attempts;\n+int limit;\n";
			brief.Files.push_back(std::move(file));
			input.Context.Brief = core::bound_review_brief(std::move(brief));
			return input;
		};
		const auto sent    = [](const application::agent_launch_request& aLaunch) { return aLaunch.Input + aLaunch.DeferredContext; };
		const auto refused = [](const harness& aTest, const std::string_view aWords) {
			return !aTest.Projection.Finished.empty() && aTest.Projection.Finished.back().Outcome == application::agent_run_outcome::failed_to_start
				&& aTest.Projection.Finished.back().RefusalReason.find(aWords) != std::string::npos && aTest.Projection.Finished.back().RefusalReason.find("Nothing was sent.") != std::string::npos;
		};

		// No qualified scope: nothing is made or started.
		{
			std::filesystem::create_directories(root / "shipped");
			auto test = harness{ root / "shipped" };
			test.Host.set_antigravity_qualifications({ }, platform);
			test.Host.observe(core::application_session_id{ 1U }, authority(core::git_host_id{ 1U }), binding(core::git_host_id{ 1U }));
			test.Host.dispatch(turn());
			test.settle();
			expect(test.Processes.Starts == 0U && test.Workspaces.Starts == 0U && refused(test, "hasn't been qualified for review on this computer"),
				   "with no qualified scope nothing is made or started, and no review content is sent");
		}

		// [[BPR-2429]]. A record naming BetterPullReview's own settings folder:
		// with no folder nothing starts; with one, the settings are written
		// first and the folder is named first after `acp`.
		{
			auto owned              = record(core::agent_review_scope::review_context);
			owned.OwnSettingsFolder = true;
			std::filesystem::create_directories(root / "unowned");
			auto bare = harness{ root / "unowned" };
			bare.Host.set_antigravity_qualifications({ owned }, platform);
			bare.Host.observe(core::application_session_id{ 1U }, authority(core::git_host_id{ 1U }), binding(core::git_host_id{ 1U }));
			bare.Host.dispatch(turn());
			bare.settle();
			expect(bare.Processes.Starts == 0U, "a record naming a folder starts nothing when the host has none");

			std::filesystem::create_directories(root / "owned");
			const auto folder = root / "owned" / "Profile Data" / "antigravity-v1";
			auto       test   = harness{ root / "owned" };
			test.Host.set_antigravity_qualifications({ owned }, platform, folder);
			test.Host.observe(core::application_session_id{ 1U }, authority(core::git_host_id{ 1U }), binding(core::git_host_id{ 1U }));
			test.Host.dispatch(turn());
			test.settle();
			expect(test.Processes.Starts == 1U, "under its own folder the review starts");
			const auto& launched = *test.Processes.LastRequest;
			const auto  acp      = std::ranges::find(launched.Arguments, std::string{ "acp" });
			expect(acp != launched.Arguments.end() && std::next(acp) != launched.Arguments.end() && *std::next(acp) == "--gemini-dir=" + folder.string(),
				   "the folder is named first after acp");
			auto in = std::ifstream{ folder / "antigravity-cli" / "settings.json", std::ios::binary };
			expect(std::string{ std::istreambuf_iterator<char>{ in }, std::istreambuf_iterator<char>{ } } == core::antigravity_settings_document(),
				   "BetterPullReview's settings are in the folder before the start");
		}

		// Review context only: no checkout, an empty folder, the patches as text.
		std::filesystem::create_directories(root / "context");
		auto test = harness{ root / "context" };
		test.Host.set_antigravity_qualifications({ record(core::agent_review_scope::review_context) }, platform);
		test.Host.observe(core::application_session_id{ 1U }, authority(core::git_host_id{ 1U }), binding(core::git_host_id{ 1U }));
		test.Host.dispatch(turn());
		test.settle();
		expect(test.Processes.Starts == 1U && test.Workspaces.Starts == 0U, "Review context only materializes no checkout");
		const auto& launched = *test.Processes.LastRequest;
		const auto  folder   = root / "context" / "review-context";
		expect(std::filesystem::path{ launched.WorkingDirectory } == folder && std::filesystem::is_directory(folder) && std::filesystem::is_empty(folder),
			   "it runs in an empty folder BetterPullReview owns: " + launched.WorkingDirectory);
		expect(launched.Qualification == record(core::agent_review_scope::review_context) && std::ranges::contains(launched.Arguments, std::string{ "--fixture-no-customizations" }),
			   "under its record, whose launch arguments it carries");
		expect(sent(launched).find("brief.workspace\treview_context_only\n") != std::string::npos && sent(launched).find("+int limit;") != std::string::npos
				   && sent(launched).find("brief.scope\tReview context only: you have no checkout") != std::string::npos && sent(launched).find("git diff ") == std::string::npos,
			   "the brief says Review context only and carries each file's patch; no diff command is named");
		const auto scope = application::native_scope_key(authority(core::git_host_id{ 1U }), "incarnation", "agent-tab");
		expect(test.NativeSessions.Records.contains(scope) && test.NativeSessions.Records.at(scope).ReviewScope == core::agent_review_scope::review_context && !test.NativeSessions.Records.at(scope).Workspace,
			   "the conversation is bound to Review context only, with no workspace");

		// The same conversation where only a checkout is qualified now: refused, history kept.
		test.Host.set_antigravity_qualifications({ record(core::agent_review_scope::checkout) }, platform);
		test.Host.dispatch(turn());
		test.settle();
		expect(test.Processes.Starts == 1U && test.Workspaces.Starts == 0U && refused(test, "This conversation runs in Review context only")
				   && refused(test, "Choose New session to ask in this pull request's read-only checkout instead"),
			   "a conversation whose scope is no longer qualified is refused, naming the scope that is");
		expect(test.NativeSessions.Records.contains(scope) && test.NativeSessions.Records.at(scope).ReviewScope == core::agent_review_scope::review_context,
			   "and keeps its binding and history");

		// A checkout conversation runs in the checkout; the patches stay home.
		{
			std::filesystem::create_directories(root / "checkout");
			auto checkout = harness{ root / "checkout" };
			checkout.Host.set_antigravity_qualifications({ record(core::agent_review_scope::review_context), record(core::agent_review_scope::checkout) }, platform);
			checkout.Host.observe(core::application_session_id{ 1U }, authority(core::git_host_id{ 1U }), binding(core::git_host_id{ 1U }));
			checkout.Host.dispatch(turn());
			checkout.settle();
			expect(checkout.Processes.Starts == 1U && checkout.Workspaces.Starts == 1U && checkout.Processes.LastRequest->Qualification->Scope == core::agent_review_scope::checkout
					   && sent(*checkout.Processes.LastRequest).find("+int limit;") == std::string::npos && sent(*checkout.Processes.LastRequest).find("brief.workspace\treview_context_only") == std::string::npos,
				   "where the checkout is qualified it is preferred, and the brief carries no patch");
			expect(checkout.NativeSessions.Records.at(scope).ReviewScope == core::agent_review_scope::checkout, "and the conversation is bound to it");
		}

		// The agent's own MCP configuration, and a deferred grant, refuse first.
		{
			std::filesystem::create_directories(root / "mcp");
			auto own = harness{ root / "mcp" };
			own.Host.set_antigravity_qualifications({ record(core::agent_review_scope::review_context) }, platform);
			own.Host.observe(core::application_session_id{ 1U }, authority(core::git_host_id{ 1U }), binding(core::git_host_id{ 1U }));
			auto asked       = turn();
			asked.McpServers = core::agent_mcp_servers::own;
			own.Host.dispatch(std::move(asked));
			own.settle();
			expect(own.Processes.Starts == 0U && refused(own, "Set MCP servers to Off"), "an entry using the agent's own MCP configuration must select Off first");
			auto granted          = turn();
			granted.ScratchFolder = true;
			own.Host.dispatch(std::move(granted));
			own.settle();
			expect(own.Processes.Starts == 0U && refused(own, "scratch folders, builds"), "a deferred grant cannot launch");
			// RFC-BPR-0132 AC03: Antigravity refuses own web search, refuses
			// unqualified Search only before starting anything, and launches
			// with --agent=bpr-review-search only where a record qualifies it.
			auto ownSearch      = turn();
			ownSearch.WebSearch = core::agent_web_search::own;
			own.Host.dispatch(std::move(ownSearch));
			own.settle();
			expect(own.Processes.Starts == 0U && refused(own, "doesn't offer Use the agent's own configuration"), "Antigravity refuses own web search before starting");
			auto unqualifiedSearch      = turn();
			unqualifiedSearch.WebSearch = core::agent_web_search::search_only;
			own.Host.dispatch(std::move(unqualifiedSearch));
			own.settle();
			expect(own.Processes.Starts == 0U && refused(own, "hasn't been qualified for review"), "Antigravity Search only refuses when only an Off record exists");
			auto searchRecord              = record(core::agent_review_scope::review_context);
			searchRecord.LaunchArguments   = { "--include-default-customizations=false", "--sandbox", "--agent=bpr-review-search" };
			searchRecord.OwnSettingsFolder = true;
			searchRecord.WebSearch         = core::agent_web_search::search_only;
			own.Host.set_antigravity_qualifications({ record(core::agent_review_scope::review_context), searchRecord }, platform, root / "search-settings");
			auto qualifiedSearch      = turn();
			qualifiedSearch.WebSearch = core::agent_web_search::search_only;
			own.Host.dispatch(std::move(qualifiedSearch));
			own.settle();
			expect(own.Processes.Starts == 1U && own.Processes.LastRequest
					   && std::ranges::contains(own.Processes.LastRequest->Arguments, std::string{ "--agent=bpr-review-search" })
					   && std::filesystem::exists(root / "search-settings" / "config/agents/bpr-review-search/agent.md"),
				   "qualified Search only writes bpr-review-search/agent.md and launches with --agent=bpr-review-search");
		}

		// The folder Review context only runs in must be empty.
		std::ofstream{ folder / "left-behind.txt" } << "written\n";
		auto fresh                         = turn();
		fresh.NativeStartAtCurrentRevision = true;
		test.NativeSessions.Records.erase(scope);
		test.Host.set_antigravity_qualifications({ record(core::agent_review_scope::review_context) }, platform);
		test.Host.dispatch(std::move(fresh));
		test.settle();
		expect(test.Processes.Starts == 1U && !test.Projection.Finished.empty() && test.Projection.Finished.back().RefusalReason.find("should be empty and is not") != std::string::npos,
			   "a folder something wrote in is refused, kept for the reviewer to look at");
	}
} // namespace

auto main(const int aCount, char** aArguments) -> int
{
	if (aCount == 2 && std::string_view{ aArguments[1] } == "--large-entry-project") {
		native_project_size_does_not_gate_first_or_continued_turns(true);
		std::cout << "native-large-entry-project:pass\n";
		return EXIT_SUCCESS;
	}
	expect(aCount == 1, "only the dedicated entry course takes an argument");
	native_workspace_and_identity_survive_window_activation();
	shared_workspace_identity_isolates_authority_and_source();
	a_running_native_turn_takes_a_correction_and_others_say_why();
	a_runtime_steer_hands_off_or_gives_the_message_back();
	pr_workspace_is_shared_across_scopes_agents_and_windows();
	continued_turn_launches_with_the_reattached_guard();
	native_storage_failures_remain_private();
	native_project_size_does_not_gate_first_or_continued_turns();
	test_tour_history_keeps_the_terminal_answer_item();
	test_a_pinned_conversation_offers_its_ways_back();
	test_a_conversation_moves_to_the_latest_head();
#if defined(_WIN32)
	test_a_windows_launch_carries_no_grant();
#else
	test_the_grant_reaches_the_launch_and_the_folder_goes_with_the_turn();
#endif
	test_explicit_settings_cross_the_existing_invocation_host();
	test_reopened_replay_uncertainty_is_visible_without_native_workspace();
	test_session_admission_answers_later_and_admits_one_turn();
	test_ghes_policy_permits_codex_and_a_refusal_precedes_effects();
	test_context_refusal_precedes_durable_admission();
	test_durable_admission_refusal_precedes_every_downstream_effect();
	test_latest_retained_session_uses_every_core_classification_without_retargeting();
	test_valid_dispatch_materializes_before_process_and_cleans_after_terminal();
	test_revision_movement_discards_result_and_still_cleans();
	test_superseded_dominates_mixed_cancellation_and_head_movement();
	test_prestart_workspace_failure_is_an_admitted_typed_terminal();
	test_projection_exceptions_never_escape_or_skip_cleanup();
	test_cancel_and_shutdown_before_effect_create_no_workspace_or_process();
	test_cancellation_is_unlosable_at_each_prelaunch_boundary_and_recovers();
	test_process_cancellation_uses_the_exact_invocation_token_and_recovers();
	test_projection_identity_and_queued_destruction_are_safe();
	test_destruction_cancels_running_work_before_ports_can_die();
	test_reentrant_projection_destruction_never_waits_on_itself();
	test_cleanup_refusal_sets_aside_exact_authority_and_releases_host();
	test_a_turn_after_a_refused_cleanup_runs_and_retries_it();
	test_shutdown_waits_for_a_set_aside_workspace();
	test_findings_reenter_once_with_the_sessions_own_binding();
	test_an_invalid_anchor_reenters_unanchored_rather_than_dropped();
	test_a_payload_after_an_accepted_head_move_arrives_stale();
	test_a_continued_turn_survives_the_binding_moving_under_it();
	test_a_fresh_turn_under_the_same_binding_change_is_superseded();
	test_a_promoted_finding_reaches_only_the_note_authority();
	test_workspace_probe_makes_and_removes_a_workspace_without_a_session();
	test_a_retirement_held_by_a_probe_is_told_when_the_probe_answers();
	test_workspace_probe_checks_a_retained_workspace_without_cloning();
	test_workspace_probe_keeps_the_workspace_for_the_first_turn();
	test_a_turn_is_kept_as_it_ended();
	test_the_brief_names_the_workspace_that_was_made();
	test_a_run_has_no_time_limit_unless_one_is_set();
	test_a_tour_prompt_past_the_chat_bound_reaches_the_agent_once();
	test_antigravity_review_scope();
	test_a_run_is_counted_for_insights_where_it_ran();
	std::cout << "agent-invocation-host-tests:pass\n";
	return EXIT_SUCCESS;
}
