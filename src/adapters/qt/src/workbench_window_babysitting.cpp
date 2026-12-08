// RFC-BPR-0138 ([[BPR-2553]]). Babysitting's controls: Babysit and Stop
// Babysitting on the Home row menu and the Pull Request menu, offered on an
// open pull request of mine and on no other, and Pause Babysitting. The
// window decides nothing: the profile's babysitting starts, refuses, stops
// and pauses, and every window shows what it holds.
#include "bpr/qt/home_list.hpp"
#include "bpr/qt/workbench_window.hpp"

#include <QAction>
#include <QMenu>
#include <QStatusBar>
#include <QString>

#include <string_view>
#include <utility>
#include <variant>

namespace bpr::qt {
	namespace {
		[[nodiscard]] auto named(const core::pull_request_ref& aRef) -> QString
		{
			return QStringLiteral("%1#%2").arg(QString::fromStdString(aRef.Repository)).arg(aRef.Number);
		}

		[[nodiscard]] auto text(const std::string_view aText) -> QString
		{
			return QString::fromUtf8(aText.data(), static_cast<qsizetype>(aText.size()));
		}
	} // namespace

	void workbench_window::set_babysitting_dispatch(std::function<std::optional<core::babysit_refusal>(const application::babysitting_intent&)> aDispatch)
	{
		BabysittingDispatch = std::move(aDispatch);
		update_babysitting_actions();
	}

	void workbench_window::present_babysitting(const application::babysitting_projection& aProjection)
	{
		if (Babysitting == aProjection) {
			return;
		}
		Babysitting = aProjection;
		update_babysitting_actions();
	}

	auto workbench_window::babysitting() const noexcept -> const application::babysitting_projection&
	{
		return Babysitting;
	}

	auto workbench_window::home_babysit_action() const noexcept -> QAction*
	{
		return HomeBabysitAction;
	}

	auto workbench_window::pause_babysitting_action() const noexcept -> QAction*
	{
		return PauseBabysittingAction;
	}

	auto workbench_window::babysit_pull_request_action() const noexcept -> QAction*
	{
		return BabysitPullRequest;
	}

	void workbench_window::dispatch_babysit(const core::queue_item& aItem)
	{
		if (!BabysittingDispatch) {
			return;
		}
		const auto on = core::babysat(Babysitting.State, aItem.Ref);
		// Home lists open pull requests; the core refuses one that is not mine.
		const auto refusal = BabysittingDispatch(application::babysitting_intent{
			.Gesture  = on ? application::babysitting_gesture::stop : application::babysitting_gesture::start,
			.Ref      = aItem.Ref,
			.Authored = aItem.Membership.authored(),
			.Open     = true,
		});
		if (refusal) {
			statusBar()->showMessage(QStringLiteral("Could not babysit %1: %2").arg(named(aItem.Ref), text(core::explanation(*refusal))), 10000);
		} else if (on) {
			statusBar()->showMessage(QStringLiteral("Stopped babysitting %1. Its log is kept for 14 days; nothing changed on GitHub.").arg(named(aItem.Ref)), 8000);
		} else {
			statusBar()->showMessage(QStringLiteral("Babysitting %1. It is read on the next cycle; nothing changes on GitHub.").arg(named(aItem.Ref)), 8000);
		}
		update_babysitting_actions();
	}

	void workbench_window::update_babysitting_actions()
	{
		const auto dispatchable = static_cast<bool>(BabysittingDispatch);
		const auto apply        = [&](QAction* const aAction, const std::optional<core::queue_item>& aItem) {
			if (aAction == nullptr) {
				return;
			}
			const auto on      = aItem && core::babysat(Babysitting.State, aItem->Ref);
			const auto offered = aItem && aItem->Membership.authored();
			aAction->setText(on ? QStringLiteral("Stop Babysitting") : QStringLiteral("Babysit"));
			const auto tip = on ? QStringLiteral("Stop watching this pull request closely; its log is kept for 14 days. Nothing changes on GitHub.")
								: QStringLiteral("Watch this pull request closely and tell me only when it is my move. Nothing changes on GitHub and no agent starts.");
			aAction->setToolTip(tip);
			aAction->setStatusTip(tip);
			aAction->setVisible(on || offered);
			aAction->setEnabled(dispatchable && (on || offered));
		};
		if (HomeBabysitAction != nullptr) {
			const auto  target = home_review_target();
			const auto* item   = target ? std::get_if<core::queue_item>(&*target) : nullptr;
			apply(HomeBabysitAction, item != nullptr ? std::optional<core::queue_item>{ *item } : std::nullopt);
		}
		if (BabysitPullRequest != nullptr && QueueLanding != nullptr) {
			const auto ref = open_queue_ref();
			// Opening a babysat pull request counts as looking at it, once per opening.
			if (ref != BabysitLooked) {
				BabysitLooked = ref;
				if (ref && dispatchable && core::babysat(Babysitting.State, *ref)) {
					static_cast<void>(BabysittingDispatch(application::babysitting_intent{ .Gesture = application::babysitting_gesture::look, .Ref = *ref }));
				}
			}
			apply(BabysitPullRequest, ref ? QueueLanding->item_for(*ref) : std::nullopt);
			// The Pull Request menu keeps its item, disabled, when it does not apply.
			BabysitPullRequest->setVisible(true);
		}
		if (PauseBabysittingAction != nullptr) {
			const auto any = core::babysat_count(Babysitting.State) != 0U;
			PauseBabysittingAction->setChecked(Babysitting.State.Paused);
			PauseBabysittingAction->setVisible(any || Babysitting.State.Paused);
			PauseBabysittingAction->setEnabled(dispatchable);
		}
	}

	void workbench_window::build_babysitting_actions()
	{
		HomeBabysitAction = new QAction{ QStringLiteral("Babysit"), this };
		HomeBabysitAction->setObjectName(QStringLiteral("homeBabysitAction"));
		HomeBabysitAction->setVisible(false);
		connect(HomeBabysitAction, &QAction::triggered, this, [this] {
			if (const auto target = home_review_target(); target.has_value()) {
				if (const auto* const item = std::get_if<core::queue_item>(&*target)) {
					dispatch_babysit(*item);
				}
			}
		});
		PauseBabysittingAction = new QAction{ QStringLiteral("Pause Babysitting"), this };
		PauseBabysittingAction->setObjectName(QStringLiteral("pauseBabysittingAction"));
		PauseBabysittingAction->setCheckable(true);
		PauseBabysittingAction->setVisible(false);
		PauseBabysittingAction->setToolTip(QStringLiteral("Stop every babysat read until I resume. Nothing changes on GitHub."));
		PauseBabysittingAction->setStatusTip(PauseBabysittingAction->toolTip());
		connect(PauseBabysittingAction, &QAction::triggered, this, [this](const bool aChecked) {
			if (BabysittingDispatch) {
				static_cast<void>(BabysittingDispatch(application::babysitting_intent{
					.Gesture = aChecked ? application::babysitting_gesture::pause : application::babysitting_gesture::resume }));
			}
			update_babysitting_actions();
		});
	}

	void workbench_window::build_babysit_pull_request_action(QMenu& aMenu)
	{
		BabysitPullRequest = aMenu.addAction(QStringLiteral("Babysit"));
		BabysitPullRequest->setObjectName(QStringLiteral("babysitPullRequestAction"));
		BabysitPullRequest->setEnabled(false);
		connect(BabysitPullRequest, &QAction::triggered, this, [this] {
			const auto ref  = open_queue_ref();
			const auto item = ref && QueueLanding != nullptr ? QueueLanding->item_for(*ref) : std::nullopt;
			if (item) {
				dispatch_babysit(*item);
			}
		});
	}
} // namespace bpr::qt
