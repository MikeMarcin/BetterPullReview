#include "bpr/application/device_authorization_application_host.hpp"
#include "bpr/application/github_read_admission.hpp"
#include "bpr/application/github_window_read_host.hpp"
#include "bpr/application/manual_executor.hpp"
#include "bpr/application/pull_request_freshness.hpp"
#include "bpr/application/pull_request_link_location.hpp"
#include "bpr/application/reference_page.hpp"
#include <algorithm>
#include <cstdlib>
#include <expected>
#include <iostream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
	using namespace bpr;
	void expect(bool aValue, const char* aMessage)
	{
		if (!aValue) {
			std::cerr << aMessage << '\n';
			std::exit(EXIT_FAILURE);
		}
	}
	struct transport final : application::github_account_transport_lease
	{ };
	struct diagnostics final : application::diagnostic_log_port
	{
		std::vector<application::diagnostic_event> Events;
		auto                                       record(const application::diagnostic_event& aEvent) noexcept -> application::diagnostic_log_status override
		{
			Events.push_back(aEvent);
			return application::diagnostic_log_status::available;
		}
		auto status() const noexcept -> application::diagnostic_log_status override { return application::diagnostic_log_status::available; }
	};
	struct reads final : application::github_pull_request_port
	{
		struct call
		{
			application::github_pull_request_provider_request   Request;
			application::github_pull_request_completion_handler Complete;
			application::github_pull_request_overview_handler   Overview{ };
		};
		std::vector<call> Calls;
		std::size_t       Cancellations = 0;
		void              fetch_pull_request(application::github_pull_request_provider_request   aRequest,
											 application::github_pull_request_completion_handler aComplete) override { Calls.push_back({ std::move(aRequest), std::move(aComplete) }); }
		void              cancel_pull_request(application::github_pull_request_provider_request) override { ++Cancellations; }
		void              fetch_pull_request_with_observations(application::github_pull_request_provider_request   aRequest,
															   application::github_pull_request_completion_handler aComplete,
															   application::github_pull_request_progress_handler,
															   application::github_pull_request_overview_handler aOverview) override
		{
			Calls.push_back({ std::move(aRequest), std::move(aComplete), std::move(aOverview) });
		}
		/// [[BPR-2316]]. The freshness probes asked, each answered by the course.
		std::vector<std::pair<application::github_freshness_request, application::github_freshness_handler>> Probes;
		void                                                                                                 probe_freshness(application::github_freshness_request aRequest, application::github_freshness_handler aDone) override
		{
			Probes.emplace_back(std::move(aRequest), std::move(aDone));
		}
	};
	struct epoch_handoffs final : application::github_epoch_handoff_port
	{
		std::vector<application::epoch_force_push_observation> ForcePushes;
		application::epoch_timeline_availability               Availability
			= application::epoch_timeline_availability::unavailable;
		std::size_t                                             AcceptCount  = 0U;
		std::size_t                                             PrepareCount = 0U;
		core::request_generation                                PullRequestGeneration;
		bool                                                    ThrowPreparation = false;
		std::optional<application::accepted_pull_request_shape> Shape;
		core::git_commit_oid                                    Base;
		core::comparison_base_basis                             Basis = core::comparison_base_basis::merge_base;

		void prepare_runtime() override
		{
			++PrepareCount;
			if (ThrowPreparation) {
				throw std::runtime_error{ "optional preparation refused" };
			}
		}
		void accept(application::accepted_pull_request_handoff aHandoff) override
		{
			Base                  = aHandoff.Base;
			Basis                 = aHandoff.BaseBasis;
			Shape                 = aHandoff.Shape;
			ForcePushes           = std::move(aHandoff.ForcePushes);
			Availability          = aHandoff.TimelineAvailability;
			PullRequestGeneration = aHandoff.PullRequestGeneration;
			++AcceptCount;
		}
		std::vector<application::pull_request_authority_invalidation> Invalidations;
		void                                                          invalidate(application::pull_request_authority_invalidation aInvalidation) override { Invalidations.push_back(aInvalidation); }
	};
	auto session() -> application::github_profile_session
	{
		application::github_profile_session result{
			.BprProfile = core::default_bpr_profile_id, .ApplicationSession = core::application_session_id{ 1 }, .ProfileAuthority = { .Profile = core::host_profile_id{ 1 }, .ProfileRevision = application::github_profile_revision{ 1 }, .Host = core::git_host_id{ 1 }, .Hostname = application::github_canonical_hostname{ "github.com" }, .ProbeContractRevision = application::github_probe_contract_revision{ 1 } }, .Session = { .Profile = core::host_profile_id{ 1 }, .Host = core::git_host_id{ 1 }, .Viewer = { .Account = core::github_account_id{ 1 }, .Node = application::github_actor_id{ "actor" }, .Login = "reader" }, .CapabilityEvidence = { .Revision = core::capability_revision{ 1 }, .ContractVersion = 1 } }, .Generation = core::github_identity_generation{ 1 }, .CapabilityEvidence = { .Authority = { .Profile = core::host_profile_id{ 1 }, .ProfileRevision = application::github_profile_revision{ 1 }, .Host = core::git_host_id{ 1 }, .Account = core::github_account_id{ 1 }, .ProbeContractRevision = application::github_probe_contract_revision{ 1 } }, .Revision = core::capability_revision{ 1 } }, .AccountTransport = std::make_shared<transport>()
		};
		return result;
	}
	[[nodiscard]] auto
	snapshot(const application::github_pull_request_provider_request& aRequest)
		-> application::github_pull_request_snapshot
	{
		return {
			.Profile = aRequest.Context.Profile,
			.Host    = aRequest.Context.Host,
			.Account = aRequest.Context.Account,
			.Viewer  = {
				.Actor = aRequest.Viewer.Node,
				.Login = aRequest.Viewer.Login,
			},
			.Snapshot   = core::provider_snapshot_id{ 91U },
			.Repository = {
				.Repository    = core::repository_id{ 71U },
				.Node          = application::github_node_id{ "repository-node" },
				.Owner         = aRequest.Context.Repository.Owner,
				.Name          = aRequest.Context.Repository.Name,
				.DefaultBranch = "main",
			},
			.PullRequest = {
				.PullRequest = core::pull_request_id{ 81U },
				.Repository  = core::repository_id{ 71U },
				.Number      = aRequest.Context.Number,
				.Node        = application::github_node_id{ "pull-request-node" },
				.Title       = "Host orchestration",
				.Body        = "Bounded.",
				.State       = application::github_pull_request_state::open,
				.Draft       = false,
				.Author      = std::nullopt,
				.BaseOid     = application::commit_oid{ "1111111111111111111111111111111111111111" },
				.HeadOid     = application::commit_oid{ "2222222222222222222222222222222222222222" },
				.BaseRef     = "main",
				.HeadRef     = "host",
			},
			.Files                     = { },
			.Commits                   = { },
			.Reviews                   = { },
			.ReviewThreadsAvailability = application::github_collection_availability::unavailable,
			.ReviewThreads             = { },
			.IssueComments             = { },
			.Checks                    = { },
			.SearchResults             = { },
			.CapabilityEvidence        = {
				.Capabilities    = aRequest.CapabilityEvidence.Capabilities,
				.Revision        = aRequest.CapabilityEvidence.Revision,
				.ReadShape       = aRequest.CapabilityEvidence.ReadShape,
				.ContractVersion = 1U,
			},
			.RateLimits = {
				.Core   = application::github_rate_limit_record{ application::github_rate_limit_resource::core, 5000U, 4999U, 100U },
				.Search = application::github_rate_limit_record{ application::github_rate_limit_resource::search, 30U, 29U, 100U },
			},
		};
	}

	struct overview_cache final : application::cached_review_overview_port
	{
		std::optional<core::cached_review_overview> Value;
		std::size_t                                 Saves = 0, Loads = 0;
		auto                                        load(const core::cached_review_key&, std::stop_token) -> std::optional<core::cached_review_overview> override
		{
			++Loads;
			return Value;
		}
		auto save(const core::cached_review_overview& aValue, std::stop_token) -> bool override
		{
			++Saves;
			Value = aValue;
			return true;
		}
	};
	struct historical_sources final : application::cached_review_source_port
	{
		std::vector<application::cached_review_source_request>    Requests;
		std::vector<application::cached_review_source_completion> Completions;
		std::vector<std::stop_token>                              Stops;
		auto                                                      read_cached_source(application::cached_review_source_request aRequest, std::stop_token aStop, application::cached_review_source_completion aCompletion) -> bool override
		{
			Requests.push_back(std::move(aRequest));
			Stops.push_back(aStop);
			Completions.push_back(std::move(aCompletion));
			return true;
		}
		void complete(std::size_t aIndex, bool aForeign = false)
		{
			const auto& request = Requests[aIndex];
			Completions[aIndex]({ .Path = request.File.Path, .BaseOid = std::string{ core::canonical_hex(request.Base).view() }, .HeadOid = aForeign ? std::string(40, '9') : std::string{ core::canonical_hex(request.Head).view() }, .Status = application::cached_source_status::available, .BaseText = "old text", .HeadText = "retained text" });
		}
	};
	void test_durable_overview_lifecycle()
	{
		reads                                               provider;
		application::manual_executor                        lane, effects;
		overview_cache                                      cache;
		historical_sources                                  sources;
		epoch_handoffs                                      epochs;
		std::vector<application::github_window_read_update> updates;
		application::github_window_read_host                host{
			{ core::default_bpr_profile_id, core::bpr_window_id{ 2 }, core::bpr_window_generation{ 1 } },
			core::application_session_id{ 2 },
			provider,
			lane,
			[&](const auto& aUpdate) { updates.push_back(aUpdate); },
			&epochs,
			nullptr,
			nullptr,
			nullptr,
			&cache,
			&effects,
			&sources
		};
		auto identity                                          = session();
		identity.CapabilityEvidence.Capabilities.ReviewThreads = core::github_capability_state::supported;
		identity.CapabilityEvidence.ReadShape.ReviewThreads    = true;
		identity.Session.CapabilityEvidence.Capabilities       = identity.CapabilityEvidence.Capabilities;
		identity.Session.CapabilityEvidence.ReadShape          = identity.CapabilityEvidence.ReadShape;
		expect(host.adopt(identity), "cache course adopts authenticated account");
		const auto                                   open = [&] { host.dispatch(core::open_pull_request_intent{ { "owner", "repo" }, core::pull_request_number{ 1 } }); };
		std::vector<application::github_file_record> serverFiles{
			{ .Path = "src/renamed.cpp", .PreviousPath = "old.cpp", .Change = application::github_file_change::renamed, .Additions = 9, .Deletions = 4 }
		};
		std::vector<application::github_review_thread_record> serverThreads{
			{ .Thread = application::github_thread_id{ "T1" }, .Path = "src/renamed.cpp", .Line = 7, .OriginalLine = 5, .DiffSide = application::github_diff_side::right, .Comments = { { .Comment = application::github_comment_id{ "C1" }, .Body = "Historical root", .Path = "src/renamed.cpp", .Line = 7 }, { .Comment = application::github_comment_id{ "C2" }, .ReplyTo = application::github_comment_id{ "C1" }, .Body = "Historical reply", .Path = "src/renamed.cpp", .Line = 7 } } }
		};
		auto       serverBase = std::string(40, '1'), serverHead = std::string(40, '2');
		const auto succeed = [&] {
			const auto call                = provider.Calls.back();
			auto       data                = snapshot(call.Request);
			data.Files                     = serverFiles;
			data.ReviewThreadsAvailability = call.Request.CapabilityEvidence.ReadShape.ReviewThreads ? application::github_collection_availability::available : application::github_collection_availability::unavailable;
			data.ReviewThreads             = serverThreads;
			data.RateLimits.Graphql        = application::github_rate_limit_record{ application::github_rate_limit_resource::graphql, 5000, 4999, 100 };
			data.PullRequest.BaseOid       = application::commit_oid{ serverBase };
			data.PullRequest.HeadOid       = application::commit_oid{ serverHead };
			// [[BPR-1560]]. GitHub named the merge base, here the recorded base;
			// without one nothing is retained for the offline source reader.
			data.MergeBaseOid          = application::commit_oid{ serverBase };
			data.MergeBaseTipOid       = application::commit_oid{ serverBase };
			data.MergeBaseAvailability = application::github_merge_base_availability::available;
			call.Complete(application::github_pull_request_success{ call.Request, std::move(data) });
			lane.drain();
		};
		const auto fail = [&](application::github_provider_failure aFailure = application::github_provider_failure::network) {
			for (unsigned attempt = 0; attempt < 3; ++attempt) {
				const auto call = provider.Calls.back();
				call.Complete(application::github_pull_request_error{ .Request = call.Request, .Error = { .Failure = aFailure } });
				lane.drain();
				if (!host.state().PendingPullRequest || effects.pending()) {
					break;
				}
			}
		};
		const auto cached = [&] { return !updates.empty() && updates.back().Presentation.CachedOverview.has_value(); };
		open();
		succeed();
		expect(host.accepted_snapshot() && cache.Saves == 0 && effects.pending() == 1, "only accepted snapshot schedules off-lane persistence");
		effects.drain();
		lane.drain();
		expect(cache.Saves == 1 && cache.Value && cache.Value->HeadOid == std::string(40, '2'), "saved overview retains exact accepted revision");
		open();
		fail();
		expect(!host.accepted_snapshot() && effects.pending() == 1 && !cached(), "failed read waits for off-lane cache observation");
		effects.drain();
		lane.drain();
		expect(cached() && !host.state().AcceptedSnapshot && !host.mutation_transport() && epochs.AcceptCount == 1,
			   "cached metadata publishes without current snapshot, mutation or epoch authority");
		expect(cache.Value->FileCatalogue && cache.Value->FileCatalogue->size() == 1
				   && cache.Value->FileCatalogue->front() == core::cached_review_file{ "src/renamed.cpp", "old.cpp", core::cached_file_change::renamed, 9, 4 }
				   && updates.back().Presentation.CachedOverview->FileCatalogue == cache.Value->FileCatalogue,
			   "cached catalogue preserves exact path provenance, operation and counts without live authority");
		expect(cache.Value->ReviewThreads && cache.Value->ReviewThreads->size() == 1
				   && cache.Value->ReviewThreads->front().Comments.back().ReplyTo == "C1"
				   && cache.Value->ReviewThreads->front().Comments.back().Body == "Historical reply"
				   && cache.Value->ReviewThreads->front().Line == 7U
				   && updates.back().Presentation.CachedOverview->ReviewThreads == cache.Value->ReviewThreads,
			   "exact thread roots, replies and anchors persist and project without live authority");
		host.read_cached_source("foreign.cpp");
		expect(sources.Requests.empty(), "unlisted source path is refused before effects");
		host.read_cached_source("src/renamed.cpp");
		expect(sources.Requests.size() == 1 && sources.Requests.back().Catalog.ExistingOnly && sources.Requests.back().File.PreviousPath == "old.cpp"
				   && sources.Requests.back().Catalog.Authority.Account == identity.Session.Viewer.Account,
			   "historical source warrant carries exact current reader, retained pair and rename provenance");
		sources.complete(0);
		expect(updates.back().Presentation.CachedSource && updates.back().Presentation.CachedSource->HeadText == "retained text" && !host.accepted_snapshot() && epochs.AcceptCount == 1 && !host.mutation_transport(), "historical source text publishes without live authority");
		host.read_cached_source("src/renamed.cpp");
		sources.complete(1, true);
		expect(updates.back().Presentation.CachedSource->Status == application::cached_source_status::unavailable && !updates.back().Presentation.CachedSource->HeadText, "foreign head completion cannot publish content");
		host.read_cached_source("src/renamed.cpp");
		host.cancel(bpr::application::pull_request_cancel_cause::reviewer);
		const auto cancelledCount = updates.size();
		sources.complete(2);
		expect(sources.Stops[2].stop_requested() && updates.size() == cancelledCount && host.is_quiescent(), "cancelled historical source completion drains without publication");
		open();
		fail();
		effects.drain();
		lane.drain();
		host.read_cached_source("src/renamed.cpp");
		expect(host.retire(identity), "retire during historical source read");
		const auto retiredCount = updates.size();
		sources.complete(3);
		expect(sources.Stops[3].stop_requested() && updates.size() == retiredCount && host.is_quiescent(), "old session historical source cannot publish into another account");
		identity.Generation = core::github_identity_generation{ identity.Generation.value() + 1 };
		expect(host.adopt(identity), "readopt for remaining lifecycle controls");
		open();
		fail(application::github_provider_failure::permission);
		expect(!cached() && effects.pending() == 0, "permission failure cannot expose historical metadata");
		open();
		fail();
		host.cancel(bpr::application::pull_request_cancel_cause::reviewer);
		effects.drain();
		lane.drain();
		expect(!cached() && host.is_quiescent(), "cancelled cache completion drains without publishing");
		open();
		fail();
		expect(host.retire(identity), "identity retirement cancels delayed cached result");
		effects.drain();
		lane.drain();
		expect(!cached() && host.is_quiescent(), "retired cache result cannot reach another session");
		identity.Generation = core::github_identity_generation{ identity.Generation.value() + 1 };
		expect(host.adopt(identity), "replacement generation adopted");
		cache.Value->Key.Account = core::github_account_id{ 99 };
		open();
		fail();
		effects.drain();
		lane.drain();
		expect(!cached(), "core refuses a cache port returning foreign account data");
		serverThreads.front().Comments.front().Body = "Changed server root";
		serverThreads.front().Resolved              = true;
		serverBase                                  = std::string(40, '3');
		serverHead                                  = std::string(40, '4');
		serverFiles                                 = { { .Path = "new-server.cpp", .Change = application::github_file_change::added, .Additions = 27 } };
		open();
		succeed();
		effects.drain();
		lane.drain();
		expect(host.accepted_snapshot() && !cached(), "reconnection adopts new server truth and clears cached presentation");
		expect(cache.Value->BaseOid == serverBase && cache.Value->HeadOid == serverHead
				   && cache.Value->FileCatalogue->front().Path == "new-server.cpp"
				   && cache.Value->FileCatalogue->front().Additions == 27
				   && cache.Value->ReviewThreads->front().Comments.front().Body == "Changed server root"
				   && cache.Value->ReviewThreads->front().Resolved,
			   "changed base/head and catalogue replace one historical observation atomically");
		serverThreads.clear();
		serverFiles.clear();
		open();
		succeed();
		effects.drain();
		lane.drain();
		open();
		fail();
		effects.drain();
		lane.drain();
		expect(cached() && updates.back().Presentation.CachedOverview->FileCatalogue
				   && updates.back().Presentation.CachedOverview->FileCatalogue->empty(),
			   "observed empty file catalogue survives cache admission");
		expect(updates.back().Presentation.CachedOverview->ReviewThreads && updates.back().Presentation.CachedOverview->ReviewThreads->empty(), "observed empty threads survive cache admission");
		serverThreads.push_back({ .Thread = application::github_thread_id{ "large" }, .Path = "file", .DiffSide = application::github_diff_side::right, .Comments = { { .Comment = application::github_comment_id{ "large-comment" }, .Body = std::string(64 * 1024 + 1, 'x'), .Path = "file" } } });
		for (std::size_t index = 0; index <= core::maximum_cached_files; ++index) {
			serverFiles.push_back({ .Path = "file" + std::to_string(index), .Change = application::github_file_change::modified });
		}
		open();
		succeed();
		effects.drain();
		lane.drain();
		expect(cache.Value->Files == serverFiles.size() && !cache.Value->FileCatalogue,
			   "oversized optional catalogue keeps current overview with unavailable files, never a truncated or old catalogue");
		expect(!cache.Value->ReviewThreads, "over-limit thread collection becomes unavailable without keeping old or partial threads");
		serverThreads.clear();
		expect(host.retire(identity), "retire thread-capable session");
		identity.Generation                                    = core::github_identity_generation{ identity.Generation.value() + 1 };
		identity.CapabilityEvidence.Capabilities.ReviewThreads = core::github_capability_state::unsupported;
		identity.CapabilityEvidence.ReadShape.ReviewThreads    = false;
		identity.Session.CapabilityEvidence.Capabilities       = identity.CapabilityEvidence.Capabilities;
		identity.Session.CapabilityEvidence.ReadShape          = identity.CapabilityEvidence.ReadShape;
		expect(host.adopt(identity), "adopt session without thread capability");
		open();
		succeed();
		effects.drain();
		lane.drain();
		expect(!cache.Value->ReviewThreads, "unobserved threads remain unavailable despite empty provider vector");
		open();
		fail();
		host.shutdown();
		effects.drain();
		lane.drain();
		expect(!cached() && host.is_quiescent(), "shutdown drains cached read and prevents presentation");
	}

	void test_provisional_checks_are_independent_and_bounded()
	{
		for (auto scenario = 0; scenario < 10; ++scenario) {
			reads                                               provider;
			application::manual_executor                        lane;
			epoch_handoffs                                      epochs;
			std::vector<application::github_window_read_update> updates;
			application::github_window_read_host                host{
				{ core::default_bpr_profile_id, core::bpr_window_id{ 2U }, core::bpr_window_generation{ 1U } },
				core::application_session_id{ 2U },
				provider,
				lane,
				[&](const auto& aUpdate) { updates.push_back(aUpdate); },
				&epochs
			};
			expect(host.adopt(session()), "checks fixture adopts its exact account");
			host.dispatch(core::open_pull_request_intent{ { "owner", "repo" }, core::pull_request_number{ 1U } });
			const auto call                      = provider.Calls.back();
			auto       data                      = snapshot(call.Request);
			data.PullRequest.ReportedCommitCount = 1U;
			auto metadata                        = application::github_pull_request_overview_observation{ call.Request.Context, data.Repository, data.PullRequest, 0U, std::nullopt, std::nullopt };
			auto check                           = application::github_check_record{ .Check = application::github_check_id{ "CI" }, .Name = "Build", .Status = application::github_check_status::completed, .Conclusion = application::github_check_conclusion::success };
			check.EvaluatedOid                   = data.PullRequest.HeadOid;
			auto observation                     = metadata;
			observation.Checks                   = application::github_pull_request_overview_observation::checks{
				.Records = { check }, .Runs = application::github_collection_availability::available, .Statuses = application::github_collection_availability::available
			};
			call.Overview(observation);
			expect(lane.pending() == 0U, "checks before metadata are refused without consuming their observation");
			call.Overview(metadata);
			lane.drain();
			auto files  = metadata;
			files.Files = std::vector<application::github_file_record>{ };
			if (scenario == 1) {
				call.Overview(files);
				lane.drain();
			}
			auto foreign               = observation;
			foreign.Context.Generation = core::request_generation{ 900U };
			call.Overview(foreign);
			expect(lane.pending() == 0U, "foreign checks do not consume current publication");
			auto& records = observation.Checks->Records;
			switch (scenario) {
			case 3:  records.front().EvaluatedOid = application::commit_oid{ std::string(40U, '9') }; break;
			case 4:  records.push_back(records.front()); break;
			case 5:  records.front().Status = static_cast<application::github_check_status>(255); break;
			case 6:  records.front().Description.assign(application::github_read_limits{ }.MaximumBodyBytes + 1U, 'x'); break;
			case 7:  records.resize(application::github_read_limits{ }.MaximumChecks + 1U, check); break;
			case 8:  observation.Checks->Runs = static_cast<application::github_collection_availability>(255); break;
			case 9:  observation.Files = std::vector<application::github_file_record>{ }; break;
			default: break;
			}
			for (auto repeat = 0; repeat < (scenario < 2 ? 1000 : 1); ++repeat) {
				call.Overview(observation);
			}
			expect(lane.pending() <= 1U, "check publications have one bounded lane task");
			if (scenario == 2) {
				host.cancel(application::pull_request_cancel_cause::reviewer);
			}
			lane.drain();
			const auto early = std::ranges::find_if(updates, [](const auto& aUpdate) { return aUpdate.Presentation.LoadingOverview && aUpdate.Presentation.LoadingOverview->Checks; });
			expect((early != updates.end()) == (scenario < 2), "only valid current results reach Overview");
			if (early != updates.end()) {
				const auto& shown = *early->Presentation.LoadingOverview->Checks;
				expect(shown.Checks.Passed == 1U && shown.CheckRows.size() == 1U && shown.CheckRows.front().Name == "Build"
						   && shown.CheckRows.front().Requirement == "Requirement still loading" && shown.ChecksComplete,
					   "complete results keep requirement loading distinct from check outcome");
				if (scenario == 0) {
					call.Overview(files);
					lane.drain();
				}
			}
			expect(!host.accepted_snapshot() && !host.state().AcceptedSnapshot && epochs.AcceptCount == 0U,
				   "provisional checks give no snapshot or epoch authority");
			call.Complete(application::github_pull_request_cancelled{ call.Request });
			lane.drain();
			call.Overview(observation);
			expect(lane.pending() == 0U, "late checks cannot revive terminal reads");
			host.shutdown();
			expect(host.is_quiescent(), "all check observation work drains");
		}
	}

	void test_provisional_people_and_merge_are_bounded()
	{
		for (const auto showPeople : { false, true }) {
			for (auto scenario = 0; scenario < 11; ++scenario) {
				reads                                               provider;
				application::manual_executor                        lane;
				epoch_handoffs                                      epochs;
				std::vector<application::github_window_read_update> updates;
				application::github_window_read_host                host{
					{ core::default_bpr_profile_id, core::bpr_window_id{ 2U }, core::bpr_window_generation{ 1U } },
					core::application_session_id{ 2U },
					provider,
					lane,
					[&](const auto& aUpdate) { updates.push_back(aUpdate); },
					&epochs
				};
				expect(host.adopt(session()), "independent status adopts its account");
				host.dispatch(core::open_pull_request_intent{ { "owner", "repo" }, core::pull_request_number{ 1U } });
				const auto call                      = provider.Calls.back();
				auto       data                      = snapshot(call.Request);
				data.PullRequest.ReportedCommitCount = 1U;
				auto metadata                        = application::github_pull_request_overview_observation{ call.Request.Context, data.Repository, data.PullRequest, 0U, std::nullopt, std::nullopt };
				auto observation                     = metadata;
				if (showPeople) {
					auto& people        = observation.People.emplace();
					people.Viewer       = data.Viewer;
					people.Availability = application::github_observation_availability::available;
					people.Commenters.push_back({ application::github_comment_id{ "comment" }, data.Viewer });
					people.Reviews.push_back({ 1U, application::github_review_id{ "review" }, data.Viewer, application::github_review_state::approved });
				} else {
					auto& merge        = observation.Merge.emplace();
					merge.Availability = application::github_observation_availability::available;
					merge.Assessment   = application::github_merge_assessment::clean;
				}
				call.Overview(observation);
				expect(lane.pending() == 0U, "each status part waits for metadata without spending its once-only publication");
				call.Overview(metadata);
				lane.drain();
				if (scenario == 1) {
					auto other = metadata;
					if (showPeople) {
						other.Merge.emplace();
					} else {
						other.People.emplace().Viewer = data.Viewer;
					}
					call.Overview(other);
					lane.drain();
				}
				auto foreign               = observation;
				foreign.Context.Generation = core::request_generation{ 99U };
				call.Overview(foreign);
				expect(lane.pending() == 0U, "foreign status observations are not queued");
				if (showPeople) {
					auto& people = *observation.People;
					switch (scenario) {
					case 3:  people.Commenters.push_back(people.Commenters.front()); break;
					case 4:  people.Commenters.front().Author->Login = "conflicting-login"; break;
					case 5:  people.Reviews.front().State = static_cast<application::github_review_state>(255); break;
					case 6:  people.Viewer.Login.assign(application::github_read_limits{ }.MaximumLoginBytes + 1U, 'x'); break;
					case 7:  people.Commenters.resize(application::github_read_limits{ }.MaximumTotalComments + 1U); break;
					case 10: people.Viewer.Actor = application::github_actor_id{ "foreign-viewer" }; break;
					case 8:  people.Availability = static_cast<application::github_observation_availability>(255); break;
					default: break;
					}
				} else {
					auto& merge = *observation.Merge;
					switch (scenario) {
					case 3:  merge.Assessment = static_cast<application::github_merge_assessment>(255); break;
					case 4:  merge.Availability = application::github_observation_availability::unobserved; break;
					case 5:  merge.Review = static_cast<application::github_review_decision>(255); break;
					case 6:  merge.Stale = true; break;
					case 7:  observation.PullRequest.Number = core::pull_request_number{ 999U }; break;
					case 10: observation.Context.Mode = core::github_access_mode::public_preview; break;
					case 8:  merge.Availability = static_cast<application::github_observation_availability>(255); break;
					default: break;
					}
				}
				if (scenario == 9) {
					observation.Files.emplace();
				}
				for (auto repeat = 0; repeat < 100; ++repeat) {
					call.Overview(observation);
				}
				expect(lane.pending() <= 1U, "independent status floods queue at most one task");
				if (scenario == 2) {
					host.cancel(application::pull_request_cancel_cause::reviewer);
				}
				lane.drain();
				const auto early = std::ranges::find_if(updates, [&](const auto& aUpdate) {
					const auto& shown = aUpdate.Presentation.LoadingOverview;
					return shown && (showPeople ? shown->People.has_value() : shown->Merge.has_value());
				});
				expect((early != updates.end()) == (scenario < 2), "only valid current people or merge facts reach the window");
				if (early != updates.end() && showPeople) {
					const auto& people = *early->Presentation.LoadingOverview->People;
					expect(people.Participants.size() == 1U && people.Participants.front().Viewer && people.Participants.front().Signoff == application::overview_signoff::approved,
						   "comment and review authors share the final participant-role policy");
				}
				expect(!host.accepted_snapshot() && !host.state().AcceptedSnapshot && epochs.AcceptCount == 0U,
					   "partial people and merge grant no snapshot, epoch or command authority");
				call.Complete(application::github_pull_request_cancelled{ call.Request });
				lane.drain();
				call.Overview(observation);
				expect(lane.pending() == 0U, "terminal status observations cannot revive a read");
				host.shutdown();
				expect(host.is_quiescent(), "status observations drain before shutdown");
			}
		}
	}

	void test_provisional_overview_is_bounded_and_never_authority()
	{
		reads                                               provider;
		application::manual_executor                        lane;
		epoch_handoffs                                      epochs;
		std::vector<application::github_window_read_update> updates;
		application::github_window_read_host                host{
			{ core::default_bpr_profile_id, core::bpr_window_id{ 2U }, core::bpr_window_generation{ 1U } },
			core::application_session_id{ 2U },
			provider,
			lane,
			[&](const auto& aUpdate) { updates.push_back(aUpdate); },
			&epochs
		};
		expect(host.adopt(session()), "progressive fixture accepts exact account session");
		const auto observation = [](const reads::call& aCall) {
			auto data                            = snapshot(aCall.Request);
			data.PullRequest.ReportedCommitCount = 5U;
			return application::github_pull_request_overview_observation{ aCall.Request.Context, data.Repository, data.PullRequest, 1523U, std::nullopt, std::nullopt };
		};
		host.dispatch(core::open_pull_request_intent{ { "owner", "repo" }, core::pull_request_number{ 1U } });
		const auto first           = provider.Calls.back();
		const auto before          = updates.size();
		auto       foreign         = observation(first);
		foreign.Context.Generation = core::request_generation{ 999U };
		first.Overview(foreign);
		expect(lane.pending() == 0U, "foreign observations do not consume the current request's single publication");
		for (auto n = 0; n < 1000; ++n) {
			first.Overview(observation(first));
		}
		expect(lane.pending() == 1U && updates.size() == before, "repeated provider observations retain one bounded decision-lane task");
		lane.drain();
		expect(updates.size() == before + 1U && updates.back().Presentation.LoadingOverview
				   && updates.back().Presentation.LoadingOverview->Title == "Host orchestration"
				   && updates.back().Presentation.LoadingOverview->ReportedFiles == 1523U
				   && !updates.back().Presentation.PullRequest && !host.accepted_snapshot() && epochs.AcceptCount == 0U,
			   "validated useful metadata is visible without snapshot, epoch or file authority");
		expect(updates.back().Presentation.LoadingOverview->Owner == "owner" && updates.back().Presentation.LoadingOverview->RepositoryName == "repo"
				   && updates.back().Presentation.LoadingOverview->Number == 1U && !updates.back().Presentation.LoadingOverview->Files,
			   "[[BPR-1842]] the metadata names its pull request for the title row, without files");
		{
			// [[BPR-1842]]. The complete file list follows once, as rows to read.
			auto       files  = observation(first);
			const auto listed = std::vector<application::github_file_record>{
				{ .Path = "src/a.cpp", .Change = application::github_file_change::modified, .Additions = 3U, .Deletions = 1U },
				{ .Path = "src/b.cpp", .PreviousPath = "src/old_b.cpp", .Change = application::github_file_change::renamed },
			};
			files.ReportedFiles = listed.size();
			files.Files         = listed;
			first.Overview(files);
			first.Overview(files);
			lane.drain();
			expect(updates.size() == before + 2U && updates.back().Presentation.LoadingOverview && updates.back().Presentation.LoadingOverview->Files
					   && updates.back().Presentation.LoadingOverview->Files->size() == listed.size()
					   && updates.back().Presentation.LoadingOverview->Files->front().Path == listed.front().Path
					   && !updates.back().Presentation.PullRequest && !host.accepted_snapshot() && epochs.AcceptCount == 0U,
				   "the file list is shown once, still without snapshot, epoch or file authority");
		}
		first.Complete(application::github_pull_request_error{ first.Request, { .Failure = application::github_provider_failure::unavailable } });
		lane.drain();
		first.Overview(observation(first));
		expect(lane.pending() == 0U && !host.accepted_snapshot(), "terminal failure rejects late metadata and never accepts partial content");
		host.dispatch(core::open_pull_request_intent{ { "owner", "other" }, core::pull_request_number{ 2U } });
		const auto second = provider.Calls.back();
		second.Overview(observation(second));
		host.cancel(bpr::application::pull_request_cancel_cause::reviewer);
		const auto afterCancel = updates.size();
		lane.drain();
		expect(updates.size() == afterCancel, "queued observations cannot revive a cancelled target");
		second.Complete(application::github_pull_request_cancelled{ second.Request });
		lane.drain();
		host.dispatch(core::open_pull_request_intent{ { "owner", "fresh" }, core::pull_request_number{ 3U } });
		const auto third   = provider.Calls.back();
		auto       invalid = observation(third);
		invalid.PullRequest.Title.assign(1025U, 'x');
		third.Overview(invalid);
		const auto beforeInvalid = updates.size();
		lane.drain();
		expect(updates.size() == beforeInvalid, "oversized metadata cannot reach the projection");
		third.Complete(application::github_pull_request_success{ third.Request, snapshot(third.Request) });
		lane.drain();
		expect(host.accepted_snapshot() && updates.back().Presentation.PullRequest && !updates.back().Presentation.LoadingOverview,
			   "only the complete validated terminal promotes authoritative content");
		host.dispatch(core::open_pull_request_intent{ { "owner", "last" }, core::pull_request_number{ 4U } });
		const auto fourth                      = provider.Calls.back();
		auto       wrongRepository             = observation(fourth);
		wrongRepository.PullRequest.Repository = core::repository_id{ 999U };
		fourth.Overview(wrongRepository);
		const auto beforeMismatch = updates.size();
		lane.drain();
		expect(updates.size() == beforeMismatch, "metadata cannot cross its exact repository relationship");
		host.shutdown();
		fourth.Complete(application::github_pull_request_cancelled{ fourth.Request });
		lane.drain();
		expect(host.is_quiescent(), "progressive publication accounts for all queued work");
	}

	/// [[BPR-1851]]. A refresh of the accepted pull request at the same head
	/// lays its conversation over the accepted snapshot as soon as the threads
	/// arrive and publishes it at once, without a new snapshot, an epoch
	/// handoff or command authority; a moved head, a first open or a
	/// conversation before its metadata shows nothing early.
	void test_refreshed_conversation_is_shown_before_the_refresh_ends(const bool aFilesFirst, const bool aDiscussionFirst)
	{
		reads                                               provider;
		application::manual_executor                        lane;
		epoch_handoffs                                      epochs;
		std::vector<application::github_window_read_update> updates;
		application::github_window_read_host                host{
			{ core::default_bpr_profile_id, core::bpr_window_id{ 3U }, core::bpr_window_generation{ 1U } },
			core::application_session_id{ 3U },
			provider,
			lane,
			[&](const auto& aUpdate) { updates.push_back(aUpdate); },
			&epochs
		};
		auto threaded                                          = session();
		threaded.CapabilityEvidence.ReadShape.ReviewThreads    = true;
		threaded.CapabilityEvidence.Capabilities.ReviewThreads = core::github_capability_state::supported;
		threaded.Session.CapabilityEvidence.ReadShape          = threaded.CapabilityEvidence.ReadShape;
		threaded.Session.CapabilityEvidence.Capabilities       = threaded.CapabilityEvidence.Capabilities;
		expect(host.adopt(threaded), "a session that reads review threads is adopted");
		const auto thread = [](std::vector<std::string> aBodies) {
			auto record     = application::github_review_thread_record{ };
			record.Thread   = application::github_thread_id{ "PRRT_1" };
			record.Path     = "src/a.cpp";
			record.Line     = 1U;
			record.DiffSide = application::github_diff_side::right;
			for (std::size_t index = 0U; index < aBodies.size(); ++index) {
				auto comment    = application::github_review_comment_record{ };
				comment.Comment = application::github_comment_id{ "PRRC_" + std::to_string(index + 1U) };
				if (index != 0U) {
					comment.ReplyTo = application::github_comment_id{ "PRRC_1" };
				}
				comment.Body = aBodies[index];
				comment.Path = "src/a.cpp";
				comment.Line = 1U;
				record.Comments.push_back(std::move(comment));
			}
			return record;
		};
		const auto accepted = [&](const reads::call& aCall) {
			auto data                      = snapshot(aCall.Request);
			data.ReviewThreadsAvailability = application::github_collection_availability::available;
			data.ReviewThreads             = { thread({ "Root" }) };
			data.RateLimits.Graphql        = application::github_rate_limit_record{ application::github_rate_limit_resource::graphql, 5000U, 4999U, 100U };
			return data;
		};
		const auto observe = [&](const reads::call& aCall, const std::optional<std::vector<std::string>>& aBodies, const std::string& aHead) {
			auto data                            = accepted(aCall);
			data.PullRequest.HeadOid             = application::commit_oid{ aHead };
			data.PullRequest.ReportedCommitCount = 5U;
			auto observation                     = application::github_pull_request_overview_observation{ aCall.Request.Context, data.Repository, data.PullRequest, 0U, std::nullopt, std::nullopt };
			if (aBodies) {
				auto conversation                      = application::github_pull_request_overview_observation::conversation{ };
				conversation.ReviewThreadsAvailability = application::github_collection_availability::available;
				conversation.ReviewThreads             = { thread(*aBodies) };
				observation.Conversation               = std::move(conversation);
			}
			return observation;
		};
		const auto discussion = [&](const reads::call& aCall, const std::string& aHead) {
			auto observation = observe(aCall, std::nullopt, aHead);
			auto comment     = application::github_issue_comment_record{ };
			comment.Comment  = application::github_comment_id{ "IC_1" };
			comment.Body     = "A PR-wide comment";
			observation.Discussion.emplace();
			observation.Discussion->IssueComments.push_back(std::move(comment));
			return observation;
		};
		const auto head = std::string(40U, '2');
		host.dispatch(core::open_pull_request_intent{ { "owner", "repo" }, core::pull_request_number{ 1U } });
		const auto opening = provider.Calls.back();
		// A first open has nothing to lay a conversation over.
		opening.Overview(observe(opening, std::nullopt, head));
		auto openingFiles  = observe(opening, std::nullopt, head);
		openingFiles.Files = std::vector<application::github_file_record>{ };
		opening.Overview(openingFiles);
		opening.Overview(observe(opening, std::vector<std::string>{ "Root", "Early" }, head));
		opening.Overview(discussion(opening, head));
		lane.drain();
		expect(std::ranges::none_of(updates, [](const auto& aUpdate) { return aUpdate.Presentation.ConversationRefreshed; }), "a first open shows no early conversation");
		opening.Complete(application::github_pull_request_success{ opening.Request, accepted(opening) });
		lane.drain();
		expect(host.accepted_snapshot() && epochs.AcceptCount == 1U, "the open is accepted");
		const auto snapshotId = host.accepted_snapshot()->Snapshot;

		host.dispatch(core::refresh_pull_request_intent{ });
		const auto refresh = provider.Calls.back();
		expect(refresh.Request.Context.ExpectedPullRequest.has_value(), "the refresh names the accepted pull request");
		// Before its metadata, a conversation is not admitted.
		refresh.Overview(observe(refresh, std::vector<std::string>{ "Root", "Reply" }, head));
		refresh.Overview(discussion(refresh, head));
		refresh.Overview(observe(refresh, std::nullopt, head));
		lane.drain();
		expect(std::ranges::none_of(updates, [](const auto& aUpdate) { return aUpdate.Presentation.ConversationRefreshed; }), "no conversation before its metadata");
		host.dispatch(core::refresh_pull_request_intent{ });
		const auto second = provider.Calls.back();
		second.Overview(observe(second, std::nullopt, head));
		auto files  = observe(second, std::nullopt, head);
		files.Files = std::vector<application::github_file_record>{ };
		if (aFilesFirst) {
			second.Overview(files);
		}
		const auto before = updates.size();
		if (aDiscussionFirst) {
			second.Overview(discussion(second, head));
		}
		second.Overview(observe(second, std::vector<std::string>{ "Root", "Reply" }, head));
		second.Overview(observe(second, std::vector<std::string>{ "Root", "Reply", "Again" }, head));
		second.Overview(discussion(second, head));
		second.Overview(discussion(second, head));
		lane.drain();
		const auto refreshed = std::ranges::find_if(updates.begin() + static_cast<std::ptrdiff_t>(before), updates.end(), [](const auto& aUpdate) { return aUpdate.Presentation.ConversationRefreshed; });
		expect(refreshed != updates.end() && refreshed->Presentation.PullRequest && refreshed->Presentation.PreserveWindowNavigation
				   && !refreshed->Transition.AcceptedSnapshot && refreshed->Presentation.PullRequest->Snapshot == snapshotId,
			   "the refresh's conversation is published once, over the accepted snapshot, before the refresh ends");
		expect(host.accepted_snapshot() && host.accepted_snapshot()->Snapshot == snapshotId && host.accepted_snapshot()->ReviewThreads.size() == 1U
				   && host.accepted_snapshot()->ReviewThreads.front().Comments.size() == 2U && epochs.AcceptCount == 1U
				   && host.state().PendingPullRequest == second.Request.Context && host.accepted_snapshot()->IssueComments.size() == 1U
				   && host.accepted_snapshot()->IssueComments.front().Body == "A PR-wide comment",
			   "the accepted snapshot holds the new reply, keeps its identity, hands nothing to the epoch, and the refresh is still pending");
		expect(std::ranges::count_if(updates, [](const auto& aUpdate) { return aUpdate.Presentation.ConversationRefreshed; }) == 2, "at most one observation for each independent conversation collection per refresh");
		if (!aFilesFirst) {
			second.Overview(files);
			second.Overview(files);
			lane.drain();
			expect(host.accepted_snapshot()->ReviewThreads.front().Comments.size() == 2U
					   && std::ranges::count_if(updates.begin() + static_cast<std::ptrdiff_t>(before), updates.end(), [](const auto& aUpdate) { return aUpdate.Presentation.LoadingOverview && aUpdate.Presentation.LoadingOverview->Files; }) == 1,
				   "the independent file list is published once without replacing the early conversation");
		}
		auto completed          = accepted(second);
		completed.Snapshot      = core::provider_snapshot_id{ 92U };
		completed.ReviewThreads = { thread({ "Root", "Reply" }) };
		completed.IssueComments = host.accepted_snapshot()->IssueComments;
		second.Complete(application::github_pull_request_success{ second.Request, completed });
		lane.drain();
		expect(host.accepted_snapshot() && host.accepted_snapshot()->Snapshot == core::provider_snapshot_id{ 92U }, "the refresh's own acceptance follows as before");
		const auto afterCompletion = updates.size();
		second.Overview(discussion(second, head));
		lane.drain();
		expect(updates.size() == afterCompletion, "a terminal refresh admits no late PR discussion");

		host.dispatch(core::refresh_pull_request_intent{ });
		const auto invalid = provider.Calls.back();
		invalid.Overview(observe(invalid, std::nullopt, head));
		auto malformed                                      = discussion(invalid, head);
		malformed.Discussion->IssueComments.front().Comment = application::github_comment_id{ };
		const auto beforeInvalid                            = updates.size();
		invalid.Overview(malformed);
		lane.drain();
		expect(std::none_of(updates.begin() + static_cast<std::ptrdiff_t>(beforeInvalid), updates.end(), [](const auto& aUpdate) { return aUpdate.Presentation.ConversationRefreshed; }),
			   "an invalid PR comment never reaches the early projection");

		// A head that moved shows nothing early: the diff on screen is the old head's.
		host.dispatch(core::refresh_pull_request_intent{ });
		const auto moved = provider.Calls.back();
		moved.Overview(observe(moved, std::nullopt, std::string(40U, '3')));
		auto movedFiles  = observe(moved, std::nullopt, std::string(40U, '3'));
		movedFiles.Files = std::vector<application::github_file_record>{ };
		moved.Overview(movedFiles);
		const auto beforeMoved = updates.size();
		moved.Overview(observe(moved, std::vector<std::string>{ "Root", "Reply", "Moved" }, std::string(40U, '3')));
		moved.Overview(discussion(moved, std::string(40U, '3')));
		invalid.Overview(discussion(invalid, head));
		lane.drain();
		expect(std::none_of(updates.begin() + static_cast<std::ptrdiff_t>(beforeMoved), updates.end(), [](const auto& aUpdate) { return aUpdate.Presentation.ConversationRefreshed; })
				   && host.accepted_snapshot()->ReviewThreads.front().Comments.size() == 2U,
			   "a refresh whose head moved lays nothing over the accepted snapshot");
		host.shutdown();
		moved.Complete(application::github_pull_request_cancelled{ moved.Request });
		lane.drain();
		expect(host.is_quiescent(), "the refreshed conversation accounts for all queued work");
	}

	/// [[BPR-2316]]. The freshness probe is asked on the accepted read's
	/// authority, compared with the stamp of what was shown, and logged with
	/// its answer; nothing shown, a read under way or no answer is unknown.
	void test_the_freshness_probe_compares_with_what_was_shown()
	{
		reads                        provider;
		application::manual_executor lane;
		diagnostics                  log;
		auto                         host = std::make_unique<application::github_window_read_host>(
			core::bpr_window_context{ core::default_bpr_profile_id, core::bpr_window_id{ 2 }, core::bpr_window_generation{ 1 } },
			core::application_session_id{ 2 }, provider, lane, [](const auto&) { }, nullptr, nullptr, nullptr, &log);
		auto threaded                                          = session();
		threaded.CapabilityEvidence.ReadShape.ReviewThreads    = true;
		threaded.CapabilityEvidence.Capabilities.ReviewThreads = core::github_capability_state::supported;
		threaded.Session.CapabilityEvidence.ReadShape          = threaded.CapabilityEvidence.ReadShape;
		threaded.Session.CapabilityEvidence.Capabilities       = threaded.CapabilityEvidence.Capabilities;
		expect(host->adopt(threaded), "freshness fixture adopts authenticated session");
		auto       answers = std::vector<core::freshness_answer>{ };
		const auto ask     = [&] {
			host->probe_freshness([&answers](const core::freshness_answer aAnswer) { answers.push_back(aAnswer); });
			lane.drain();
		};
		const auto logged = [&log]() -> std::string {
			const auto found = std::ranges::find_if(log.Events.rbegin(), log.Events.rend(), [](const auto& aEvent) {
				return aEvent.Operation == application::diagnostic_operation::pull_request && aEvent.Outcome == application::diagnostic_outcome::response_received;
			});
			return found == log.Events.rend() ? std::string{ "none" } : std::string{ found->Summary.text() };
		};
		ask();
		expect(answers.size() == 1U && answers.back() == core::freshness_answer::unknown && provider.Probes.empty() && logged() == "freshness_probe=unknown",
			   "nothing shown: unknown, nothing asked, and logged");

		host->dispatch(core::open_pull_request_intent{ { "owner", "repo" }, core::pull_request_number{ 17U } });
		lane.drain();
		auto opened                             = provider.Calls.back();
		auto shownSnapshot                      = snapshot(opened.Request);
		shownSnapshot.PullRequest.UpdatedAt     = "2026-11-20T10:00:00Z";
		shownSnapshot.ReviewThreadsAvailability = application::github_collection_availability::available;
		auto shownThread                        = application::github_review_thread_record{ };
		shownThread.Thread                      = application::github_thread_id{ "PRRT_1" };
		shownThread.Path                        = "src/a.cpp";
		shownThread.Line                        = 1U;
		shownThread.DiffSide                    = application::github_diff_side::right;
		auto shownComment                       = application::github_review_comment_record{ };
		shownComment.Comment                    = application::github_comment_id{ "PRRC_1" };
		shownComment.Body                       = "Root";
		shownComment.Path                       = "src/a.cpp";
		shownComment.Line                       = 1U;
		shownThread.Comments.push_back(std::move(shownComment));
		shownSnapshot.ReviewThreads      = { shownThread };
		shownSnapshot.RateLimits.Graphql = application::github_rate_limit_record{ application::github_rate_limit_resource::graphql, 5000U, 4999U, 100U };
		opened.Complete(application::github_pull_request_success{ opened.Request, shownSnapshot });
		lane.drain();
		expect(host->accepted_snapshot().has_value(), "the pull request is shown");
		const auto shown = application::freshness_stamp_of(*host->accepted_snapshot());
		expect(shown.UpdatedAt == std::optional<std::string>{ "2026-11-20T10:00:00Z" } && shown.Head == std::string(40U, '2') && shown.State == "open" && shown.ThreadTotal == std::optional<std::uint32_t>{ 1U }
				   && shown.CheckRuns && shown.CheckRuns->empty() && !shown.Statuses,
			   "the shown stamp is the accepted read's: update time, head, state, threads and the checks it read");

		const auto answer = [&](std::optional<core::pull_request_stamp> aStamp) {
			ask();
			expect(!provider.Probes.empty(), "a probe is asked");
			const auto& asked = provider.Probes.back().first;
			expect(asked.Read.Context.Number == core::pull_request_number{ 17U } && asked.Repository == core::repository_id{ 71U } && asked.Read.Mode == core::github_access_mode::authenticated,
				   "on the accepted read's authority, for its repository");
			provider.Probes.back().second(std::move(aStamp));
			lane.drain();
			return answers.back();
		};
		expect(answer(shown) == core::freshness_answer::unchanged && logged() == "freshness_probe=unchanged", "the same stamp is unchanged, and logged so");
		auto moved      = shown;
		moved.UpdatedAt = "2026-11-20T10:05:00Z";
		expect(answer(moved) == core::freshness_answer::changed && logged() == "freshness_probe=changed", "a moved update time is changed");
		auto resolved                      = shown;
		resolved.Threads->front().Resolved = true;
		expect(answer(resolved) == core::freshness_answer::changed, "a resolved thread is changed");
		expect(answer(std::nullopt) == core::freshness_answer::unknown && logged() == "freshness_probe=unknown", "no answer is unknown");
		expect(core::parse_freshness_detail(logged()) == core::freshness_answer::unknown, "the line reads back");

		// An answer that arrives while a read runs is unknown; asked during
		// one, nothing is asked at all.
		ask();
		const auto late = provider.Probes.size();
		host->dispatch(core::refresh_pull_request_intent{ }, core::refresh_cause::return_to_window);
		lane.drain();
		provider.Probes.back().second(shown);
		lane.drain();
		expect(answers.back() == core::freshness_answer::unknown, "an answer that lands during a read is unknown");
		ask();
		expect(provider.Probes.size() == late && answers.back() == core::freshness_answer::unknown, "a probe asked during a read is unknown without a request");
		const auto refresh = provider.Calls.back();
		refresh.Complete(application::github_pull_request_success{ refresh.Request, shownSnapshot });
		lane.drain();
		host->shutdown();
	}

	/// [[BPR-1875]]. Every cancelled read's line names why it ended, and
	/// nothing else.
	void test_cancelled_read_names_its_cause()
	{
		reads                                               provider;
		application::manual_executor                        lane;
		diagnostics                                         log;
		std::vector<application::github_window_read_update> updates;
		auto                                                host = std::make_unique<application::github_window_read_host>(
			core::bpr_window_context{ core::default_bpr_profile_id, core::bpr_window_id{ 2 }, core::bpr_window_generation{ 1 } },
			core::application_session_id{ 2 }, provider, lane, [&updates](const auto& aUpdate) { updates.push_back(aUpdate); }, nullptr, nullptr, nullptr, &log);
		const auto identity = session();
		expect(host->adopt(identity), "cause fixture adopts authenticated session");
		auto       number = 0U;
		const auto open   = [&] {
			host->dispatch(core::open_pull_request_intent{ { "owner", "repo" }, core::pull_request_number{ ++number } });
			lane.drain();
			return provider.Calls.back();
		};
		const auto named = [&](const application::pull_request_cancel_cause aCause) {
			const auto& event = log.Events.back();
			return event.Operation == application::diagnostic_operation::pull_request && event.Outcome == application::diagnostic_outcome::cancelled
				&& event.Summary.State == application::diagnostic_summary_state::sanitized
				&& event.Summary.text() == "cancel_cause=" + std::string{ application::name(aCause) }
			&& application::parse_pull_request_cancel_detail(event.Summary.text()) == aCause;
		};
		// [[BPR-2315]]. A refresh's started line names what asked for it; an
		// opening's names nothing.
		const auto started = [&log]() -> std::string {
			const auto found = std::ranges::find_if(log.Events.rbegin(), log.Events.rend(), [](const auto& aEvent) {
				return aEvent.Operation == application::diagnostic_operation::pull_request && aEvent.Outcome == application::diagnostic_outcome::started;
			});
			return found == log.Events.rend() ? std::string{ "none" } : std::string{ found->Summary.text() };
		};
		const auto opened = open();
		expect(started().empty(), "an opening's started line names no cause");
		opened.Complete(application::github_pull_request_success{ opened.Request, snapshot(opened.Request) });
		lane.drain();
		for (const auto cause : { core::refresh_cause::activity, core::refresh_cause::return_to_window, core::refresh_cause::reviewer }) {
			host->dispatch(core::refresh_pull_request_intent{ }, cause);
			lane.drain();
			const auto call = provider.Calls.back();
			call.Complete(application::github_pull_request_success{ call.Request, snapshot(call.Request) });
			lane.drain();
			expect(started() == "refresh_cause=" + std::string{ core::name(cause) } && core::parse_refresh_cause_detail(started()) == cause,
				   "a refresh's started line names its cause");
		}
		// [[BPR-2088]]. An open asked while the pull request is refreshed
		// takes: the refresh is stopped and logged as superseded, then the
		// open is read as an ordinary opening.
		{
			const auto superseded = [&log] {
				return std::ranges::count_if(log.Events, [](const auto& aEvent) {
					return aEvent.Outcome == application::diagnostic_outcome::cancelled
						&& application::parse_pull_request_cancel_detail(aEvent.Summary.text()) == application::pull_request_cancel_cause::superseded;
				});
			};
			host->dispatch(core::refresh_pull_request_intent{ }, core::refresh_cause::publication);
			lane.drain();
			const auto cancellations = provider.Cancellations;
			const auto calls         = provider.Calls.size();
			const auto before        = superseded();
			const auto taken         = open();
			expect(provider.Cancellations == cancellations + 1U && superseded() == before + 1, "the refresh an open supersedes is stopped and logged as superseded");
			expect(provider.Calls.size() == calls + 1U && !taken.Request.Context.ExpectedPullRequest && taken.Request.Context.Number == core::pull_request_number{ number }
					   && host->state().PendingPullRequest == taken.Request.Context,
				   "the open is read as an ordinary opening");
			taken.Complete(application::github_pull_request_success{ taken.Request, snapshot(taken.Request) });
			lane.drain();
			expect(host->accepted_snapshot().has_value() && host->accepted_snapshot()->PullRequest.Number == core::pull_request_number{ number }, "the opened pull request is accepted");
		}
		static_cast<void>(open());
		host->cancel(application::pull_request_cancel_cause::reviewer);
		expect(named(application::pull_request_cancel_cause::reviewer), "Home's Cancel is named as the reviewer's");
		static_cast<void>(open());
		host->cancel(application::pull_request_cancel_cause::restoration);
		expect(named(application::pull_request_cancel_cause::restoration), "giving up a restoration is named as that");
		for (const auto source : { application::github_pull_request_cancel_source::stop_requested, application::github_pull_request_cancel_source::provider_closing,
								   application::github_pull_request_cancel_source::transport }) {
			const auto call = open();
			call.Complete(application::github_pull_request_cancelled{ .Request = call.Request, .Source = source });
			lane.drain();
			const auto expected = source == application::github_pull_request_cancel_source::stop_requested ? application::pull_request_cancel_cause::provider_stopped
				: source == application::github_pull_request_cancel_source::provider_closing               ? application::pull_request_cancel_cause::provider_closing
																										   : application::pull_request_cancel_cause::transport;
			expect(named(expected), "a provider's cancelled answer is named by its source");
		}
		static_cast<void>(open());
		host->dispatch(core::close_pull_request_intent{ });
		lane.drain();
		expect(named(application::pull_request_cancel_cause::review_closed), "closing the review is named as that");
		static_cast<void>(open());
		expect(host->retire(identity), "the session is retired while a read is in flight");
		expect(named(application::pull_request_cancel_cause::session_retired), "a retired session is named as that");
		auto replacement       = session();
		replacement.Generation = core::github_identity_generation{ 2 };
		expect(host->adopt(replacement), "a replacement session is adopted");
		static_cast<void>(open());
		host->shutdown();
		expect(named(application::pull_request_cancel_cause::window_closed), "a window shut down is named as that");
		for (const auto& event : log.Events) {
			if (event.Outcome == application::diagnostic_outcome::cancelled) {
				expect(application::parse_pull_request_cancel_detail(event.Summary.text()).has_value(), "every cancelled line names a cause");
			}
		}
		expect(!application::parse_pull_request_cancel_detail("cancel_cause=").has_value() && !application::parse_pull_request_cancel_detail("cancel_cause=elsewhere").has_value()
				   && !application::parse_pull_request_cancel_detail("reviewer").has_value(),
			   "only an exact known cause parses");
	}

	void test_safe_read_presentation_matches_accepted_state()
	{
		reads                                               provider;
		application::manual_executor                        lane;
		diagnostics                                         log;
		std::vector<application::github_window_read_update> updates;
		application::github_window_read_host                host{
			{ core::default_bpr_profile_id, core::bpr_window_id{ 2 }, core::bpr_window_generation{ 1 } },
			core::application_session_id{ 2 },
			provider,
			lane,
			[&updates](const auto& aUpdate) { updates.push_back(aUpdate); },
			nullptr,
			nullptr,
			nullptr,
			&log
		};
		expect(host.adopt(session()), "presentation fixture adopts authenticated session");
		host.dispatch(core::open_pull_request_intent{ { "owner", "repo" }, core::pull_request_number{ 1 } });
		const auto first = provider.Calls.back();
		expect(first.Request.Context.ApplicationSession == core::application_session_id{ 2U }
				   && first.Request.AuthenticationSession == session().ApplicationSession,
			   "window causal session and trusted authentication provenance remain distinct");
		auto accepted               = snapshot(first.Request);
		accepted.SearchAvailability = application::github_search_availability::result_limit;
		first.Complete(application::github_pull_request_success{ first.Request, accepted, application::diagnostic_paged_operation::list_reviews });
		expect(!host.take_review_preflight({ }), "provider-side preparation is unavailable before the decision lane admits the read");
		lane.drain();
		expect(log.Events.size() == 2U
				   && log.Events[0].Outcome == application::diagnostic_outcome::started
				   && log.Events[1].Outcome == application::diagnostic_outcome::succeeded
				   && log.Events[1].PagedOperation == application::diagnostic_paged_operation::list_reviews
				   && log.Events[1].Request == first.Request.Context.Request.value(),
			   "accepted load has one typed succeeded diagnostic");
		expect(host.accepted_snapshot().has_value() && updates.back().Presentation.PullRequest.has_value(), "a refused ancillary search still permits the accepted exact PR projection");
		const auto& shown = *updates.back().Presentation.PullRequest;
		expect(shown.Snapshot == host.accepted_snapshot()->Snapshot && shown.Repository == accepted.Repository.Repository
				   && shown.PullRequest == accepted.PullRequest.PullRequest && shown.Title == accepted.PullRequest.Title
				   && shown.Body == accepted.PullRequest.Body && shown.Number == accepted.PullRequest.Number
				   && shown.RateLimits.Core->Remaining == accepted.RateLimits.Core->Remaining,
			   "safe accepted fields match the exact authoritative snapshot");
		const auto handoff = host.lend_epoch_handoff(core::application_session_id{ 3 });
		expect(handoff.has_value(), "the accepted read exposes a matching scope");
		const auto scope = core::cached_review_key{ handoff->HostAuthority.bytes(), handoff->Profile, handoff->Host, handoff->Account, handoff->Locator, handoff->Number };
		auto       other = scope;
		other.Number     = core::pull_request_number{ 2 };
		expect(!host.take_review_preflight(other), "a mismatched scope cannot consume the prepared observation");
		const auto direct   = application::observe_review_preflight(scope, accepted);
		const auto prepared = host.take_review_preflight(scope);
		expect(prepared && prepared->Snapshot == direct.Snapshot && prepared->Account == direct.Account
				   && prepared->Head == direct.Head && prepared->Submitter == direct.Submitter
				   && prepared->Admitted == direct.Admitted && prepared->References == direct.References,
			   "the matching accepted scope gets the prepared observation");
		expect(!host.take_review_preflight(scope), "an admitted observation is transferred once");
		host.dispatch(core::open_pull_request_intent{ { "owner", "other" }, core::pull_request_number{ 2 } });
		expect(!host.accepted_snapshot() && !updates.back().Presentation.PullRequest,
			   "a replacement read clears raw snapshot and publishes no stale PR payload");
		const auto second = provider.Calls.back();
		const auto error  = application::github_provider_error{
			.Failure           = application::github_provider_failure::unavailable,
			.RetryAfterSeconds = 9U,
		};
		second.Complete(application::github_pull_request_error{ second.Request, error, application::diagnostic_paged_operation::list_pull_request_files });
		lane.drain();
		expect(log.Events.size() == 4U
				   && log.Events[3].Outcome == application::diagnostic_outcome::failed
				   && log.Events[3].PagedOperation == application::diagnostic_paged_operation::list_pull_request_files
				   && std::get<core::github_failure>(log.Events[3].GithubFailure) == core::github_failure::network
				   && log.Events[3].Summary.text().empty(),
			   "failed load retains mapped failure and last typed page without text");
		expect(updates.back().ProviderError == error && updates.back().Presentation.HostDiagnostics.size() == 1U
				   && updates.back().Presentation.HostDiagnostics.front().Reason == core::reason_for(core::github_failure::network)
				   && updates.back().Presentation.HostDiagnostics.front().RetryAfterSeconds == error.RetryAfterSeconds,
			   "accepted provider advisory maps typed failure and retry facts in the same update");
		host.dispatch(core::open_pull_request_intent{ { "owner", "repo" }, core::pull_request_number{ 3 } });
		const auto third   = provider.Calls.back();
		auto       invalid = snapshot(third.Request);
		invalid.PullRequest.Title.clear();
		third.Complete(application::github_pull_request_success{ third.Request, invalid, application::diagnostic_paged_operation::get_pull_request });
		lane.drain();
		expect(log.Events.size() == 6U
				   && log.Events[5].Outcome == application::diagnostic_outcome::failed
				   && std::holds_alternative<application::github_read_validation_error>(log.Events[5].GithubFailure)
				   && std::get<application::github_read_validation_error>(log.Events[5].GithubFailure) == application::github_read_validation_error::missing_required_text,
			   "snapshot refusal records validation error name in typed failure field");
		host.dispatch(core::open_pull_request_intent{ { "owner", "repo" }, core::pull_request_number{ 4 } });
		const auto fourth = provider.Calls.back();
		fourth.Complete(application::github_pull_request_error{
			fourth.Request,
			{ .Failure = application::github_provider_failure::malformed_response },
			application::diagnostic_paged_operation::list_reviews,
			application::github_read_validation_error::invalid_relationship,
			application::github_read_validation_error::relationship_actor_login,
		});
		lane.drain();
		expect(log.Events.size() == 8U
				   && log.Events[7].PagedOperation == application::diagnostic_paged_operation::list_reviews
				   && std::get<application::github_read_validation_error>(log.Events[7].GithubFailure) == application::github_read_validation_error::invalid_relationship
				   && log.Events[7].RelationshipDetail == application::github_read_validation_error::relationship_actor_login,
			   "provider-side validation refusal retains its exact typed name");
		for (const auto status : { 403U, 404U }) {
			host.dispatch(core::open_pull_request_intent{ { "owner", "repo" }, core::pull_request_number{ status } });
			const auto call = provider.Calls.back();
			call.Complete(application::github_pull_request_error{
				call.Request,
				{ .Failure                = application::github_provider_failure::permission,
				  .HttpStatus             = static_cast<std::uint16_t>(status),
				  .TransportFailureSource = application::diagnostic_transport_failure_source::http_response },
				application::diagnostic_paged_operation::get_repository,
			});
			lane.drain();
			const auto& event = log.Events.back();
			expect(event.Outcome == application::diagnostic_outcome::failed
					   && event.HttpStatus == status
					   && event.TransportFailureSource == application::diagnostic_transport_failure_source::http_response
					   && event.PagedOperation == application::diagnostic_paged_operation::get_repository
					   && std::get<core::github_failure>(event.GithubFailure) == core::github_failure::permission
					   && event.Summary.text().empty() && !host.accepted_snapshot(),
				   "GetRepository denial retains only status/source with unchanged permission refusal");
			expect(host.state().ActiveProfile == first.Request.Context.Profile
					   && host.state().Host == first.Request.Context.Host && host.state().Account == first.Request.Context.Account
					   && host.state().IdentityGeneration == first.Request.Context.IdentityGeneration
					   && host.state().AccessMode == core::github_access_mode::authenticated
					   && call.Request.AccountTransport == first.Request.AccountTransport
					   && call.Request.AuthenticationSession == first.Request.AuthenticationSession,
				   "403 and 404 refuse only the read, preserving the exact authenticated session and transport");
		}
		for (const auto& update : updates) {
			expect(update.Presentation.Transition && update.Presentation.Transition->Status == update.Transition.Status
					   && update.Presentation.Transition->PullRequest == update.Transition.PullRequest
					   && update.Presentation.Transition->Identity == update.Transition.Identity
					   && update.Presentation.Transition->Diagnostics == update.Transition.Diagnostics,
				   "every safe transition preserves exact status, clear, identity and diagnostics deltas");
			expect(!update.Presentation.Session, "read updates do not overwrite profile-owned session and grant presentation");
		}
		expect(!host.projection_delivery_failed(), "mapping and delivery stay inside the successful host boundary");
		host.dispatch(core::open_pull_request_intent{ { "owner", "repo" }, core::pull_request_number{ 1 } });
		const auto next  = provider.Calls.back();
		auto       fresh = snapshot(next.Request);
		fresh.Snapshot   = core::provider_snapshot_id{ 92U };
		next.Complete(application::github_pull_request_success{ next.Request, fresh });
		expect(!host.take_review_preflight(scope), "even an exact scope cannot read unadmitted preflight preparation");
		lane.drain();
		const auto after = host.take_review_preflight(scope);
		expect(after && after->Snapshot == fresh.Snapshot && after->Snapshot != accepted.Snapshot,
			   "a new acceptance at the same scope yields its own snapshot's preflight");
	}

	void test_runtime_preparation_does_not_accept_or_refuse_the_read()
	{
		for (const bool throws : { false, true }) {
			reads                        provider;
			application::manual_executor lane;
			epoch_handoffs               epochs;
			epochs.ThrowPreparation = throws;
			application::github_window_read_host host{
				{ core::default_bpr_profile_id, core::bpr_window_id{ 7 }, core::bpr_window_generation{ 1 } },
				core::application_session_id{ 2 },
				provider,
				lane,
				[](const auto&) { },
				&epochs
			};
			expect(host.adopt(session()) && epochs.PrepareCount == 0U, "adopting an account does not prepare Git");
			host.dispatch(core::open_pull_request_intent{ { "owner", "repo" }, core::pull_request_number{ 1 } });
			expect(epochs.PrepareCount == 1U && epochs.AcceptCount == 0U && provider.Calls.size() == 1U
					   && !host.accepted_snapshot(),
				   "preparation starts alongside the read without accepting snapshot authority");
			const auto call = provider.Calls.back();
			call.Complete(application::github_pull_request_success{ call.Request, snapshot(call.Request) });
			lane.drain();
			expect(host.accepted_snapshot() && epochs.AcceptCount == 1U,
				   "optional preparation failure cannot change the accepted read or its normal handoff");
			host.shutdown();
			lane.drain();
			expect(host.is_quiescent(), "prepared read drains normally");
		}
	}

	void test_initial_epoch_handoff_yields_to_the_window()
	{
		enum class action : std::uint8_t { single_page,
										   refresh,
										   close,
										   shutdown };
		for (const auto scenario : { action::single_page, action::refresh, action::close, action::shutdown }) {
			reads                                provider;
			application::manual_executor         lane;
			epoch_handoffs                       epochs;
			auto                                 publications = 0U;
			application::github_window_read_host host{
				{ core::default_bpr_profile_id, core::bpr_window_id{ 7 }, core::bpr_window_generation{ 1 } },
				core::application_session_id{ 2 },
				provider,
				lane,
				[&](const auto& aUpdate) { if (aUpdate.Presentation.PullRequest) { ++publications; } },
				&epochs,
			};
			expect(host.adopt(session()), "initial epoch course adopts an account");
			const auto open = [&](const std::size_t aPosts) {
				host.dispatch(core::open_pull_request_intent{ { "owner", "repo" }, core::pull_request_number{ 1 } });
				const auto call     = provider.Calls.back();
				auto       observed = snapshot(call.Request);
				for (std::size_t index = 0U; index < aPosts; ++index) {
					observed.IssueComments.push_back({
						.Comment = application::github_comment_id{ "comment-" + std::to_string(index) },
						.Body    = "A retained comment.",
					});
				}
				call.Complete(application::github_pull_request_success{ call.Request, std::move(observed) });
				lane.run_next();
				return call.Request.Context.Generation;
			};
			const auto generation = open(scenario == action::single_page ? 100U : 101U);
			expect(host.accepted_snapshot() && !host.state().PendingPullRequest && publications == 1U,
				   "the installed metadata is immediately published");
			if (scenario == action::single_page) {
				expect(epochs.AcceptCount == 1U && host.is_quiescent() && lane.posted_after_input() == 0U, "an initial review within a page composes in the same turn");
				continue;
			}
			expect(epochs.AcceptCount == 0U && lane.pending() == 1U && !host.is_quiescent(),
				   "the first large projection yields to input before epoch composition");
			// [[BPR-2660]]. Queued after input: a plain post ran in the same
			// event-loop turn as the publication on Linux and Windows.
			expect(lane.posted_after_input() == 1U, "the first epoch handoff is queued after input, not beside the publication");
			if (scenario == action::close || scenario == action::shutdown) {
				if (scenario == action::close) {
					host.dispatch(core::close_pull_request_intent{ });
				} else {
					host.shutdown();
				}
				lane.drain();
				expect(!host.accepted_snapshot() && epochs.AcceptCount == 0U
						   && epochs.Invalidations.size() == 1U && host.is_quiescent(),
					   "closing the review or window retires the published scope before the queued handoff");
				continue;
			}
			host.dispatch(core::refresh_pull_request_intent{ });
			expect(host.state().PendingPullRequest.has_value(), "a refresh can start in the gap");
			lane.run_next();
			expect(epochs.AcceptCount == 1U && epochs.PullRequestGeneration == generation && !host.is_quiescent(),
				   "a pending refresh keeps the accepted generation and authority");
			const auto refresh = provider.Calls.back();
			auto       next    = snapshot(refresh.Request);
			next.Snapshot      = core::provider_snapshot_id{ 92U };
			refresh.Complete(application::github_pull_request_success{ refresh.Request, next });
			lane.run_next();
			expect(epochs.AcceptCount == 2U && epochs.PullRequestGeneration == refresh.Request.Context.Generation && host.is_quiescent(),
				   "an accepted refresh of an active epoch composes in the completion turn");
			const auto reopened = open(101U);
			expect(epochs.AcceptCount == 3U && epochs.PullRequestGeneration == reopened && host.is_quiescent(),
				   "a subsequent large open with prior epoch history uses the original ordering");
		}
	}

	void test_timeline_evidence_reaches_epoch_handoff_without_blocking_live_read()
	{
		reads                                provider;
		application::manual_executor         lane;
		epoch_handoffs                       epochs;
		application::github_window_read_host host{
			{ core::default_bpr_profile_id, core::bpr_window_id{ 7 }, core::bpr_window_generation{ 1 } },
			core::application_session_id{ 2 },
			provider,
			lane,
			[](const auto&) { },
			&epochs
		};
		const auto identity = session();
		expect(host.adopt(identity), "timeline fixture adopts session");
		host.dispatch(core::open_pull_request_intent{ { "owner", "repo" }, core::pull_request_number{ 1 } });
		const auto first              = provider.Calls.back();
		auto       accepted           = snapshot(first.Request);
		accepted.TimelineAvailability = application::github_timeline_availability::available;
		accepted.ForcePushEvents.push_back({
			.EventId                   = 917U,
			.AfterHeadOid              = "3333333333333333333333333333333333333333",
			.CreatedAtUnixMilliseconds = 1'789'000'000'000LL,
		});
		first.Complete(application::github_pull_request_success{ first.Request, accepted });
		lane.drain();
		expect(epochs.AcceptCount == 1U && epochs.ForcePushes.size() == 1U
				   && epochs.ForcePushes.front().EventId == 917U
				   && epochs.Availability == application::epoch_timeline_availability::available,
			   "accepted timeline crosses the exact live epoch handoff");
		expect(epochs.Shape && epochs.Shape->FileCount == accepted.Files.size()
				   && epochs.Shape->ReturnedCommitCount == accepted.Commits.size()
				   && epochs.Shape->ReportedCommitCount == accepted.PullRequest.ReportedCommitCount,
			   "handoff count facts come from the accepted snapshot");

		host.dispatch(core::open_pull_request_intent{ { "owner", "repo" }, core::pull_request_number{ 2 } });
		const auto second             = provider.Calls.back();
		auto       degraded           = snapshot(second.Request);
		degraded.TimelineAvailability = application::github_timeline_availability::refused;
		second.Complete(application::github_pull_request_success{ second.Request, degraded });
		lane.drain();
		expect(epochs.AcceptCount == 2U && epochs.ForcePushes.empty()
				   && epochs.Availability == application::epoch_timeline_availability::refused,
			   "timeline refusal retains the live handoff without fabricated updates");
		const auto currentShape = epochs.Shape;
		host.dispatch(core::open_pull_request_intent{ { "owner", "repo" }, core::pull_request_number{ 3 } });
		const auto stale = provider.Calls.back();
		expect(host.retire(identity), "identity switch retires pending shape observation");
		auto replacement       = session();
		replacement.Generation = core::github_identity_generation{ 2 };
		expect(host.adopt(replacement), "replacement identity becomes active");
		stale.Complete(application::github_pull_request_success{ stale.Request, snapshot(stale.Request) });
		lane.drain();
		expect(epochs.AcceptCount == 2U && epochs.Shape == currentShape && !host.accepted_snapshot(),
			   "superseded snapshot cannot replace accepted shape");
	}

	/// [[BPR-1573]]. Close review: the host lets go of the accepted pull request
	/// as opening another one does (its epoch authority is invalidated once and
	/// its mutation transport revoked), stops a read in flight without
	/// publishing its late answer, and changes nothing when nothing is open.
	void test_close_review_releases_the_read()
	{
		reads                                               provider;
		application::manual_executor                        lane;
		epoch_handoffs                                      epochs;
		std::vector<application::github_window_read_update> updates;
		application::github_window_read_host                host{
			{ core::default_bpr_profile_id, core::bpr_window_id{ 9 }, core::bpr_window_generation{ 1 } },
			core::application_session_id{ 2 },
			provider,
			lane,
			[&updates](const auto& aUpdate) { updates.push_back(aUpdate); },
			&epochs
		};
		expect(host.adopt(session()), "close fixture adopts session");
		updates.clear();
		host.dispatch(core::close_pull_request_intent{ });
		expect(updates.size() == 1U && !updates.back().Transition.PullRequest && updates.back().Transition.Diagnostics.size() == 1U
				   && updates.back().Transition.Diagnostics.front().Code == core::github_reason_code::no_active_pull_request
				   && epochs.Invalidations.empty() && provider.Cancellations == 0U,
			   "a close with nothing open is refused and releases nothing");
		host.dispatch(core::open_pull_request_intent{ { "owner", "repo" }, core::pull_request_number{ 1 } });
		const auto first = provider.Calls.back();
		first.Complete(application::github_pull_request_success{ first.Request, snapshot(first.Request) });
		lane.drain();
		expect(epochs.AcceptCount == 1U && host.accepted_snapshot(), "the pull request is accepted with an epoch authority");
		updates.clear();
		host.dispatch(core::close_pull_request_intent{ });
		expect(epochs.Invalidations.size() == 1U && epochs.Invalidations.front().PullRequest == core::pull_request_id{ 81U }
				   && !host.accepted_snapshot() && !host.state().ActiveLocator && !host.state().PullRequest,
			   "close review invalidates the accepted epoch authority");
		expect(updates.size() == 1U && updates.back().Transition.PullRequest && !updates.back().Transition.PullRequest->Summary
				   && updates.back().Transition.Status && updates.back().Transition.Status->Status == core::github_status::session_ready,
			   "close review publishes a window with no pull request and its session kept");
		host.dispatch(core::open_pull_request_intent{ { "owner", "repo" }, core::pull_request_number{ 2 } });
		const auto pending = provider.Calls.back();
		const auto cancels = provider.Cancellations;
		host.dispatch(core::close_pull_request_intent{ });
		expect(provider.Cancellations == cancels + 1U && !host.state().PendingPullRequest, "close review stops the read in flight");
		updates.clear();
		pending.Complete(application::github_pull_request_success{ pending.Request, snapshot(pending.Request) });
		lane.drain();
		expect(updates.empty() && !host.accepted_snapshot() && epochs.AcceptCount == 1U && host.is_quiescent(),
			   "the closed read's late answer is neither published nor accepted");
		host.shutdown();
	}

	/// [[BPR-1560]]. A merge base GitHub named outlives a later failed read of
	/// it for the same head, recorded base and base branch, and never an
	/// answer that proves it stale: the base branch naming another merge base,
	/// or the pull request moving under the read. After such a refusal a
	/// failed read brings nothing back.
	void test_merge_base_carries_forward_only_across_failures()
	{
		reads                                provider;
		application::manual_executor         lane;
		epoch_handoffs                       epochs;
		application::github_window_read_host host{
			{ core::default_bpr_profile_id, core::bpr_window_id{ 8 }, core::bpr_window_generation{ 1 } },
			core::application_session_id{ 2 },
			provider,
			lane,
			[](const auto&) { },
			&epochs
		};
		expect(host.adopt(session()), "merge-base fixture adopts session");
		const auto mergeBase = std::string(40, 'a');
		const auto recorded  = std::string(40, '1');
		const auto answer    = [&](const application::github_merge_base_availability aAvailability) {
			const auto call = provider.Calls.back();
			auto       data = snapshot(call.Request);
			if (aAvailability == application::github_merge_base_availability::available) {
				data.MergeBaseOid    = application::commit_oid{ mergeBase };
				data.MergeBaseTipOid = application::commit_oid{ std::string(40, 'b') };
			}
			data.MergeBaseAvailability = aAvailability;
			call.Complete(application::github_pull_request_success{ call.Request, std::move(data) });
			lane.drain();
		};
		const auto from = [&](const std::string& aBase, const core::comparison_base_basis aBasis) {
			return epochs.Base == core::parse_git_commit_oid(aBase) && epochs.Basis == aBasis;
		};
		host.dispatch(core::open_pull_request_intent{ { "owner", "repo" }, core::pull_request_number{ 1 } });
		answer(application::github_merge_base_availability::available);
		expect(epochs.AcceptCount == 1U && from(mergeBase, core::comparison_base_basis::merge_base), "the named merge base is the comparison base");
		host.dispatch(core::refresh_pull_request_intent{ });
		answer(application::github_merge_base_availability::failed);
		expect(epochs.AcceptCount == 2U && from(mergeBase, core::comparison_base_basis::merge_base)
				   && host.accepted_snapshot()->MergeBaseAvailability == application::github_merge_base_availability::available,
			   "a failed read keeps the merge base named for the same head and recorded base");
		host.dispatch(core::refresh_pull_request_intent{ });
		answer(application::github_merge_base_availability::refused);
		expect(epochs.AcceptCount == 3U && from(recorded, core::comparison_base_basis::disputed_base)
				   && host.accepted_snapshot()->MergeBaseAvailability == application::github_merge_base_availability::refused
				   && !host.accepted_snapshot()->MergeBaseOid,
			   "an answer proving the merge base stale is never overridden by the one before it");
		host.dispatch(core::refresh_pull_request_intent{ });
		answer(application::github_merge_base_availability::failed);
		expect(epochs.AcceptCount == 4U && from(recorded, core::comparison_base_basis::recorded_base),
			   "a failed read after a refusal brings no earlier merge base back");
		host.dispatch(core::refresh_pull_request_intent{ });
		answer(application::github_merge_base_availability::available);
		expect(epochs.AcceptCount == 5U && from(mergeBase, core::comparison_base_basis::merge_base), "a merge base named again is the comparison base again");
	}

	void test_loading_budget_shape()
	{
		using shape         = application::accepted_pull_request_shape;
		using route         = application::pull_request_object_loading;
		const auto classify = [](std::optional<shape> aShape) {
			return application::object_loading_for(aShape);
		};
		expect(classify(std::nullopt) == route::complete, "missing shape grants no lazy acquisition");
		expect(classify(shape{ 100U, 100U, 100U, std::nullopt }) == route::selected_objects, "PR counts cannot bound the repository closure");
		expect(classify(shape{ 101U, 1U, 1U, std::nullopt }) == route::selected_objects, "a second file page permits bounded selected objects");
		expect(classify(shape{ 1U, 101U, 101U, std::nullopt }) == route::selected_objects, "a second commit page permits bounded selected objects");
		expect(classify(shape{ 3000U, 250U, 1000U, std::nullopt }) == route::selected_objects, "reported total remains distinct from capped returned commits");
		expect(classify(shape{ 101U, 1U, std::nullopt, std::nullopt }) == route::complete, "missing reported count grants no lazy acquisition");
		expect(classify(shape{ 101U, 1U, 2U, std::nullopt }) == route::complete, "inconsistent count grants no lazy acquisition");
		expect(classify(shape{ 3001U, 1U, 1U, std::nullopt }) == route::complete, "file limit violation grants no lazy acquisition");
		expect(classify(shape{ 101U, 251U, 251U, std::nullopt }) == route::complete, "commit limit violation grants no lazy acquisition");
		// [[BPR-2291]]. A complete closure is the whole history: past the size
		// a whole-history fetch may be, the review loads selected objects.
		constexpr auto budget = application::maximum_complete_closure_repository_bytes;
		expect(classify(shape{ 3001U, 1U, 1U, budget }) == route::complete && classify(shape{ 101U, 1U, std::nullopt, budget }) == route::complete,
			   "a repository within the whole-history size keeps complete loading for a shape past the limits");
		expect(classify(shape{ 3001U, 1U, 1U, budget + 1U }) == route::selected_objects
				   && classify(shape{ 101U, 1U, std::nullopt, 9ULL * 1024ULL * 1024ULL * 1024ULL }) == route::selected_objects
				   && classify(shape{ 101U, 251U, 251U, budget + 1U }) == route::selected_objects,
			   "a repository past the whole-history size never loads its whole history, whatever the shape");
		expect(!application::complete_closure_too_large(std::nullopt) && !application::complete_closure_too_large(shape{ 1U, 1U, 1U, std::nullopt })
				   && application::complete_closure_too_large(shape{ 1U, 1U, 1U, budget + 1U }),
			   "an unknown size is not too large");
	}

	void test_two_windows_have_distinct_diagnostic_courses()
	{
		reads                                firstReads, secondReads;
		application::manual_executor         lane;
		diagnostics                          log;
		application::github_window_read_host first{
			{ core::default_bpr_profile_id, core::bpr_window_id{ 11 }, core::bpr_window_generation{ 1 } },
			core::application_session_id{ 12 },
			firstReads,
			lane,
			[](const auto&) { },
			nullptr,
			nullptr,
			nullptr,
			&log
		};
		application::github_window_read_host second{
			{ core::default_bpr_profile_id, core::bpr_window_id{ 12 }, core::bpr_window_generation{ 1 } },
			core::application_session_id{ 13 },
			secondReads,
			lane,
			[](const auto&) { },
			nullptr,
			nullptr,
			nullptr,
			&log
		};
		expect(first.adopt(session()) && second.adopt(session()), "both windows adopt recorded identity");
		first.dispatch(core::open_pull_request_intent{ { "owner", "repo" }, core::pull_request_number{ 1 } });
		second.dispatch(core::open_pull_request_intent{ { "owner", "repo" }, core::pull_request_number{ 1 } });
		expect(log.Events.size() == 2U && log.Events[0].Request == log.Events[1].Request
				   && log.Events[0].WindowSession == 12U && log.Events[1].WindowSession == 13U,
			   "window-local request ids remain distinct in the shared diagnostic stream");
		first.cancel(bpr::application::pull_request_cancel_cause::reviewer);
		second.cancel(bpr::application::pull_request_cancel_cause::reviewer);
		firstReads.Calls.front().Complete(application::github_pull_request_cancelled{ firstReads.Calls.front().Request });
		secondReads.Calls.front().Complete(application::github_pull_request_cancelled{ secondReads.Calls.front().Request });
		lane.drain();
	}

	void test_reentrant_read_publication()
	{
		reads                        provider;
		application::manual_executor lane;
		auto                         identity          = session();
		auto                         replacement       = identity;
		replacement.Generation                         = core::github_identity_generation{ 2 };
		application::github_window_read_host* target   = nullptr;
		bool                                  replaced = false;
		application::github_window_read_host  host{
			{ core::default_bpr_profile_id, core::bpr_window_id{ 2 }, core::bpr_window_generation{ 1 } },
			core::application_session_id{ 2 },
			provider,
			lane,
			[&](const application::github_window_read_update& aUpdate) {
				if (replaced || aUpdate.Transition.Requests.empty()) {
					return;
				}
				replaced = true;
				expect(target->retire(identity) && target->adopt(replacement),
					   "publication may synchronously replace exact profile generation");
				target->dispatch(core::open_pull_request_intent{ { "owner", "repo" }, core::pull_request_number{ 2 } });
			}
		};
		target = &host;
		expect(host.adopt(identity), "reentrant fixture adopts initial identity");
		host.dispatch(core::open_pull_request_intent{ { "owner", "repo" }, core::pull_request_number{ 1 } });
		expect(provider.Calls.size() == 1 && provider.Calls.front().Request.Context.Number == core::pull_request_number{ 2 }
				   && provider.Calls.front().Request.Context.IdentityGeneration == replacement.Generation,
			   "unwinding retired open A cannot overwrite replacement open B provider work");
		const auto pending = provider.Calls.front();
		pending.Complete(application::github_pull_request_cancelled{ pending.Request });
		lane.drain();
		expect(!host.state().PendingPullRequest && host.is_quiescent(), "replacement B terminal drains the actual pending request");

		reads                                 secondProvider;
		application::github_window_read_host* secondTarget = nullptr;
		bool                                  opened       = false;
		application::github_window_read_host  second{
			{ core::default_bpr_profile_id, core::bpr_window_id{ 3 }, core::bpr_window_generation{ 1 } },
			core::application_session_id{ 3 },
			secondProvider,
			lane,
			[&](const application::github_window_read_update& aUpdate) {
				if (opened || aUpdate.Transition.Requests.empty()) {
					return;
				}
				opened = true;
				secondTarget->dispatch(core::open_pull_request_intent{ { "owner", "repo" }, core::pull_request_number{ 2 } });
			}
		};
		secondTarget = &second;
		expect(second.adopt(identity), "second reentrant fixture adopts identity");
		second.dispatch(core::open_pull_request_intent{ { "owner", "repo" }, core::pull_request_number{ 1 } });
		expect(secondProvider.Calls.size() == 1 && secondProvider.Calls.front().Request.Context.Number == core::pull_request_number{ 1 },
			   "reentrant open B respects the current in-progress A decision without duplicating effects");
		const auto first = secondProvider.Calls.front();
		first.Complete(application::github_pull_request_cancelled{ first.Request });
		lane.drain();
	}

	/// [[BPR-1338]]. Open on GitHub names the window's current publication; the
	/// host builds the page from the accepted authority and snapshot.
	void test_pull_request_page_admission()
	{
		struct browser final : application::device_authorization_browser_port
		{
			std::vector<std::string> Opened;
			bool                     Succeeds = true;
			auto                     open(const std::string_view aAddress) -> bool override
			{
				Opened.emplace_back(aAddress);
				return Succeeds;
			}
		} opener;
		reads                                                      provider;
		application::manual_executor                               lane;
		std::optional<application::github_pull_request_projection> projected;
		application::github_window_read_host                       host{
			{ core::default_bpr_profile_id, core::bpr_window_id{ 2 }, core::bpr_window_generation{ 1 } },
			core::application_session_id{ 2 },
			provider,
			lane,
			[&](const auto& aUpdate) { if (aUpdate.Presentation.PullRequest) { projected = aUpdate.Presentation.PullRequest; } }
		};
		const auto unpublished = core::markdown_context{ { core::default_bpr_profile_id, core::bpr_window_id{ 2 }, core::bpr_window_generation{ 1 } }, core::application_session_id{ 2 }, core::github_identity_generation{ 1 }, core::provider_snapshot_id{ 1 }, 1 };
		expect(host.open_pull_request_page(unpublished, &opener) == core::markdown_link_result::stale && opener.Opened.empty(), "no accepted pull request, no page");
		expect(host.adopt(session()), "page fixture adopts accepted session");
		host.dispatch(core::open_pull_request_intent{ { "owner", "repo" }, core::pull_request_number{ 42 } });
		auto call = provider.Calls.back();
		auto data = snapshot(call.Request);
		// Remote text that looks like an address is never where the page comes from.
		data.PullRequest.Title = "https://evil.invalid/owner/repo/pull/42";
		data.PullRequest.Body  = "[x](https://evil.invalid/)";
		call.Complete(application::github_pull_request_success{ call.Request, data });
		lane.drain();
		expect(projected && projected->MarkdownContext && opener.Opened.empty(), "acceptance opens nothing");
		const auto current = *projected->MarkdownContext;
		expect(host.open_pull_request_page(current, &opener) == core::markdown_link_result::opened && opener.Opened.size() == 1
				   && opener.Opened.back() == "https://github.com/owner/repo/pull/42",
			   "the page is the canonical address from the accepted hostname, repository and number");
		expect(host.open_pull_request_page(current, nullptr) == core::markdown_link_result::unavailable && opener.Opened.size() == 1, "no browser capability, no page");
		auto foreign          = current;
		foreign.Window.Window = core::bpr_window_id{ 99 };
		expect(host.open_pull_request_page(foreign, &opener) == core::markdown_link_result::stale && opener.Opened.size() == 1, "another window cannot borrow this page");
		opener.Succeeds = false;
		expect(host.open_pull_request_page(current, &opener) == core::markdown_link_result::failed, "a browser failure is explicit");
		opener.Succeeds = true;
		host.dispatch(core::refresh_pull_request_intent{ });
		call = provider.Calls.back();
		call.Complete(application::github_pull_request_success{ call.Request, snapshot(call.Request) });
		lane.drain();
		expect(host.open_pull_request_page(current, &opener) == core::markdown_link_result::stale && opener.Opened.size() == 2, "a new publication retires the old gesture");
		expect(host.open_pull_request_page(*projected->MarkdownContext, &opener) == core::markdown_link_result::opened && opener.Opened.back() == "https://github.com/owner/repo/pull/42", "the new publication opens the same page");
		host.dispatch(core::open_pull_request_intent{ { "owner", "other" }, core::pull_request_number{ 43 } });
		expect(host.open_pull_request_page(*projected->MarkdownContext, &opener) == core::markdown_link_result::stale && opener.Opened.size() == 3, "replacing the pull request revokes its page before the replacement arrives");
		host.shutdown();
		provider.Calls.back().Complete(application::github_pull_request_cancelled{ provider.Calls.back().Request });
		lane.drain();
	}

	/// [[BPR-1566]]. A named reference page opens at exactly its HTTPS address
	/// through the window's browser, and only there.
	void test_reference_page_opening()
	{
		struct browser final : application::device_authorization_browser_port
		{
			std::vector<std::string> Opened;
			bool                     Succeeds = true;
			bool                     Throws   = false;
			auto                     open(const std::string_view aAddress) -> bool override
			{
				if (Throws) {
					throw std::runtime_error{ "launch" };
				}
				Opened.emplace_back(aAddress);
				return Succeeds;
			}
		} opener;
		const auto page = core::reference_page::conventional_comments;
		expect(application::reference_page_address({ .Hostname = "conventionalcomments.org", .Path = "/" }) == "https://conventionalcomments.org/", "the address is HTTPS, the host and the path");
		expect(application::open_reference_page(page, &opener) == core::markdown_link_result::opened && opener.Opened == std::vector<std::string>{ "https://conventionalcomments.org/" },
			   "Conventional Comments opens at exactly its site's root, once");
		expect(application::open_reference_page(page, nullptr) == core::markdown_link_result::unavailable && opener.Opened.size() == 1U, "no browser capability, no page");
		expect(application::open_reference_page(static_cast<core::reference_page>(9), &opener) == core::markdown_link_result::refused && opener.Opened.size() == 1U,
			   "a value that names no page reaches no browser");
		opener.Succeeds = false;
		expect(application::open_reference_page(page, &opener) == core::markdown_link_result::failed, "a browser that declines is a failure");
		opener.Throws = true;
		expect(application::open_reference_page(page, &opener) == core::markdown_link_result::failed && opener.Opened.size() == 2U, "and so is one that throws");
	}

	void test_markdown_link_admission()
	{
		struct browser final : application::device_authorization_browser_port
		{
			std::vector<std::string> Opened;
			bool                     Succeeds = true;
			auto                     open(const std::string_view aAddress) -> bool override
			{
				Opened.emplace_back(aAddress);
				return Succeeds;
			}
		} opener;
		reads                                                      provider;
		application::manual_executor                               lane;
		std::optional<application::github_pull_request_projection> projected;
		application::github_window_read_host                       host{
			{ core::default_bpr_profile_id, core::bpr_window_id{ 2 }, core::bpr_window_generation{ 1 } },
			core::application_session_id{ 2 },
			provider,
			lane,
			[&](const auto& aUpdate) { if (aUpdate.Presentation.PullRequest) { projected = aUpdate.Presentation.PullRequest; } }
		};
		expect(host.adopt(session()), "Markdown fixture adopts accepted session");
		host.dispatch(core::open_pull_request_intent{ { "owner", "repo" }, core::pull_request_number{ 42 } });
		auto call             = provider.Calls.back();
		auto data             = snapshot(call.Request);
		data.PullRequest.Body = "# Original\r\n\r\n[link](./guide.md)\r\n";
		auto check            = application::github_check_record{ };
		check.Check           = application::github_check_id{ "details" };
		check.Name            = "Branch Freshness";
		check.Status          = application::github_check_status::completed;
		check.Conclusion      = application::github_check_conclusion::failure;
		check.DetailsUrl      = "https://ci.example.invalid/result";
		data.Checks.push_back(std::move(check));
		call.Complete(application::github_pull_request_success{ call.Request, data });
		lane.drain();
		expect(projected && projected->MarkdownContext && projected->Body == data.PullRequest.Body
				   && host.accepted_snapshot()->PullRequest.Body == data.PullRequest.Body && opener.Opened.empty(),
			   "acceptance preserves exact source and performs no browser effect");
		const auto old     = *projected->MarkdownContext;
		const auto gesture = core::markdown_link_intent{ old, { }, "./guide.md" };
		// The address the window shows before opening is the one the open
		// would hand over, and naming it opens nothing.
		expect(host.markdown_link_address(gesture, &opener) == std::expected<std::string, core::markdown_link_result>{ "https://github.com/owner/repo/blob/2222222222222222222222222222222222222222/guide.md" }
				   && host.markdown_link_address({ old, { }, "https://example.invalid/a?b=c#d" }, &opener) == std::expected<std::string, core::markdown_link_result>{ "https://example.invalid/a?b=c#d" }
				   && opener.Opened.empty(),
			   "naming a current link's exact address performs no browser effect");
		expect(host.markdown_link_address({ old, { }, "file:///tmp/secret" }, &opener) == std::expected<std::string, core::markdown_link_result>{ std::unexpected(core::markdown_link_result::refused) }
				   && host.markdown_link_address({ old, { }, "javascript:alert(1)" }, &opener) == std::expected<std::string, core::markdown_link_result>{ std::unexpected(core::markdown_link_result::refused) }
				   && host.markdown_link_address(gesture, nullptr) == std::expected<std::string, core::markdown_link_result>{ std::unexpected(core::markdown_link_result::unavailable) }
				   && host.markdown_link_address({ old, "absent", "https://example.invalid" }, &opener) == std::expected<std::string, core::markdown_link_result>{ std::unexpected(core::markdown_link_result::stale) },
			   "a non-web scheme, a missing browser and an absent body name no address");
		expect(host.open_markdown_link(gesture, &opener) == core::markdown_link_result::opened
				   && opener.Opened.back() == "https://github.com/owner/repo/blob/2222222222222222222222222222222222222222/guide.md",
			   "current explicit gesture reaches browser with exact accepted revision");
		expect(host.open_markdown_link({ old, "absent", "https://example.invalid" }, &opener) == core::markdown_link_result::stale, "absent body cannot lend navigation identity");
		expect(host.open_markdown_link(gesture, nullptr) == core::markdown_link_result::unavailable, "construction cut disables browser capability");
		expect(host.open_markdown_link({ old, { }, "file:///tmp/secret" }, &opener) == core::markdown_link_result::refused && opener.Opened.size() == 1, "hostile scheme never reaches browser");
		for (const auto* address : { "https://user:secret@example.invalid", "https://example.invalid/?access_token=secret", "javascript:alert(1)", "//ambiguous.invalid/a", "../outside.md" }) {
			expect(host.open_markdown_link({ old, { }, address }, &opener) == core::markdown_link_result::refused && opener.Opened.size() == 1, "credential-bearing and ambiguous destinations never reach the public host port");
		}
		auto foreign          = old;
		foreign.Window.Window = core::bpr_window_id{ 99 };
		expect(host.open_markdown_link({ foreign, { }, "https://example.invalid" }, &opener) == core::markdown_link_result::stale && opener.Opened.size() == 1, "another window cannot borrow the current body's navigation authority");
		foreign                   = old;
		foreign.Window.Generation = core::bpr_window_generation{ 99 };
		expect(host.open_markdown_link({ foreign, { }, "https://example.invalid" }, &opener) == core::markdown_link_result::stale && opener.Opened.size() == 1, "a replaced window generation cannot borrow body authority");
		browser    checkOpener;
		const auto checkGesture = core::markdown_link_intent{ old, "check:details", "https://ci.example.invalid/result" };
		expect(host.open_markdown_link(checkGesture, &checkOpener) == core::markdown_link_result::opened && checkOpener.Opened.size() == 1, "accepted exact check destination uses the existing host browser admission");
		expect(host.open_markdown_link({ old, "check:details", "https://different.invalid" }, &checkOpener) == core::markdown_link_result::stale && checkOpener.Opened.size() == 1, "check identity cannot lend authority to a substituted destination");
		host.dispatch(core::refresh_pull_request_intent{ });
		call = provider.Calls.back();
		data = snapshot(call.Request); // deliberately reuses provider snapshot id
		call.Complete(application::github_pull_request_success{ call.Request, data });
		lane.drain();
		expect(projected->MarkdownContext != old && host.open_markdown_link(gesture, &opener) == core::markdown_link_result::stale, "fresh body publication invalidates gestures even if provider reuses snapshot id");
		expect(host.markdown_link_address(gesture, &opener) == std::expected<std::string, core::markdown_link_result>{ std::unexpected(core::markdown_link_result::stale) },
			   "a link asked about before a fresh publication names no address afterwards");
		expect(host.open_markdown_link(checkGesture, &checkOpener) == core::markdown_link_result::stale && checkOpener.Opened.size() == 1, "old check result loses navigation authority on accepted refresh");
		opener.Succeeds = false;
		expect(host.open_markdown_link({ *projected->MarkdownContext, { }, "http://example.invalid/doc" }, &opener) == core::markdown_link_result::failed, "browser failure remains explicit");
		host.dispatch(core::open_pull_request_intent{ { "owner", "other" }, core::pull_request_number{ 43 } });
		expect(host.open_markdown_link({ *projected->MarkdownContext, { }, "https://example.invalid" }, &opener) == core::markdown_link_result::stale, "authority replacement revokes current links before replacement completion");
		const auto pending = provider.Calls.back();
		call.Complete(application::github_pull_request_success{ call.Request, data });
		lane.drain();
		expect(!host.accepted_snapshot(), "late prior completion cannot restore body authority");
		host.shutdown();
		pending.Complete(application::github_pull_request_cancelled{ pending.Request });
		lane.drain();
		expect(host.is_quiescent() && host.open_markdown_link(gesture, &opener) == core::markdown_link_result::stale, "shutdown refuses gestures and drains terminals");
	}

	/// A link into the open pull request that the window shows itself is
	/// decided here, with no browser and no effect; every other link keeps
	/// its question.
	void test_markdown_in_app_links()
	{
		reads                                                      provider;
		application::manual_executor                               lane;
		std::optional<application::github_pull_request_projection> projected;
		application::github_window_read_host                       host{
			{ core::default_bpr_profile_id, core::bpr_window_id{ 3 }, core::bpr_window_generation{ 1 } },
			core::application_session_id{ 2 },
			provider,
			lane,
			[&](const auto& aUpdate) { if (aUpdate.Presentation.PullRequest) { projected = aUpdate.Presentation.PullRequest; } }
		};
		expect(host.adopt(session()), "in-app link fixture adopts accepted session");
		host.dispatch(core::open_pull_request_intent{ { "owner", "repo" }, core::pull_request_number{ 42 } });
		auto       call             = provider.Calls.back();
		auto       data             = snapshot(call.Request);
		const auto page             = std::string{ "https://github.com/owner/repo/pull/42" };
		data.PullRequest.Body       = "[Review tour](" + page + "#pullrequestreview-4001)\n";
		auto tour                   = application::github_review_record{ .DatabaseId = 4001U, .Review = application::github_review_id{ "PRR_tour" }, .State = application::github_review_state::commented };
		tour.Observation.DatabaseId = 4001U;
		auto other                  = application::github_review_record{ .DatabaseId = 4002U, .Review = application::github_review_id{ "PRR_other" }, .State = application::github_review_state::commented };
		data.Reviews                = { tour, other };
		auto headCommit             = application::github_commit_record{ };
		headCommit.Oid              = application::commit_oid{ "3333333333333333333333333333333333333333" };
		headCommit.Node             = application::github_node_id{ "commit-node-3" };
		data.Commits.push_back(std::move(headCommit));
		call.Complete(application::github_pull_request_success{ call.Request, data });
		lane.drain();
		expect(projected && projected->MarkdownContext, "the body is published");
		const auto context = *projected->MarkdownContext;
		const auto roots   = std::vector<core::tour_remote_binding>{ { .Kind = core::tour_remote_kind::review, .DatabaseId = 4001U, .Entity = "PRR_tour", .WebUrl = page + "#pullrequestreview-4001" } };
		const auto in      = [&](std::string aDestination) { return host.markdown_in_app_link_of({ context, { }, std::move(aDestination) }, roots, true); };

		const auto opened = in(page + "#pullrequestreview-4001");
		expect(opened && opened->Decision.Route == core::pull_request_link_route::tour && opened->Decision.Tour == 0U, "the description's tour link opens the offered tour");
		const auto relative = in("#pullrequestreview-4001");
		expect(relative && relative->Decision.Route == core::pull_request_link_route::tour, "a fragment written alone names the same tour");
		const auto review = in(page + "#pullrequestreview-4002");
		expect(review && review->Decision.Route == core::pull_request_link_route::location && review->Decision.Target.Conversation == "review:PRR_other", "a review that is no tour opens in place");
		// A signed-in read's thread comment that carries its numeric identity
		// (GraphQL's fullDatabaseId) is a location fact, as a review is; one
		// that does not is not guessed.
		{
			auto threaded               = data;
			auto stop                   = application::github_review_comment_record{ };
			stop.Comment                = application::github_comment_id{ "PRRC_stop" };
			stop.Observation.DatabaseId = 6001U;
			auto plain                  = application::github_review_comment_record{ };
			plain.Comment               = application::github_comment_id{ "PRRC_plain" };
			auto thread                 = application::github_review_thread_record{ };
			thread.Thread               = application::github_thread_id{ "PRRT_stop" };
			thread.Path                 = "src/a.cpp";
			thread.Comments             = { stop, plain };
			threaded.ReviewThreads.push_back(std::move(thread));
			const auto facts = application::pull_request_link_location_facts_of(threaded);
			expect(facts.ReviewComments.size() == 1U && facts.ReviewComments.front().Identity == 6001U && facts.ReviewComments.front().Conversation == "review-comment:PRRC_stop",
				   "a thread comment the read numbered is named by that number");
		}
		expect(in(page) && in(page)->Decision.Route == core::pull_request_link_route::conversation_page && in(page + "/files")->Decision.Route == core::pull_request_link_route::files_page,
			   "the page itself and Files changed open in the window");
		const auto commits = in(page + "/commits");
		const auto commit  = in(page + "/commits/3333333333333333333333333333333333333333");
		const auto named   = in(page + "/commits/3333333");
		expect(commits && commits->Decision.Route == core::pull_request_link_route::commits_page && commit && commit->Decision.Route == core::pull_request_link_route::commit
				   && commit->Decision.Commit == "3333333333333333333333333333333333333333" && named && named->Decision.Commit == commit->Decision.Commit,
			   "the Commits page and a commit of the pull request open in the window");
		for (const auto& external : { std::string{ "https://github.com/owner/repo/pull/43#pullrequestreview-4001" }, std::string{ "https://github.com/owner/other/pull/42#pullrequestreview-4001" },
									  std::string{ "https://github.com.evil.example/owner/repo/pull/42#pullrequestreview-4001" }, std::string{ "http://github.com/owner/repo/pull/42#pullrequestreview-4001" },
									  page + "#pullrequestreview-9999", page + "#issuecomment-4001", page + "/commits/0123456789abcdef", page + "/checks", page + "#discussion_r1", std::string{ "https://example.invalid/review" },
									  std::string{ "https://github.com/owner/repo/blob/main/README.md" }, std::string{ "file:///tmp/secret" } }) {
			expect(!in(external), "another pull request, a look-alike host, plain http, an unread identity, another page or a foreign link keeps its question");
		}
		expect(!host.markdown_in_app_link_of({ context, "absent", page + "#pullrequestreview-4001" }, roots, true), "an absent body lends no authority");
		const auto untoured = host.markdown_in_app_link_of({ context, { }, page + "#pullrequestreview-4001" }, { }, true);
		expect(untoured && untoured->Decision.Route == core::pull_request_link_route::location && untoured->Decision.Target.Conversation == "review:PRR_tour", "with no tour offered it is the review itself");
		host.dispatch(core::refresh_pull_request_intent{ });
		call = provider.Calls.back();
		call.Complete(application::github_pull_request_success{ call.Request, data });
		lane.drain();
		expect(!in(page + "#pullrequestreview-4001"), "a link from an earlier publication is stale and opens nothing");
		host.shutdown();
		lane.drain();
		expect(host.is_quiescent(), "the host drains");
	}

}
namespace {
	auto limited_error(bool aSecondary, application::github_rate_limit_resource aResource = application::github_rate_limit_resource::core) -> application::github_provider_error
	{
		auto rate  = application::github_rate_limit_record{ aResource, 5000, aSecondary ? 4999U : 0U, 105U, aSecondary };
		auto error = application::github_provider_error{ .Failure = application::github_provider_failure::rate_limit, .RetryAfterSeconds = 2, .RateLimitCause = rate };
		expect(application::observe(error.RateLimits, rate), "valid typed rate cause");
		return error;
	}

	void test_shared_backoff_lifecycle()
	{
		auto                                                now       = core::github_read_time{ 1000, 100 };
		auto                                                admission = std::make_shared<application::github_read_admission>([&] { return now; });
		reads                                               provider;
		application::manual_executor                        lane;
		epoch_handoffs                                      epochs;
		std::vector<application::github_window_read_update> updates;
		application::github_window_read_host                first{
			{ core::default_bpr_profile_id, core::bpr_window_id{ 2 }, core::bpr_window_generation{ 1 } }, core::application_session_id{ 2 }, provider, lane, [&](const auto& aUpdate) { updates.push_back(aUpdate); }, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, admission
		};
		application::github_window_read_host second{
			{ core::default_bpr_profile_id, core::bpr_window_id{ 3 }, core::bpr_window_generation{ 1 } }, core::application_session_id{ 3 }, provider, lane, [](const auto&) { }, &epochs, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, admission
		};
		auto identity = session();
		expect(first.adopt(identity) && second.adopt(identity), "two windows share accepted session and admission");
		const auto open = core::open_pull_request_intent{ { "owner", "repo" }, core::pull_request_number{ 1 } };
		first.dispatch(open);
		auto call = provider.Calls.back();
		call.Complete(application::github_pull_request_success{ call.Request, snapshot(call.Request) });
		lane.drain();
		first.dispatch(core::refresh_pull_request_intent{ });
		call = provider.Calls.back();
		call.Complete(application::github_pull_request_error{ call.Request, limited_error(false) });
		lane.drain();
		expect(provider.Calls.size() == 2 && first.is_quiescent() && first.accepted_snapshot(), "primary refusal schedules zero automatic attempts and retains snapshot");
		for (int i = 0; i < 10; ++i) {
			first.dispatch(core::refresh_pull_request_intent{ });
			second.dispatch(open);
		}
		expect(provider.Calls.size() == 2 && second.is_quiescent(), "Refresh and sibling Open cannot bypass primary reset");
		expect(epochs.PrepareCount == 0U, "refused PR reads do not start optional Git preparation");
		expect(updates.back().Presentation.HostDiagnostics.back().RetryAfterSeconds == 5U, "blocked explicit retry projects actual remaining primary delay");
		first.cancel(bpr::application::pull_request_cancel_cause::reviewer);
		now.MonotonicMilliseconds = 5999;
		second.dispatch(open);
		expect(provider.Calls.size() == 2, "one millisecond before deadline remains refused");
		now.MonotonicMilliseconds = 6000;
		lane.drain();
		expect(provider.Calls.size() == 2, "deadline expiration alone starts no work");
		second.dispatch(open);
		expect(provider.Calls.size() == 3, "explicit retry at deadline gets one request");
		call = provider.Calls.back();
		second.cancel(bpr::application::pull_request_cancel_cause::reviewer);
		call.Complete(application::github_pull_request_error{ call.Request, limited_error(true) });
		lane.drain();
		expect(second.is_quiescent() && !second.accepted_snapshot(), "cancelled request's late rate failure cannot publish");
		second.dispatch(open);
		expect(provider.Calls.size() == 4, "late cancelled refusal does not change current admission");
		call = provider.Calls.back();
		expect(second.retire(identity), "retire exact request authority");
		auto replacement                                 = identity;
		replacement.Generation                           = core::github_identity_generation{ 2 };
		replacement.Session.Viewer.Account               = core::github_account_id{ 2 };
		replacement.Session.Viewer.Node                  = application::github_actor_id{ "other-actor" };
		replacement.CapabilityEvidence.Authority.Account = replacement.Session.Viewer.Account;
		expect(second.adopt(replacement), "replacement account adopts independently");
		call.Complete(application::github_pull_request_success{ call.Request, snapshot(call.Request) });
		lane.drain();
		expect(!second.accepted_snapshot(), "old account success cannot publish after retirement");
		admission->observe(identity.ProfileAuthority, identity.Session.Viewer, limited_error(true));
		second.dispatch(open);
		expect(provider.Calls.size() == 5, "other account does not inherit cooldown");
		call = provider.Calls.back();
		second.cancel(bpr::application::pull_request_cancel_cause::reviewer);
		call.Complete(application::github_pull_request_cancelled{ call.Request });
		lane.drain();
		expect(first.retire(identity), "retire rate-limited session");
		identity.Generation = core::github_identity_generation{ 2 };
		expect(first.adopt(identity), "reauthenticate same account with new authority");
		first.dispatch(open);
		expect(provider.Calls.size() == 5, "same account reauthentication cannot erase cooldown");
		now.MonotonicMilliseconds += 2000;
		first.dispatch(open);
		call = provider.Calls.back();
		// Existing transient retry policy is also bounded: exactly three attempts.
		for (unsigned attempt = 1; attempt <= application::maximum_github_provider_attempts; ++attempt) {
			call = provider.Calls.back();
			expect(call.Request.Attempt.value() == attempt, "transient retry carries bounded attempt identity");
			call.Complete(application::github_pull_request_error{ call.Request, { .Failure = application::github_provider_failure::timeout } });
			lane.drain();
		}
		expect(provider.Calls.size() == 8 && first.is_quiescent(), "transient failure stops at three attempts");
		first.dispatch(open);
		call = provider.Calls.back();
		admission->observe(identity.ProfileAuthority, identity.Session.Viewer, limited_error(true));
		call.Complete(application::github_pull_request_error{ call.Request, { .Failure = application::github_provider_failure::timeout } });
		lane.drain();
		expect(provider.Calls.size() == 9 && first.is_quiescent(), "transient automatic retry rechecks a sibling's newly observed rate minimum");

		first.shutdown();
		second.shutdown();
		expect(first.is_quiescent() && second.is_quiescent(), "all cancelled/retired terminals drain");
	}

	void test_resource_and_account_admission()
	{
		auto                               now = core::github_read_time{ 0, 100 };
		application::github_read_admission admission{ [&] { return now; } };
		const auto                         identity = session();
		const auto&                        profile  = identity.ProfileAuthority;
		const auto&                        viewer   = identity.Session.Viewer;
		admission.observe(profile, viewer, limited_error(true, application::github_rate_limit_resource::graphql));
		expect(!admission.refusal(profile, viewer, false) && admission.refusal(profile, viewer, true), "GraphQL scope gates only PR shapes that use GraphQL");
		auto otherProfile     = profile;
		otherProfile.Hostname = application::github_canonical_hostname{ "ghe.example.invalid" };
		expect(!admission.refusal(otherProfile, viewer, true), "other host is independent");
		otherProfile         = profile;
		otherProfile.Profile = core::host_profile_id{ 99 };
		expect(admission.refusal(otherProfile, viewer, true).has_value(), "another connection to same host/account shares cooldown");
		admission.observe(profile, viewer, limited_error(true, application::github_rate_limit_resource::search));
		expect(admission.refusal(profile, viewer, false).has_value(), "search delay covers PR's ancillary search resource");
		now.MonotonicMilliseconds = 1999;
		admission.succeeded(profile, viewer, true);
		expect(admission.refusal(profile, viewer, true).has_value(), "older concurrent success cannot clear active cooldown");
		now.MonotonicMilliseconds = 2000;
		expect(!admission.refusal(profile, viewer, true), "all resource minimums expire exactly");
		application::github_read_admission bounded{ [&] { return now; } };
		for (unsigned index = 0; index < 256; ++index) {
			auto account = viewer;
			account.Node = application::github_actor_id{ std::to_string(index) };
			bounded.observe(profile, account, limited_error(true));
		}
		expect(bounded.refusal(profile, viewer, true)->Failure == application::github_provider_failure::response_limit, "full live registry fails closed for an unretained account");
		auto late              = limited_error(true);
		late.RetryAfterSeconds = 10;
		bounded.observe(profile, viewer, late);
		now.MonotonicMilliseconds += 2000;
		expect(bounded.refusal(profile, viewer, true)->Failure == application::github_provider_failure::response_limit, "late in-flight overflow preserves its longer minimum");
		now.MonotonicMilliseconds += 8000;
		expect(!bounded.refusal(profile, viewer, true), "bounded registry recovers after overflow minimum");
	}
	void test_merge_observation_freshness()
	{
		reads                                provider;
		application::manual_executor         lane;
		application::github_window_read_host host{ { core::default_bpr_profile_id, core::bpr_window_id{ 2 }, core::bpr_window_generation{ 1 } }, core::application_session_id{ 2 }, provider, lane, [](const auto&) { } };
		expect(host.adopt(session()), "optional merge course adopts exact account");
		host.dispatch(core::open_pull_request_intent{ { "owner", "repo" }, core::pull_request_number{ 1 } });
		auto call                           = provider.Calls.back();
		auto accepted                       = snapshot(call.Request);
		accepted.Merge.Availability         = application::github_observation_availability::available;
		accepted.Merge.Assessment           = application::github_merge_assessment::blocked;
		accepted.Merge.Review               = application::github_review_decision::required;
		accepted.ReviewRequestsAvailability = application::github_observation_availability::available;
		auto request                        = application::github_review_request_record{ };
		request.Request                     = "request";
		request.Actor                       = "team";
		request.Login                       = "owners";
		request.Organization                = "owner";
		request.AsCodeOwner                 = true;
		request.Kind                        = application::github_requested_actor_kind::team;
		accepted.ReviewRequests.push_back(request);
		call.Complete(application::github_pull_request_success{ call.Request, accepted });
		lane.drain();
		for (int repetition = 0; repetition < 2; ++repetition) {
			host.dispatch(core::refresh_pull_request_intent{ });
			call                                   = provider.Calls.back();
			auto unavailable                       = snapshot(call.Request);
			unavailable.Merge.Availability         = application::github_observation_availability::permission;
			unavailable.ReviewRequestsAvailability = application::github_observation_availability::incomplete;
			call.Complete(application::github_pull_request_success{ call.Request, unavailable });
			lane.drain();
			expect(host.accepted_snapshot()->Merge.Stale && host.accepted_snapshot()->Merge.Assessment == application::github_merge_assessment::blocked && host.accepted_snapshot()->ReviewRequestsStale && host.accepted_snapshot()->ReviewRequests.size() == 1, "repeated optional failure retains exact same-head block and roster as explicitly stale");
		}
		for (const auto empty : { false, true }) {
			host.dispatch(core::refresh_pull_request_intent{ });
			call                                 = provider.Calls.back();
			auto fallback                        = snapshot(call.Request);
			fallback.ReviewRequestsAvailability  = application::github_observation_availability::permission;
			fallback.ReviewRequestActorsObserved = true;
			if (!empty) {
				auto actor    = application::github_review_request_record{ };
				actor.Request = "rest:fresh-user";
				actor.Actor   = "fresh-user";
				actor.Login   = "new-reviewer";
				actor.Kind    = application::github_requested_actor_kind::user;
				fallback.ReviewRequests.push_back(actor);
			}
			call.Complete(application::github_pull_request_success{ call.Request, fallback });
			lane.drain();
			const auto& current = *host.accepted_snapshot();
			expect(!current.ReviewRequestsStale && current.ReviewRequestsAvailability == application::github_observation_availability::permission && current.ReviewRequests.size() == (empty ? 0U : 1U), "fresh complete REST fallback, including empty, replaces old code-owner requests while richer availability stays qualified");
			if (!empty) {
				expect(current.ReviewRequests.front().Login == "new-reviewer" && !current.ReviewRequests.front().AsCodeOwner, "current fallback actor never inherits a stale actor or code-owner origin");
			}
		}
		host.dispatch(core::refresh_pull_request_intent{ });
		call                               = provider.Calls.back();
		auto removed                       = snapshot(call.Request);
		removed.ReviewRequestsAvailability = application::github_observation_availability::available;
		removed.Merge.Availability         = application::github_observation_availability::available;
		removed.Merge.Review               = application::github_review_decision::approved;
		call.Complete(application::github_pull_request_success{ call.Request, removed });
		lane.drain();
		expect(host.accepted_snapshot()->ReviewRequests.empty() && !host.accepted_snapshot()->ReviewRequestsStale && !host.accepted_snapshot()->Merge.Stale, "accepted removal and approval replace retained stale requests");
		host.dispatch(core::refresh_pull_request_intent{ });
		const auto late = provider.Calls.back();
		host.cancel(bpr::application::pull_request_cancel_cause::reviewer);
		lane.drain();
		host.dispatch(core::open_pull_request_intent{ { "owner", "repo" }, core::pull_request_number{ 2 } });
		late.Complete(application::github_pull_request_success{ late.Request, accepted });
		lane.drain();
		expect(!host.accepted_snapshot() || host.accepted_snapshot()->PullRequest.Number.value() != 2, "late merge facts cannot cross replacement identity");
		call                          = provider.Calls.back();
		auto different                = snapshot(call.Request);
		different.PullRequest.HeadOid = application::commit_oid{ std::string(40, '3') };
		call.Complete(application::github_pull_request_success{ call.Request, different });
		lane.drain();
		expect(host.accepted_snapshot()->PullRequest.Number.value() == 2 && host.accepted_snapshot()->ReviewRequests.empty() && !host.accepted_snapshot()->Merge.Stale, "replacement head never borrows stale requirements");
		host.shutdown();
		lane.drain();
		expect(host.is_quiescent(), "optional merge lifecycle quiesces");
	}

}

int main()
{
	test_runtime_preparation_does_not_accept_or_refuse_the_read();
	test_initial_epoch_handoff_yields_to_the_window();
	test_merge_observation_freshness();
	test_durable_overview_lifecycle();
	test_markdown_link_admission();
	test_markdown_in_app_links();
	test_pull_request_page_admission();
	test_reference_page_opening();
	test_provisional_checks_are_independent_and_bounded();
	test_provisional_people_and_merge_are_bounded();
	test_provisional_overview_is_bounded_and_never_authority();
	for (const auto filesFirst : { false, true }) {
		for (const auto discussionFirst : { false, true }) {
			test_refreshed_conversation_is_shown_before_the_refresh_ends(filesFirst, discussionFirst);
		}
	}
	test_loading_budget_shape();
	test_shared_backoff_lifecycle();
	test_resource_and_account_admission();
	test_reentrant_read_publication();
	test_cancelled_read_names_its_cause();
	test_the_freshness_probe_compares_with_what_was_shown();
	test_safe_read_presentation_matches_accepted_state();
	test_two_windows_have_distinct_diagnostic_courses();
	test_timeline_evidence_reaches_epoch_handoff_without_blocking_live_read();
	test_merge_base_carries_forward_only_across_failures();
	test_close_review_releases_the_read();
	reads                                provider;
	application::manual_executor         lane;
	std::size_t                          publications = 0;
	application::github_window_read_host host{
		{ core::default_bpr_profile_id, core::bpr_window_id{ 2 }, core::bpr_window_generation{ 1 } },
		core::application_session_id{ 2 },
		provider,
		lane,
		[&publications](const auto&) { ++publications; }
	};
	auto identity      = session();
	auto foreign       = identity;
	foreign.BprProfile = core::bpr_profile_id{ 2 };
	expect(!host.adopt(foreign), "foreign BPR profile cannot lend its account authority");
	expect(host.adopt(identity), "exact authenticated profile observation is accepted");
	host.dispatch(core::open_pull_request_intent{ { "owner", "repo" }, core::pull_request_number{ 1 } });
	expect(provider.Calls.size() == 1 && !host.is_quiescent(), "read owns one pending terminal");
	host.dispatch(core::pull_request_loaded_event{ provider.Calls.front().Request.Context,
												   core::repository_id{ 1 }, core::pull_request_id{ 1 }, core::provider_snapshot_id{ 1 } });
	expect(!host.state().AcceptedSnapshot, "public dispatch cannot manufacture provider completion acceptance");
	auto retired       = identity;
	retired.Generation = core::github_identity_generation{ 2 };
	expect(!host.retire(retired) && provider.Cancellations == 0, "wrong generation cannot cancel current read");
	expect(host.retire(identity) && provider.Cancellations == 1, "exact retirement cancels current read");
	expect(!host.adopt(identity), "retired identity cannot be replayed");
	const auto before = publications;
	provider.Calls.front().Complete(application::github_pull_request_cancelled{ provider.Calls.front().Request });
	lane.drain();
	expect(host.is_quiescent() && publications == before, "cancel terminal drains without publishing retired result");
	expect(host.adopt(retired), "new profile generation can reauthenticate existing window");
	host.shutdown();
	expect(!host.adopt(retired), "closed window cannot resume authentication");
	return EXIT_SUCCESS;
}
