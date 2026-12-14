#include "github_application/profile_runtime.hpp"

#include "github_application/cli_accounts.hpp"

#include "bpr/qt/babysat_count.hpp"

#include <QObject>

#include <algorithm>

namespace bpr::app {
	void github_profile_runtime::note_profile_cleanup_failure(std::string aDetail)
	{
		if (CleanupDetail.empty()) {
			CleanupDetail = aDetail.empty() ? std::string{ "unnamed" } : std::move(aDetail);
		}
	}

	void github_profile_runtime::begin_shutdown()
	{
		Closing = true;
		if (EnergyTimer) {
			EnergyTimer->stop();
		}
		QObject::disconnect(EnergyActivation);
		WorkMetrics.reset();
		if (EnergySampler) {
			EnergySampler->shutdown();
		}
		if (Insights) {
			Insights->hide();
			Insights->set_dispatch({ });
		}
		if (InsightsHost) {
			InsightsHost->shutdown();
		}
		cli_account_users().set(this, std::nullopt);
		if (Diagnostics) {
			Diagnostics->shutdown();
		}
		if (Maintenance) {
			Maintenance->shutdown();
		}
		if (ServicesClosing) {
			return;
		}
		ServicesClosing = true;
#if defined(BPR_AGENT_INTEGRATIONS)
		// [[BPR-2293]]. A sweep in progress stops between workspaces.
		WorkspaceExpiryStop.request_stop();
		WorkspaceExpiryTimer.reset();
#endif
		if (ReviewRestoration) {
			if (RestorationOrderly) {
				ReviewRestoration->shutdown_orderly();
			} else {
				ReviewRestoration->shutdown();
			}
		}
		for (auto& owner : DraftOwners) {
			owner.Host->shutdown();
		}
		if (DeviceHost) {
			DeviceHost->shutdown();
		}
		if (Connections) {
			Connections->shutdown();
		}
		if (Host) {
			Host->shutdown();
		}
		if (Activity) {
			Activity->shutdown();
		}
		if (BabysatUpdates) {
			BabysatUpdates->shutdown();
		}
#if defined(BPR_AGENT_INTEGRATIONS)
		if (BabysatPreparation) {
			BabysatPreparation->shutdown();
		}
#endif
		if (InsightsRecorder) {
			InsightsRecorder->set_agent_runs_observer({ });
		}
		if (Babysitting) {
			Babysitting->shutdown();
			qt::show_babysat_count(this, BabysittingSink != nullptr ? BabysittingSink->tray_icon() : nullptr, 0);
		}
		if (Discovery) {
			Discovery->shutdown();
		}
		if (QueueHost) {
			QueueHost->shutdown();
		}
		if (AppearancePreferences) {
			AppearancePreferences->shutdown();
		}
		if (WorkbenchPreferences) {
			WorkbenchPreferences->shutdown();
		}
		if (ViewFilterMemory) {
			ViewFilterMemory->shutdown();
		}
		if (DiscussPreferences) {
			DiscussPreferences->shutdown();
		}
#if defined(BPR_AGENT_INTEGRATIONS)
		// [[BPR-2181]]. The review agent runtimes' stacks consume the epoch
		// registry and the agent lane: they close first.
		if (AgentRuntimes) {
			AgentRuntimes->shutdown();
		}
#endif
		close_epoch_actors();
		if (Images) {
			Images->shutdown();
		}
	}

	/// [[BPR-2181]]. A runtime's agent workspace is removed through its
	/// stack's epoch host, a consumer of these actors: they close only once
	/// every runtime is quiescent, so a refused removal can still be retried.
	void github_profile_runtime::close_epoch_actors()
	{
#if defined(BPR_AGENT_INTEGRATIONS)
		if (AgentRuntimes && !AgentRuntimes->is_quiescent()) {
			return;
		}
#endif
		// RFC-BPR-0140. And so is the babysat update reader's epoch host.
		if (BabysatUpdates && !BabysatUpdates->is_quiescent()) {
			return;
		}
#if defined(BPR_AGENT_INTEGRATIONS)
		// RFC-BPR-0141 ([[BPR-2562]]). And a preparation run's read and stack.
		if (BabysatPreparation && !BabysatPreparation->is_quiescent()) {
			BabysatPreparation->retry_cleanup();
			return;
		}
#endif
		if (EpochActorsClosed) {
			return;
		}
		EpochActorsClosed = true;
		if (EpochActors) {
			EpochActors->shutdown();
		}
	}

	void github_profile_runtime::poll_shutdown()
	{
		if (!ServicesClosing || ShutdownComplete) {
			return;
		}
		// [[BPR-2526]]. The final record was accepted before close was
		// posted. Keep pumping input until the log actually drains.
		if (Diagnostics && Diagnostics->closing_log()) {
			ShutdownComplete = Diagnostics->quiescent();
			return;
		}
#if defined(BPR_AGENT_INTEGRATIONS)
		if (AgentRuntimes && !AgentRuntimes->is_quiescent()) {
			// [[BPR-2181]]. A runtime's workspace whose removal was refused is
			// tried again, as a window's shutdown poll does for its own host,
			// while the epoch actors it is removed through are still open.
			AgentRuntimes->retry_cleanup();
			return;
		}
#endif
		close_epoch_actors();
		if (InsightsInitializing || !InsightsEffects.idle() || (InsightsHost && !InsightsHost->quiescent()) || (Diagnostics && !Diagnostics->quiescent()) || (Maintenance && !Maintenance->quiescent())) {
			return;
		}
		if ((Connections && !Connections->quiescent()) || ReleaseAccessPending != 0U || (ReviewRestoration && !ReviewRestoration->is_quiescent()) || (Host && !Host->is_quiescent()) || (DeviceHost && !DeviceHost->is_quiescent())
			|| (DevicePersistence && !DevicePersistence->is_quiescent()) || (QueueHost && !QueueHost->is_quiescent()) || (Discovery && !Discovery->is_quiescent())
			|| (AppearancePreferences && !AppearancePreferences->is_quiescent()) || (WorkbenchPreferences && !WorkbenchPreferences->is_quiescent())
			|| (ViewFilterMemory && !ViewFilterMemory->quiescent()) || (DiscussPreferences && !DiscussPreferences->quiescent())
			|| (EpochActors && !EpochActors->is_quiescent()) || (BabysatUpdates && !BabysatUpdates->is_quiescent())
#if defined(BPR_AGENT_INTEGRATIONS)
			|| (BabysatPreparation && !BabysatPreparation->is_quiescent())
#endif
			|| AgentWorkspaceRecoveryPending.load(std::memory_order_acquire)
			|| (Images && !Images->quiescent())) {
			return;
		}
		if (!ImageDecodeEffects.idle() || std::ranges::any_of(ImageFetchEffects, [](const worker_executor& aLane) { return !aLane.idle(); })
			|| std::ranges::any_of(DiscoveryEffects, [](const worker_executor& aLane) { return !aLane.idle(); })) {
			return;
		}
		if (!ConnectionEffects.idle() || !ProviderEffects.idle() || !VaultEffects.idle() || !DeviceBindingEffects.idle() || !DeviceTransportEffects.idle()
			|| !EpochEffects.idle() || !EpochHistoryEffects.idle() || !DiffEffects.idle() || !SearchEffects.idle() || !PrepareEffects.idle()
			|| !WorkbenchEffects.idle() || !AppearanceEffects.idle() || !QueueEffects.idle()
			|| !ReviewMutationEffects.idle() || !ReviewSubmissionEffects.idle() || !ReviewLedgerEffects.idle()) {
			return;
		}
#if defined(BPR_AGENT_INTEGRATIONS)
		if (AgentRuntimes && !AgentRuntimes->is_quiescent()) {
			return;
		}
		if (!AgentEffects.idle() || !McpEffects.idle() || !TourAgentEffects.idle() || !WorkspaceExpiryEffects.idle()) {
			return;
		}
#endif
#if defined(BPR_LOCAL_AUTOMATION)
		if (!OwnerCommandEffects.idle()) {
			return;
		}
#endif
		if (!AgentWorkspaceCleanupAttempted) {
			AgentWorkspaceCleanupAttempted = true;
			if (AgentWorkspaceParent
				&& !adapters::git::remove_installed_agent_workspace_parent(*AgentWorkspaceParent)) {
				// [[BPR-0875]]. Distinct from the recovery refusal above: this
				// one is a removal at quit, and only this one is about a path
				// that would not go away.
				note_profile_cleanup_failure(
					std::string{ "agent-workspace-parent-remove:" } + AgentWorkspaceParent->Path.string());
				AgentWorkspaceCleanupFailed = true;
			}
		}
		// [[BPR-0875]]. The profile's own flag folds five sources together,
		// and a real quit turns it into exit 1, so each one is named here as
		// it is folded in. The window host's own detail is taken whole: it
		// already says which of its three cleanups refused and why.
		if (ReviewRestoration && ReviewRestoration->projection_delivery_failed()) {
			note_profile_cleanup_failure("review-restoration-projection-delivery");
			CleanupFailed = true;
		}
		if (UpdateShutdown && ((ReviewRestoration && !ReviewRestoration->durable()) || (AppearancePreferences && !AppearancePreferences->durable()) || (WorkbenchPreferences && WorkbenchPreferences->delivery_failed()))) {
			note_profile_cleanup_failure("update-state-flush");
			CleanupFailed = true;
		}
		// [[BPR-0817]]. Only the quit's own workspace cleanup reaches this fold:
		// the removal above, or a recovery that could not even be posted. Each
		// was named where it was raised. A recovery refusal does not reach it.
		// The refusal is decided at startup and stated in every window, and
		// under RFC-BPR-0033's owner-delegated amendment an orderly quit still
		// exits 0.
		if (AgentWorkspaceCleanupFailed) {
			note_profile_cleanup_failure("agent-workspace-cleanup:unnamed-origin");
			CleanupFailed = true;
		}
		if (AgentWorkspaceRecoveryPostFailed.load(std::memory_order_acquire)) {
			note_profile_cleanup_failure("agent-workspace-recovery-post");
			CleanupFailed = true;
		}
		if (Host && Host->shutdown_cleanup_failed()) {
			note_profile_cleanup_failure("application-host-shutdown-cleanup");
			CleanupFailed = true;
		}
		Provider->shutdown();
		AnonymousProvider->shutdown();
		ProfileCatalog->shutdown();
		SearchEffects.close_and_drain();
		DiffEffects.close_and_drain();
		PrepareEffects.close_and_drain();
		EpochHistoryEffects.close_and_drain();
		EpochEffects.close_and_drain();
#if defined(BPR_AGENT_INTEGRATIONS)
		AgentEffects.close_and_drain();
		McpEffects.close_and_drain();
		TourAgentEffects.close_and_drain();
		WorkspaceExpiryEffects.close_and_drain();
#endif
		InsightsEffects.close_and_drain();
		ConnectionEffects.close_and_drain();
		WorkbenchEffects.close_and_drain();
		AppearanceEffects.close_and_drain();
		QueueEffects.close_and_drain();
		ReviewMutationEffects.close_and_drain();
		ReviewSubmissionEffects.close_and_drain();
		ReviewLedgerEffects.close_and_drain();
		for (auto& lane : ImageFetchEffects) {
			lane.close_and_drain();
		}
		ImageDecodeEffects.close_and_drain();
		for (auto& lane : DiscoveryEffects) {
			lane.close_and_drain();
		}
		ProviderEffects.close_and_drain();
		VaultEffects.close_and_drain();
		DeviceTransportEffects.close_and_drain();
		DeviceBindingEffects.close_and_drain();
		// [[BPR-1831]]. Held-back storage, image and search ends first.
		StorageDiagnostics.reset();
		if (OperationAggregate) {
			OperationAggregate->flush();
		}
		if (DiagnosticLog) {
			static_cast<void>(DiagnosticLog->record({ .Operation = application::diagnostic_operation::application, .Outcome = application::diagnostic_outcome::shutdown }));
		}
		if (Diagnostics) {
			Diagnostics->close_log();
			return;
		}
		if (OwnedDiagnosticLog) {
			// The log was created but allocating its settings host failed.
			OwnedDiagnosticLog->close();
		}
		ShutdownComplete = true;
	}
}
