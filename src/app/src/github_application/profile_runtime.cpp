#include "github_application/profile_runtime.hpp"

#include "bpr/adapters/sqlite/agent_setup_store.hpp"
#include "bpr/application/github_window_read_host.hpp"
#include "bpr/application/insights_projection.hpp"
#include "bpr/application/profile_storage_authority.hpp"
#include "bpr/application/review_queue_notification.hpp"
#include "bpr/application/review_queue_refresh.hpp"
#include "bpr/core/anonymous_read_policy.hpp"
#include "bpr/core/appearance_model.hpp"
#include "bpr/core/babysat_status.hpp"
#include "bpr/core/home_open.hpp"
#include "bpr/core/pull_request_activity.hpp"
#include "bpr/core/review_queue_attention.hpp"
#include "bpr/qt/babysat_count.hpp"

#include <QCheckBox>
#include <QDesktopServices>
#include <QUrl>

#include <algorithm>
#include <limits>
#include <span>

namespace bpr::app {
	void github_profile_runtime::recent_changed()
	{
		for_each_window([](const window_observer& aObserver) { if (aObserver.RecentChanged) { aObserver.RecentChanged(); } });
	}

	auto github_profile_runtime::ledger_observer(application::workbench_pull_request_authority aAuthority, core::bpr_window_context aOrigin)
		-> std::function<void(application::ledger_change)>
	{
		auto pending = std::make_shared<pending_ledger_changes>();
		return [weak = weak_from_this(), pending, aAuthority, aOrigin](application::ledger_change aChange) {
			const auto self = weak.lock();
			if (!self) {
				return;
			}
			const auto lock = std::scoped_lock{ pending->Mutex };
			switch (aChange.Domain) {
			case application::ledger_change_domain::receipt:
				pending->Receipts = true;
				if (!aChange.File || pending->ReceiptFiles.size() >= maximum_named_receipt_changes) {
					pending->AllReceipts = true;
					pending->ReceiptFiles.clear();
				} else if (!pending->AllReceipts) {
					pending->ReceiptFiles.push_back(*aChange.File);
				}
				break;
			case application::ledger_change_domain::conversation:    pending->Conversations = true; break;
			case application::ledger_change_domain::private_records: pending->PrivateRecords = true; break;
			}
			if (pending->Scheduled) {
				return;
			}
			pending->Scheduled = true;
			self->DecisionLane.post([weak, pending, aAuthority, aOrigin] {
				auto changes = ledger_changes{ };
				{
					const auto drainLock = std::scoped_lock{ pending->Mutex };
					changes              = {
						.Receipts       = std::exchange(pending->Receipts, false),
						.AllReceipts    = std::exchange(pending->AllReceipts, false),
						.Conversations  = std::exchange(pending->Conversations, false),
						.PrivateRecords = std::exchange(pending->PrivateRecords, false),
						.ReceiptFiles   = std::exchange(pending->ReceiptFiles, { }),
						.Origin         = aOrigin,
					};
					pending->Scheduled = false;
				}
				const auto owner = weak.lock();
				if (!owner || owner->Closing || !owner->Host || owner->Host->accepted_identity_generation() != aAuthority.IdentityGeneration) {
					return;
				}
				owner->for_each_window([&](const window_observer& aObserver) {
					if (aObserver.Ledger) {
						try {
							aObserver.Ledger(aAuthority, changes);
						} catch (...) { }
					}
				});
			});
		};
	}

	void github_profile_runtime::present_insights(core::bpr_window_context aContext, QWidget* aOpener, const qt::appearance_profile* aAppearance)
	{
		if (!current_window(aContext)) {
			return;
		}
		if (!Insights) {
			Insights = std::make_unique<qt::insights_window>();
		}
		InsightsOwner = aContext;
		Insights->set_profile_label(QString::fromStdString(Admission.Label));
		Insights->setPalette(aOpener->palette());
		Insights->setFont(aOpener->font());
		if (aAppearance) {
			Insights->set_chart_colors(aAppearance->color(core::appearance_role::state_accepted), aAppearance->color(core::appearance_role::state_unread));
		}
		const auto weak = weak_from_this();
		Insights->set_dispatch({
			.Refresh      = [weak](bool aStorage) {
				if (auto self = weak.lock(); self && !self->Closing && self->InsightsHost) {
					self->WorkMetrics->flush();
                        const auto work = !self->ProviderEffects.idle() || std::ranges::any_of(self->DiscoveryEffects, [](const worker_executor& aLane) { return !aLane.idle(); }) ? "GitHub requests" : !self->EpochEffects.idle() ? "Git cache work" : !self->DiffEffects.idle() ? "Computing diffs" : !self->SearchEffects.idle() ? "Searching source" : "Idle";
					self->InsightsHost->refresh(aStorage, std::string{ work } + "\nNext inbox refresh: on activation");
				} },
			.RevealData   = [weak] { if (auto self = weak.lock(); self && !self->Closing) { QDesktopServices::openUrl(QUrl::fromLocalFile(QString::fromStdU16String(self->ApplicationDataRoot.u16string()))); } },
			.Export       = [weak, aContext] { if (auto self = weak.lock()) { self->present_diagnostic_export(aContext, core::diagnostic_export_policy::anonymized); } },
			.ManageCaches = [weak, aContext] { if (auto self = weak.lock()) { self->present_settings(aContext, qt::settings_page::storage_and_privacy); } },
		});
		Insights->present(aOpener);
	}

	void github_profile_runtime::present_settings(core::bpr_window_context aContext, std::optional<qt::settings_page> aPage)
	{
		if (!current_window(aContext)) {
			return;
		}
		if (!Settings) {
			Settings = std::make_unique<qt::settings_window>();
			Settings->set_profile_label(QString::fromStdString(Admission.Label));
		}
		if (SettingsOwner && *SettingsOwner != aContext) {
			const auto previous = Observers.find(*SettingsOwner);
			if (previous != Observers.end() && previous->second.UnmountSettings) {
				previous->second.UnmountSettings();
			}
		}
		SettingsOwner    = aContext;
		const auto found = Observers.find(aContext);
		if (found != Observers.end() && found->second.Settings) {
			found->second.Settings(*Settings, aPage);
		}
		if (!Maintenance) {
			Maintenance = release_maintenance_controls::start_profile(ApplicationDataRoot, RuntimeLease, Admission.Authority.profile(), MaintenanceRetirement, std::dynamic_pointer_cast<application::diagnostic_control_port>(DiagnosticLog));
		}
		Maintenance->attach(*Settings, Admission.Label);
		if (Diagnostics) {
			Diagnostics->attach(*Settings);
		}
		attach_babysitting_settings(*Settings);
	}

	void github_profile_runtime::attach_babysitting_settings(qt::settings_window& aSettings)
	{
		if (Babysitting == nullptr || aSettings.findChild<QWidget*>(QStringLiteral("babysittingSettingsGroup")) != nullptr) {
			return;
		}
		// RFC-BPR-0138: what new babysitting takes; Babysitting Options… on a
		// babysat row changes one pull request's.
		auto* const card    = new qt::babysitting_settings_card;
		BabysittingDefaults = card->form();
		BabysittingDefaults->set_options(Babysitting->defaults());
		BabysittingDefaults->set_change_observer([this] {
			if (!Closing && Babysitting != nullptr && BabysittingDefaults) {
				static_cast<void>(Babysitting->apply(application::babysitting_intent{ .Gesture = application::babysitting_gesture::defaults, .Options = BabysittingDefaults->options() }));
			}
		});
		// RFC-BPR-0140 ([[BPR-2559]]). Off by default.
		auto* const reviewed = card->babysit_reviewed();
		reviewed->setChecked(Babysitting->babysit_reviewed());
		QObject::connect(reviewed, &QCheckBox::toggled, card, [this](const bool aOn) {
			if (!Closing && Babysitting != nullptr) {
				static_cast<void>(Babysitting->apply(application::babysitting_intent{ .Gesture = application::babysitting_gesture::babysit_reviewed, .Reviewed = aOn }));
			}
		});
		// RFC-BPR-0141 ([[BPR-2561]]). The preparation budget's numbers are
		// settings (P15).
		auto* const budget = card->budget();
		budget->set_budget(Babysitting->state().Budget);
		budget->set_change_observer([this, form = QPointer<qt::babysitting_budget_form>{ budget }] {
			if (!Closing && Babysitting != nullptr && form) {
				static_cast<void>(Babysitting->apply(application::babysitting_intent{ .Gesture = application::babysitting_gesture::budget, .Budget = form->budget() }));
			}
		});
		// Under the page's sentence, above the window's sections.
		const auto* const page     = aSettings.page_widget(qt::settings_page::home_and_queue);
		const auto* const sentence = page != nullptr ? page->findChild<QWidget*>(QStringLiteral("reviewsSubtitle"), Qt::FindDirectChildrenOnly) : nullptr;
		aSettings.adopt_panel_below(qt::settings_page::home_and_queue, card, sentence);
	}

	void github_profile_runtime::present_diagnostic_export(core::bpr_window_context aContext, core::diagnostic_export_policy aPolicy)
	{
		if (!current_window(aContext)) {
			return;
		}
		if (!Settings) {
			Settings = std::make_unique<qt::settings_window>();
			Settings->set_profile_label(QString::fromStdString(Admission.Label));
		}
		if (!Maintenance) {
			Maintenance = release_maintenance_controls::start_profile(ApplicationDataRoot, RuntimeLease, Admission.Authority.profile(), MaintenanceRetirement, std::dynamic_pointer_cast<application::diagnostic_control_port>(DiagnosticLog));
		}
		Maintenance->attach(*Settings, Admission.Label);
		Maintenance->open_export(aPolicy);
	}

	auto github_profile_runtime::current(const core::bpr_window_context& aContext) const noexcept -> bool { return current_window(aContext); }

	github_profile_runtime::epoch_contexts::epoch_contexts(github_profile_runtime& aOwner)
		: Owner{ aOwner }
	{ }

	auto github_profile_runtime::epoch_contexts::current(core::bpr_window_context aContext) const noexcept -> bool { return Owner.current_window(aContext); }

	auto github_profile_runtime::current_window(core::bpr_window_context aContext) const noexcept -> bool
	{
		if (Closing || aContext.Profile != Admission.Authority.profile() || !Observers.contains(aContext)) {
			return false;
		}
		try {
			return !WindowAdmission || WindowAdmission(aContext);
		} catch (...) {
			return false;
		}
	}

	auto github_profile_runtime::drafts(const application::shared_draft_authority& aAuthority) -> std::optional<draft_owner>
	{
		for (const auto& owner : DraftOwners) {
			if (owner.Host->authority() == aAuthority) {
				return owner;
			}
		}
		if (Closing || DraftOwners.size() >= application::maximum_shared_drafts || LastDraftScope == std::numeric_limits<std::uint64_t>::max()) {
			return std::nullopt;
		}
		auto scope = core::review_draft_scope_id{ ++LastDraftScope };
		auto owner = draft_owner{ scope, std::make_shared<application::shared_draft_application_host>(aAuthority, scope, *this) };
		DraftOwners.push_back(owner);
		return owner;
	}

	auto github_profile_runtime::markdown_image_media_factory(adapters::github::detail::github_provider::media_transport_factory aProduction)
		-> adapters::github::detail::github_provider::media_transport_factory
	{
#if defined(BPR_BUILD_TESTING)
		if (Fixture) {
			return Fixture->markdown_image_media_factory();
		}
#endif
		return aProduction;
	}

	void github_profile_runtime::publish(const application::github_presentation_update& aUpdate)
	{
		reconcile_release_access();
		// Invalidation is presented before the host retires its previous
		// accepted model. Remember only when an accepted session is delivered.
		if (aUpdate.Session) {
			observe_connection();
		}
		if (aUpdate.Transition && aUpdate.Transition->Identity && aUpdate.Transition->Identity->Generation != QueueIdentityGeneration) {
			QueueIdentityGeneration = aUpdate.Transition->Identity->Generation;
			if (QueueHost) {
				QueueHost->cancel();
			}
			if (QueueRefresh) {
				QueueRefresh->clear();
			}
			QueueActivity.reset();
			QueueActivityBaseline.reset();
			ActiveQueueNotifications.clear();
		}
		bind_device_refresh_authority(aUpdate);
		observe_restoration_session();
		if (aUpdate.Transition && aUpdate.Transition->Status) {
			recent_changed();
		}
		if (ReviewRestoration && RestorationStartup && ReviewRestoration->current_startup(RestorationStartup->Request)
			&& aUpdate.Transition && aUpdate.Transition->Status
			&& (aUpdate.Transition->Status->Status == core::github_status::session_failed || aUpdate.Transition->Status->Status == core::github_status::session_cancelled)) {
			ReviewRestoration->complete_startup(RestorationStartup->Request, std::unexpected(core::window_review_failure::unavailable));
		}
		record_cli_account_use();
		for_each_window([&](const window_observer& aObserver) { if (aObserver.Github){ aObserver.Github(aUpdate);
} });
		adopt_discovery();
		// A session change can end a window's read without a read update of its
		// own, so Home's discovery asks again whether it gives way.
		yield_discovery();
	}

	void github_profile_runtime::adopt_discovery()
	{
		// [[BPR-0990]]. The accepted account session, or none. The same session
		// again changes nothing, so every presentation may ask.
		if (Closing || Discovery == nullptr || Host == nullptr) {
			return;
		}
		const auto session = Host->access_mode() == core::github_access_mode::authenticated ? Host->accepted_profile_session() : std::nullopt;
		Discovery->adopt(session ? application::personal_discovery_session_of(*session) : std::nullopt);
		adopt_activity();
		adopt_babysitting();
	}

	void github_profile_runtime::adopt_babysitting()
	{
		if (Closing || Babysitting == nullptr || Host == nullptr) {
			return;
		}
		const auto session = Host->access_mode() == core::github_access_mode::authenticated ? Host->accepted_profile_session() : std::nullopt;
		Babysitting->adopt(session ? application::personal_discovery_session_of(*session) : std::nullopt);
	}

	void github_profile_runtime::present_babysitting()
	{
		if (Closing || Babysitting == nullptr) {
			return;
		}
		const auto projection = Babysitting->projection();
		if (BabysittingDefaults && BabysittingDefaults->options() != projection.State.Defaults) {
			BabysittingDefaults->set_options(projection.State.Defaults);
		}
		for_each_window([&](const window_observer& aObserver) {
			if (aObserver.PresentBabysitting) {
				aObserver.PresentBabysitting(projection);
			}
		});
		// RFC-BPR-0144 ([[BPR-2567]]). The raised, unseen babysat pull
		// requests, counted by the core, on the icon and the tray.
		qt::show_babysat_count(this, BabysittingSink != nullptr ? BabysittingSink->tray_icon() : nullptr, core::babysat_raised_unseen_count(projection.State));
		read_babysat_updates();
	}

	void github_profile_runtime::read_babysat_updates()
	{
		if (Closing || Babysitting == nullptr || QueueHost == nullptr || Host == nullptr || Provider == nullptr || !EpochActors || !EpochCatalogs || !EpochEntropy || !EpochClock
			|| (BabysatUpdates != nullptr && BabysatUpdates->busy())) {
			return;
		}
		const auto& state = Babysitting->state();
		for (const auto& ref : Babysitting->updates_due()) {
			const auto pullRequest = std::ranges::find(state.PullRequests, ref, &core::babysat_pull_request::Ref);
			if (pullRequest == state.PullRequests.end() || BabysatUpdatesTried.contains({ ref, pullRequest->Memory.Head })) {
				continue;
			}
			if (BabysatUpdates == nullptr) {
				// Above every window's session and every agent runtime's.
				BabysatUpdates = babysat_update_reader::make(babysat_update_reader_ports{
					.Host                = *Host,
					.Reads               = *Provider,
					.DecisionLane        = DecisionLane,
					.Actors              = *EpochActors,
					.Catalogs            = *EpochCatalogs,
					.Entropy             = *EpochEntropy,
					.Clock               = *EpochClock,
					.EpochEffects        = EpochEffects,
					.ClassifyEffects     = WorkbenchEffects,
					.LedgerEffects       = ReviewLedgerStoreEffects,
					.ApplicationDataRoot = ApplicationDataRoot,
					.Log                 = DiagnosticLog,
					.Profile             = Config.Profile,
					.Session             = core::application_session_id{ std::uint64_t{ 1U } << 41U },
				});
				if (BabysatUpdates == nullptr) {
					return;
				}
			}
			auto target = babysat_update_target{ .Ref = ref, .ReturningHead = pullRequest->ReturningHead, .ReturningBase = pullRequest->ReturningBase, .Head = pullRequest->Memory.Head };
			// A read not started (no session yet) is asked again on the next
			// change; one started is not sent again for the same head.
			if (BabysatUpdates->read(std::move(target), [this](std::optional<babysat_update_reading> aReading) { settle_babysat_update(std::move(aReading)); })) {
				BabysatUpdatesTried.insert({ ref, pullRequest->Memory.Head });
				return;
			}
		}
	}

	void github_profile_runtime::settle_babysat_update(std::optional<babysat_update_reading> aReading)
	{
		if (Closing || Babysitting == nullptr || QueueHost == nullptr) {
			return;
		}
		if (aReading) {
			// The update decided is the head the reader read. Until Home's row
			// is at that head ([[BPR-2560]]) there is no Seen to say: a row
			// at the head I reviewed says nothing changed since my review.
			// The files are decided now, so the review carries their
			// progress; an update with nothing new waits for the row and is
			// decided again against it, whose facts (a dismissed approval, a
			// request again) say whether the Seen is mine.
			const auto queue        = QueueHost->queue();
			const auto item         = std::ranges::find(queue, aReading->Ref, &core::queue_item::Ref);
			const auto atRow        = item != queue.end() && item->Facts.Waiting.Head == aReading->Head;
			auto       read         = atRow ? *item : core::queue_item{ .Ref = aReading->Ref };
			read.Facts.Waiting.Head = aReading->Head;
			if (!atRow && aReading->Classification.uninteresting()) {
				BabysatUpdatesWaiting.insert_or_assign(aReading->Ref, *aReading);
			} else {
				BabysatUpdatesWaiting.erase(aReading->Ref);
			}
			if (Babysitting->decide_update(read, aReading->Classification, aReading->Facts) && atRow) {
				// RFC-BPR-0140 AC06. The row's Seen alone: no comment is read.
				QueueHost->apply(application::queue_seen_intent{ .Ref = aReading->Ref, .Head = aReading->Head });
				Babysitting->returning(aReading->Ref, aReading->Head, aReading->Base);
			}
			prepare_babysat_update(*aReading);
		}
		// The next one, off this answer.
		DecisionLane.post([this] { read_babysat_updates(); });
	}

	void github_profile_runtime::prepare_babysat_update(const babysat_update_reading& aReading)
	{
		if (Closing || Babysitting == nullptr) {
			return;
		}
		const auto& state = Babysitting->state();
		const auto  found = std::ranges::find(state.PullRequests, aReading.Ref, &core::babysat_pull_request::Ref);
		if (found == state.PullRequests.end()) {
			return;
		}
		// A copy: asking may change the state the pull request is read from.
		const auto pullRequest = *found;
		for (const auto& request : core::babysat_update_preparations(pullRequest, aReading.Classification, aReading.Head, aReading.Conversations)) {
			static_cast<void>(Babysitting->prepare(request));
		}
	}

#if defined(BPR_AGENT_INTEGRATIONS)
	void github_profile_runtime::set_preparation_agent(std::optional<babysat_preparation_agent_context> aAgent)
	{
		PreparationAgent = std::move(aAgent);
	}
#endif

	void github_profile_runtime::settle_waiting_babysat_updates(const application::queue_landing_projection& aProjection)
	{
		if (BabysatUpdatesWaiting.empty() || BabysatUpdatesWaitingPosted) {
			return;
		}
		const auto items  = aProjection.UpdatedItem ? std::span<const core::queue_item>{ &*aProjection.UpdatedItem, 1U } : std::span<const core::queue_item>{ aProjection.Items };
		const auto listed = std::ranges::any_of(items, [this](const core::queue_item& aItem) {
			const auto waiting = BabysatUpdatesWaiting.find(aItem.Ref);
			return waiting != BabysatUpdatesWaiting.end() && waiting->second.Head == aItem.Facts.Waiting.Head;
		});
		if (!listed) {
			return;
		}
		// Posted, so nothing is applied to the queue while its projection is
		// delivered; settled once the row is there.
		BabysatUpdatesWaitingPosted = true;
		try {
			DecisionLane.post([this] {
				BabysatUpdatesWaitingPosted = false;
				if (Closing || Babysitting == nullptr || QueueHost == nullptr) {
					return;
				}
				const auto queue = QueueHost->queue();
				auto       ready = std::vector<babysat_update_reading>{ };
				for (auto each = BabysatUpdatesWaiting.begin(); each != BabysatUpdatesWaiting.end();) {
					const auto row = std::ranges::find(queue, each->first, &core::queue_item::Ref);
					if (row != queue.end() && row->Facts.Waiting.Head == each->second.Head) {
						ready.push_back(std::move(each->second));
						each = BabysatUpdatesWaiting.erase(each);
					} else {
						++each;
					}
				}
				for (auto& reading : ready) {
					settle_babysat_update(std::move(reading));
				}
			});
		} catch (...) {
			BabysatUpdatesWaitingPosted = false;
		}
	}

	void github_profile_runtime::activate_babysitting()
	{
		if (Closing || Babysitting == nullptr) {
			return;
		}
		// RFC-BPR-0138: activating a raise opens that pull request, in the
		// focused window first, then any. RFC-BPR-0144 ([[BPR-2567]]): its
		// status, where a window can show it; the pull request otherwise.
		const auto target = Babysitting->activate();
		if (!target) {
			return;
		}
		auto       opened = false;
		const auto open   = [&](const window_observer& aObserver) {
			if (!opened && aObserver.OpenBabysittingStatus) {
				opened = aObserver.OpenBabysittingStatus(*target);
			}
			if (!opened && aObserver.OpenNotified) {
				opened = aObserver.OpenNotified(target);
			}
		};
		if (Focused) {
			if (const auto found = Observers.find(*Focused); found != Observers.end() && !found->second.Lifetime.expired()) {
				open(found->second);
			}
		}
		for_each_window(open);
	}

	void github_profile_runtime::adopt_activity()
	{
		if (Closing || Activity == nullptr || Host == nullptr) {
			return;
		}
		const auto session = Host->access_mode() == core::github_access_mode::authenticated ? Host->accepted_profile_session() : std::nullopt;
		Activity->adopt(session ? application::personal_discovery_session_of(*session) : std::nullopt);
		present_activity();
	}

	void github_profile_runtime::present_activity()
	{
		if (Closing || Activity == nullptr) {
			return;
		}
		auto status = QString{ };
		switch (Activity->state()) {
		case application::pull_request_activity_state::off:         status = QStringLiteral("Off."); break;
		case application::pull_request_activity_state::signed_out:  status = QStringLiteral("Waiting for a GitHub sign-in."); break;
		case application::pull_request_activity_state::unsupported: status = QStringLiteral("Needs a GitHub CLI sign-in."); break;
		case application::pull_request_activity_state::watching:    status = QStringLiteral("Checking GitHub every minute."); break;
		case application::pull_request_activity_state::waiting:     status = QStringLiteral("GitHub is not answering; checking less often."); break;
		}
		const auto enabled = Activity->enabled();
		for_each_window([&](const window_observer& aObserver) {
			if (aObserver.PresentActivity) {
				aObserver.PresentActivity(enabled, status);
			}
		});
	}

	void github_profile_runtime::set_activity_enabled(const bool aEnabled)
	{
		if (Closing || Activity == nullptr) {
			return;
		}
		Activity->set_enabled(aEnabled);
		present_activity();
	}

	auto github_profile_runtime::activity_focus() -> std::vector<core::pull_request_ref>
	{
		auto focused = std::vector<core::pull_request_ref>{ };
		for_each_window([&](const window_observer& aObserver) {
			if (aObserver.FocusedPullRequest) {
				if (auto ref = aObserver.FocusedPullRequest()) {
					focused.push_back(std::move(*ref));
				}
			}
		});
		return focused;
	}

	void github_profile_runtime::activity_arrived(const std::vector<core::pull_request_ref>& aActive)
	{
		if (Closing || aActive.empty()) {
			return;
		}
		for_each_window([&](const window_observer& aObserver) {
			if (aObserver.ActivityArrived) {
				aObserver.ActivityArrived(aActive);
			}
		});
	}

	void github_profile_runtime::activate_activity()
	{
		if (Closing || Activity == nullptr) {
			return;
		}
		const auto target = Activity->activate();
		// The focused window first, then any: it opens the pull request, or for
		// a summary only comes forward on what it shows.
		auto       opened = false;
		const auto open   = [&](const window_observer& aObserver) {
			if (opened || !aObserver.OpenNotified) {
				return;
			}
			opened = aObserver.OpenNotified(target.PullRequest);
		};
		if (Focused) {
			if (const auto found = Observers.find(*Focused); found != Observers.end() && !found->second.Lifetime.expired()) {
				open(found->second);
			}
		}
		for_each_window(open);
	}

	void github_profile_runtime::yield_discovery()
	{
		if (Closing || Discovery == nullptr) {
			return;
		}
		const auto yields = [this] {
			auto lanes = std::vector<core::github_state>{ };
			for_each_window([&lanes](const window_observer& aObserver) {
				if (aObserver.ReadLane) {
					if (auto lane = aObserver.ReadLane()) {
						lanes.push_back(std::move(*lane));
					}
				}
			});
			// [[BPR-1680]]. Discovery on lanes of its own never holds up a read.
			const auto session = Host != nullptr && Host->access_mode() == core::github_access_mode::authenticated ? Host->accepted_profile_session() : std::nullopt;
			const auto beside  = Provider != nullptr && session && Provider->discovery_beside_reads(session->AccountTransport);
			return core::home_loading_yields(lanes, beside);
		};
		// Given way at once, in the turn of the gesture that asked for the
		// read, so the lane reaches that read next.
		if (yields()) {
			Discovery->yield(true);
			return;
		}
		if (!Discovery->yielding() || DiscoveryResumePosted) {
			return;
		}
		// Resumed on its own turn, so discovery never publishes into the window
		// read update being delivered; asked again then, so a read begun in
		// between keeps it waiting.
		DiscoveryResumePosted = true;
		try {
			DecisionLane.post([this, yields] {
				DiscoveryResumePosted = false;
				if (!Closing && Discovery != nullptr) {
					Discovery->yield(yields());
				}
			});
		} catch (...) {
			DiscoveryResumePosted = false;
			Discovery->yield(false);
		}
	}

	void github_profile_runtime::observe_recent_facts(const application::queue_landing_projection& aProjection)
	{
		const auto session   = Host->access_mode() == core::github_access_mode::authenticated ? Host->accepted_profile_session() : std::nullopt;
		const auto discovery = session ? application::personal_discovery_session_of(*session) : std::nullopt;
		if (ReviewRestoration && discovery && discovery->Queue == aProjection.Session) {
			const auto observed = aProjection.UpdatedItem ? std::span<const core::queue_item>{ &*aProjection.UpdatedItem, 1U } : std::span<const core::queue_item>{ aProjection.Items };
			for (const auto& item : observed) {
				const auto split = item.Ref.Repository.find('/');
				if ((item.Facts.Draft || !item.Facts.Author.empty()) && item.Ref.Host == discovery->Queue.Host && item.Ref.Account == discovery->Queue.Account && split != std::string::npos && item.Ref.Number > 0 && item.Ref.Number <= core::maximum_pull_request_number) {
					const auto destination = core::window_review_destination{ core::github_access_mode::authenticated, item.Ref.Host, { item.Ref.Repository.substr(0, split), item.Ref.Repository.substr(split + 1) }, core::pull_request_number{ static_cast<std::uint32_t>(item.Ref.Number) }, discovery->Viewer.Account };
					ReviewRestoration->accepted_draft(destination, item.Facts.Draft);
					// [[BPR-2605]]. A listed pull request the queue also holds
					// takes its author from there, so a row recorded before
					// authors were kept gains its byline without being opened.
					ReviewRestoration->accepted_author(destination, item.Facts.Author);
				}
			}
		}
	}

	void github_profile_runtime::publish(
		const application::queue_landing_projection& aProjection)
	{
		if (Closing) {
			return;
		}
		// [[BPR-0990]]. A repository saved since discovery last searched is
		// searched now. Posted, so discovery never publishes into the queue
		// projection that is being delivered; coalesced, so a burst of
		// projections asks once.
		if (!aProjection.UpdatedItem && Discovery != nullptr && !DiscoveryReconcilePosted) {
			DiscoveryReconcilePosted = true;
			try {
				DecisionLane.post([this] {
					DiscoveryReconcilePosted = false;
					if (!Closing && Discovery != nullptr) {
						Discovery->reconcile();
					}
				});
			} catch (...) {
				DiscoveryReconcilePosted = false;
			}
		}

		observe_recent_facts(aProjection);
		settle_waiting_babysat_updates(aProjection);

		// Presentation receives the exact accepted projection before any
		// notification can activate back into it.

		if (aProjection.UpdatedItem && (!QueueActivity || QueueActivity->Ref != aProjection.UpdatedItem->Ref)) {
			return;
		}
		const auto items   = aProjection.UpdatedItem ? std::span<const core::queue_item>{ &*aProjection.UpdatedItem, 1U } : std::span<const core::queue_item>{ aProjection.Items };
		auto       trusted = std::vector<core::queue_item>{ };
		for (const auto& item : items) {
			// [[BPR-1780]]. Compared as the queue decided it, with the
			// item's draft status.
			auto activity              = QueueActivity.has_value() ? QueueActivity->Activity : core::queue_activity_observation{ };
			activity.Draft             = item.Facts.Draft;
			const auto trustedActivity = QueueActivity.has_value()
				&& QueueActivity->Session == aProjection.Session
				&& QueueActivity->Ref == item.Ref
				&& item.Bucket
					== core::bucket_for(
						item.Membership, activity);
			if (trustedActivity) {
				trusted.push_back(item);
			}
		}
		// [[BPR-2330]]. Another author's draft waiting in Following is never
		// active, so the state it holds when marked ready is due then, once.
		const auto drafts = WorkbenchPreferences && WorkbenchPreferences->accepted() ? WorkbenchPreferences->accepted()->Behaviour.OthersDrafts : core::home_draft_placement::following;
		auto       step   = application::step_queue_notifications(ActiveQueueNotifications, aProjection.Session, trusted, drafts);
		for (const auto index : step.Due) {
			const auto& item = trusted[index];
#if defined(BPR_BUILD_TESTING)
			if (DisableNotificationRequestWire) {
				continue;
			}
#endif
			const auto unseen  = QueueActivity->Activity.UnseenComments;
			const auto request = application::notification_for(item, unseen, drafts);
			if (!request.has_value() || !core::permits_notification(aProjection.Preferences.Notifications, item.Bucket)) {
				continue;
			}
			++NotificationRequestsAttempted;
			if (Notifications != nullptr) {
				static_cast<void>(Notifications->deliver(*request));
			}
		}
		ActiveQueueNotifications = std::move(step.Active);
	}
#if defined(BPR_AGENT_INTEGRATIONS)
	/// RFC-BPR-0126 AC04 ([[BPR-2151]], [[BPR-2181]]). The profile's session
	/// queue host, made by the first window that asks. Its store is read once
	/// here and written on the queue lane, off the decision lane (AC05).
	void github_profile_runtime::compose_agent_queue()
	{
		if (!AgentQueue) {
			AgentQueueStore      = adapters::sqlite::make_agent_queue_store(ApplicationDataRoot);
			auto dependencies    = application::agent_queue_dependencies{ };
			dependencies.Store   = AgentQueueStore.get();
			dependencies.Runner  = &AgentRunner;
			dependencies.Effects = &QueueEffects;
			// AC05: a write the store refused comes back here.
			dependencies.DecisionLane = &DecisionLane;
			AgentQueue                = std::make_unique<application::agent_queue_host>(dependencies);
			AgentRunner.bind(*AgentQueue);
			AgentQueue->load();
		}
		compose_agent_runtimes();
	}

	/// [[BPR-2181]], RFC-BPR-0126 AC01. The registry runs the Agent tab's
	/// sessions; a tour's still runs in its window (slice 6). Each runtime is
	/// composed from the seed the window that opened it handed over, on the
	/// profile's own ports, under an application session of its own.
	void github_profile_runtime::compose_agent_runtimes()
	{
		if (AgentRuntimes || !AgentQueue || !EpochActors || !EpochCatalogs || !EpochEntropy || !EpochClock) {
			return;
		}
		auto dependencies         = application::review_agent_runtime_dependencies{ };
		dependencies.Queue        = AgentQueue.get();
		dependencies.Runner       = &AgentRunner;
		dependencies.DecisionLane = &DecisionLane;
		dependencies.Runs         = [](const std::string& aSession) {
			const auto session = core::parse_session_key(aSession);
			return session && session->Kind == core::queued_session_kind::agent_tab;
		};
		// A turn no window saw joins its conversation on disk, so a quit
		// before any window attaches loses none.
		AgentConversationStore           = adapters::sqlite::make_agent_conversation_store(ApplicationDataRoot);
		dependencies.Conversations       = AgentConversationStore.get();
		dependencies.ConversationEffects = &WorkbenchEffects;
		dependencies.Compose             = [this](const std::string& aSession, application::agent_invocation_projection_port& aProjection, std::function<void()> aRetired) -> std::unique_ptr<application::review_agent_turn_port> {
			const auto seed = AgentRuntimeSeeds.find(aSession);
			if (seed == AgentRuntimeSeeds.end() || Closing) {
				return nullptr;
			}
			// Above every window's session (a window's is its id plus one).
			const auto session = core::application_session_id{ (std::uint64_t{ 1U } << 40U) + ++LastAgentRuntimeSession };
			const auto ports   = review_agent_stack_ports{
				.Actors          = *EpochActors,
				.Catalogs        = *EpochCatalogs,
				.Entropy         = *EpochEntropy,
				.Clock           = *EpochClock,
				.EpochEffects    = EpochEffects,
				.AgentEffects    = AgentEffects,
				.LedgerEffects   = ReviewLedgerStoreEffects,
				.DecisionLane    = DecisionLane,
				.LedgerFile      = ReviewLedgerFile,
				.WorkspaceParent = AgentWorkspaceNeighbourhood,
				.NativeSessions  = NativeAgentSessions.get(),
				.Log             = DiagnosticLog,
				.Insights        = InsightsRecorder,
			};
			// The review's epoch is accepted and observed after construction:
			// the queue is told then that the session's agent may take a turn.
			auto ready = [this, aSession, alive = std::weak_ptr<application::review_agent_runtimes>{ AgentRuntimes }] {
				DecisionLane.post([this, aSession, alive] {
					if (const auto runtimes = alive.lock(); runtimes && !Closing && AgentQueue) {
						// A turn sent before the review was accepted starts now.
						if (auto* const runtime = runtimes->find(aSession); runtime != nullptr) {
							runtime->ready();
						}
						AgentQueue->agent_changed(aSession);
					}
				});
			};
			auto stack = review_agent_stack::make(session, seed->second, ports, aProjection, std::move(aRetired), std::move(ready));
			if (stack) {
				AgentRuntimeStacks[aSession] = agent_runtime_stack{ .Stack = stack.get(), .Alive = stack->liveness() };
			}
			return stack;
		};
		AgentRuntimes = std::make_shared<application::review_agent_runtimes>(std::move(dependencies));
	}

	auto github_profile_runtime::open_agent_runtime(const std::string& aSession, review_agent_stack_seed aSeed) -> application::review_agent_runtime*
	{
		compose_agent_runtimes();
		if (!AgentRuntimes || Closing) {
			return nullptr;
		}
		if (auto* const found = AgentRuntimes->find(aSession); found != nullptr) {
			return found;
		}
		AgentRuntimeSeeds.insert_or_assign(aSession, std::move(aSeed));
		return AgentRuntimes->open(aSession);
	}

	auto github_profile_runtime::agent_stack(const std::string& aSession) const -> review_agent_stack*
	{
		const auto found = AgentRuntimeStacks.find(aSession);
		if (found == AgentRuntimeStacks.end()) {
			return nullptr;
		}
		const auto alive = found->second.Alive.lock();
		return alive && *alive ? found->second.Stack : nullptr;
	}
#endif
}
