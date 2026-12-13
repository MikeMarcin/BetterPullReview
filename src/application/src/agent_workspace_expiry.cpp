#include "bpr/application/agent_workspace_expiry.hpp"

#include "bpr/application/agent_scratch_folder.hpp"

#include <algorithm>
#include <condition_variable>
#include <memory>
#include <mutex>
#include <optional>
#include <vector>

namespace bpr::application {
	struct workspace_lease_state
	{
		std::mutex                           Mutex;
		std::condition_variable_any          Released;
		std::optional<workspace_lease_owner> Owner;
	};

	agent_workspace_turn_lease::agent_workspace_turn_lease(std::shared_ptr<workspace_lease_state> aState)
		: State{ std::move(aState) }
	{ }

	agent_workspace_turn_lease::~agent_workspace_turn_lease()
	{
		{
			const auto lock = std::scoped_lock{ State->Mutex };
			State->Owner.reset();
		}
		State->Released.notify_all();
	}

	auto native_agent_session_store_port::try_lock_workspace(const std::string& aKey, const workspace_lease_owner aOwner,
															 const std::stop_token aWaitForCleanup) -> std::unique_ptr<agent_workspace_turn_lease>
	{
		auto state = std::shared_ptr<workspace_lease_state>{ };
		{
			const auto lock = std::scoped_lock{ WorkspaceLocksMutex };
			std::erase_if(WorkspaceLocks, [](const auto& aEntry) { return aEntry.second.expired(); });
			state = WorkspaceLocks[aKey].lock();
			if (!state) {
				state                = std::make_shared<workspace_lease_state>();
				WorkspaceLocks[aKey] = state;
			}
		}
		auto lock = std::unique_lock{ state->Mutex };
		if (aOwner == workspace_lease_owner::turn && aWaitForCleanup.stop_possible() && state->Owner == workspace_lease_owner::cleanup) {
			// Git verification can outlast the reviewer choosing another chat.
			// No catalog lock or other lease is held during this cancellable wait.
			state->Released.wait(lock, aWaitForCleanup, [&] { return state->Owner != workspace_lease_owner::cleanup; });
		}
		if (state->Owner || aWaitForCleanup.stop_requested()) {
			return nullptr;
		}
		auto lease   = std::make_unique<agent_workspace_turn_lease>(state);
		state->Owner = aOwner;
		return lease;
	}

	namespace {
		using lease_set = std::vector<std::unique_ptr<agent_workspace_turn_lease>>;

		/// Every lease that guards \p aRecord, or none when a turn holds any.
		[[nodiscard]] auto take_leases(native_agent_session_store_port& aStore, const retained_workspace_record& aRecord) -> std::optional<lease_set>
		{
			for (const auto& conversation : aRecord.Conversations) {
				if (aStore.has_proposal(conversation)) {
					return std::nullopt;
				}
			}
			auto leases = lease_set{ };
			for (const auto& conversation : aRecord.Conversations) {
				auto lease = aStore.try_lock_workspace("conversation:" + conversation, workspace_lease_owner::cleanup);
				if (!lease) {
					return std::nullopt;
				}
				leases.push_back(std::move(lease));
			}
			auto path = aStore.try_lock_workspace(agent_workspace_path_lease(aRecord.Workspace.Workspace.Path), workspace_lease_owner::cleanup);
			if (!path) {
				return std::nullopt;
			}
			leases.push_back(std::move(path));
			for (const auto& key : aRecord.Keys) {
				auto lease = aStore.try_lock_workspace(key, workspace_lease_owner::cleanup);
				if (!lease) {
					return std::nullopt;
				}
				leases.push_back(std::move(lease));
			}
			return leases;
		}

		struct observed_workspace
		{
			retained_workspace_record     Record;
			core::retained_workspace_fact Fact;
		};

		/// Measures each record; one whose folder is gone is cleared from the
		/// catalog and left out.
		[[nodiscard]] auto observe(native_agent_session_store_port& aStore, retained_workspace_files_port& aFiles, std::vector<retained_workspace_record> aRecords, const std::stop_token& aStop, const workspace_loss aLoss)
			-> std::vector<observed_workspace>
		{
			auto observed = std::vector<observed_workspace>{ };
			for (auto& record : aRecords) {
				if (aStop.stop_requested()) {
					break;
				}
				const auto measured = aFiles.measure(record.Workspace, aStop);
				if (!measured.Present && !record.Pending) {
					if (auto leases = take_leases(aStore, record); leases) {
						static_cast<void>(aStore.forget_workspace(record.Workspace, aLoss));
					}
					continue;
				}
				auto fact           = core::retained_workspace_fact{ };
				fact.Bytes          = measured.Bytes;
				fact.LastUseSeconds = std::max(record.LastUse.value_or(0), measured.NewestSeconds);
				fact.InUse          = record.Pending || !take_leases(aStore, record).has_value();
				fact.Ended          = record.Ended;
				observed.push_back({ .Record = std::move(record), .Fact = fact });
			}
			return observed;
		}
		auto sweep_records(native_agent_session_store_port& aStore, retained_workspace_files_port& aFiles, std::vector<retained_workspace_record> aRecords,
						   const retained_workspace_sweep aSweep, const core::agent_workspace_expiry_policy& aPolicy, const std::int64_t aNowSeconds, const std::stop_token aStop, const workspace_loss aLoss = workspace_loss::replace_on_demand) -> retained_workspace_summary
		{
			auto       summary  = retained_workspace_summary{ };
			const auto observed = observe(aStore, aFiles, std::move(aRecords), aStop, aLoss);
			auto       facts    = std::vector<core::retained_workspace_fact>{ };
			facts.reserve(observed.size());
			for (const auto& item : observed) {
				facts.push_back(item.Fact);
				summary.Bytes += item.Fact.Bytes;
				summary.InUse += item.Fact.InUse ? 1U : 0U;
			}
			summary.Count     = observed.size();
			const auto chosen = aSweep == retained_workspace_sweep::policy ? core::choose_expired_workspaces(facts, aPolicy, aNowSeconds)
				: aSweep == retained_workspace_sweep::remove_all           ? core::choose_all_idle_workspaces(facts)
																		   : std::vector<core::workspace_expiry_choice>{ };
			for (const auto& choice : chosen) {
				if (aStop.stop_requested()) {
					break;
				}
				const auto& item   = observed[choice.Index];
				const auto  leases = take_leases(aStore, item.Record);
				if (!leases) {
					++summary.InUse;
					continue;
				}
				const auto removal = aFiles.remove(item.Record.Workspace, aStop);
				if (removal == retained_workspace_removal::in_use) {
					++summary.InUse;
					continue;
				}
				if (removal == retained_workspace_removal::refused) {
					++summary.Failed;
					continue;
				}
				// The folder is gone either way. A catalog that could not be
				// written still names it; the next sweep finds it gone and clears it.
				if (!aStore.forget_workspace(item.Record.Workspace, aLoss)) {
					++summary.Failed;
				}
				++summary.Removed;
				summary.RemovedBytes += item.Fact.Bytes;
				--summary.Count;
				summary.Bytes -= item.Fact.Bytes;
			}
			return summary;
		}
	} // namespace

	auto sweep_retained_workspaces(native_agent_session_store_port& aStore, retained_workspace_files_port& aFiles, const retained_workspace_sweep aSweep,
								   const core::agent_workspace_expiry_policy& aPolicy, const std::int64_t aNowSeconds, const std::stop_token aStop)
		-> retained_workspace_summary
	{
		auto summary = retained_workspace_summary{ };
		auto records = aStore.retained_workspaces();
		if (!records) {
			summary.Unavailable = true;
			return summary;
		}
		return sweep_records(aStore, aFiles, std::move(*records), aSweep, aPolicy, aNowSeconds, aStop);
	}

	auto clean_departed_agent_files(native_agent_session_store_port& aStore, retained_workspace_files_port& aFiles, const agent_file_owner& aOwner,
									const std::filesystem::path& aScratchRoot, const std::stop_token aStop) -> retained_workspace_summary
	{
		const auto scope = aStore.pull_request_scope(aOwner);
		if (!scope || scope->empty() || aStop.stop_requested()) {
			return { .Unavailable = true };
		}
		auto records = aStore.retained_workspaces();
		if (!records) {
			return { .Unavailable = true };
		}
		// A shared folder goes only if all its holders and every key agree.
		// A prewarmed workspace has only a key, a legacy one only a holder.
		std::erase_if(*records, [&](const retained_workspace_record& aRecord) {
			return (aRecord.Keys.empty() && aRecord.Scopes.empty())
				|| !std::ranges::all_of(aRecord.Scopes, [&](const auto& aHeld) { return aHeld == *scope; })
				|| !std::ranges::all_of(aRecord.Keys, [&](const auto& aKey) { return aKey.starts_with(*scope); });
		});
		auto summary = sweep_records(aStore, aFiles, std::move(*records), retained_workspace_sweep::remove_all, { }, 0, aStop, workspace_loss::retire_conversations);
		// Only a session without a workspace can retire. A refused, busy or
		// unverifiable tree therefore also protects its scratch folder.
		const auto sessions = aStore.idle_conversations(*scope);
		if (!sessions) {
			summary.Unavailable = true;
			return summary;
		}
		for (const auto& id : *sessions) {
			if (aStop.stop_requested()) {
				break;
			}
			if (id.size() != 32U || id.find_first_not_of("0123456789abcdef") != std::string::npos) {
				++summary.Failed;
				continue;
			}
			const auto lease = aStore.try_lock_workspace("conversation:" + id, workspace_lease_owner::cleanup);
			if (!lease || aStore.has_proposal(id)) {
				++summary.InUse;
				continue;
			}
			if (!aStore.retire_conversation(*scope, id) || (!aScratchRoot.empty() && !remove_agent_scratch_folder(aScratchRoot, id))) {
				++summary.Failed;
			}
		}
		return summary;
	}
} // namespace bpr::application
