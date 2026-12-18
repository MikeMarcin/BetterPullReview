// RFC-BPR-0138 ([[BPR-2553]]). Babysitting's controls: Babysit and Stop
// Babysitting on the Home row menu and the Pull Request menu, offered on an
// open pull request of mine and on no other, Pause Babysitting on the section, Babysitting
// Options… and the Babysitting section with its log (the owner's amendment of
// 2026-12-08). The window decides nothing: the profile's babysitting starts,
// refuses, stops and pauses, the core decides a babysat row's move from
// better facts, and every window shows what the profile holds.
#include "bpr/qt/home_babysitting_section.hpp"
#include "bpr/qt/home_list.hpp"
#include "bpr/qt/home_row_delegate.hpp"
#include "bpr/qt/pending_veil.hpp"
#include "bpr/qt/quiet_tool_button.hpp"
#include "bpr/qt/review_landing_model.hpp"
#include "bpr/qt/workbench_window.hpp"

#include <QAction>
#include <QDateTime>
#include <QLocale>
#include <QMenu>
#include <QMessageBox>
#include <QPushButton>
#include <QSet>
#include <QStatusBar>
#include <QString>

#include <algorithm>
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
		const auto facts = Babysitting.State.PullRequests != aProjection.State.PullRequests;
		Babysitting      = aProjection;
		// AC03: a babysat row's move is decided from better facts, so Home's
		// rows are given again whenever what babysitting knows changed.
		if (facts && QueueLanding != nullptr && !QueueSourceItems.empty()) {
			QueueLanding->apply(babysat_queue_items());
			if (HomeList != nullptr) {
				HomeList->refresh();
			}
		}
		update_babysitting_actions();
		// [[BPR-2557]]. The surface too: before the account's check ends it
		// is shown for the babysat set alone.
		update_home_surface();
		refresh_babysitting_status();
	}

	auto workbench_window::babysat_queue_items() const -> std::vector<core::queue_item>
	{
		return core::babysat_queue(QueueSourceItems, Babysitting.State);
	}

	auto workbench_window::home_babysitting_options_action() const noexcept -> QAction*
	{
		return HomeBabysittingOptions;
	}

	auto workbench_window::home_babysitting_log_action() const noexcept -> QAction*
	{
		return HomeBabysittingLog;
	}

	auto workbench_window::home_show_as_new_action() const noexcept -> QAction*
	{
		return HomeShowAsNew;
	}

	auto workbench_window::babysitting_section() const noexcept -> home_babysitting_section*
	{
		return BabysittingSection;
	}

	auto workbench_window::babysitting_log() const noexcept -> babysitting_log_dialog*
	{
		return BabysittingLog;
	}

	auto workbench_window::babysitting_options() const noexcept -> babysitting_options_dialog*
	{
		return BabysittingOptions;
	}

	auto workbench_window::babysitting_statement() const noexcept -> babysitting_statement_dialog*
	{
		return BabysittingStatement;
	}

	void workbench_window::open_babysitting_log(const core::pull_request_ref& aRef)
	{
		const auto& pullRequests = Babysitting.State.PullRequests;
		const auto  found        = std::ranges::find(pullRequests, aRef, &core::babysat_pull_request::Ref);
		if (found == pullRequests.end() || BabysittingLog == nullptr) {
			return;
		}
		const auto item  = QueueLanding != nullptr ? QueueLanding->item_for(aRef) : std::nullopt;
		const auto title = item && !item->Facts.Title.empty() ? item->Facts.Title : found->Title;
		BabysittingLog->setWindowTitle(QStringLiteral("Babysitting Log \u2014 #%1").arg(aRef.Number));
		BabysittingLog->present(*found, QStringLiteral("#%1 %2\n%3").arg(aRef.Number).arg(text(title), named(aRef)), found->LastLookedAt,
								core::babysat_preparations_of(Babysitting.State, *found), Babysitting.State.Budget);
		// Opening the log counts as looking.
		if (BabysittingDispatch) {
			static_cast<void>(BabysittingDispatch(application::babysitting_intent{ .Gesture = application::babysitting_gesture::look, .Ref = aRef, .Title = title }));
		}
	}

	void workbench_window::open_babysitting_options(const core::pull_request_ref& aRef)
	{
		const auto& pullRequests = Babysitting.State.PullRequests;
		const auto  found        = std::ranges::find(pullRequests, aRef, &core::babysat_pull_request::Ref);
		if (found == pullRequests.end() || BabysittingOptions == nullptr) {
			return;
		}
		const auto item  = QueueLanding != nullptr ? QueueLanding->item_for(aRef) : std::nullopt;
		const auto title = item && !item->Facts.Title.empty() ? item->Facts.Title : found->Title;
		BabysittingOptions->present(aRef, QStringLiteral("#%1 %2").arg(aRef.Number).arg(text(title)), found->Options, QString::fromStdString(found->Base),
									text(core::babysat_preparation_statement(Babysitting.Agent, Babysitting.State.Budget)));
	}

	void workbench_window::show_babysat_in_home(const core::pull_request_ref& aRef)
	{
		// Selects the row in its move section, expanding it, and scrolls it
		// clear of the sticky header.
		if (HomeList == nullptr || !HomeList->select(aRef, true)) {
			statusBar()->showMessage(QStringLiteral("%1 is not listed on Home now.").arg(named(aRef)), 8000);
		}
	}

	void workbench_window::stop_babysitting(const core::pull_request_ref& aRef)
	{
		if (!BabysittingDispatch || !core::babysat(Babysitting.State, aRef)) {
			return;
		}
		static_cast<void>(BabysittingDispatch(application::babysitting_intent{ .Gesture = application::babysitting_gesture::stop, .Ref = aRef }));
		statusBar()->showMessage(QStringLiteral("Stopped babysitting %1. Its log is kept for 14 days; nothing changed on GitHub.").arg(named(aRef)), 8000);
		update_babysitting_actions();
	}

	void workbench_window::remove_babysitting(const core::pull_request_ref& aRef)
	{
		if (!BabysittingDispatch || !core::babysitting_removable(Babysitting.State, aRef)) {
			return;
		}
		static_cast<void>(BabysittingDispatch(application::babysitting_intent{ .Gesture = application::babysitting_gesture::remove, .Ref = aRef }));
		statusBar()->showMessage(QStringLiteral("Removed %1 from Babysitting with its log. Nothing changed on GitHub.").arg(named(aRef)), 8000);
		update_babysitting_actions();
	}

	void workbench_window::build_babysitting_section()
	{
		if (HomeList == nullptr || BabysittingSection != nullptr) {
			return;
		}
		BabysittingSection = new home_babysitting_section{ };
		BabysittingSection->set_open_dispatch([this](const core::pull_request_ref& aRef) {
			const auto item = QueueLanding != nullptr ? QueueLanding->item_for(aRef) : std::nullopt;
			if (item) {
				open_home_item(*item);
			} else {
				// Ended and no longer on Home: its log is what is left to read.
				open_babysitting_log(aRef);
			}
		});
		BabysittingSection->set_log_dispatch([this](const core::pull_request_ref& aRef) { open_babysitting_log(aRef); });
		BabysittingSection->set_options_dispatch([this](const core::pull_request_ref& aRef) { open_babysitting_options(aRef); });
		BabysittingSection->set_show_dispatch([this](const core::pull_request_ref& aRef) { show_babysat_in_home(aRef); });
		BabysittingSection->set_stop_dispatch([this](const core::pull_request_ref& aRef) { stop_babysitting(aRef); });
		BabysittingSection->set_remove_dispatch([this](const core::pull_request_ref& aRef) { remove_babysitting(aRef); });
		// [[BPR-2662]]. The page a Home row's Open on GitHub opens, by the same admission.
		BabysittingSection->set_page_dispatch([this](const core::pull_request_ref& aRef) { open_pull_request_page(aRef); });
		// RFC-BPR-0144 ([[BPR-2567]]). The move word opens the status; the
		// line's button is the status's. Merge the base in opens the status
		// first, so what it will cost is read before it is pressed.
		BabysittingSection->set_status_dispatch([this](const core::pull_request_ref& aRef) { static_cast<void>(open_babysitting_status(aRef)); });
		BabysittingSection->set_button_dispatch([this](const core::pull_request_ref& aRef) {
			const auto status = babysat_status_for(aRef);
			if (!status) {
				return;
			}
			if (status->Button == core::babysat_button::merge_base) {
				static_cast<void>(open_babysitting_status(aRef));
				return;
			}
			press_babysat_button(*status);
		});
		// The owner, 2026-12-08: Pause is the section's, not a row's.
		BabysittingSection->set_pause_dispatch([this](const bool aPause) {
			if (BabysittingDispatch) {
				static_cast<void>(BabysittingDispatch(application::babysitting_intent{
					.Gesture = aPause ? application::babysitting_gesture::pause : application::babysitting_gesture::resume }));
			}
			update_babysitting_actions();
		});
		HomeList->adopt_babysitting(*BabysittingSection, BabysittingSection->pause_button(), [this] { return BabysittingSection->focus_chain(); });
		// [[BPR-2557]]. The owner, 2026-12-09: "if its missing some data show a
		// placeholder loading thing like we do elsewhere in the app". The lines
		// stored from the last run stay readable under it, as Home's rows do.
		BabysittingVeil = new pending_veil{ *BabysittingSection, pending_shape::rows, QStringLiteral("Babysitting") };
		BabysittingVeil->setObjectName(QStringLiteral("babysittingPendingVeil"));
		BabysittingVeil->set_placeholder_count(2);
		BabysittingVeil->set_announces(false);
		BabysittingLog       = new babysitting_log_dialog{ this };
		BabysittingOptions   = new babysitting_options_dialog{ this };
		BabysittingStatement = new babysitting_statement_dialog{ this };
		BabysittingStatus    = new babysitting_status_dialog{ this };
		BabysittingStatus->set_button_dispatch([this](const core::babysat_status& aStatus) { press_babysat_button(aStatus); });
		BabysittingStatus->set_check_now_dispatch([this](const core::pull_request_ref&) {
			if (BabysittingDispatch) {
				static_cast<void>(BabysittingDispatch(application::babysitting_intent{ .Gesture = application::babysitting_gesture::check_now }));
			}
		});
		connect(BabysittingOptions, &QDialog::accepted, this, [this] {
			if (BabysittingDispatch && BabysittingOptions->ref()) {
				static_cast<void>(BabysittingDispatch(application::babysitting_intent{
					.Gesture = application::babysitting_gesture::options, .Ref = *BabysittingOptions->ref(), .Options = BabysittingOptions->options() }));
			}
		});
		update_babysitting_section();
	}

	void workbench_window::update_babysitting_section()
	{
		if (BabysittingSection == nullptr || HomeList == nullptr) {
			return;
		}
		const auto& state  = Babysitting.State;
		const auto  now    = HomeClock ? HomeClock() : std::nullopt;
		const auto& tones  = HomeList->row_delegate()->state_colours();
		auto        active = std::vector<std::pair<std::optional<core::queue_item>, const core::babysat_pull_request*>>{ };
		auto        ended  = std::vector<const core::babysat_pull_request*>{ };
		for (const auto& pullRequest : state.PullRequests) {
			if (pullRequest.EndedAt) {
				// Stopped by me says nothing more; an end by itself stays
				// while its log is kept.
				if (pullRequest.End) {
					ended.push_back(&pullRequest);
				}
				continue;
			}
			active.emplace_back(QueueLanding != nullptr ? QueueLanding->item_for(pullRequest.Ref) : std::nullopt, &pullRequest);
		}
		// RFC-BPR-0098's order, as the rows keep it in their own sections; a
		// pull request Home does not list yet after them.
		std::ranges::stable_sort(active, [](const auto& aLeft, const auto& aRight) {
			if (aLeft.first.has_value() != aRight.first.has_value()) {
				return aLeft.first.has_value();
			}
			return aLeft.first && core::queue_precedes(*aLeft.first, *aRight.first);
		});
		std::ranges::sort(ended, [](const auto* aLeft, const auto* aRight) { return *aLeft->EndedAt > *aRight->EndedAt; });
		auto       lines  = std::vector<home_babysat_line>{ };
		const auto latest = [&](home_babysat_line& aLine, const core::babysat_pull_request& aPullRequest) {
			if (!aPullRequest.Log.empty()) {
				const auto& newest = aPullRequest.Log.back();
				aLine.Latest       = home_babysat_note(newest);
				aLine.When         = home_babysat_age(newest.At, now);
			}
			const auto* const unseen = core::babysat_unseen_entry(aPullRequest);
			aLine.Unseen             = unseen != nullptr;
			aLine.Raised             = unseen != nullptr && unseen->Kind == core::babysat_log_kind::raise;
		};
		for (const auto& [item, pullRequest] : active) {
			auto line  = home_babysat_line{ .Ref = pullRequest->Ref, .Number = QStringLiteral("#%1").arg(pullRequest->Ref.Number), .Repository = text(pullRequest->Ref.Repository) };
			line.Title = text(item && !item->Facts.Title.empty() ? item->Facts.Title : pullRequest->Title);
			if (item) {
				line.Move = home_row_word(*item);
				if (const auto tone = home_move_tone(*item)) {
					line.Tone = tones.for_tone(static_cast<home_row_tone>(*tone));
				}
			} else {
				line.Move = QStringLiteral("Reading");
			}
			latest(line, *pullRequest);
			// RFC-BPR-0144: a raised line carries the status's one button.
			if (const auto status = babysat_status_for(pullRequest->Ref); status && status->Raised) {
				line.Button    = text(core::label(status->Button));
				line.ButtonTip = text(status->Will);
				line.Pressing  = Babysitting.Pressing == std::optional{ pullRequest->Ref };
			}
			lines.push_back(std::move(line));
		}
		for (const auto* const pullRequest : ended) {
			auto line = home_babysat_line{ .Ref = pullRequest->Ref, .Number = QStringLiteral("#%1").arg(pullRequest->Ref.Number), .Title = text(pullRequest->Title), .Repository = text(pullRequest->Ref.Repository), .Ended = true };
			switch (*pullRequest->End) {
			case core::babysat_end::merged:      line.Move = QStringLiteral("Merged"); break;
			case core::babysat_end::closed:      line.Move = QStringLiteral("Closed"); break;
			case core::babysat_end::lost_access: line.Move = QStringLiteral("Not readable"); break;
			}
			latest(line, *pullRequest);
			const auto kept = QDateTime::fromSecsSinceEpoch(*pullRequest->EndedAt + core::babysat_log_retention_seconds);
			line.Latest     = QStringLiteral("Log kept until %1").arg(QLocale{ }.toString(kept.date(), QStringLiteral("d MMM")));
			lines.push_back(std::move(line));
		}
		BabysittingSection->set_lines(std::move(lines));
		// The owner, 2026-12-08: "Should probably give the main cards a babysit
		// chip as well." Each babysat row keeps its section and carries it.
		auto chips = QSet<QString>{ };
		for (const auto& [item, pullRequest] : active) {
			chips.insert(QStringLiteral("%1#%2").arg(text(pullRequest->Ref.Repository)).arg(pullRequest->Ref.Number));
		}
		HomeList->set_babysat(std::move(chips));
		auto status = QString{ };
		// Paused is the header button's fill and its Resume, not a sentence here.
		if (!state.Paused && Babysitting.RateFloorUntil) {
			const auto reset = QDateTime::fromSecsSinceEpoch(*Babysitting.RateFloorUntil);
			status           = QStringLiteral("GitHub's rate limit is low, so babysitting reads again at %1.").arg(QLocale{ }.toString(reset.time(), QLocale::ShortFormat));
		}
		BabysittingSection->set_status(status);
		// [[BPR-2557]]. The owner, 2026-12-09: "why can't it show immediately".
		// The babysat set is the profile's own, stored and read before the
		// window was built; only Home's queue waits for the account's check
		// with GitHub. While that check runs the section is on Home already,
		// its stored lines under the loading look, and they fill in as reads
		// arrive: a line whose pull request Home has not listed yet says it
		// is still being read on the look's plate.
		const auto connecting = home_account().Presence == core::home_account_presence::connecting;
		const auto count      = static_cast<int>(core::babysat_count(state));
		const auto any        = !BabysittingSection->lines().empty();
		HomeList->set_babysitting(count, home_babysitting_summary(state), any || state.Paused, connecting && any);
		if (BabysittingVeil != nullptr) {
			const auto reading = static_cast<int>(std::ranges::count_if(active, [](const auto& aLine) { return !aLine.first.has_value(); }));
			if (connecting && any) {
				BabysittingVeil->present(core::pending_activity::loading, true, false, { .Loading = QStringLiteral("Loading babysitting\u2026"), .Done = QStringLiteral("Babysitting loaded.") });
			} else if (reading > 0 && HomeAccount) {
				BabysittingVeil->present(core::pending_activity::loading, true, true,
										 { .Coming = reading == 1 ? QStringLiteral("Reading 1 babysat pull request\u2026") : QStringLiteral("Reading %1 babysat pull requests\u2026").arg(reading) });
			} else {
				BabysittingVeil->present_ready();
			}
		}
	}

	auto workbench_window::babysitting() const noexcept -> const application::babysitting_projection&
	{
		return Babysitting;
	}

	auto workbench_window::home_babysit_action() const noexcept -> QAction*
	{
		return HomeBabysitAction;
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
		// RFC-BPR-0141 AC01: the profile's first Babysit says once what it starts.
		const auto stated = Babysitting.State.PreparationStated;
		// Home lists open pull requests; the core refuses one that is not mine.
		const auto refusal = BabysittingDispatch(application::babysitting_intent{
			.Gesture  = on ? application::babysitting_gesture::stop : application::babysitting_gesture::start,
			.Ref      = aItem.Ref,
			.Authored = aItem.Membership.authored(),
			.Open     = true,
			.Reviewed = aItem.Facts.MyReview.Verdict != core::my_review_verdict::none,
			.Title    = aItem.Facts.Title,
		});
		if (refusal) {
			statusBar()->showMessage(QStringLiteral("Could not babysit %1: %2").arg(named(aItem.Ref), text(core::explanation(*refusal))), 10000);
		} else if (on) {
			statusBar()->showMessage(QStringLiteral("Stopped babysitting %1. Its log is kept for 14 days; nothing changed on GitHub.").arg(named(aItem.Ref)), 8000);
		} else {
			statusBar()->showMessage(QStringLiteral("Babysitting %1. It is read now and listed under Babysitting; nothing changes on GitHub.").arg(named(aItem.Ref)), 8000);
			if (!stated && BabysittingStatement != nullptr) {
				BabysittingStatement->present(text(core::babysat_preparation_statement(Babysitting.Agent, Babysitting.State.Budget)));
				static_cast<void>(BabysittingDispatch(application::babysitting_intent{ .Gesture = application::babysitting_gesture::stated }));
			}
			if (aItem.Membership.authored() && WorktreeDispatch.ChooseExisting) {
				if (BabysittingStatement != nullptr && BabysittingStatement->isVisible()) {
					connect(BabysittingStatement, &QDialog::finished, this, [this, item = aItem] { offer_babysat_folder(item); }, Qt::SingleShotConnection);
				} else {
					offer_babysat_folder(aItem);
				}
			}
		}
		update_babysitting_actions();
	}

	void workbench_window::offer_babysat_folder(const core::queue_item& aItem)
	{
		const auto& ref = aItem.Ref;
		if (!core::babysat(Babysitting.State, ref) || std::ranges::any_of(DraftHome.Marks, [&](const auto& aMark) {
				return core::same_login(aMark.Host, ref.Host) && core::same_login(aMark.Owner + "/" + aMark.Name, ref.Repository) && aMark.Number == static_cast<std::uint64_t>(ref.Number);
			})) {
			return;
		}
		auto* const question = new QMessageBox{ QMessageBox::Question, tr("Babysitting %1").arg(named(ref)), tr("Choose the folder where this branch is checked out?"), QMessageBox::NoButton, this };
		question->setAttribute(Qt::WA_DeleteOnClose);
		question->setObjectName(QStringLiteral("babysatFolderOffer"));
		question->setInformativeText(tr("You can check now, rerun a check, merge the base or ask for review without a local folder."));
		auto* const choose = question->addButton(tr("Choose folder…"), QMessageBox::AcceptRole);
		question->addButton(tr("Later"), QMessageBox::RejectRole);
		connect(question, &QMessageBox::finished, this, [this, question, choose, ref] {
			if (question->clickedButton() != choose || !core::babysat(Babysitting.State, ref) || QueueLanding == nullptr) {
				return;
			}
			if (const auto current = QueueLanding->item_for(ref)) {
				open_author_destination(*current, author_destination::folder);
			}
		});
		question->open();
	}

	void workbench_window::update_babysitting_actions()
	{
		const auto dispatchable = static_cast<bool>(BabysittingDispatch);
		const auto apply        = [&](QAction* const aAction, const std::optional<core::queue_item>& aItem) {
			if (aAction == nullptr) {
				return;
			}
			const auto on = aItem && core::babysat(Babysitting.State, aItem->Ref);
			// RFC-BPR-0140: a pull request I reviewed too.
			const auto offered = aItem && core::babysit_offered(*aItem);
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
			const auto on = item != nullptr && core::babysat(Babysitting.State, item->Ref);
			for (auto* const action : { HomeBabysittingStatus, HomeBabysittingOptions, HomeBabysittingLog }) {
				if (action != nullptr) {
					action->setVisible(on);
					action->setEnabled(on && dispatchable);
				}
			}
			if (HomeShowAsNew != nullptr) {
				const auto& pullRequests = Babysitting.State.PullRequests;
				const auto  found        = item != nullptr ? std::ranges::find(pullRequests, item->Ref, &core::babysat_pull_request::Ref) : pullRequests.end();
				const auto  offered      = on && found != pullRequests.end() && core::babysat_update_shown_as_seen(*found, item->Facts.Waiting.Head);
				HomeShowAsNew->setVisible(offered);
				HomeShowAsNew->setEnabled(offered && dispatchable);
			}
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
			if (BabysittingStatusPullRequest != nullptr) {
				BabysittingStatusPullRequest->setEnabled(dispatchable && ref && core::babysat(Babysitting.State, *ref));
			}
		}
		if (BabysittingSection != nullptr) {
			const auto any = core::babysat_count(Babysitting.State) != 0U;
			BabysittingSection->set_paused(Babysitting.State.Paused, any || Babysitting.State.Paused, dispatchable);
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
		const auto babysatTarget = [this]() -> std::optional<core::queue_item> {
			const auto  target = home_review_target();
			const auto* item   = target ? std::get_if<core::queue_item>(&*target) : nullptr;
			return item != nullptr && core::babysat(Babysitting.State, item->Ref) ? std::optional{ *item } : std::nullopt;
		};
		HomeBabysittingStatus = new QAction{ QStringLiteral("Babysitting Status"), this };
		HomeBabysittingStatus->setObjectName(QStringLiteral("homeBabysittingStatusAction"));
		HomeBabysittingStatus->setVisible(false);
		HomeBabysittingStatus->setStatusTip(QStringLiteral("Show where this pull request stands, what is wrong and its one button."));
		connect(HomeBabysittingStatus, &QAction::triggered, this, [this, babysatTarget] {
			if (const auto item = babysatTarget()) {
				static_cast<void>(open_babysitting_status(item->Ref));
			}
		});
		HomeBabysittingOptions = new QAction{ QStringLiteral("Babysitting Options\u2026"), this };
		HomeBabysittingOptions->setObjectName(QStringLiteral("homeBabysittingOptionsAction"));
		HomeBabysittingOptions->setVisible(false);
		HomeBabysittingOptions->setStatusTip(QStringLiteral("Choose whether Ready and Still waiting are told for this pull request, and how long reviewers may take."));
		connect(HomeBabysittingOptions, &QAction::triggered, this, [this, babysatTarget] {
			if (const auto item = babysatTarget()) {
				open_babysitting_options(item->Ref);
			}
		});
		// RFC-BPR-0140 ([[BPR-2559]]). Babysitting marked the update seen for
		// me; this puts the row back in Needs me. Local, as Seen is.
		HomeShowAsNew = new QAction{ QStringLiteral("Show as New"), this };
		HomeShowAsNew->setObjectName(QStringLiteral("homeShowAsNewAction"));
		HomeShowAsNew->setVisible(false);
		HomeShowAsNew->setStatusTip(QStringLiteral("Undo the Seen babysitting marked for you: the new commits are new to you again. Nothing changes on GitHub."));
		connect(HomeShowAsNew, &QAction::triggered, this, [this, babysatTarget] {
			if (const auto item = babysatTarget(); item && BabysittingDispatch) {
				static_cast<void>(BabysittingDispatch(application::babysitting_intent{ .Gesture = application::babysitting_gesture::show_as_new, .Ref = item->Ref }));
				statusBar()->showMessage(QStringLiteral("%1 is new to you again. Nothing changed on GitHub.").arg(named(item->Ref)), 8000);
				update_babysitting_actions();
			}
		});
		HomeBabysittingLog = new QAction{ QStringLiteral("Babysitting Log"), this };
		HomeBabysittingLog->setObjectName(QStringLiteral("homeBabysittingLogAction"));
		HomeBabysittingLog->setVisible(false);
		HomeBabysittingLog->setStatusTip(QStringLiteral("Show what babysitting saw, kept quiet and raised for this pull request."));
		connect(HomeBabysittingLog, &QAction::triggered, this, [this, babysatTarget] {
			if (const auto item = babysatTarget()) {
				open_babysitting_log(item->Ref);
			}
		});
	}

	void workbench_window::build_babysit_pull_request_action(QMenu& aMenu)
	{
		BabysitPullRequest = aMenu.addAction(QStringLiteral("Babysit"));
		BabysitPullRequest->setObjectName(QStringLiteral("babysitPullRequestAction"));
		BabysitPullRequest->setEnabled(false);
		// RFC-BPR-0144 ([[BPR-2567]]). The status of the open babysat pull request.
		BabysittingStatusPullRequest = aMenu.addAction(QStringLiteral("Babysitting Status"));
		BabysittingStatusPullRequest->setObjectName(QStringLiteral("babysittingStatusPullRequestAction"));
		BabysittingStatusPullRequest->setStatusTip(QStringLiteral("Show where this pull request stands, what is wrong and its one button."));
		BabysittingStatusPullRequest->setEnabled(false);
		connect(BabysittingStatusPullRequest, &QAction::triggered, this, [this] {
			if (const auto ref = open_queue_ref()) {
				static_cast<void>(open_babysitting_status(*ref));
			}
		});
		connect(BabysitPullRequest, &QAction::triggered, this, [this] {
			const auto ref  = open_queue_ref();
			const auto item = ref && QueueLanding != nullptr ? QueueLanding->item_for(*ref) : std::nullopt;
			if (item) {
				dispatch_babysit(*item);
			}
		});
	}

	// --- RFC-BPR-0144 ([[BPR-2567]]): the status and its one button ----------

	auto workbench_window::babysitting_status() const noexcept -> babysitting_status_dialog*
	{
		return BabysittingStatus;
	}

	auto workbench_window::babysitting_status_pull_request_action() const noexcept -> QAction*
	{
		return BabysittingStatusPullRequest;
	}

	auto workbench_window::home_babysitting_status_action() const noexcept -> QAction*
	{
		return HomeBabysittingStatus;
	}

	auto workbench_window::babysat_status_for(const core::pull_request_ref& aRef) const -> std::optional<core::babysat_status>
	{
		const auto& pullRequests = Babysitting.State.PullRequests;
		const auto  found        = std::ranges::find_if(pullRequests, [&aRef](const core::babysat_pull_request& aPullRequest) { return aPullRequest.Ref == aRef && !aPullRequest.EndedAt; });
		if (found == pullRequests.end()) {
			return std::nullopt;
		}
		const auto read   = std::ranges::find(Babysitting.Reads, aRef, &application::babysat_last_read::Ref);
		const auto item   = QueueLanding != nullptr ? QueueLanding->item_for(aRef) : std::nullopt;
		const auto move   = item ? core::next_move_for(*item) : std::nullopt;
		const auto now    = (HomeClock ? HomeClock() : std::nullopt).value_or(QDateTime::currentSecsSinceEpoch());
		auto       status = core::babysat_status_with_workflow(Babysitting.State, *found, read == Babysitting.Reads.end() ? std::nullopt : std::optional{ read->Read }, Babysitting.Workflows, move, now);
		if (item && !item->Facts.Title.empty()) {
			status.Title = item->Facts.Title;
		}
		return status;
	}

	auto workbench_window::open_babysitting_status(const core::pull_request_ref& aRef) -> bool
	{
		if (BabysittingStatus == nullptr) {
			build_babysitting_section();
		}
		const auto status = babysat_status_for(aRef);
		if (!status || BabysittingStatus == nullptr) {
			return false;
		}
		BabysittingStatus->setWindowTitle(QStringLiteral("Babysitting Status — #%1").arg(aRef.Number));
		refresh_babysitting_status();
		BabysittingStatus->present(*status, QStringLiteral("#%1 %2\n%3").arg(aRef.Number).arg(text(status->Title), named(aRef)), { },
								   Babysitting.Pressing == std::optional{ aRef });
		refresh_babysitting_status();
		BabysittingStatus->show();
		BabysittingStatus->raise();
		BabysittingStatus->activateWindow();
		// Opening the status counts as looking: the count clears.
		if (BabysittingDispatch) {
			static_cast<void>(BabysittingDispatch(application::babysitting_intent{ .Gesture = application::babysitting_gesture::look, .Ref = aRef, .Title = status->Title }));
		}
		return true;
	}

	void workbench_window::refresh_babysitting_status()
	{
		if (BabysittingStatus == nullptr || !BabysittingStatus->status()) {
			return;
		}
		const auto ref    = BabysittingStatus->status()->Ref;
		const auto status = babysat_status_for(ref);
		if (!status) {
			return;
		}
		auto read = QString{ };
		if (status->ReadAt) {
			const auto now = HomeClock ? HomeClock() : std::nullopt;
			const auto age = home_babysat_age(*status->ReadAt, now);
			read           = age == QStringLiteral("now") ? QStringLiteral("Read just now") : QStringLiteral("Read %1 ago").arg(age);
		}
		const auto pressing = Babysitting.Pressing == std::optional{ ref };
		if (*BabysittingStatus->status() == *status && BabysittingStatus->read_label()->text() == read && BabysittingStatus->primary()->isEnabled() == !pressing) {
			return;
		}
		BabysittingStatus->present(*status, QStringLiteral("#%1 %2\n%3").arg(ref.Number).arg(text(status->Title), named(ref)), read, pressing);
	}

	void workbench_window::press_babysat_button(const core::babysat_status& aStatus)
	{
		if (!BabysittingDispatch) {
			return;
		}
		const auto ref = aStatus.Ref;
		switch (aStatus.Button) {
		case core::babysat_button::rerun:
		case core::babysat_button::merge_base:
		case core::babysat_button::ask_again:
			// One write, read for, recorded and sent once by the profile's
			// babysitting under this press's own grant.
			if (aStatus.Act) {
				static_cast<void>(BabysittingDispatch(application::babysitting_intent{ .Gesture = application::babysitting_gesture::press, .Ref = ref, .Act = aStatus.Act }));
				statusBar()->showMessage(QStringLiteral("%1 on %2: reading GitHub, then sending it once.").arg(text(core::label(aStatus.Button)), named(ref)), 8000);
			}
			break;
		case core::babysat_button::check_now:
			static_cast<void>(BabysittingDispatch(application::babysitting_intent{ .Gesture = application::babysitting_gesture::check_now }));
			statusBar()->showMessage(QStringLiteral("Reading %1 on GitHub now.").arg(named(ref)), 6000);
			break;
		case core::babysat_button::open_on_github: open_pull_request_page(ref); break;
		case core::babysat_button::address_feedback:
		case core::babysat_button::fix_failure:
		case core::babysat_button::open_conflict:
			if (const auto item = QueueLanding != nullptr ? QueueLanding->item_for(ref) : std::nullopt) {
				if (BabysittingStatus != nullptr) {
					BabysittingStatus->close();
				}
				open_author_destination(*item, aStatus.Button == core::babysat_button::open_conflict ? author_destination::conflict : author_destination::feedback);
			} else {
				statusBar()->showMessage(tr("Refresh Home to open %1.").arg(named(ref)), 8000);
			}
			break;
		}
		update_babysitting_section();
		refresh_babysitting_status();
	}
} // namespace bpr::qt
