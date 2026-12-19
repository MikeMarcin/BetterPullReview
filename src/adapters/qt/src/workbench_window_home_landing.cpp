#include "bpr/core/account_setup.hpp"
#include "bpr/core/author_mode.hpp"
#include "bpr/core/discuss_layout.hpp"
#include "bpr/core/file_progress_mark.hpp"
#include "bpr/core/home_filter.hpp"
#include "bpr/core/review_comment_range.hpp"
#include "bpr/qt/agent_footer.hpp"
#include "bpr/qt/appearance_profile.hpp"
#include "bpr/qt/device_authorization_panel.hpp"
#include "bpr/qt/dif_runtime.hpp"
#include "bpr/qt/diff_workbench.hpp"
#include "bpr/qt/discuss_quick_filters_editor.hpp"
#include "bpr/qt/editor_find.hpp"
#include "bpr/qt/epoch_comparison_control.hpp"
#include "bpr/qt/feedback_label_settings.hpp"
#include "bpr/qt/github_conversation_model.hpp"
#include "bpr/qt/home_filter_field.hpp"
#include "bpr/qt/home_list.hpp"
#include "bpr/qt/identity_avatar_pictures.hpp"
#include "bpr/qt/item_side_chat.hpp"
#include "bpr/qt/keyboard_shortcuts.hpp"
#include "bpr/qt/local_draft_parts.hpp"
#include "bpr/qt/markdown_body_view.hpp"
#include "bpr/qt/overview_status_drawer.hpp"
#include "bpr/qt/private_review_panel.hpp"
#include "bpr/qt/progress_mark.hpp"
#include "bpr/qt/review_tour_editor.hpp"
#include "bpr/qt/suggestion_editor.hpp"
#include "bpr/qt/text_zoom.hpp"
#include "bpr/qt/type_preview.hpp"
#include "bpr/qt/workbench_window.hpp"
#include "report_page_find.hpp"
#include "workbench_window_support.hpp"
#include "zoom_pill.hpp"

#include <QAbstractButton>
#include <QAbstractListModel>
#include <QAbstractSlider>
#include <QAccessible>
#include <QAccessibleAnnouncementEvent>
#include <QAction>
#include <QApplication>
#include <QBoxLayout>
#include <QChar>
#include <QCheckBox>
#include <QComboBox>
#include <QDateTime>
#include <QDialog>
#include <QFlags>
#include <QFont>
#include <QFontMetrics>
#include <QFontMetricsF>
#include <QHBoxLayout>
#include <QKeySequence>
#include <QLabel>
#include <QLatin1Char>
#include <QLatin1String>
#include <QLayout>
#include <QLineEdit>
#include <QList>
#include <QListSpecialMethodsBase>
#include <QListView>
#include <QListWidget>
#include <QListWidgetItem>
#include <QMainWindow>
#include <QMargins>
#include <QMenu>
#include <QMenuBar>
#include <QMetaObject>
#include <QModelIndex>
#include <QObject>
#include <QPlainTextEdit>
#include <QPoint>
#include <QPointer>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QSignalBlocker>
#include <QSize>
#include <QSpinBox>
#include <QStackedWidget>
#include <QStatusBar>
#include <QString>
#include <QTabWidget>
#include <QTextEdit>
#include <QTimer>
#include <QToolBar>
#include <QToolButton>
#include <QVBoxLayout>
#include <QVariant>
#include <QWidget>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstddef>
#include <functional>
#include <initializer_list>
#include <memory>
#include <optional>
#include <string>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

namespace bpr::qt {
	namespace {
		[[nodiscard]] auto review_position_text_width(const QFontMetrics& aMetrics, const QString& aName, const bool aShown, const bool aCompact) -> int
		{
			// Native glyph advances can be fractional. Rounding down makes
			// elidedText shorten even the group name that the slot must retain.
			const auto precise = QFontMetricsF{ aMetrics };
			const auto width   = [&precise](const QString& aText) {
				return static_cast<int>(std::ceil(precise.horizontalAdvance(aText)));
			};
			auto result = width(aName);
			if (!aShown) {
				return result;
			}
			for (auto digit = '0'; digit <= '9'; ++digit) {
				const auto number = QString(aCompact ? 3 : 4, QLatin1Char{ digit });
				const auto sample = aCompact ? QStringLiteral("%1 %2/%2").arg(aName, number)
											 : QStringLiteral("%1 %2 of %2").arg(aName, number);
				result            = std::max(result, width(sample));
			}
			return result;
		}

		/// \brief [[BPR-1200]]. A read's first two answered pages are its
		/// repository and its pull request: GitHub has shown both to this
		/// connection, so the read may leave Home for Overview.
		constexpr std::uint32_t minimum_answered_pages = 2U;

		/// \brief [[BPR-1129]]. The least of the title worth showing after the
		/// number; with less room the name drops the title rather than show a
		/// sliver of it.
		constexpr int identity_title_minimum = 80;

		/// \brief [[BPR-2512]]. The title the name keeps before the mode
		/// switcher gives up its modes' names: enough to read what the pull
		/// request is about. A longer title elides past it, so a long title
		/// does not fold the switcher on a wide window.
		constexpr int identity_title_share = 240;

		/// \brief Least width the repository keeps beside the number when elided.
		constexpr int identity_fragment_width = 24;

		/// \brief [[BPR-1532]]. Whether the focused widget, or a widget between
		/// it and the window, binds `aKey` with a widget-scoped shortcut of its
		/// own, as the tour editor's stop outline binds Option-Shift-Up to
		/// reorder. A window shortcut on the same key there would make Qt's
		/// match ambiguous, and neither would run.
		[[nodiscard]] auto binds_key_nearer(const QWidget* const aFocus, const QWidget* const aWindow, const QKeySequence& aKey) -> bool
		{
			for (const auto* widget = aFocus; widget != nullptr && widget != aWindow; widget = widget->parentWidget()) {
				const auto actions = widget->actions();
				if (std::ranges::any_of(actions, [&](const QAction* const aAction) {
						const auto context = aAction->shortcutContext();
						return (context == Qt::WidgetWithChildrenShortcut || (context == Qt::WidgetShortcut && widget == aFocus))
							&& aAction->shortcuts().contains(aKey);
					})) {
					return true;
				}
			}
			return false;
		}
	}

	auto workbench_window::behaviour_from_controls() const -> application::review_behaviour_settings
	{
		const auto finishChoice = [](const QCheckBox* const aBox) {
			return aBox->isChecked() ? core::review_finish_return::home : core::review_finish_return::pull_request;
		};
		const auto chosen = [this](const std::size_t aRow) -> std::size_t {
			const auto& buttons = BehaviourOptions[aRow];
			for (std::size_t index = 0U; index < buttons.size(); ++index) {
				if (buttons[index]->isChecked()) {
					return index;
				}
			}
			return 0U;
		};
		return application::review_behaviour_settings{
			.OpenModality      = static_cast<application::review_open_modality>(chosen(0U)),
			.MarkRead          = static_cast<application::review_mark_read_behaviour>(chosen(2U)),
			.ReturnComparison  = static_cast<application::review_return_comparison>(chosen(3U)),
			.CommentsFilter    = static_cast<application::review_comments_filter>(chosen(4U)),
			.DrawerControls    = static_cast<application::review_drawer_controls>(chosen(5U)),
			.FeedbackMarks     = static_cast<application::review_feedback_marks>(chosen(6U)),
			.LabelHelper       = LabelHelperSwitch != nullptr && LabelHelperSwitch->isChecked() ? application::review_label_helper::on : application::review_label_helper::off,
			.OverviewCounts    = static_cast<application::review_overview_counts>(chosen(7U)),
			.LabelColumns      = LabelColumnsEditor != nullptr ? LabelColumnsEditor->columns() : Behaviour.LabelColumns,
			.LineDetails       = BehaviourOptions[8].empty() ? Behaviour.LineDetails : static_cast<application::review_line_details>(chosen(8U)),
			.CenterRibbonWidth = CenterRibbonWidth != nullptr ? static_cast<std::uint32_t>(CenterRibbonWidth->value()) : Behaviour.CenterRibbonWidth,
			.MarkdownImages    = BehaviourOptions[9].empty() ? Behaviour.MarkdownImages : static_cast<application::review_markdown_images>(chosen(9U)),
			.OthersDrafts      = BehaviourOptions[11].empty() ? Behaviour.OthersDrafts : static_cast<core::home_draft_placement>(chosen(11U)),
			.ReadingWidth      = BehaviourOptions[10].empty() ? Behaviour.ReadingWidth : static_cast<core::reading_width>(chosen(10U)),
			// [[BPR-2299]]. Set in the Advanced dialog, which asks for its own
			// record; any other control keeps what was last asked for.
			.ReadingOverrides = AskedBehaviour.value_or(Behaviour).ReadingOverrides,
			.FinishReview     = FinishReviewSwitches[0] == nullptr ? Behaviour.FinishReview : core::review_finish_settings{
																								  .Comment        = finishChoice(FinishReviewSwitches[0]),
																								  .Approve        = finishChoice(FinishReviewSwitches[1]),
																								  .RequestChanges = finishChoice(FinishReviewSwitches[2]),
																							  },
			// [[BPR-2577]]. The list, or what was last asked: a pin in the
			// Filters menu asks without the list.
			.QuickFilters = QuickFiltersEditor != nullptr ? QuickFiltersEditor->quick_filters() : AskedBehaviour.value_or(Behaviour).QuickFilters,
		};
	}

	void workbench_window::dispatch_behaviour_from_controls()
	{
		if (!BehaviourDispatch) {
			return;
		}
		const auto next = behaviour_from_controls();
		if (next != AskedBehaviour.value_or(Behaviour)) {
			// [[BPR-1844]]. Choosing the first filter in Settings is a choice of
			// Review's Comments' filters: the next pull request opens with it.
			if (next.CommentsFilter != AskedBehaviour.value_or(Behaviour).CommentsFilter && ViewFilterRemember) {
				ViewFilterRemember({ .View = core::filter_view::review_comments, .Choice = application::first_filter_choice(next.CommentsFilter) });
			}
			AskedBehaviour = next;
			BehaviourDispatch(next);
		}
	}

	auto workbench_window::opening_modality() const -> review_modality
	{
		switch (Behaviour.OpenModality) {
		case application::review_open_modality::review:
			return review_modality::review;
		case application::review_open_modality::last_used:
			return LastUsedModality.value_or(review_modality::overview);
		case application::review_open_modality::author:
			// [[BPR-2689]]. Overview until the pull request is known to be
			// the viewer's; `set_pull_request_author_case` then enters Author.
		case application::review_open_modality::overview:
			break;
		}
		return review_modality::overview;
	}

	void workbench_window::apply_first_comments_filter()
	{
		if (ConversationPanel == nullptr || FirstFilterApplied || !BehaviourPublished) {
			return;
		}
		FirstFilterApplied = true;
		// [[BPR-1844]]. Each view opens with the profile's last choice; Review's
		// Comments, until one is made, with the first-filter preference.
		ViewFilters = core::open_view_filters(ViewFilterDefaults ? ViewFilterDefaults() : core::view_filter_defaults{ },
											  application::first_filter_choice(Behaviour.CommentsFilter));
		ConversationPanel->open_with_filters(ViewFilters.Discuss, ViewFilters.ReviewComments);
		if (Finder != nullptr) {
			auto filters         = Finder->filters();
			filters.OnlyNew      = ViewFilters.Discuss.OnlyNew;
			filters.HideResolved = ViewFilters.Discuss.HideResolved;
			filters.HideBots     = ViewFilters.Discuss.HideBots;
			Finder->set_filters(std::move(filters));
		}
	}

	void workbench_window::choose_view_filter(const core::filter_view aView, const core::view_filter_choice aChoice)
	{
		auto step   = core::choose_view_filter(ViewFilters, aView, aChoice);
		ViewFilters = step.State;
		if (step.Remember && ViewFilterRemember) {
			ViewFilterRemember(*step.Remember);
		}
	}

	void workbench_window::set_view_filter_memory(std::function<core::view_filter_defaults()> aDefaults, std::function<void(const core::view_filter_remember&)> aRemember)
	{
		ViewFilterDefaults = std::move(aDefaults);
		ViewFilterRemember = std::move(aRemember);
	}

	void workbench_window::set_discuss_preferences(std::function<core::discuss_preferences()> aRead, std::function<void(const std::string&, const std::string&, bool)> aMark)
	{
		DiscussPreferencesRead = std::move(aRead);
		DiscussMark            = std::move(aMark);
		if (ConversationPanel != nullptr && ConversationPanel->cards() != nullptr) {
			ConversationPanel->cards()->set_author_bot_dispatch([this](const std::string& aLogin, const bool aBot) {
				if (DiscussMark && !DiscussRepository.empty()) {
					DiscussMark(DiscussRepository, aLogin, aBot);
				}
				apply_discuss_preferences();
			});
		}
		apply_discuss_preferences();
	}

	void workbench_window::apply_discuss_preferences()
	{
		// [[BPR-2171]]. This repository's bot marks; the column's width is
		// the Reading width's ([[BPR-2299]], `apply_reading_width`).
		const auto preferences = DiscussPreferencesRead ? DiscussPreferencesRead() : core::discuss_preferences{ };
		if (ConversationPanel != nullptr && ConversationPanel->cards() != nullptr) {
			ConversationPanel->cards()->set_author_bots(core::marks_of(preferences, DiscussRepository));
		}
		// [[BPR-2504]]. Threads' Hide bot threads asks who is a bot by the
		// same marks, so Threads and Discuss never disagree.
		if (Finder != nullptr) {
			Finder->set_author_bots(core::marks_of(preferences, DiscussRepository));
		}
	}

	auto workbench_window::view_filters() const noexcept -> const core::view_filter_state&
	{
		return ViewFilters;
	}

	// The named comparison is dispatched through the control's own action,
	// which is what carries the catalog revision the core expects; until the
	// history offers it the preference waits, and a later epoch publish asks
	// again.
	void workbench_window::honour_return_comparison()
	{
		if (!ReturnComparisonPending || EpochSelectors == nullptr) {
			return;
		}
		auto* const action = Behaviour.ReturnComparison
				== application::review_return_comparison::since_last_review
			? EpochSelectors->last_reviewed_action()
			: Behaviour.ReturnComparison == application::review_return_comparison::since_last_upload
			? EpochSelectors->previous_upload_action()
			: nullptr;
		if (action == nullptr) {
			ReturnComparisonPending = false;
			return;
		}
		if (!action->isEnabled()) {
			return;
		}
		ReturnComparisonPending = false;
		ReturnComparisonAsked   = true;
		if (!action->isChecked()) {
			action->trigger();
		}
	}

	// "Fully seen" is the shared scrollbar at its end (or nothing to scroll)
	// with a comparison shown; the file's own mark-read command is dispatched
	// once per file and material, only while the ledger offers it.
	void workbench_window::consider_mark_read_when_fully_seen()
	{
		if (Behaviour.MarkRead != application::review_mark_read_behaviour::when_fully_seen
			|| (TourEditor != nullptr && TourEditor->isVisible())
			// [[BPR-2684]]. A worktree's comparison is not the pull request's.
			|| LocalDraftShown
			|| !ReceiptDispatch || !Receipt.has_value() || ComparisonSurface == nullptr
			|| ComparisonSurface->current_result() == nullptr) {
			return;
		}
		const auto* const scrollbar = ComparisonSurface->shared_scrollbar();
		if (scrollbar == nullptr || scrollbar->value() < scrollbar->maximum()) {
			return;
		}
		for (const auto& action : Receipt->Actions) {
			if (action.Command.Kind != core::file_receipt_command_kind::mark_read || !action.Enabled) {
				continue;
			}
			if (MarkedReadWhenSeen == std::optional{ action.Command }) {
				return;
			}
			MarkedReadWhenSeen = action.Command;
			ReceiptDispatch(action.Command);
			return;
		}
	}

	auto workbench_window::file_for_path(const QString& aPath) const
		-> std::optional<core::workbench_file_id>
	{
		const auto* const model = Drawers[0].Panel != nullptr ? Drawers[0].Panel->contents() : nullptr;
		if (model == nullptr) {
			return std::nullopt;
		}
		for (int row = 0; row < model->rowCount(); ++row) {
			const auto index = model->index(row, 0);
			if (model->data(index, Qt::DisplayRole).toString() == aPath) {
				return model->file_at(index);
			}
		}
		return std::nullopt;
	}

	auto workbench_window::opening_presence() const -> core::home_open_presence
	{
		// [[BPR-2216]]. The core decides from the read's request on; the
		// window supplies only the row the open was asked from and whether
		// GitHub has answered ([[BPR-1200]]).
		const auto answered = LoadingOverviewShown || (ReadProgress.has_value() && ReadProgress->PagesReceived >= minimum_answered_pages);
		return core::decide_home_open_presence(HomeOpen.has_value() ? HomeOpen->State : std::nullopt,
											   core::home_open_facts{ .Listed = ListedOpen, .Answered = answered });
	}

	auto workbench_window::listed_opening() const -> bool
	{
		return !HasGithubPullRequest && ListedOpen.has_value() && HomeOpen.has_value()
			&& core::home_open_in_flight(HomeOpen->State, ListedOpen->Repository, ListedOpen->Number) && opening_presence().Active;
	}

	void workbench_window::update_home_landing()
	{
		if (HomeLanding == nullptr || SessionPanel == nullptr) {
			return;
		}
		// Home hosts the empty state. Which way in it
		// offers follows the session: an account first, then a pull request.
		const auto status = SessionPanel->status();
		// [[BPR-0732]]. A public-preview session is signed in for the
		// window's chrome but has no account: no queue, no picker, and the
		// same card and bar as before the session, since the bar is what
		// opened it.
		// [[BPR-2502]]. The core decides. An account the server could not be
		// reached for is still the window's: its lists stay, and Home says
		// it is unreachable rather than showing the first run.
		const auto decided   = home_account();
		const auto account   = decided.KeepsAccountSurface;
		const auto comparing = ComparisonSurface != nullptr
			&& ComparisonSurface->current_result() != nullptr;
		const auto loading = status == core::github_status::loading_pull_request;
		// [[BPR-2216]]. A pull request being opened is the window's own from
		// the request on when the core says so: its page, Home's Active review
		// card and Return, before its read has finished.
		const auto presence = opening_presence();
		const auto opened   = HasGithubPullRequest || HasCachedOverview || presence.Active;
		// [[BPR-1843]]. The Active review card names the pull request as a
		// link does, with its literal title beside it. While it is being
		// opened, by the name its Home row or GitHub's first answer gave.
		const auto named = !IdentityText.isEmpty() || !LoadingIdentity.has_value();
		if (named) {
			HomeLanding->set_review_identity(
				IdentityOwner.isEmpty() || IdentityRepository.isEmpty() || IdentityNumber.isEmpty()
					? IdentityText
					: QStringLiteral("%1/%2#%3").arg(IdentityOwner, IdentityRepository, IdentityNumber));
			HomeLanding->set_review_title(
				IdentityOwner.isEmpty() ? QString{ } : QString::fromStdString(OpenQueueTitle));
		} else {
			HomeLanding->set_review_identity(QStringLiteral("%1/%2#%3").arg(LoadingIdentity->Owner, LoadingIdentity->Repository, LoadingIdentity->Number));
			HomeLanding->set_review_title(LoadingIdentity->Title);
		}
		HomeLanding->set_review_position(
			Cursor && Cursor->Ordinal > 0U
				? QStringLiteral("file %1 of %2").arg(Cursor->Ordinal).arg(Cursor->ActionableCount)
				: QString{ });
		const auto landing = status == core::github_status::establishing_session ? landing_state::connecting
			: opened                                                             ? landing_state::back_to_review
			: decided.Presence == core::home_account_presence::signed_in         ? landing_state::choose_pull_request
			: decided.Presence == core::home_account_presence::unreachable       ? landing_state::account_unreachable
																				 : landing_state::sign_in;
		// [[BPR-1843]]. Opening another pull request from Home lets the open
		// review go before the new one arrives. Its card's place is held,
		// empty, until that open is over, so nothing under the pointer moves.
		// The open's projection may reach the window just after the review is
		// let go, in the same turn, so the hold is checked once that turn is
		// over. Close review holds nothing.
		const auto opening = HomeOpen.has_value() && HomeOpen->State.has_value();
		// [[BPR-2216]]. An opening that stood as the Active review and ended
		// without its review (failed or cancelled) lets its card go: nothing
		// arrives to take the held place.
		const auto openingCard = std::exchange(LandingFromOpening, !HasGithubPullRequest && !HasCachedOverview && presence.Active);
		if (HomeLanding->state() == landing_state::back_to_review && landing == landing_state::choose_pull_request && !ReleasingReview
			&& !openingCard && showing_home() && HomeLanding->isVisible()) {
			HomeLandingHold = HomeLanding->height();
			if (!opening) {
				QTimer::singleShot(0, this, [this] {
					if (HomeLandingHold > 0 && !(HomeOpen.has_value() && HomeOpen->State.has_value())) {
						HomeLandingHold = 0;
						update_home_landing();
					}
				});
			}
		} else if (landing != landing_state::choose_pull_request) {
			HomeLandingHold = 0;
		}
		HomeLanding->set_held_height(HomeLandingHold);
		present_unreachable_account(decided);
		HomeLanding->set_state(landing);
		// RFC-BPR-0032 amendment r1. Signed out, Home begins the account setup
		// in place of the first-launch card. Beginning asks the host for
		// nothing; the setup's first step is the reviewer's choice.
		if (landing == landing_state::sign_in && decided.BeginsSetup && AccountSetupDispatch && !AccountSetupBeginning && AccountSetup != nullptr
			&& AccountSetup->projection().State.Phase == core::account_setup_phase::idle) {
			AccountSetupBeginning = true;
			auto automatic        = core::begin_account_setup{ };
			automatic.Automatic   = true;
			AccountSetupDispatch(std::move(automatic));
			AccountSetupBeginning = false;
		}
		place_home_landing();
		if (HomeOpenAction != nullptr && HomeOpenBar != nullptr) {
			HomeOpenAction->setEnabled(status != core::github_status::establishing_session && !HomeOpenBar->text().trimmed().isEmpty());
		}
		// [[BPR-0775]]. Signed out, the bar reads a public pull request without
		// an account and says so; with an account it names any pull request.
		if (HomeOpenBar != nullptr) {
			HomeOpenBar->setPlaceholderText(
				account ? QStringLiteral("Paste a link, or write owner/name#123")
						: QStringLiteral("Paste a public pull request link to read it without an account"));
		}
		// The queue is a signed-in surface (RFC-BPR-0026 writes it for a
		// viewer); without an account there is nothing it could list.
		// [[BPR-0776]]. Recently viewed stays, for a signed-out window's public
		// reading, as [[BPR-0733]] and [[BPR-0775]] keep it.
		// The decision applies once the queue's surface exists; a window whose
		// session never spoke after it was built shows its queue, as it did.
		if (QueueSurface != nullptr) {
			HomeAccount = account;
			update_home_surface();
		}
		// Host-projected commands also keep standalone workbench compositions
		// visible before a GitHub snapshot or comparison has been presented.
		auto active = false;
		for (std::size_t index = 0U; index < core::workbench_command_count; ++index) {
			const auto projection = command(static_cast<core::workbench_command_id>(index));
			active                = active || (projection && projection->Enabled);
		}
		// Drawer commands remain enabled without accepted review content. An
		// initial read failure or cancellation belongs on Home, where the Open
		// bar and diagnostic are available; a retained review stays in place.
		const auto readUnavailable = status == core::github_status::pull_request_failed
			|| status == core::github_status::pull_request_cancelled;
		// [[BPR-1200]]. A first read stays on Home, said under the bar, until
		// something shows that this connection can read it: GitHub has answered
		// for both the repository and the pull request, the read has shown its
		// overview, or the review or a cached overview is here. A read the
		// connection is refused therefore never passes through an empty
		// Overview on its way back; a long read still shows its progress on
		// Overview from its first answers ([[BPR-0795]]).
		const auto answered    = ReadProgress.has_value() && ReadProgress->PagesReceived >= minimum_answered_pages;
		const auto unconfirmed = loading && !LoadingOverviewShown && !answered && !presence.Page;
		const auto nothing     = !HasGithubPullRequest && !HasCachedOverview && !comparing
			&& (!loading || unconfirmed) && (!active || readUnavailable || unconfirmed);
		// RFC-BPR-0032 amendment r1. The account setup is Home's; while it is
		// open Home stays, unless a pull request is opening or open, or its
		// cached overview is shown. A local draft the reviewer opened needs no
		// account, and shows over it. A local draft is not a page: it is shown
		// in the review surface itself, with the pull request's title row
		// (RFC-BPR-0108, owner 2026-11-13).
		const auto setupHolds = account_setup_shown() && !HasGithubPullRequest && !HasCachedOverview && !loading && !LocalDraftShown;
		const auto home       = (nothing && !LocalDraftShown) || HomeRequested || SetupDestinationNeedsHome || setupHolds;
		present_home_action(home);
		auto leavingHome = false;
		auto arrivedHome = false;
		if (CentralStack != nullptr) {
			const auto arriving = home && CentralStack->currentWidget() != HomePage;
			arrivedHome         = arriving;
			leavingHome         = !home && CentralStack->currentWidget() == HomePage;
			if (arriving) {
				// [[BPR-0775]]. What had focus in the review has it again when
				// the review returns: Home covering it moves nothing there.
				// The window's own focus child, which it keeps whether or not it
				// is the active window.
				auto* const focused = focusWidget();
				FocusBeforeHome     = focused != nullptr && isAncestorOf(focused) && !HomePage->isAncestorOf(focused)
					? focused
					: nullptr;
			}
			CentralStack->setCurrentWidget(home ? HomePage : ReviewSurface);
			// [[BPR-0732]], [[BPR-0775]]. The bar has focus when Home appears,
			// signed in or out. Only on arrival, so a projection cannot steal
			// focus from wherever the reviewer has moved it since.
			if ((arriving || !HomeFocused) && home && HomeOpenBar != nullptr && isVisible()) {
				HomeOpenBar->setFocus(Qt::OtherFocusReason);
				HomeFocused = true;
			}
		}
		update_dif_presentation();
		// On Home the strip keeps only what Home can use: the account and
		// settings at its right, the inset and the spacers that place them.
		// Drawers, navigation, the modalities, review details and refresh
		// are a pull request's, and return with one.
		const auto stripHome = home;
		if (PrimaryToolbar != nullptr && (StripHome != stripHome || stripHome)) {
			StripHome = stripHome;
			for (auto* const action : PrimaryToolbar->actions()) {
				const auto name = action->objectName();
				const auto kept = action == AccountAction || action == SettingsAction
					|| action == HomeAction
					|| name == QLatin1String{ "workbenchStripInsetAction" }
					|| name == QLatin1String{ "workbenchNavigationSpacerAction" }
					// [[BPR-0653]]. On Windows the strip is the title row on
					// Home too: its menu control and caption buttons stay.
					|| name == QLatin1String{ "workbenchStripMenuAction" }
					|| name == QLatin1String{ "workbenchCaptionButtonsAction" }
					// With a review open behind Home, the modalities are the
					// way back to it.
					|| (HasGithubPullRequest
						&& name == QLatin1String{ "workbenchModalityAction" });
				action->setVisible(!stripHome || kept);
			}
			// [[BPR-0783]], [[BPR-1580]]. View is Home's own, and
			// only while an account can fill the list: absent from the review
			// strip, and absent rather than disabled while signed out, which is
			// how RFC-BPR-0028's rule still holds there. [[BPR-0990]]: on Home
			// the refresh glyph standing with them is the profile's discovery;
			// the pull request's refresh is the review strip's.
			if (HomeViewItem != nullptr) {
				HomeViewItem->setVisible(home && HomeAccount);
			}
			if (GithubRefreshAction != nullptr) {
				GithubRefreshAction->setVisible(!stripHome);
			}
			// [[BPR-1575]]. The freshness follows the surface shown.
			present_refresh();
			if (QueueRefreshAction != nullptr) {
				QueueRefreshAction->setVisible(home && HomeAccount);
			}
			apply_refresh_key(home);
			apply_strip_width();
			// [[BPR-1295]]. Home has no review, so Hide Drawers is disabled.
			apply_drawers_toggle();
			// The toolbar shows and hides a widget action's widget on its
			// next layout; take it now so what the strip shows is settled
			// when this returns.
			if (auto* const layout = PrimaryToolbar->layout(); layout != nullptr) {
				layout->invalidate();
				layout->activate();
			}
		}
		// [[BPR-0775]]. Focus goes back once the strip is settled, so a strip
		// control that had it before Home is shown again to take it back.
		if (leavingHome && HomeFilter != nullptr) {
			// [[BPR-1865]]. A filter is for finding one pull request; coming
			// back finds Home whole.
			HomeFilter->clear_query();
		}
		if (leavingHome) {
			if (FocusBeforeHome != nullptr && FocusBeforeHome->isVisible()) {
				FocusBeforeHome->setFocus(Qt::OtherFocusReason);
			}
			FocusBeforeHome = nullptr;
		}
		// [[BPR-0671]], [[BPR-0775]]. The pull request stack's empty page is not
		// Home's. It stays parented in the hidden pull request column, so what
		// writes to it keeps its shape. A first load in progress and a load
		// refusal are said under the bar, and a session's problem on its host's
		// card.
		if (StatusLabel != nullptr) {
			// update_status_text calls here, so the line is recomputed rather
			// than refreshed through it.
			present_status_line();
		}
		update_discovery_controls();
		// [[BPR-0990]]. Arriving at Home asks discovery to catch up if its list
		// is older than the freshness window; the host decides whether it is.
		// [[BPR-1848]]. Coming back from a pull request names it, so a fresh
		// list reads only that row and an aged one reads it first.
		if (!home) {
			if (auto shown = open_queue_ref()) {
				ReviewShownRef = std::move(shown);
			}
		}
		if (arrivedHome) {
			const auto left = std::exchange(ReviewShownRef, std::nullopt);
			if (HomeAccount && left && HomeReturnDispatch) {
				HomeReturnDispatch(*left);
			} else if (HomeAccount && QueueDiscoveryDispatch) {
				QueueDiscoveryDispatch(application::queue_discovery_intent::activate);
			}
		}
		update_open_on_github_action();
		update_window_title();
	}

	auto workbench_window::showing_ai_tools() const -> bool
	{
		return AiToolsSelected && !showing_home()
			&& DrawerStates.Conversations == core::workbench_drawer_state::expanded
			&& Drawers[1].Panel != nullptr && Drawers[1].Panel->isVisible()
			&& Drawers[1].Panel->width() >= 240;
	}

	auto workbench_window::showing_dif_workshop() const -> bool
	{
		// Reuse the editor's exact draft/proposal and conflict gate rather than
		// retaining a second workshop identity just for decoration.
		return !showing_home() && CompositionPage == ComposeInlinePage
			&& ReviewEditor != nullptr && ReviewEditor->isVisible()
			&& ReviewEditor->accept_revision_action()->isEnabled();
	}

	void workbench_window::update_dif_presentation()
	{
		// [[BPR-2051]]. The agent footer belongs to a pull request's window.
		if (AgentFooter != nullptr) {
			AgentFooter->setVisible(!showing_home());
		}
		if (WorkshopHeader != nullptr) {
			WorkshopHeader->setVisible(!showing_home() && CompositionPage == ComposeInlinePage
									   && ReviewEditor->shown_proposal().has_value());
		}
		if (HomeLanding == nullptr || !DifResolutionReady) {
			return;
		}
		const auto shown = DifResolution.Preferences.Visibility == core::dif_visibility::shown;
		const auto home  = showing_home();
		// [[BPR-1209]]. Home and the exact offered workshop are prime spots;
		// every other surface uses the 28-pixel status corner.
		// [[BPR-2206]]. Once the account setup stands in the card's place
		// (RFC-BPR-0032 amendment r1) there is no card to hold Dif: the setup
		// is another surface, and Dif rests in the corner as on any other.
		const auto card         = home && HomeLanding->state() == landing_state::sign_in && !account_setup_shown();
		const auto cardSlot     = card && HomeLanding->illustration_space_available();
		const auto workshopSlot = showing_dif_workshop();
		const auto cornerSlot   = !card && !workshopSlot;
		const auto cornerShown  = cornerSlot && statusBar()->currentMessage().isEmpty();
		if (Dif == nullptr && shown && isVisible() && (cardSlot || cornerSlot || workshopSlot) && DifCatalog) {
			if (auto cache = DifCatalog->acquire()) {
				auto* const parent = cardSlot ? static_cast<QWidget*>(HomeLanding)
					: cornerSlot              ? static_cast<QWidget*>(this)
											  : DifWorkshopSlot;
				Dif                = new dif_widget{ std::move(cache), parent };
				Dif->setObjectName(QStringLiteral("workbenchDif"));
				Dif->setAttribute(Qt::WA_TransparentForMouseEvents, true);
			}
		}
		HomeLanding->set_illustration_enabled(shown && card);
		DifWorkshopSlot->setVisible(shown && workshopSlot && Dif != nullptr);
		DifCornerSlot->setVisible(shown && cornerShown && Dif != nullptr);
		DifCues->set_visible(
			shown && (workshopSlot || cornerShown) && DifResolution.EffectiveMotion == core::motion_mode::full
			&& isActiveWindow() && QApplication::activeModalWidget() == nullptr);
		if (Dif == nullptr) {
			return;
		}
		if (card) {
			if (HomeLanding->illustration() != Dif) {
				HomeLanding->set_illustration(Dif);
			}
		} else if (cornerSlot) {
			if (HomeLanding->illustration() == Dif) {
				static_cast<void>(HomeLanding->take_illustration());
			}
			if (Dif->parentWidget() != this) {
				Dif->setParent(this);
			}
			Dif->setFixedSize(dif_corner_size, dif_corner_size);
			place_dif_corner();
		} else if (workshopSlot) {
			if (HomeLanding->illustration() == Dif) {
				static_cast<void>(HomeLanding->take_illustration());
			}
			if (Dif->parentWidget() != DifWorkshopSlot) {
				Dif->setParent(DifWorkshopSlot);
				DifWorkshopSlot->layout()->addWidget(Dif);
				DifWorkshopSlot->layout()->setAlignment(Dif, Qt::AlignCenter);
			}
			Dif->setFixedSize(dif_workshop_size, dif_workshop_size);
			Dif->show();
		} else {
			Dif->hide();
		}
		Dif->set_eligibility({
			.Shown      = shown && (cardSlot || cornerShown || workshopSlot),
			.FullMotion = DifResolution.EffectiveMotion == core::motion_mode::full,
			.Active     = isActiveWindow(),
			.Modal      = QApplication::activeModalWidget() != nullptr,
			.Suspended  = false,
		});
		Dif->set_home(home);
	}

	auto workbench_window::home_action() const noexcept -> QAction*
	{
		return HomeAction;
	}

	void workbench_window::choose_home(const bool aHome)
	{
		if (ReviewNavigationDispatch) {
			ReviewNavigationDispatch(std::nullopt);
		}
		// Asked for, Home shows over an open review until a modality or a
		// pull request brings the review back; with nothing open Home is
		// simply where the window is, and cannot be left.
		HomeRequested = aHome;
		update_home_landing();
	}

	auto workbench_window::home_page() const noexcept -> QWidget*
	{
		return HomePage;
	}

	auto workbench_window::local_draft() const noexcept -> local_draft_parts*
	{
		return LocalDraft;
	}

	auto workbench_window::showing_local_draft() const noexcept -> bool
	{
		return LocalDraftShown && CentralStack != nullptr && CentralStack->currentWidget() == ReviewSurface;
	}

	auto workbench_window::home_draft_age(const std::int64_t aUpdated) const -> QString
	{
		const auto now     = QDateTime::currentSecsSinceEpoch();
		const auto seconds = std::max<std::int64_t>(0, now - aUpdated);
		if (aUpdated <= 0) {
			return { };
		}
		if (seconds < 3600) {
			return QStringLiteral("%1 min").arg(std::max<std::int64_t>(1, seconds / 60));
		}
		if (seconds < 86400) {
			return QStringLiteral("%1 h").arg(seconds / 3600);
		}
		return seconds < 2 * 86400 ? QStringLiteral("yesterday") : QStringLiteral("%1 d").arg(seconds / 86400);
	}

	void workbench_window::present_local_drafts(const application::local_draft_home_projection& aHome)
	{
		DraftHome = aHome;
		if (HomeDraftsList == nullptr) {
			return;
		}
		HomeDraftsList->clear();
		const auto text = [](const std::string& aText) { return QString::fromUtf8(aText.data(), static_cast<qsizetype>(aText.size())); };
		for (const auto& row : DraftHome.InPreparation) {
			// X03, [[BPR-2691]]: only a draft with no pull request says Local,
			// in its chip; one on GitHub is named as its pull request. The
			// core says which (`decide_preparation_row`).
			const auto& shown = row.Shown;
			auto* const item  = new QListWidgetItem{ QStringLiteral("%1  —  %2, %3  ·  %4").arg(text(row.Title), text(row.Repository), text(row.Branch), text(shown.Description)), HomeDraftsList };
			item->setData(Qt::UserRole + 10, text(row.Title));
			item->setData(Qt::UserRole + 11, text(row.Repository));
			item->setData(Qt::UserRole + 12, text(row.Branch));
			item->setData(Qt::UserRole + 13, home_draft_age(row.Updated));
			item->setData(Qt::UserRole + 14, shown.Chip == core::title_chip::local);
			item->setData(Qt::UserRole + 15, text(shown.Words));
			item->setToolTip(QStringLiteral("%1: %2 into %3").arg(text(shown.Description), text(row.Branch), text(row.Repository)));
			item->setSizeHint(QSize{ 0, 26 });
		}
		// One 26 px line each; past five the group scrolls rather than push Home down.
		HomeDraftsList->setFixedHeight(static_cast<int>(std::min<std::size_t>(DraftHome.InPreparation.size(), 5U)) * 26 + 2);
		HomeDrafts->setVisible(!DraftHome.InPreparation.empty());
		if (HomeList != nullptr) {
			// [[BPR-2550]]. Only a pull request whose draft holds something
			// GitHub does not have is marked; the core says what, in words.
			auto prepared = QHash<QString, QString>{ };
			for (const auto& mark : DraftHome.Marks) {
				if (mark.Unpublished.any()) {
					prepared.insert(QStringLiteral("%1/%2#%3").arg(text(mark.Owner), text(mark.Name)).arg(mark.Number), text(core::unpublished_words(mark.Unpublished)));
				}
			}
			HomeList->set_prepared(std::move(prepared));
		}
		update_home_surface();
	}

	void workbench_window::set_local_draft_entry_dispatch(std::function<void()> aPrepare, std::function<void(const core::local_draft_id&)> aResume)
	{
		PrepareDispatch     = std::move(aPrepare);
		ResumeDraftDispatch = std::move(aResume);
		if (HomePrepare != nullptr) {
			HomePrepare->setEnabled(static_cast<bool>(PrepareDispatch));
		}
	}

	auto workbench_window::home_prepare_button() const noexcept -> QPushButton*
	{
		return HomePrepare;
	}

	auto workbench_window::home_drafts_list() const noexcept -> QListWidget*
	{
		return HomeDraftsList;
	}

	auto workbench_window::home_open_preparation_action() const noexcept -> QAction*
	{
		return HomeOpenPreparationAction;
	}

	void workbench_window::apply_refresh_key(const bool aHome)
	{
		// [[BPR-1600]]. One window shows Home or a pull request, and the Refresh
		// key does the refresh that is showing. The key is on one action at a
		// time, taken off before it is put on, so no press is ever ambiguous.
		if (GithubRefreshAction == nullptr || QueueRefreshAction == nullptr) {
			return;
		}
		auto* const from = aHome ? GithubRefreshAction : QueueRefreshAction;
		auto* const to   = aHome ? QueueRefreshAction : GithubRefreshAction;
		from->setShortcuts({ });
		to->setShortcuts(shortcut_keys(aHome ? shortcut_command::home_refresh : shortcut_command::refresh));
		place_find_key(aHome);
	}

	void workbench_window::place_find_key(const bool aHome)
	{
		// [[BPR-1865]]. Find's key, the same way: Home's filter while Home
		// shows, the file's Find otherwise. RFC-BPR-0146: Discuss's Find a
		// thread while Discuss shows (`core::decide_find_key`). Every action
		// loses the key before one takes it.
		if (HomeFilterAction == nullptr || SourceFindActions[0] == nullptr) {
			return;
		}
		const auto owner = core::decide_find_key(aHome, !aHome && DiscussFindAction != nullptr && discuss_surface_shown(), !aHome && FeedbackReportShown, !aHome && edit_view_in_front());
		for (auto* const action : { static_cast<QAction*>(HomeFilterAction), SourceFindActions[0], DiscussFindAction }) {
			if (action != nullptr) {
				action->setShortcuts({ });
			}
		}
		switch (owner) {
		case core::find_key_owner::home:
			HomeFilterAction->setShortcuts(shortcut_keys(shortcut_command::home_filter));
			break;
		case core::find_key_owner::discuss:
			DiscussFindAction->setShortcuts(shortcut_keys(shortcut_command::discuss_find));
			break;
		// [[BPR-2643]]. View > Find is the report's while its page stands:
		// the same action holds the key and finds in the page in front.
		// [[BPR-2672]]. And the Edit view's file's while that view stands.
		case core::find_key_owner::report:
		case core::find_key_owner::editor:
		case core::find_key_owner::source:
			SourceFindActions[0]->setShortcuts(shortcut_keys(shortcut_command::find));
			break;
		}
	}

	auto workbench_window::find_key_owner() const -> core::find_key_owner
	{
		const auto home = showing_home();
		return core::decide_find_key(home, !home && DiscussFindAction != nullptr && discuss_surface_shown(), !home && FeedbackReportShown && FeedbackFind != nullptr,
									 !home && LocalDraft != nullptr && edit_view_in_front());
	}

	auto workbench_window::showing_home() const -> bool
	{
		return CentralStack != nullptr && CentralStack->currentWidget() == HomePage;
	}

	void workbench_window::place_home_landing()
	{
		if (HomeLanding == nullptr || HomeColumn == nullptr || HomeSetupRow == nullptr) {
			return;
		}
		const auto state = HomeLanding->state();
		// RFC-BPR-0032 amendment r1. The account setup, once begun, is the
		// sign-in surface until it is finished; the card gives way to it.
		const auto setupShown = account_setup_shown();
		const auto setupMoved = AccountSetup != nullptr && AccountSetup->isVisibleTo(this) != setupShown;
		if (AccountSetup != nullptr) {
			AccountSetup->setVisible(setupShown);
		}
		// [[BPR-2206]]. Dif goes where the card or the setup leaves it room.
		if (setupMoved) {
			update_dif_presentation();
		}
		// [[BPR-1865]]. Over a review the card is filtered with the lists; the
		// sign-in and first-launch cards are not rows and always stand.
		HomeLanding->setVisible(!setupShown && (state != landing_state::choose_pull_request || HomeLandingHold > 0)
								&& !(HomeLandingFiltered && state == landing_state::back_to_review));
		// [[BPR-1843]]. Over a review the Active review card follows the bar
		// and stands above every list, as the first-launch card does signed
		// out. The bar keeps its whole width and never moves ([[BPR-1381]]).
		// [[BPR-1865]]. Under the filter, which stands above all it filters.
		const auto anchor = [this] {
			return HomeFilter != nullptr ? HomeColumn->indexOf(HomeFilter) : HomeColumn->indexOf(HomeSetupRow);
		};
		const auto wanted = anchor() + 1;
		if (HomeColumn->indexOf(HomeLanding) != wanted) {
			if (HomeOpenRow != nullptr) {
				HomeOpenRow->removeWidget(HomeLanding);
			}
			HomeColumn->removeWidget(HomeLanding);
			HomeColumn->insertWidget(anchor() + 1, HomeLanding);
		}
		// The setup stands directly under the card's place, taking Home's
		// remaining height.
		if (AccountSetup != nullptr && HomeColumn->indexOf(AccountSetup) != HomeColumn->indexOf(HomeLanding) + 1) {
			HomeColumn->removeWidget(AccountSetup);
			HomeColumn->insertWidget(HomeColumn->indexOf(HomeLanding) + 1, AccountSetup, 1);
		}
	}

	void workbench_window::set_account_setup_intents(account_setup_intents aIntents)
	{
		AccountSetupDispatch = aIntents.Dispatch;
		if (AccountSetup == nullptr) {
			return;
		}
		AccountSetup->set_intents(std::move(aIntents));
		update_home_landing();
	}

	void workbench_window::present_account_setup(const application::account_setup_projection& aProjection)
	{
		if (AccountSetup == nullptr) {
			return;
		}
		const auto wasShown = AccountSetup->projection().State.Phase != core::account_setup_phase::idle;
		AccountSetup->present(aProjection);
		const auto shown = aProjection.State.Phase != core::account_setup_phase::idle;
		if (wasShown && !shown && !AccountSetupBeginning) {
			// Finished: Home shows what a signed-in window shows.
			update_home_landing();
			return;
		}
		if (wasShown != shown && !AccountSetupBeginning) {
			update_home_surface();
			update_home_landing();
			return;
		}
		place_home_landing();
	}

	auto workbench_window::account_setup_shown() const -> bool
	{
		if (AccountSetup == nullptr || !AccountSetupDispatch) {
			return false;
		}
		const auto phase = AccountSetup->projection().State.Phase;
		// A remembered connection being validated is said by Home's Connecting
		// card; a setup that has not left its first step waits behind it.
		const auto connecting = HomeLanding != nullptr && HomeLanding->state() == landing_state::connecting && phase == core::account_setup_phase::choosing_server;
		return phase != core::account_setup_phase::idle && !connecting;
	}

	auto workbench_window::account_setup() const noexcept -> account_setup_view* { return AccountSetup; }

	void workbench_window::focus_home_bar()
	{
		if (HomeOpenBar == nullptr) {
			return;
		}
		if (!showing_home()) {
			choose_home(true);
		}
		HomeOpenBar->setFocus(Qt::ShortcutFocusReason);
		HomeOpenBar->selectAll();
	}

	void workbench_window::place_dif_corner()
	{
		if (Dif == nullptr || DifCornerSlot == nullptr || Dif->parentWidget() != this) {
			return;
		}
		// The slot is hidden while a prime spot holds Dif, and while the
		// status bar shows a transient message over its ordinary widgets; the
		// sprite follows it rather than covering that message.
		if (!DifCornerSlot->isVisible()) {
			Dif->hide();
			return;
		}
		const auto bottomLeft = DifCornerSlot->mapTo(this, QPoint{ 0, DifCornerSlot->height() });
		Dif->move(bottomLeft.x(), bottomLeft.y() - dif_corner_size);
		// Home's rows end above the part of the sprite that rises over the
		// status bar, whatever height the platform gives that bar (review of
		// BPR-0775, finding 6).
		if (HomeColumn != nullptr) {
			const auto inset = std::max(0, dif_corner_size - statusBar()->height()) + 4;
			if (HomeColumn->contentsMargins().bottom() != inset) {
				HomeColumn->setContentsMargins(0, 0, 0, inset);
			}
		}
		Dif->raise();
		Dif->show();
	}

	void workbench_window::begin_enterprise_server_from_home() { begin_account_setup(core::account_setup_server::enterprise); }

	void workbench_window::begin_github_cli_from_home() { begin_account_setup(core::account_setup_server::github_com, "github.com", core::account_setup_way::github_cli); }

	auto workbench_window::session_signed_in() const -> bool
	{
		if (SessionPanel == nullptr) {
			return false;
		}
		const auto status = SessionPanel->status();
		return status == core::github_status::session_ready
			|| status == core::github_status::loading_pull_request
			|| status == core::github_status::pull_request_ready
			|| status == core::github_status::pull_request_failed
			|| status == core::github_status::pull_request_cancelled;
	}

	auto workbench_window::home_account() const -> core::home_account_decision
	{
		auto facts = core::home_account_facts{ };
		if (SessionPanel != nullptr) {
			facts.Status        = SessionPanel->status();
			facts.AccountChosen = SessionPanel->active_profile().has_value();
			facts.Reason        = SessionPanel->diagnostic_reason();
		}
		facts.PublicPreview = PublicPreviewSignedOut;
		return core::decide_home_account(facts);
	}

	void workbench_window::present_unreachable_account(const core::home_account_decision& aAccount)
	{
		const auto unreachable = aAccount.Presence == core::home_account_presence::unreachable;
		if (unreachable && SessionPanel != nullptr && HomeLanding != nullptr) {
			const auto  host    = QString::fromStdString(SessionPanel->active_host_text());
			const auto  active  = SessionPanel->active_profile();
			const auto* option  = active.has_value() ? SessionPanel->profile_option(*active) : nullptr;
			const auto  cli     = option != nullptr && option->Transport == application::github_profile_transport::github_cli;
			const auto  named   = host.isEmpty() ? QStringLiteral("GitHub") : host;
			const auto  account = cli ? QStringLiteral("Your GitHub CLI account on %1").arg(named) : QStringLiteral("Your account on %1").arg(named);
			auto        title   = QStringLiteral("Can't connect to %1").arg(named);
			auto        body    = QStringLiteral("%1 could not be connected. It is still set up here; try again.").arg(account);
			switch (aAccount.Cause) {
			case core::account_unreachable_cause::network:
				title = QStringLiteral("Can't reach %1").arg(named);
				body  = QStringLiteral("%1 is still set up here, but the server didn't answer. Check your network or VPN; "
									   "Home tries again every minute.")
							.arg(account);
				break;
			case core::account_unreachable_cause::authentication:
				title = QStringLiteral("%1 didn't accept your account").arg(named);
				body  = cli ? QStringLiteral("%1 was refused, or gh could not give its sign-in. Run gh auth status to check it, then try again.").arg(account)
							: QStringLiteral("%1 was refused, or its sign-in could not be read. Try again, or sign in again in Accounts & hosts.").arg(account);
				break;
			case core::account_unreachable_cause::github_cli:
				title = QStringLiteral("GitHub CLI isn't available");
				body  = QStringLiteral("%1 is still set up here, but gh could not be run. Check that GitHub CLI is installed, then try again.").arg(account);
				break;
			case core::account_unreachable_cause::server:
				body = QStringLiteral("%1 is still set up here, but the server's answer could not be used. Try again later; "
									  "Accounts & hosts has the details.")
						   .arg(account);
				break;
			case core::account_unreachable_cause::interrupted:
				title = QStringLiteral("Not connected to %1").arg(named);
				body  = QStringLiteral("%1 is still set up here. Checking it was stopped before it finished; try again.").arg(account);
				break;
			case core::account_unreachable_cause::unknown:
				break;
			}
			HomeLanding->set_account_problem(title, body);
			// Home began the first run by itself before the account's check
			// finished. The account is the window's after all, so that setup
			// ends; one the reviewer asked for stays.
			if (AccountSetupDispatch && AccountSetup != nullptr && !AccountSetupBeginning
				&& core::account_setup_superseded(AccountSetup->projection().State)) {
				AccountSetupBeginning = true;
				AccountSetupDispatch(core::finish_account_setup{ });
				AccountSetupBeginning = false;
			}
		}
		if (AccountRecheckTimer == nullptr) {
			AccountRecheckTimer = new QTimer{ this };
			AccountRecheckTimer->setObjectName(QStringLiteral("workbenchAccountRecheckTimer"));
			AccountRecheckTimer->setSingleShot(true);
			connect(AccountRecheckTimer, &QTimer::timeout, this, [this] {
				// A window hidden or in the reviewer's setup waits another round.
				if (isVisible() && !account_setup_shown()) {
					retry_unreachable_account();
				} else if (home_account().RechecksAutomatically) {
					AccountRecheckTimer->start(std::chrono::seconds{ core::account_reachability_recheck_seconds });
				}
			});
		}
		if (!aAccount.RechecksAutomatically) {
			AccountRecheckTimer->stop();
		} else if (!AccountRecheckTimer->isActive()) {
			AccountRecheckTimer->start(std::chrono::seconds{ core::account_reachability_recheck_seconds });
		}
	}

	void workbench_window::retry_unreachable_account()
	{
		if (SessionPanel == nullptr || home_account().Presence != core::home_account_presence::unreachable || !SessionPanel->connect_enabled()) {
			return;
		}
		if (const auto profile = SessionPanel->active_profile(); profile.has_value()) {
			connect_github_profile(*profile);
		}
	}

	auto workbench_window::account_recheck_timer() const noexcept -> QTimer*
	{
		return AccountRecheckTimer;
	}

	auto workbench_window::home_session_line() const -> QString
	{
		// [[BPR-0775]]. RFC-BPR-0032's session line. The session projection
		// carries one account on one host and no refresh time, so the line says
		// that much and no more.
		const auto host = SessionPanel != nullptr
			? QString::fromStdString(SessionPanel->active_host_text())
			: QString{ };
		if (session_signed_in() && !PublicPreviewSignedOut) {
			// The accepted session's login. The strip's account text is a label
			// ("Not authenticated" until the account row learns its login), not
			// the login itself.
			const auto& session = SessionPanel->session();
			const auto  login   = session.has_value() ? QString::fromStdString(session->Login) : QString{ };
			if (!login.isEmpty()) {
				return host.isEmpty() ? QStringLiteral("Signed in as %1.").arg(login)
									  : QStringLiteral("Signed in as %1 on %2.").arg(login, host);
			}
			return host.isEmpty() ? QStringLiteral("Signed in.")
								  : QStringLiteral("Signed in on %1.").arg(host);
		}
		if (SessionPanel != nullptr && SessionPanel->status() == core::github_status::establishing_session) {
			return host.isEmpty() ? QStringLiteral("Connecting.")
								  : QStringLiteral("Connecting to %1.").arg(host);
		}
		if (home_account().Presence == core::home_account_presence::unreachable) {
			return host.isEmpty() ? QStringLiteral("Not connected. The account is kept.")
								  : QStringLiteral("Not connected to %1. The account is kept.").arg(host);
		}
		return QStringLiteral("Not signed in. Public pull requests open read-only.");
	}

	auto workbench_window::dif_corner_slot() const noexcept -> QWidget*
	{
		return DifCornerSlot;
	}

	auto workbench_window::home_open_label() const noexcept -> QLabel*
	{
		return HomeOpenLabel;
	}

	auto workbench_window::home_open_frame() const noexcept -> QWidget*
	{
		return HomeOpenFrame;
	}

	auto workbench_window::home_filter_box() const noexcept -> home_filter_field*
	{
		return HomeFilter;
	}

	auto workbench_window::home_filter_action() const noexcept -> QAction*
	{
		return HomeFilterAction;
	}

	auto workbench_window::home_landing_matches() const -> bool
	{
		if (HomeFilter == nullptr || IdentityOwner.isEmpty() || IdentityRepository.isEmpty()) {
			return false;
		}
		const auto candidate = core::home_filter_candidate{
			.Number     = IdentityNumber.toLongLong(),
			.Title      = OpenQueueTitle,
			.Repository = QStringLiteral("%1/%2").arg(IdentityOwner, IdentityRepository).toStdString(),
		};
		return core::match_home_filter(HomeFilter->query().toStdString(), candidate).has_value();
	}

	void workbench_window::apply_home_filter()
	{
		if (HomeFilter == nullptr || HomeList == nullptr) {
			return;
		}
		const auto query  = HomeFilter->query();
		const auto active = core::home_filter_active(query.toStdString());
		HomeList->set_filter(query);
		// The Active review card is filtered with the list: it is shown while
		// it matches, and counted as a match.
		auto elsewhere      = 0;
		HomeLandingFiltered = active && !home_landing_matches();
		if (active && !HomeLandingFiltered && HomeLanding != nullptr && HomeLanding->state() == landing_state::back_to_review) {
			++elsewhere;
		}
		HomeList->set_filter_elsewhere(elsewhere);
		HomeFilter->set_count(HomeList->filter_matches() + elsewhere);
		update_home_landing();
	}

	auto workbench_window::home_focus_bar_action() const noexcept -> QAction*
	{
		return HomeFocusBarAction;
	}

	auto workbench_window::status_label() const noexcept -> QLabel*
	{
		return StatusLabel;
	}

	auto workbench_window::account_action() const noexcept -> QAction*
	{
		return AccountAction;
	}

	auto workbench_window::identity_label() const noexcept -> QLabel*
	{
		return IdentityLabel;
	}

	auto workbench_window::change_position_label() const noexcept -> QLabel*
	{
		return ChangePositionLabel;
	}

	auto workbench_window::file_position_label() const noexcept -> QLabel*
	{
		return FilePositionLabel;
	}

	void workbench_window::update_strip_positions()
	{
		if (FilePositionLabel == nullptr || ChangePositionLabel == nullptr) {
			return;
		}
		// [[BPR-1385]]. Native glyph widths and digit boundaries must not move
		// the arrow hit targets. Both positions reserve four digits per number
		// (three in compact mode), even without a selection. Larger positions elide with
		// their complete words retained in the tooltip and accessible description.
		const auto present = [this](QLabel& aLabel, const QString& aName, const QString& aText, const QString& aWords) {
			const auto metrics   = aLabel.fontMetrics();
			const auto textWidth = review_position_text_width(metrics, aName, ReviewBarPositionsShown, ReviewBarCompact);
			const auto margins   = aLabel.contentsMargins();
			aLabel.setFixedWidth(textWidth + margins.left() + margins.right());
			aLabel.setText(metrics.elidedText(ReviewBarPositionsShown ? aText : aName, Qt::ElideRight, textWidth));
			aLabel.setToolTip(aWords);
			aLabel.setAccessibleDescription(aWords);
		};
		// [[BPR-1202]]. The group names remain visible even with no selection.
		// Narrow bars shorten the position, keeping its label before the arrows.
		auto fileText  = QStringLiteral("File");
		auto fileWords = QStringLiteral("No actionable file selected");
		if (Cursor && Cursor->ActionableCount > 0U) {
			fileWords = Cursor->Ordinal > 0U
				? QStringLiteral("File %1 of %2")
					  .arg(Cursor->Ordinal)
					  .arg(Cursor->ActionableCount)
				: QStringLiteral("Files %1").arg(Cursor->ActionableCount);
			fileText  = ReviewBarCompact && Cursor->Ordinal > 0U
				? QStringLiteral("File %1/%2").arg(Cursor->Ordinal).arg(Cursor->ActionableCount)
				: fileWords;
		}
		// A local draft counts its own files, as the core counts a pull request's.
		if (LocalDraftShown && LocalDraft != nullptr) {
			const auto& shown = LocalDraft->projection().File;
			// With the file's tab closed no file is open ([[BPR-2642]]).
			const auto found = shown && LocalTabClosedFor.empty() ? std::ranges::find(LocalFiles, shown->Path) : LocalFiles.end();
			if (found != LocalFiles.end()) {
				fileWords = QStringLiteral("File %1 of %2").arg(std::distance(LocalFiles.begin(), found) + 1).arg(LocalFiles.size());
				fileText  = fileWords;
			}
		}
		// Owner amendment, 2026-12-09. While Discuss shows, File N of M counts
		// the files Discuss lists; Review's file is kept for Review.
		if (discuss_surface_shown()) {
			const auto [at, count] = discuss_file_position();
			if (count > 0U) {
				fileWords = at.has_value() ? QStringLiteral("File %1 of %2").arg(*at + 1U).arg(count) : QStringLiteral("Files %1").arg(count);
				fileText  = ReviewBarCompact && at.has_value() ? QStringLiteral("File %1/%2").arg(*at + 1U).arg(count) : fileWords;
			}
		}
		present(*FilePositionLabel, QStringLiteral("File"), fileText, fileWords);

		// Derived from the comparison the surface holds, exactly as the host
		// derives the change cursor it observes for the core: the group the
		// selection names, counted among the alignment's groups. No second
		// authority, and nothing when the selection is for another comparison.
		auto changeText  = QStringLiteral("Changes");
		auto changeWords = QStringLiteral("No comparison selected");
		if (ComparisonSurface != nullptr) {
			const auto& result    = ComparisonSurface->current_result();
			const auto& selection = ComparisonSurface->selection();
			if (result && result->Alignment.Key.EarlierUnavailable) {
				changeWords = tr("Change navigation needs the earlier version");
			} else if (result != nullptr) {
				const auto& groups  = result->Alignment.Groups;
				auto        ordinal = std::size_t{ 0U };
				if (selection.has_value() && selection->Group.has_value()
					&& selection->Comparison == result->Alignment.Digest) {
					const auto found = std::ranges::find(
						groups, *selection->Group, &core::change_group::Id);
					if (found != groups.end()) {
						ordinal = static_cast<std::size_t>(
							std::ranges::distance(groups.begin(), found) + 1);
					}
				}
				changeWords = ordinal > 0U
					? QStringLiteral("Changes %1 of %2").arg(ordinal).arg(groups.size())
					: QStringLiteral("Changes %1").arg(groups.size());
				changeText  = ReviewBarCompact && ordinal > 0U
					? QStringLiteral("Changes %1/%2").arg(ordinal).arg(groups.size())
					: changeWords;
			}
		}
		present(*ChangePositionLabel, QStringLiteral("Changes"), changeText, changeWords);
		update_idle_direction();
	}

	// [[BPR-1287]]. The owner, 2026-10-06: "this is what happens when you go
	// to Read without a file open. We need to not show a blank diff here and
	// instead have some clear direction to open a file." The comparison area
	// says so and offers the window's own gestures: Next file, which from no
	// file opens the first, and the Files drawer.
	void workbench_window::update_idle_direction()
	{
		if (ComparisonSurface == nullptr || Navigation[1].Action == nullptr) {
			return;
		}
		const auto actionable = Cursor.has_value() ? Cursor->ActionableCount : std::size_t{ 0U };
		const auto next       = Navigation[1].Action->shortcut().toString(QKeySequence::NativeText);
		auto       direction  = diff_workbench::idle_direction{ };
		if (Cursor.has_value() && actionable == 0U) {
			direction.Title  = QStringLiteral("No files to read");
			direction.Detail = QStringLiteral("This pull request has no file this comparison can show.");
		} else {
			direction.Title     = QStringLiteral("No file open");
			direction.Detail    = actionable > 0U
				? QStringLiteral("Choose one of the %1 files in Files, or open the first one. %2 opens the next file.").arg(actionable).arg(next)
				: QStringLiteral("Choose a file in Files, or open the first one. %1 opens the next file.").arg(next);
			direction.OpenFirst = [this] {
				if (Navigation[1].Action->isEnabled()) {
					Navigation[1].Action->trigger();
				}
			};
		}
		direction.ShowFiles = [this] {
			if (Drawers[0].Panel != nullptr && Drawers[0].Panel->state() != core::workbench_drawer_state::expanded && Drawers[0].Toggle != nullptr) {
				Drawers[0].Toggle->trigger();
			}
			if (FilesTree != nullptr) {
				FilesTree->setFocus(Qt::OtherFocusReason);
			}
		};
		ComparisonSurface->set_idle_direction(std::move(direction));
		ComparisonSurface->idle_open_first_button()->setEnabled(Navigation[1].Action->isEnabled());
	}

	void workbench_window::update_strip_identity()
	{
		// [[BPR-1864]]. The window's title names what the strip names.
		update_window_title();
		if (IdentityLabel == nullptr) {
			return;
		}
		update_open_on_github_action();
		// [[BPR-0722]]. The identity is the only in-window statement of which
		// pull request is open (the macOS title bar is hidden), so it yields
		// last. By width it sheds the title, then the owner; the number stays
		// as far down as it has room (apply_strip_width decides that). Nothing
		// here folds into an overflow menu.
		const auto& metrics = IdentityLabel->fontMetrics();
		// What the other title row items leave: the toolbar folds anything
		// past its width into the extension button, so the name never asks
		// for more than that remainder.
		const auto margins = IdentityLabel->contentsMargins();
		const auto room    = std::max(strip_identity_budget() - margins.left() - margins.right(), 0);
		auto       text    = QString{ };
		if (LocalDraftShown && !showing_home() && !titled_as_pull_request()) {
			// [[BPR-1157]]. A local draft is named by its title.
			// [[BPR-2684]]. That it is local is the chip beside it, which the
			// core decides (`title_identity`), not words trailing the title;
			// a pull request's worktree whose pull request the window has
			// read is named below, exactly as that pull request is.
			text = metrics.elidedText(LocalPageTitle, Qt::ElideRight, std::max(room, identity_fragment_width));
			IdentityLabel->setText(text);
			IdentityLabel->setToolTip(LocalPageTitle);
			return;
		}
		// [[BPR-1842]]. While nothing is accepted, the name GitHub's first
		// answer gave stands in, in the same forms.
		const auto  loading     = IdentityText.isEmpty() && LoadingIdentity.has_value();
		const auto& shownText   = loading ? LoadingIdentity->Text : IdentityText;
		const auto& shownOwner  = loading ? LoadingIdentity->Owner : IdentityOwner;
		const auto& shownRepo   = loading ? LoadingIdentity->Repository : IdentityRepository;
		const auto& shownNumber = loading ? LoadingIdentity->Number : IdentityNumber;
		if (!shownText.isEmpty()) {
			// [[BPR-1129]]. The name has the room the navigation took, so the
			// forms follow the room rather than fixed widths: the whole name
			// with its title elided at the right, then owner/repository with
			// the number, then the repository, then a fragment of it; the
			// number stays in every form.
			const auto number = QStringLiteral("  #%1").arg(shownNumber);
			const auto owned  = QStringLiteral("%1/%2").arg(shownOwner, shownRepo) + number;
			const auto titled = metrics.horizontalAdvance(owned) + identity_title_minimum;
			const auto bare   = shownRepo + number;
			// [[BPR-2197]]. The switcher's fold already gave the name its room
			// from the widest face down (apply_strip_width), and that room only
			// shrinks as the window narrows, so a form that yields here never
			// returns at a narrower width.
			if (room >= titled) {
				text = metrics.elidedText(shownText, Qt::ElideRight, room);
			} else if (room >= metrics.horizontalAdvance(owned)) {
				text = owned;
			} else if (room >= metrics.horizontalAdvance(bare)) {
				text = bare;
			} else {
				const auto budget = room - metrics.horizontalAdvance(number);
				text              = metrics.elidedText(shownRepo, Qt::ElideMiddle, std::max(budget, identity_fragment_width)) + number;
			}
		}
		IdentityLabel->setText(text);
		IdentityLabel->setToolTip(shownText);
	}

	auto workbench_window::strip_identity_budget() const -> int
	{
		if (PrimaryToolbar == nullptr || IdentityLabel == nullptr || IdentityAction == nullptr) {
			return 0;
		}
		// [[BPR-0722]]. The toolbar folds into its extension button exactly
		// when its size hint exceeds its width, so the identity's room is
		// the width less what every other visible item asks for: the hint
		// with the identity's own current hint taken back out. A small
		// slack covers the toolbar's rounding; the floor leaves no other.
		constexpr int slack    = 12;
		const auto    identity = IdentityAction->isVisible() ? IdentityLabel->sizeHint().width() : 0;
		return width() - (PrimaryToolbar->sizeHint().width() - identity) - slack;
	}

	auto workbench_window::strip_identity_name_widths() const -> switcher_name_widths
	{
		if (IdentityLabel == nullptr || IdentityAction == nullptr || !IdentityAction->isVisible()) {
			return { };
		}
		const auto  margins = IdentityLabel->contentsMargins().left() + IdentityLabel->contentsMargins().right();
		const auto& metrics = IdentityLabel->fontMetrics();
		if (LocalDraftShown && !showing_home() && !titled_as_pull_request()) {
			// [[BPR-2684]]. The title alone: the chip is its own item of the row.
			const auto title = metrics.horizontalAdvance(LocalPageTitle);
			return {
				.Whole  = title + margins,
				.Shared = std::min(title, identity_title_share) + margins,
				.Titled = std::min(title, identity_title_minimum) + margins,
			};
		}
		const auto  loading = IdentityText.isEmpty() && LoadingIdentity.has_value();
		const auto& owner   = loading ? LoadingIdentity->Owner : IdentityOwner;
		const auto& repo    = loading ? LoadingIdentity->Repository : IdentityRepository;
		const auto& number  = loading ? LoadingIdentity->Number : IdentityNumber;
		const auto  owned   = metrics.horizontalAdvance(QStringLiteral("%1/%2  #%3").arg(owner, repo, number)) + margins;
		return {
			.Whole  = metrics.horizontalAdvance(loading ? LoadingIdentity->Text : IdentityText) + margins,
			.Shared = owned + identity_title_share,
			.Titled = owned + identity_title_minimum,
		};
	}

	auto workbench_window::strip_identity_minimum() const -> int
	{
		if (IdentityLabel == nullptr) {
			return 0;
		}
		// The number, a short repository fragment and the label's margins.
		const auto  margins = IdentityLabel->contentsMargins();
		const auto& number  = IdentityText.isEmpty() && LoadingIdentity.has_value() ? LoadingIdentity->Number : IdentityNumber;
		return IdentityLabel->fontMetrics().horizontalAdvance(QStringLiteral("  #%1").arg(number))
			+ identity_fragment_width + margins.left() + margins.right();
	}

	void workbench_window::update_account_action()
	{
		if (AccountAction == nullptr || SessionPanel == nullptr) {
			return;
		}
		const auto status   = SessionPanel->status();
		const auto signedIn = status == core::github_status::session_ready
			|| status == core::github_status::loading_pull_request
			|| status == core::github_status::pull_request_ready
			|| status == core::github_status::pull_request_failed
			|| status == core::github_status::pull_request_cancelled;
		const auto account     = QString::fromStdString(SessionPanel->active_account_text());
		const auto description = signedIn
			? QStringLiteral("Signed in as %1. Open the accounts and hosts settings.")
				  .arg(account)
			: QStringLiteral("Sign in with a device code.");
		AccountAction->setText(signedIn ? account : QStringLiteral("Sign in"));
		AccountAction->setToolTip(description);
		AccountAction->setStatusTip(description);
		if (auto* const button = qobject_cast<QToolButton*>(
				PrimaryToolbar->widgetForAction(AccountAction));
			button != nullptr) {
			button->setAccessibleName(QStringLiteral("Account"));
			button->setAccessibleDescription(description);
			button->setFocusPolicy(Qt::StrongFocus);
		}
	}

	auto workbench_window::previous_file_action() const noexcept -> QAction*
	{
		return Navigation[0].Action;
	}

	auto workbench_window::next_file_action() const noexcept -> QAction*
	{
		return Navigation[1].Action;
	}

	auto workbench_window::header_source_action() const noexcept -> QAction*
	{
		return HeaderSourceAction;
	}

	void workbench_window::set_header_source_dispatch(std::function<void()> aDispatch)
	{
		HeaderSourceDispatch = std::move(aDispatch);
		update_header_source_action();
		update_source_find_actions();
	}

	void workbench_window::present_header_source_result(const core::header_source_resolution aResult)
	{
		auto message = QString{ };
		switch (aResult.Status) {
		case core::header_source_status::matched:
			ComparisonSurface->focus_source();
			return;
		case core::header_source_status::no_match:
			message = aResult.SelectedFamily == core::header_source_family::source ? tr("No matching header in this review") : tr("No matching source file in this review");
			break;
		case core::header_source_status::ambiguous:
			message = tr("More than one equally close header or source file matches in this review");
			break;
		case core::header_source_status::unavailable_catalogue:
			message = reason_text(core::workbench_reason_code::header_source_unavailable_catalogue);
			break;
		case core::header_source_status::unsupported_file:
			message = reason_text(core::workbench_reason_code::header_source_unsupported_file);
			break;
		case core::header_source_status::no_selection:
			message = reason_text(core::workbench_reason_code::header_source_no_selection);
			break;
		}
		statusBar()->showMessage(message, bounded_navigation_message_ms);
		QAccessibleAnnouncementEvent announcement{ this, message };
		announcement.setPoliteness(QAccessible::AnnouncementPoliteness::Polite);
		QAccessible::updateAccessibility(&announcement);
	}

	void workbench_window::set_pr_search_dispatch(std::function<void(source_find_gesture)> aDispatch)
	{
		PrSearchDispatch = std::move(aDispatch);
		connect(FileSearchTabs, &QTabWidget::currentChanged, this, [this](int aIndex) {if(aIndex==1 && PrSearchDispatch){PrSearchDispatch(source_find_gesture::document_changed);} });
		SearchPanel->Dispatch = [this](auto aGesture) {if(PrSearchDispatch){PrSearchDispatch(aGesture);}if(aGesture==source_find_gesture::close){FileSearchTabs->setCurrentIndex(SearchPreviousTab);if(SearchWasCollapsed && Dispatch){Dispatch(core::set_workbench_drawer_intent{core::workbench_drawer::files,core::workbench_drawer_state::collapsed});}ComparisonSurface->focus_source();}update_source_find_actions(); };
		update_source_find_actions();
	}

	auto workbench_window::pr_search() const -> source_search_panel* { return SearchPanel; }

	void workbench_window::update_source_find_actions()
	{
		update_go_to_line_action();
		if (!SourceFindActions[0] || !ComparisonSurface) {
			return;
		}
		auto*      focused     = QApplication::focusWidget();
		const bool sourceFocus = focused == ComparisonSurface->left_pane() || focused == ComparisonSurface->right_pane()
			|| (focused && focused->objectName() == QStringLiteral("diffUnifiedSource"));
		const bool queryFocus = focused && ComparisonSurface->source_find()->isAncestorOf(focused);
		const bool textFocus  = qobject_cast<QLineEdit*>(focused) || qobject_cast<QPlainTextEdit*>(focused) || qobject_cast<QTextEdit*>(focused);

		const auto filesCommands = core::project_source_files_commands({ .PullRequest = (HasGithubPullRequest || LocalDraftShown) && !showing_home() && static_cast<bool>(PrSearchDispatch), .Modal = QApplication::activeModalWidget() != nullptr, .Editor = textFocus && !sourceFocus && !queryFocus && !(focused && SearchPanel && SearchPanel->isAncestorOf(focused)), .Query = SearchPanel && !SearchPanel->projection().Query.empty(), .Hits = SearchPanel && SearchPanel->projection().CurrentMatch.has_value() });
		for (std::size_t index = 0; index < SourceFilesActions.size(); ++index) {
			if (SourceFilesActions[index]) {
				describe_action(SourceFilesActions[index], filesCommands[index], index == 0 ? tr("Search full changed files in the active comparison") : tr("Open the next exact search occurrence"), tr("Open a pull request and leave modal dialogs"));
			}
		}
		// [[BPR-2643]]. While Feedback's report stands, Find and its Next and
		// Previous are the page's: there is always a page to find in, and a
		// match to step to once its bar holds a query that found one.
		// [[BPR-2672]]. Find and Replace is the Edit view's alone: there it
		// opens the file's Find with its replace row; anywhere else nothing
		// can be replaced, and the item says so.
		const auto owner = find_key_owner();
		if (SourceReplaceAction != nullptr) {
			const auto editable = owner == core::find_key_owner::editor && LocalDraft->edit_file_open() && !LocalDraft->editor()->read_only();
			describe_action(SourceReplaceAction, editable && QApplication::activeModalWidget() == nullptr, tr("Find and replace in the file you are editing"),
							owner == core::find_key_owner::editor ? tr("This file cannot be edited") : tr("Open a file in Author's Edit view to replace in it"));
		}
		// While the Edit view stands, Find and its Next and Previous are the
		// file's: a match to step to once a query is held, shown or not.
		if (owner == core::find_key_owner::editor) {
			const auto* const find  = LocalDraft->edit_find();
			const auto        found = core::project_source_find_commands({ .Reader   = true,
																		   .Material = LocalDraft->edit_file_open(),
																		   .Modal    = QApplication::activeModalWidget() != nullptr,
																		   .Query    = find->has_query(),
																		   .Hits     = !find->shown() || find->match_count() != 0U });
			for (std::size_t index = 0; index < SourceFindActions.size(); ++index) {
				describe_action(SourceFindActions[index], found[index], index == 0U ? tr("Find in the file you are editing") : tr("Go to the next or previous match in the file"),
								index == 0U ? tr("Open a file in the Edit view to find in it") : tr("Find something in the file first"));
			}
			return;
		}
		if (owner == core::find_key_owner::report) {
			const auto found = core::project_source_find_commands({ .Reader   = true,
																	.Material = true,
																	.Modal    = QApplication::activeModalWidget() != nullptr,
																	.Query    = FeedbackFind->shown() && !FeedbackFind->bar()->query().empty(),
																	.Hits     = FeedbackFind->match_count() != 0U });
			for (std::size_t index = 0; index < SourceFindActions.size(); ++index) {
				describe_action(SourceFindActions[index], found[index], index == 0U ? tr("Find in the Feedback report") : tr("Go to the next or previous match in the Feedback report"),
								index == 0U ? tr("Leave the dialog to find in the report") : tr("Find something in the report first"));
			}
			return;
		}
		const auto commands = core::project_source_find_commands({ .Reader         = reading_code(),
																   .Material       = ComparisonSurface->source_find_available(),
																   .EditorOwnsFind = textFocus && !sourceFocus && !queryFocus,
																   .Modal          = QApplication::activeModalWidget() != nullptr,
																   .Query          = !ComparisonSurface->source_find()->query().empty(),
																   .Hits           = ComparisonSurface->source_find_navigable() });
		for (std::size_t index = 0; index < SourceFindActions.size(); ++index) {
			describe_action(SourceFindActions[index], commands[index], index == 0U ? tr("Find in the focused source pane") : tr("Traverse source matches"), tr("Focus an available source reader in Review"));
		}
	}

	void workbench_window::update_header_source_action()
	{
		if (HeaderSourceAction == nullptr) {
			return;
		}
		const auto  projection = command(core::workbench_command_id::go_to_header_source);
		const auto* focused    = QApplication::focusWidget();
		const auto* line       = qobject_cast<const QLineEdit*>(focused);
		const auto  editing    = focused != nullptr && isAncestorOf(focused) && (editable_multi_line(focused) || (line != nullptr && !line->isReadOnly()));
		const auto  inReview   = !showing_home() && CompositionPage == nullptr && current_modality() == review_modality::review;
		const auto  reason     = !inReview ? reason_text(core::workbench_reason_code::header_source_requires_review)
			: editing                      ? tr("Keep Option/Alt text input in the editor. Focus the source comparison to navigate.")
										   : reason_text(projection ? projection->DisabledReason : core::workbench_reason_code::header_source_no_selection);
		// [[BPR-1815]]. The review bar presents it, so its tooltip names its
		// key first, as the arrows beside it do.
		const auto enabled = inReview && !editing && projection && projection->Enabled && static_cast<bool>(HeaderSourceDispatch);
		const auto purpose = tr("Go to the closest matching header or source file in this review");
		describe_navigation_action(HeaderSourceAction, tr("Go to header/source"), enabled, purpose, enabled ? purpose : reason, presented_key(HeaderSourceAction));
		if (auto* const button = ReviewBar != nullptr ? qobject_cast<QToolButton*>(ReviewBar->widgetForAction(HeaderSourceAction)) : nullptr;
			button != nullptr && button->accessibleDescription() != HeaderSourceAction->toolTip()) {
			button->setAccessibleDescription(HeaderSourceAction->toolTip());
		}
	}

	auto workbench_window::previous_change_action() const noexcept -> QAction*
	{
		return Navigation[2].Action;
	}

	auto workbench_window::next_change_action() const noexcept -> QAction*
	{
		return Navigation[3].Action;
	}

	auto workbench_window::first_change_action() const noexcept -> QAction*
	{
		return ChangeEnds[0].Action;
	}

	auto workbench_window::last_change_action() const noexcept -> QAction*
	{
		return ChangeEnds[1].Action;
	}

	void workbench_window::update_change_end_keys()
	{
		const auto* const focused = QApplication::focusWidget();
		const auto        inside  = focused != nullptr && isAncestorOf(focused);
		const auto        keys    = change_end_keys();
		for (std::size_t index = 0U; index < ChangeEnds.size(); ++index) {
			if (ChangeEnds[index].Action == nullptr) {
				continue;
			}
			const auto yields = inside && (takes_typed_text(focused) || binds_key_nearer(focused, this, keys[index]));
			ChangeEnds[index].Action->setShortcut(yields ? QKeySequence{ } : keys[index]);
		}
		describe_change_ends();
	}

	void workbench_window::describe_change_ends()
	{
		for (const auto& [entry, id] : { std::pair{ &ChangeEnds[0], core::workbench_command_id::first_change }, std::pair{ &ChangeEnds[1], core::workbench_command_id::last_change } }) {
			if (entry->Action == nullptr) {
				continue;
			}
			const auto projection = command(id);
			const auto enabled    = projection && projection->Enabled;
			const auto shown      = !projection ? core::workbench_reason_code::no_active_workbench
				: enabled                       ? projection->Bound
												: projection->DisabledReason;
			describe_navigation_action(entry->Action, entry->Name, enabled, entry->Purpose, change_reason_text(shown));
		}
	}

	auto workbench_window::seen_action() const noexcept -> QAction*
	{
		return ReceiptActions[0];
	}

	auto workbench_window::read_action() const noexcept -> QAction*
	{
		return ReceiptActions[1];
	}

	auto workbench_window::accept_action() const noexcept -> QAction*
	{
		return ReceiptActions[2];
	}

	auto workbench_window::exclude_action() const noexcept -> QAction*
	{
		return ReceiptActions[3];
	}

	auto workbench_window::review_controls_button() const noexcept
		-> QToolButton*
	{
		return ReviewControlsButton;
	}

	auto workbench_window::review_controls_menu() const noexcept -> QMenu*
	{
		return ReviewControlsMenu;
	}

	auto workbench_window::menu_bar() const noexcept -> QMenuBar*
	{
		return PrimaryMenuBar;
	}

	auto workbench_window::toggle_status_drawer_action() const noexcept -> QAction*
	{
		return ToggleStatusDrawerAction;
	}

	auto workbench_window::view_menu() const noexcept -> QMenu*
	{
		return ViewMenu;
	}

	auto workbench_window::line_numbers_action() const noexcept -> QAction*
	{
		return LineNumbersAction;
	}

	auto workbench_window::line_details_action() const noexcept -> QAction*
	{
		return LineDetailsAction;
	}

	auto workbench_window::one_pane_action() const noexcept -> QAction*
	{
		return OnePaneAction;
	}

	auto workbench_window::zoom_in_action() const noexcept -> QAction*
	{
		return ZoomInAction;
	}

	auto workbench_window::zoom_out_action() const noexcept -> QAction*
	{
		return ZoomOutAction;
	}

	auto workbench_window::actual_size_action() const noexcept -> QAction*
	{
		return ActualSizeAction;
	}

	void workbench_window::set_code_zoom_dispatch(std::function<void(core::code_zoom_step)> aDispatch)
	{
		CodeZoomDispatch = std::move(aDispatch);
		apply_code_zoom();
	}

	void workbench_window::set_text_zoom_dispatch(std::function<void(core::zoom_step)> aDispatch)
	{
		if (!TextZoomDispatch) {
			route_text_zoom_gestures(*this, [this](const core::zoom_step aStep) { dispatch_text_zoom(aStep); });
		}
		TextZoomDispatch = std::move(aDispatch);
		apply_code_zoom();
	}

	void workbench_window::dispatch_zoom(const core::zoom_step aStep)
	{
		if (zoom_target() == core::zoom_target::text) {
			dispatch_text_zoom(aStep);
		} else {
			dispatch_code_zoom(aStep);
		}
	}

	void workbench_window::dispatch_text_zoom(const core::zoom_step aStep)
	{
		if (TextZoomDispatch && TextZoom && core::text_zoom_steps_from(*TextZoom, aStep)) {
			TextZoomDispatch(aStep);
		}
	}

	void workbench_window::adopt_text_zoom(const core::ui_font_settings& aUi)
	{
		const auto moved = TextZoom && TextZoom->ZoomPercent != aUi.ZoomPercent;
		TextZoom         = aUi;
		if (set_text_zoom(*this, aUi.ZoomPercent)) {
			apply_reading_width();
		}
		apply_code_zoom();
		if (moved) {
			show_text_zoom(aUi.ZoomPercent);
		}
	}

	auto workbench_window::text_zoom_indicator() const noexcept -> QWidget* { return TextZoomIndicator; }

	auto workbench_window::zoom_place_of(const QWidget* const aWidget) const -> core::zoom_place
	{
		if (aWidget == nullptr || aWidget->window() != this) {
			return core::zoom_place::other;
		}
		const auto inside = [aWidget](const QWidget* const aPart) { return aPart != nullptr && (aPart == aWidget || aPart->isAncestorOf(aWidget)); };
		if (text_zoom_root_of(*aWidget) != nullptr || inside(Drawers[1].Panel) || inside(ItemSideChat) || inside(ReportView) || inside(TourDocument) || inside(DiscussPage)) {
			return core::zoom_place::text;
		}
		if (inside(ComparisonSurface) || inside(Drawers[0].Panel)) {
			return core::zoom_place::code;
		}
		return core::zoom_place::other;
	}

	auto workbench_window::zoom_target() const -> core::zoom_target
	{
		auto page = core::zoom_place::other;
		if (CentreStack != nullptr && CentreStack->currentWidget() == DiscussPage && DiscussPage != nullptr) {
			page = core::zoom_place::text;
		} else if (CentreStack != nullptr && CentreStack->currentWidget() == ComparisonPage && ComparisonPage != nullptr) {
			// [[BPR-2459]]. The tour's tab is a document, as a report is.
			page = ReportShown || TourShown ? core::zoom_place::text : core::zoom_place::code;
		}
		return core::zoom_target_of(zoom_place_of(QApplication::focusWidget()), page);
	}

	auto workbench_window::text_zoom_scales_the_tour() const -> bool
	{
		// The keyboard in the tour's tab, or nowhere that decides with the
		// tab in front.
		if (!TourShown || TourDocument == nullptr) {
			return false;
		}
		const auto* const focus = QApplication::focusWidget();
		if (focus != nullptr && (focus == TourDocument || TourDocument->isAncestorOf(focus))) {
			return true;
		}
		return zoom_place_of(focus) == core::zoom_place::other && CentreStack != nullptr && CentreStack->currentWidget() == ComparisonPage;
	}

	auto workbench_window::text_zoom_anchor() const -> QWidget*
	{
		const auto* const focus = QApplication::focusWidget();
		for (auto* const part : { static_cast<QWidget*>(ItemSideChat), static_cast<QWidget*>(ReportView), AuthorFeedbackPage, TourDocument, DiscussPage, static_cast<QWidget*>(Drawers[1].Panel) }) {
			if (part != nullptr && part->isVisible() && focus != nullptr && (part == focus || part->isAncestorOf(focus))) {
				return part;
			}
		}
		if (CentreStack != nullptr && DiscussPage != nullptr && CentreStack->currentWidget() == DiscussPage) {
			return DiscussPage;
		}
		// [[BPR-2634]]. Feedback's report is the report in front.
		if (FeedbackReportShown && AuthorFeedbackPage != nullptr && AuthorFeedbackPage->isVisible()) {
			return AuthorFeedbackPage;
		}
		if (ReportShown && ReportView != nullptr && ReportView->isVisible()) {
			return ReportView;
		}
		if (TourShown && TourDocument != nullptr && TourDocument->isVisible()) {
			return TourDocument;
		}
		if (Drawers[1].Panel != nullptr && Drawers[1].Panel->isVisible()) {
			return Drawers[1].Panel;
		}
		return nullptr;
	}

	/// \brief Shows the text zoom for a moment over the text it scaled, as
	/// the comparison shows its own, and says it politely.
	void workbench_window::show_text_zoom(const std::uint32_t aPercent)
	{
		if (TextZoomIndicator == nullptr) {
			auto* const pill = new zoom_pill{ this };
			pill->setObjectName(QStringLiteral("textZoomIndicator"));
			pill->set_subject(tr("Text zoom"));
			TextZoomIndicator      = pill;
			TextZoomIndicatorTimer = new QTimer{ this };
			TextZoomIndicatorTimer->setSingleShot(true);
			TextZoomIndicatorTimer->setInterval(1200);
			connect(TextZoomIndicatorTimer, &QTimer::timeout, TextZoomIndicator, &QWidget::hide);
		}
		const auto percent = QStringLiteral("%1%").arg(aPercent);
		static_cast<zoom_pill*>(TextZoomIndicator)->set_zoom(percent, tr("text"));
		if (auto* anchor = text_zoom_anchor(); anchor != nullptr) {
			// Over the text itself, below the drawer's tabs and headers: the
			// largest reading surface shown in the part that zoomed.
			auto area = 0;
			for (auto* const part : anchor->findChildren<QWidget*>()) {
				if (part->isVisible() && text_zoom_root_of(*part) == part && part->width() * part->height() > area) {
					area   = part->width() * part->height();
					anchor = part;
				}
			}
			const auto at = anchor->mapTo(this, QPoint{ 0, 0 });
			TextZoomIndicator->move(at.x() + (anchor->width() - TextZoomIndicator->width()) / 2, at.y() + 12);
			TextZoomIndicator->raise();
			TextZoomIndicator->show();
			TextZoomIndicatorTimer->start();
		}
		QAccessibleAnnouncementEvent event{ this, tr("Text zoom %1").arg(percent) };
		event.setPoliteness(QAccessible::AnnouncementPoliteness::Polite);
		QAccessible::updateAccessibility(&event);
	}

	void workbench_window::dispatch_code_zoom(const core::code_zoom_step aStep)
	{
		if (CodeZoomDispatch && CodeZoom && core::code_zoom_steps_from(*CodeZoom, aStep)) {
			CodeZoomDispatch(aStep);
		}
	}

	void workbench_window::adopt_code_zoom(const core::code_font_settings& aCode)
	{
		const auto moved = CodeZoom && CodeZoom->ZoomPercent != aCode.ZoomPercent;
		CodeZoom         = aCode;
		apply_code_zoom();
		// [[BPR-1805]] repair. A tour stop sets its code in the profile's
		// code font, as comments do.
		if (TourEditor != nullptr) {
			TourEditor->set_code_font(to_presentation_font(aCode));
		}
		if (moved && ComparisonSurface != nullptr) {
			ComparisonSurface->show_code_zoom(aCode.ZoomPercent, core::zoomed_point_size(aCode));
		}
	}

	/// \brief [[BPR-1336]]. Each zoom command's state and the reason for it.
	///
	/// \details The core says whether a step changes what is shown and what it
	/// leads to; the words here only report it. Before the profile's code
	/// record arrives there is nothing to step from.
	void workbench_window::apply_code_zoom()
	{
		if (ZoomInAction == nullptr) {
			return;
		}
		// The text's zoom, when a conversation or report is what the
		// commands scale now.
		if (zoom_target() == core::zoom_target::text) {
			if (!TextZoom || !TextZoomDispatch) {
				const auto reason = tr("The text size is not loaded yet.");
				for (auto* const action : { ZoomInAction, ZoomOutAction, ActualSizeAction }) {
					describe_action(action, false, { }, reason);
				}
				return;
			}
			const auto& ui      = *TextZoom;
			const auto  towards = [&ui](const core::zoom_step aStep) { return core::stepped_text_zoom(ui, aStep); };
			// [[BPR-2459]]. With the tour's tab what the commands scale, they
			// say so: the tour, and the conversations that share its zoom.
			if (text_zoom_scales_the_tour()) {
				describe_action(ZoomInAction, core::text_zoom_steps_from(ui, core::zoom_step::in),
								tr("Show the tour and conversations larger: %1%.").arg(towards(core::zoom_step::in)),
								tr("The tour and conversations are as large as they go: %1%.").arg(ui.ZoomPercent));
				describe_action(ZoomOutAction, core::text_zoom_steps_from(ui, core::zoom_step::out),
								tr("Show the tour and conversations smaller: %1%.").arg(towards(core::zoom_step::out)),
								tr("The tour and conversations are as small as they go: %1%.").arg(ui.ZoomPercent));
				describe_action(ActualSizeAction, core::text_zoom_steps_from(ui, core::zoom_step::actual_size),
								tr("Show the tour and conversations at the interface's size, 100%."),
								tr("The tour and conversations are at the interface's size, 100%."));
				return;
			}
			describe_action(ZoomInAction, core::text_zoom_steps_from(ui, core::zoom_step::in),
							tr("Show conversations and reports larger: %1%.").arg(towards(core::zoom_step::in)),
							tr("Conversations and reports are as large as they go: %1%.").arg(ui.ZoomPercent));
			describe_action(ZoomOutAction, core::text_zoom_steps_from(ui, core::zoom_step::out),
							tr("Show conversations and reports smaller: %1%.").arg(towards(core::zoom_step::out)),
							tr("Conversations and reports are as small as they go: %1%.").arg(ui.ZoomPercent));
			describe_action(ActualSizeAction, core::text_zoom_steps_from(ui, core::zoom_step::actual_size),
							tr("Show conversations and reports at the interface's size, 100%."),
							tr("Conversations and reports are at the interface's size, 100%."));
			return;
		}
		const auto size = [](const std::uint32_t aCentipoints) {
			return point_size_text(aCentipoints) + QStringLiteral(" pt");
		};
		if (!CodeZoom || !CodeZoomDispatch) {
			const auto reason = QStringLiteral("The code size is not loaded yet.");
			for (auto* const action : { ZoomInAction, ZoomOutAction, ActualSizeAction }) {
				describe_action(action, false, { }, reason);
			}
			return;
		}
		const auto& code    = *CodeZoom;
		const auto  shown   = size(core::zoomed_point_size(code));
		const auto  towards = [&](const core::code_zoom_step aStep) {
			auto next        = code;
			next.ZoomPercent = core::stepped_code_zoom(code, aStep);
			return QStringLiteral("%1% (%2)").arg(next.ZoomPercent).arg(size(core::zoomed_point_size(next)));
		};
		describe_action(ZoomInAction, core::code_zoom_steps_from(code, core::code_zoom_step::in),
						QStringLiteral("Show the code in the comparison larger: %1.").arg(towards(core::code_zoom_step::in)),
						QStringLiteral("The code in the comparison is as large as it goes: %1% (%2).").arg(code.ZoomPercent).arg(shown));
		describe_action(ZoomOutAction, core::code_zoom_steps_from(code, core::code_zoom_step::out),
						QStringLiteral("Show the code in the comparison smaller: %1.").arg(towards(core::code_zoom_step::out)),
						QStringLiteral("The code in the comparison is as small as it goes: %1% (%2).").arg(code.ZoomPercent).arg(shown));
		const auto own = size(code.Font.PointSizeCentipoints);
		describe_action(ActualSizeAction, core::code_zoom_steps_from(code, core::code_zoom_step::actual_size),
						QStringLiteral("Show the code in the comparison at your code size, %1.").arg(own),
						QStringLiteral("The code in the comparison is at your code size, %1.").arg(own));
	}

	auto workbench_window::files_drawer() const noexcept -> workbench_drawer_panel*
	{
		return Drawers[0].Panel;
	}

	auto workbench_window::files_tree() const noexcept -> files_tree_view*
	{
		return FilesTree;
	}

	auto workbench_window::files_order_selector() const noexcept -> QComboBox*
	{
		return FilesOrderSelector;
	}

	auto workbench_window::files_filter() const noexcept -> QLineEdit*
	{
		return FilesFilter;
	}

	auto workbench_window::files_filter_notice() const noexcept -> filter_empty_notice*
	{
		return FilesFilterNotice;
	}

	auto workbench_window::repositories_filter() const noexcept -> QLineEdit*
	{
		return RepositoriesFilter;
	}

	auto workbench_window::repositories_filter_notice() const noexcept -> filter_empty_notice*
	{
		return RepositoriesFilterNotice;
	}

	void workbench_window::refresh_filter_notices()
	{
		// An empty state is a filter that found nothing among rows that exist;
		// an empty drawer with no filter says nothing new.
		if (FilesFilterNotice != nullptr && FilesTree != nullptr && FilesFilter != nullptr) {
			const auto filter = FilesFilter->text().trimmed();
			FilesFilterNotice->set_filter(filter);
			FilesFilterNotice->setVisible(!filter.isEmpty() && FilesTree->tree_model()->file_count() == 0U);
		}
		if (RepositoriesFilterNotice != nullptr && RepositoriesTree != nullptr && RepositoriesFilter != nullptr) {
			const auto filter = RepositoriesFilter->text().trimmed();
			RepositoriesFilterNotice->set_filter(filter);
			RepositoriesFilterNotice->setVisible(!filter.isEmpty() && RepositoriesTree->tree_model()->rowCount() == 0);
		}
	}

	auto workbench_window::central_splitter() const noexcept -> workbench_central_splitter*
	{
		return CentralSplitter;
	}

	auto workbench_window::repositories_drawer() const noexcept -> workbench_drawer_panel*
	{
		return Drawers[2].Panel;
	}

	auto workbench_window::repositories_drawer_toggle_action() const noexcept -> QAction*
	{
		return Drawers[2].Toggle;
	}

	auto workbench_window::repositories_tree() const noexcept -> repositories_tree_view*
	{
		return RepositoriesTree;
	}

	auto workbench_window::rules_editor() const noexcept -> QWidget*
	{
		return RulesEditor;
	}

	auto workbench_window::presented_repositories_state() const
		-> core::workbench_drawer_state
	{
		// As the files drawer: shown while the core offers no drawer command,
		// so a reviewer with nothing open can still reach a pull request.
		// A local draft has no repository to choose: the drawer stays closed.
		if (LocalDraftShown) {
			return core::workbench_drawer_state::collapsed;
		}
		const auto toggle = command(core::workbench_command_id::toggle_repositories_drawer);
		if (!toggle || !toggle->Enabled) {
			return core::workbench_drawer_state::expanded;
		}
		return DrawerStates.Repositories;
	}

	auto workbench_window::conversations_drawer() const noexcept
		-> workbench_drawer_panel*
	{
		return Drawers[1].Panel;
	}

	void workbench_window::publish(
		const application::github_presentation_update& aUpdate)
	{
		if (aUpdate.ReadProgress) {
			const auto wasAnswered = ReadProgress.has_value() && ReadProgress->PagesReceived >= minimum_answered_pages;
			ReadProgress           = aUpdate.ReadProgress;
			// [[BPR-1200]]. The first answers that show the connection can read
			// what was named decide the page again.
			if (!wasAnswered && ReadProgress->PagesReceived >= minimum_answered_pages) {
				update_home_landing();
				// [[BPR-2513]]. A typed name's opening is the window's own from
				// here: its row's reviewing mark and the bar's Seen follow.
				update_pull_request_queue_actions();
			}
			// [[BPR-1357]]. The step a waiting opening names.
			if (HomeOpen.has_value() && HomeOpen->State.has_value() && HomeOpen->State->Phase == core::home_open_phase::waiting) {
				refresh_home_open();
			}
		}
		// [[BPR-2180]]. The read lane's account of a first read, part by part;
		// each waiting pane maps its own part. Taken before the transition, so
		// a page the transition clears is presented against the read it says.
		if (aUpdate.Loading) {
			LoadingReadiness = *aUpdate.Loading;
			OverviewPage->present_loading_readiness(LoadingReadiness);
		}
		if (aUpdate.Transition.has_value()) {
			apply_github_transition(*aUpdate.Transition);
			if (const auto& status = aUpdate.Transition->Status; status.has_value()) {
				// A combined acceptance chooses its modality with the accepted
				// review. Keep the same tabs through the preceding status update.
				if (status->Status != core::github_status::pull_request_ready || !aUpdate.PullRequest) {
					apply_modality_surface();
				}
			}
		}
		// [[BPR-2180]]. The owner, 2026-11-14: "going to review the file list
		// should be loaded becuase it's already loaded on overview". The files
		// the read reported are the file rows until the review's replace them.
		if (aUpdate.ProvisionalFiles) {
			present_provisional_files(*aUpdate.ProvisionalFiles);
		}
		if (aUpdate.LoadingOverview && !HasGithubPullRequest
			&& SessionPanel->status() == core::github_status::loading_pull_request) {
			if (aUpdate.LoadingOverview->People) {
				if (LoadingOverviewShown) {
					OverviewPage->present_observed_people(*aUpdate.LoadingOverview->People);
				}
			} else if (aUpdate.LoadingOverview->Merge) {
				if (LoadingOverviewShown) {
					OverviewPage->present_observed_merge(*aUpdate.LoadingOverview->Merge);
				}
			} else if (aUpdate.LoadingOverview->Checks) {
				if (LoadingOverviewShown) {
					OverviewPage->present_observed_checks(*aUpdate.LoadingOverview->Checks);
				}
			} else if (aUpdate.LoadingOverview->Files) {
				// [[BPR-1842]]. The file list, once its pages have arrived, to
				// read while the rest of the review still loads.
				if (LoadingOverviewShown) {
					OverviewPage->present_observed_files(*aUpdate.LoadingOverview->Files);
				}
			} else {
				OverviewPage->present_observation(*aUpdate.LoadingOverview);
				// [[BPR-1200]]. The read has shown what it names, so the connection
				// can read it: Overview now has something to be about.
				LoadingOverviewShown = true;
				// [[BPR-1842]]. The title row names the pull request as soon as
				// GitHub does, not when the whole review has arrived.
				const auto& overview = *aUpdate.LoadingOverview;
				if (!overview.Owner.empty() && !overview.RepositoryName.empty() && overview.Number != 0U) {
					auto name       = loading_identity{ };
					name.Owner      = QString::fromStdString(overview.Owner);
					name.Repository = QString::fromStdString(overview.RepositoryName);
					name.Number     = QString::number(overview.Number);
					name.Title      = QString::fromStdString(overview.Title);
					name.Text       = QStringLiteral("%1/%2  #%3 %4").arg(name.Owner, name.Repository, name.Number, QString::fromStdString(overview.Title));
					name.Draft      = overview.Draft && overview.State == application::github_pull_request_state_projection::open;
					LoadingIdentity = std::move(name);
					apply_strip_width();
				}
				update_home_landing();
				update_pull_request_queue_actions();
			}
		}
		if (aUpdate.CachedOverview && !HasGithubPullRequest) {
			HasCachedOverview = true;
			HomeRequested     = false;
			OverviewPage->present_cached(*aUpdate.CachedOverview);
			update_status_text();
			enter_opening_modality(review_modality::overview);
			apply_modality_surface();
		}
		if (aUpdate.CachedSource && HasCachedOverview && !HasGithubPullRequest) {
			OverviewPage->present_cached_source(*aUpdate.CachedSource);
		}
		// RFC-BPR-0084. Each answer reaches the body it names; a reader ignores
		// one that is not for its current image.
		for (const auto& image : aUpdate.Images) {
			if (image.Body.empty()) {
				OverviewPage->body_view()->apply_image(image);
			} else {
				ConversationPanel->apply_markdown_image(image);
			}
		}
		if (aUpdate.Session.has_value()) {
			// [[BPR-0803]]. A device flow still asking for its code when some
			// other way in -- GitHub CLI above all -- has signed in is ended
			// here, through its own Cancel, so it never keeps running where the
			// reviewer cannot see it. The flow's own session arrives after the
			// flow has authorized, so it is never cancelled by this.
			if (aUpdate.Session->Account.value() != 0U && DevicePanel != nullptr && DevicePanel->signing_in()
				&& DevicePanel->cancel_button()->isEnabled()) {
				DevicePanel->cancel_button()->click();
			}
			SessionPanel->apply_session(*aUpdate.Session);
			update_server_cards();
			// [[BPR-0775]]. Home's line names the accepted session's login, which
			// arrives after the transition that already decided the line.
			if (StatusLabel != nullptr) {
				present_status_line();
			}
			// [[BPR-1017]]. So does the strip's account button. A window told the
			// session in one presentation has no later transition to correct it.
			update_account_action();
			if (ConversationPanel != nullptr) {
				ConversationPanel->cards()->set_viewer_login(
					QString::fromStdString(aUpdate.Session->Login));
				if (Finder != nullptr) {
					Finder->set_viewer_login(QString::fromStdString(aUpdate.Session->Login));
				}
			}
		}
		// [[BPR-1807]]. A picture belongs to one host and account: another one, or
		// a sign-in that changed the account, forgets them all first.
		if (aUpdate.Session.has_value() || aUpdate.PullRequest.has_value()) {
			const auto scope = aUpdate.PullRequest.has_value()
				? std::to_string(aUpdate.PullRequest->Profile.value()) + ":" + std::to_string(aUpdate.PullRequest->Host.value()) + ":" + std::to_string(aUpdate.PullRequest->Account.value())
				: std::to_string(aUpdate.Session->Profile.value()) + ":" + std::to_string(aUpdate.Session->Host.value()) + ":" + std::to_string(aUpdate.Session->Account.value());
			if (scope != AvatarScope) {
				AvatarPictures->reset();
			}
			AvatarScope = scope;
		}
		for (const auto& avatar : aUpdate.Avatars) {
			AvatarPictures->apply(avatar);
		}
		if (aUpdate.PullRequest.has_value()) {
			apply_github_pull_request(*aUpdate.PullRequest, aUpdate.PreserveWindowNavigation);
			if (aUpdate.ConversationRefreshed && SessionPanel != nullptr && SessionPanel->status() == core::github_status::loading_pull_request) {
				RefreshConversationCurrent = true;
			}
		}
		for (const auto& diagnostic : aUpdate.HostDiagnostics) {
			apply_github_host_diagnostic(diagnostic);
		}
		update_review_readiness();
		update_pending_panes();
		settle_pull_request_refresh(aUpdate);
		announce_github_presentation_update();
	}
}
