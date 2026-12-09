#include "github_application/babysat_update_reader.hpp"

#include "bpr/application/diff_line_matcher.hpp"
#include "bpr/core/diff_line_matcher.hpp"
#include "bpr/core/github_model.hpp"
#include "github_application/workbench_composition.hpp"

#include <algorithm>
#include <exception>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace bpr::app {
	namespace {
		/// \brief The window context the reader's read host answers to: above
		/// every window's and never shown. Its session is the reader's own.
		[[nodiscard]] auto reader_window(const core::bpr_profile_id aProfile, const core::application_session_id aSession) -> core::bpr_window_context
		{
			return core::bpr_window_context{ .Profile = aProfile, .Window = core::bpr_window_id{ aSession.value() }, .Generation = core::bpr_window_generation{ 1U } };
		}

		[[nodiscard]] auto locator_of(const std::string& aRepository) -> std::optional<core::repository_locator>
		{
			const auto slash = aRepository.find('/');
			if (slash == std::string::npos || slash == 0U || slash + 1U >= aRepository.size()) {
				return std::nullopt;
			}
			return core::repository_locator{ .Owner = aRepository.substr(0U, slash), .Name = aRepository.substr(slash + 1U) };
		}

		/// \brief The update's commits after my returning point, and whether
		/// every one of them only merged another branch (the base) in.
		[[nodiscard]] auto update_commits(const application::github_pull_request_snapshot& aSnapshot, const std::string& aReturning) -> std::pair<std::uint32_t, bool>
		{
			const auto& commits  = aSnapshot.Commits;
			const auto  returned = std::ranges::find_if(commits, [&aReturning](const application::github_commit_record& aCommit) { return aCommit.Oid.value() == aReturning; });
			if (returned == commits.end()) {
				return { 0U, false };
			}
			auto pullRequest = std::set<std::string>{ };
			for (const auto& commit : commits) {
				pullRequest.insert(std::string{ commit.Oid.value() });
			}
			auto count  = std::uint32_t{ 0U };
			auto merges = true;
			for (auto commit = std::next(returned); commit != commits.end(); ++commit) {
				++count;
				const auto& parents = commit->Parents;
				merges              = merges && parents && parents->size() == 2U && !pullRequest.contains(std::string{ parents->back().value() });
			}
			return { count, count > 0U && merges };
		}
	} // namespace

	babysat_update_reader::babysat_update_reader(const babysat_update_reader_ports& aPorts)
		: Ports(aPorts)
	{ }

	auto babysat_update_reader::make(const babysat_update_reader_ports& aPorts) -> std::unique_ptr<babysat_update_reader>
	{
		auto  reader = std::unique_ptr<babysat_update_reader>{ new babysat_update_reader(aPorts) };
		auto& self   = *reader;
		try {
			// The profile's own consumer of its cache actors, as a review agent
			// runtime's: no window's close decides it.
			self.Epoch = std::make_unique<application::epoch_application_host>(core::epoch_state{ .ApplicationSession = aPorts.Session }, aPorts.Actors, aPorts.Catalogs, aPorts.Entropy, aPorts.Clock,
																			   aPorts.EpochEffects, aPorts.DecisionLane, self, application::epoch_host_limits{ }, aPorts.Log);
		} catch (...) {
			return nullptr;
		}
		self.Read = std::make_shared<application::github_window_read_host>(
			reader_window(aPorts.Profile, aPorts.Session), aPorts.Session, aPorts.Reads, aPorts.DecisionLane,
			[&self, alive = std::weak_ptr<bool>{ self.Alive }](const application::github_window_read_update& aUpdate) {
				if (const auto live = alive.lock(); live && *live) {
					self.observe_read(aUpdate);
				}
			},
			&self, nullptr, nullptr, aPorts.Log.get());
		return reader;
	}

	babysat_update_reader::~babysat_update_reader()
	{
		*Alive = false;
		shutdown();
	}

	auto babysat_update_reader::read(babysat_update_target aTarget, completion aDone) -> bool
	{
		if (Closing || Phase != phase::idle || !aDone) {
			return false;
		}
		const auto session = Ports.Host.accepted_profile_session();
		const auto locator = locator_of(aTarget.Ref.Repository);
		if (!session || !locator || aTarget.Ref.Number <= 0) {
			Stopped = "no session";
			return false;
		}
		if (!Read->adopt(*session)) {
			Stopped = "session refused";
			return false;
		}
		Stopped = "reading";
		Target  = std::move(aTarget);
		Done    = std::move(aDone);
		Authority.reset();
		Head.clear();
		Base.clear();
		Phase = phase::reading;
		Read->dispatch(core::open_pull_request_intent{ .Repository = *locator, .Number = core::pull_request_number{ static_cast<std::uint32_t>(Target->Ref.Number) } });
		if (Phase == phase::reading && !Read->state().PendingPullRequest) {
			Stopped = "read not started";
			finish(std::nullopt);
		}
		return true;
	}

	auto babysat_update_reader::stopped() const -> const std::string&
	{
		return Stopped;
	}

	auto babysat_update_reader::busy() const noexcept -> bool
	{
		return Phase != phase::idle;
	}

	auto babysat_update_reader::accepted_authority() const -> std::optional<core::pull_request_authority>
	{
		return Epoch != nullptr ? Epoch->state().Authority : std::nullopt;
	}

	void babysat_update_reader::shutdown()
	{
		if (Closing) {
			return;
		}
		Closing = true;
		Done    = { };
		Phase   = phase::idle;
		if (Read != nullptr) {
			Read->shutdown();
		}
		if (Epoch != nullptr) {
			Epoch->shutdown();
		}
	}

	auto babysat_update_reader::is_quiescent() const noexcept -> bool
	{
		return Classifying == 0U && (Read == nullptr || Read->is_quiescent()) && (Epoch == nullptr || Epoch->is_quiescent());
	}

	void babysat_update_reader::observe_read(const application::github_window_read_update& aUpdate)
	{
		if (Closing || Phase != phase::reading) {
			return;
		}
		// The read ended without the pull request: nothing to classify.
		if (!Read->state().PendingPullRequest && !aUpdate.Transition.AcceptedSnapshot.has_value()) {
			Stopped = "read ended without the pull request" + (aUpdate.ProviderError ? " (provider " + std::to_string(static_cast<int>(aUpdate.ProviderError->Failure)) + ")" : std::string{ })
				+ (aUpdate.Transition.PullRequest ? " (pull request transition)" : std::string{ }) + (aUpdate.Transition.Refusal ? " (refused " + std::to_string(static_cast<int>(aUpdate.Transition.Refusal->Reason)) + ")" : std::string{ })
				+ " diagnostics=" + std::to_string(aUpdate.Transition.Diagnostics.size());
			finish(std::nullopt);
		}
	}

	void babysat_update_reader::accept(application::accepted_pull_request_handoff aHandoff)
	{
		if (Closing || Phase != phase::reading || !Target) {
			return;
		}
		// Exactly the window's handoff: its smart-Git authority is bound to
		// the profile's account transport over the same repository.
		Authority = workbench_authority(aHandoff);
		Head      = std::string{ core::canonical_hex(aHandoff.Head).view() };
		Base      = std::string{ core::canonical_hex(aHandoff.Base).view() };
		Phase     = phase::ingesting;
		Stopped   = "ingesting";
		Epoch->accept(std::move(aHandoff));
		resolve();
	}

	void babysat_update_reader::invalidate(application::pull_request_authority_invalidation aInvalidation)
	{
		if (Epoch != nullptr) {
			Epoch->invalidate(std::move(aInvalidation));
		}
		if (Phase == phase::ingesting || Phase == phase::resolving) {
			finish(std::nullopt);
		}
	}

	void babysat_update_reader::publish(const application::epoch_presentation_update& /*aUpdate*/)
	{
		if (Phase == phase::ingesting) {
			resolve();
		}
	}

	/// Both ends' changes, once the new head is ingested: my returning point
	/// against its merge base, and the new head against its merge base.
	void babysat_update_reader::resolve()
	{
		if (Closing || Phase != phase::ingesting || !Target || !Authority) {
			return;
		}
		const auto& state = Epoch->state();
		if (state.Status == core::epoch_status::failed || state.Status == core::epoch_status::unavailable || state.Status == core::epoch_status::cancelled) {
			Stopped = "epoch " + std::to_string(static_cast<int>(state.Status));
			finish(std::nullopt);
			return;
		}
		if (!state.AcceptedRevision || std::string{ core::canonical_hex(state.AcceptedRevision->Head).view() } != Head || state.PendingIngestion) {
			return;
		}
		const auto head         = core::parse_git_commit_oid(Head);
		const auto base         = core::parse_git_commit_oid(Base);
		const auto returning    = core::parse_git_commit_oid(Target->ReturningHead);
		const auto returnedBase = core::parse_git_commit_oid(Target->ReturningBase);
		if (!head || !base) {
			finish(std::nullopt);
			return;
		}
		// Unknown returning point: what is new cannot be told.
		if (!returning || !returnedBase || *returning == *returnedBase || *head == *base) {
			Phase = phase::resolving;
			classify(application::returning_change_observation{ .Status = application::returning_change_status::earlier_unavailable });
			return;
		}
		auto request               = application::returning_change_request{ };
		request.WorkbenchAuthority = *Authority;
		request.Head               = *head;
		request.Steps              = { { .Parent = *returnedBase, .Commit = *returning }, { .Parent = *base, .Commit = *head } };
		request.Outside            = *returning;
		Phase                      = phase::resolving;
		const auto admitted        = Epoch->resolve_returning_change(std::move(request), [this, alive = std::weak_ptr<bool>{ Alive }](const application::returning_change_observation& aObservation) {
			if (const auto live = alive.lock(); live && *live && Phase == phase::resolving) {
				classify(aObservation);
			}
		});
		if (!admitted) {
			// Not ingested yet: asked again on the next projection.
			Phase   = phase::ingesting;
			Stopped = "returning change not admitted";
		}
	}

	void babysat_update_reader::classify(const application::returning_change_observation& aObservation)
	{
		if (Closing || !Target) {
			return;
		}
		using status = application::returning_change_status;
		if (aObservation.Status == status::stale || aObservation.Status == status::cancelled || aObservation.Status == status::failure) {
			Stopped = "returning change " + std::to_string(static_cast<int>(aObservation.Status));
			finish(std::nullopt);
			return;
		}
		auto observation = core::update_observation{ };
		if (aObservation.Status == status::earlier_unavailable) {
			observation.EarlierReadable = false;
		} else if (aObservation.Status == status::limit_exceeded) {
			observation.ChangedFiles = core::maximum_update_files + 1U;
		} else {
			auto files = std::map<std::string, core::update_file>{ };
			if (aObservation.Steps.size() == 2U) {
				for (const auto& file : aObservation.Steps[0].Files) {
					auto& entry         = files[file.Path];
					entry.Path          = file.Path;
					entry.EarlierBase   = file.Earlier;
					entry.EarlierHead   = file.Current;
					entry.InPullRequest = false;
					entry.Unreadable    = entry.Unreadable || file.TooLarge;
				}
				for (const auto& file : aObservation.Steps[1].Files) {
					auto& entry         = files[file.Path];
					entry.Path          = file.Path;
					entry.CurrentBase   = file.Earlier;
					entry.CurrentHead   = file.Current;
					entry.InPullRequest = true;
					entry.Unreadable    = entry.Unreadable || file.TooLarge;
				}
			} else {
				observation.EarlierReadable = false;
			}
			// A file past the read's bound was not read: one the pull request
			// changes now is interesting; any other leaves the update untold.
			auto omitted = aObservation.FilesOmitted;
			if (omitted > 0U && Read->accepted_snapshot()) {
				for (const auto& file : Read->accepted_snapshot()->Files) {
					if (omitted == 0U) {
						break;
					}
					if (!files.contains(file.Path)) {
						files[file.Path] = core::update_file{ .Path = file.Path, .Unreadable = true };
						--omitted;
					}
				}
			}
			if (omitted > 0U) {
				observation.EarlierReadable = false;
			}
			observation.ChangedFiles = files.size() + omitted;
			observation.Files.reserve(files.size());
			for (auto& [path, file] : files) {
				observation.Files.push_back(std::move(file));
			}
		}
		auto facts      = core::babysat_update_facts{ .Returning = Target->ReturningHead };
		auto mergedBase = false;
		if (Read->accepted_snapshot()) {
			const auto [commits, merges] = update_commits(*Read->accepted_snapshot(), Target->ReturningHead);
			facts.Commits                = commits;
			mergedBase                   = merges;
		}
		Phase = phase::classifying;
		++Classifying;
		// The core decides every file off the decision lane: the diffs are
		// the review's own engine's, over bytes already read.
		try {
			Ports.ClassifyEffects.post([this, lane = &Ports.DecisionLane, alive = std::weak_ptr<bool>{ Alive }, read = std::move(observation), facts, mergedBase]() mutable {
				auto matcher = core::make_xdiff_line_matcher();
				auto decided = std::optional<core::update_classification>{ };
				if (matcher != nullptr) {
					auto matching = application::diff_line_matching{ *matcher };
					decided       = core::classify_update(read, matching);
				}
				lane->post([this, alive, classification = std::move(decided), facts, mergedBase]() mutable {
					const auto live = alive.lock();
					if (!live) {
						return;
					}
					--Classifying;
					if (!*live || Closing || Phase != phase::classifying || !Target || !classification) {
						if (*live && !Closing) {
							finish(std::nullopt);
						}
						return;
					}
					facts.OnlyMergedBase = mergedBase && classification->uninteresting();
					finish(babysat_update_reading{ .Ref = Target->Ref, .Head = Head, .Base = Base, .Classification = std::move(*classification), .Facts = std::move(facts) });
				});
			});
		} catch (...) {
			--Classifying;
			finish(std::nullopt);
		}
	}

	void babysat_update_reader::finish(std::optional<babysat_update_reading> aReading)
	{
		auto done = std::exchange(Done, { });
		Phase     = phase::idle;
		Target.reset();
		if (done) {
			done(std::move(aReading));
		}
	}
}
