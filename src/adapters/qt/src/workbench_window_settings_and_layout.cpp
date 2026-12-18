#include "bpr/core/file_progress_mark.hpp"
#include "bpr/core/overview_tour.hpp"
#include "bpr/core/review_comment_range.hpp"
#include "bpr/qt/compose_review_sheet.hpp"
#include "bpr/qt/device_authorization_panel.hpp"
#include "bpr/qt/diff_workbench.hpp"
#include "bpr/qt/drawer_parts.hpp"
#include "bpr/qt/epoch_comparison_control.hpp"
#include "bpr/qt/finding_queue_view.hpp"
#include "bpr/qt/github_conversation_model.hpp"
#include "bpr/qt/home_list.hpp"
#include "bpr/qt/keyboard_shortcuts_window.hpp"
#include "bpr/qt/local_draft_parts.hpp"
#include "bpr/qt/overview_status_drawer.hpp"
#include "bpr/qt/pending_veil.hpp"
#include "bpr/qt/progress_mark.hpp"
#include "bpr/qt/resize_handle_cursor.hpp"
#include "bpr/qt/settings_window.hpp"
#include "bpr/qt/view_picker.hpp"
#include "bpr/qt/workbench_window.hpp"
#include "conversation_glyphs.hpp"
#include "workbench_window_support.hpp"

#include <QAbstractButton>
#include <QAbstractScrollArea>
#include <QAccessible>
#include <QAccessibleAnnouncementEvent>
#include <QAction>
#include <QAnyStringView>
#include <QApplication>
#include <QBoxLayout>
#include <QByteArrayView>
#include <QChar>
#include <QColor>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFlags>
#include <QFontMetrics>
#include <QFrame>
#include <QIcon>
#include <QKeySequence>
#include <QLabel>
#include <QLatin1Char>
#include <QLayout>
#include <QLayoutItem>
#include <QList>
#include <QListSpecialMethods>
#include <QListSpecialMethodsBase>
#include <QMainWindow>
#include <QMenu>
#include <QMenuBar>
#include <QMetaObject>
#include <QObject>
#include <QPaintEvent>
#include <QPainter>
#include <QPalette>
#include <QPlainTextEdit>
#include <QPointer>
#include <QPushButton>
#include <QRect>
#include <QScrollArea>
#include <QSignalBlocker>
#include <QSplitter>
#include <QSplitterHandle>
#include <QStackedWidget>
#include <QString>
#include <QStyle>
#include <QTimer>
#include <QToolBar>
#include <QToolButton>
#include <QVBoxLayout>
#include <QVariant>
#include <QWidget>

#include <algorithm>
#include <array>
#include <cstddef>
#include <functional>
#include <initializer_list>
#include <iterator>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <variant>
#include <vector>

namespace bpr::qt {
	namespace {
		/// \brief [[BPR-1331]]. The mark the private progress button shows: the
		/// core's decision for the selected file's receipt, or none while no
		/// file's progress is known.
		[[nodiscard]] auto shown_progress_mark(const std::optional<application::file_receipt_action_projection>& aReceipt,
											   const bool                                                        aLedgerUnavailable) -> std::optional<core::file_progress_mark>
		{
			if (aLedgerUnavailable || !aReceipt.has_value()) {
				return std::nullopt;
			}
			return core::progress_mark(aReceipt->Receipt);
		}

		/// \brief The width the conversations drawer opens at, in logical pixels.
		///
		/// \details Stated here because the alternative is what the drawer had
		/// before: whichever row was widest set the column's size hint, the
		/// splitter handed the drawer exactly that, and then the vertical scroll
		/// bar took 18 px back out of it. So the widest row was always the row
		/// that lost its last control, at whatever width the drawer opened -
		/// 540 px while the defect rows were horizontal, 366 px once BPR-0520
		/// stacked them and the agent launcher's run controls became the widest
		/// row instead. A number nobody chose, that moved whenever a label did,
		/// and that was wrong by the scroll bar's width every time.
		///
		/// Measured at 100 % with every row of the drawer stacked (BPR-0506,
		/// BPR-0520, BPR-0527): the column asks for 357 px to draw every control
		/// at its natural width, needs 251 px for its widest single control -
		/// *Classify selected conversation as defect* - below which it starts
		/// losing controls again, and the vertical scroll bar takes 18 px that
		/// the column never gets. 357 plus 18 is this. A style or system font
		/// whose metrics run wider than this machine's - the headless Linux gate
		/// uses a different style from macOS - squeezes the column toward the
		/// 251 it needs rather than clipping it, which is why the number that is
		/// stated is the one the column asks for and not the one it needs.
		///
		/// It is the width the product opens at, not a floor on the drawer.
		/// [[BPR-0728]]: the drawer's content stops at
		/// `minimum_presented_drawer_width` like the other drawers, so a
		/// reviewer can drag it narrower and the host persists what they chose.
		/// What holds at those narrower widths is that every row is a column, so
		/// a row cannot put its last control out of reach.
		constexpr int conversation_drawer_default_width = 375;

		/// \brief Narrowest width a drawer is ever presented at when expanded.
		///
		/// \details [[BPR-0662]]. The host's floor is 64 pixels, the least it
		/// will retain; a persisted width beneath this one was not chosen by a
		/// reviewer but written by a squeeze (a hidden splitter laid out at
		/// its default size wrote 64 for every drawer), so the window grants
		/// the drawer's design width instead and the next drag persists a
		/// real one.
		constexpr std::uint32_t minimum_presented_drawer_width = 160U;

		[[nodiscard]] auto receipt_failure_text(
			const application::receipt_failure_publication& aFailure) -> QString
		{
			if (aFailure.Store.has_value()) {
				switch (*aFailure.Store) {
				case application::ledger_store_failure::unavailable:
					return QStringLiteral("Private review progress is unavailable.");
				case application::ledger_store_failure::conflict:
					return QStringLiteral("Private review progress changed elsewhere.");
				case application::ledger_store_failure::integrity_failure:
					return QStringLiteral("Private review progress failed its integrity check.");
				case application::ledger_store_failure::quota_exceeded:
					return QStringLiteral("Private review progress reached its storage limit.");
				case application::ledger_store_failure::cancelled:
					return QStringLiteral("The private progress change was cancelled.");
				case application::ledger_store_failure::invalid_record:
					return QStringLiteral("The private progress change was invalid.");
				}
			}
			switch (aFailure.Rejection) {
			case core::file_receipt_rejection::none:
				break;
			case core::file_receipt_rejection::unknown_file:
				return QStringLiteral("The selected file is no longer current.");
			case core::file_receipt_rejection::material_mismatch:
				return QStringLiteral("The selected file material changed.");
			case core::file_receipt_rejection::excluded_file_cannot_be_accepted:
				return QStringLiteral("Include this file before accepting it.");
			case core::file_receipt_rejection::accepted_file_cannot_be_excluded:
				return QStringLiteral("Revoke acceptance before excluding this file.");
			}
			return QStringLiteral("Private review progress could not be updated.");
		}

		void swap_settings_pages(settings_window& aFirst, settings_window& aSecond)
		{
			auto*      first      = aFirst.pages();
			auto*      second     = aSecond.pages();
			const auto firstPage  = first->currentIndex();
			const auto secondPage = second->currentIndex();
			for (int index = 0; index < static_cast<int>(settings_page_count); ++index) {
				auto* firstPageWidget  = first->widget(index);
				auto* secondPageWidget = second->widget(index);
				first->removeWidget(firstPageWidget);
				second->removeWidget(secondPageWidget);
				first->insertWidget(index, secondPageWidget);
				second->insertWidget(index, firstPageWidget);
			}
			first->setCurrentIndex(firstPage);
			second->setCurrentIndex(secondPage);
		}
	}

	void workbench_window::set_profile_management_dispatch(
		application::profile_management_dispatch aDispatch,
		std::function<void()> aManage, std::function<void()> aQuit)
	{
		ProfileManagementDispatch = std::move(aDispatch);
		ManageProfiles            = std::move(aManage);
		QuitProfiles              = std::move(aQuit);
		ManageProfilesAction->setEnabled(static_cast<bool>(ManageProfiles));
		QuitProfilesAction->setEnabled(static_cast<bool>(QuitProfiles));
	}

	void workbench_window::dispatch_profile_management(application::profile_management_intent aIntent)
	{
		if (ProfileManagementDispatch) {
			ProfileManagementDispatch(std::move(aIntent));
		}
	}

	void workbench_window::present_profiles_settings()
	{
		open_settings(settings_page::profiles);
		if (auto* const shown = settings(); shown != nullptr && shown->current_page() == settings_page::profiles) {
			ProfilesSettings->focus_profiles();
		}
	}

	void workbench_window::adopt_profile_management(
		const application::profile_management_projection& aProjection,
		const core::bpr_profile_id                        aCurrentProfile,
		const std::map<core::bpr_profile_id, int>&        aWindowCounts)
	{
		ProfilesSettings->set_current_profile(aCurrentProfile);
		ProfilesSettings->set_window_counts(aWindowCounts);
		ProfilesSettings->adopt(aProjection);
		// [[BPR-0777]]. Adopted before the bounded-list guard: a refused projection is
		// exactly when this window has to say so.
		ProfileFailure = aProjection.Failure
			? std::optional{ aProjection.Failure->Reason }
			: std::nullopt;
		ProfileStatusAction->setText(ProfileFailure
										 ? profile_management_failure_text(*ProfileFailure)
										 : QString{ });
		ProfileStatusAction->setVisible(ProfileFailure.has_value());
		ProfileStatusSeparator->setVisible(ProfileFailure.has_value());
		update_status_text();
		// [[BPR-1864]]. With more than one profile, a pull request's title
		// names the profile too.
		ProfileCount = aProjection.Profiles.size();
		update_window_title();
		if (aProjection.Profiles.size() > core::maximum_bpr_profiles) {
			return;
		}
		CurrentBprProfile = aCurrentProfile;
		NewBprWindowAction->setEnabled(aProjection.Ready && !aProjection.Closing
									   && std::ranges::any_of(aProjection.Profiles, [aCurrentProfile](const auto& aProfile) {
											  return aProfile.Profile == aCurrentProfile && aProfile.Runtime == application::profile_management_runtime::open;
										  }));
		update_home_review_actions();
		for (auto iterator = ProfileActions.begin(); iterator != ProfileActions.end();) {
			if (std::ranges::none_of(aProjection.Profiles, [iterator](const auto& aProfile) { return aProfile.Profile == iterator->first; })) {
				delete iterator->second;
				iterator = ProfileActions.erase(iterator);
			} else {
				++iterator;
			}
		}
		auto* before = ManageProfilesAction;
		for (auto iterator = aProjection.Profiles.rbegin(); iterator != aProjection.Profiles.rend(); ++iterator) {
			const auto& profile    = *iterator;
			auto [entry, inserted] = ProfileActions.try_emplace(profile.Profile, nullptr);
			if (inserted) {
				entry->second = new QAction{ ProfilesMenu };
				entry->second->setCheckable(true);
				entry->second->setData(QVariant::fromValue<qulonglong>(profile.Profile.value()));
				entry->second->setObjectName(QStringLiteral("openBprProfile_%1").arg(profile.Profile.value()));
				connect(entry->second, &QAction::triggered, this, [this, profileId = profile.Profile] {
					ProfileActions.at(profileId)->setChecked(profileId == CurrentBprProfile);
					if (ProfileManagementDispatch) {
						ProfileManagementDispatch(application::open_bpr_profile_intent{ profileId });
					}
				});
			}
			auto* action = entry->second;
			auto  label  = QString::fromStdString(profile.Label);
			label.replace(QStringLiteral("&"), QStringLiteral("&&"));
			action->setText(label);
			action->setChecked(profile.Profile == aCurrentProfile);
			action->setEnabled(aProjection.Ready && !aProjection.Closing
							   && profile.Runtime != application::profile_management_runtime::closing);
			const auto actions = ProfilesMenu->actions();
			if (actions.indexOf(action) + 1 != actions.indexOf(before) || !actions.contains(action)) {
				ProfilesMenu->insertAction(before, action);
			}
			before = action;
		}
	}

	auto workbench_window::profiles_menu() const noexcept -> QMenu*
	{
		return ProfilesMenu;
	}

	void workbench_window::set_diagnostic_exporter(std::function<void(core::diagnostic_export_policy)> aExporter)
	{
		DiagnosticExporter = std::move(aExporter);
	}

	void workbench_window::set_insights_presenter(std::function<void()> aPresenter) { InsightsPresenter = std::move(aPresenter); }

	void workbench_window::set_settings_presenter(std::function<void(std::optional<settings_page>)> aPresenter)
	{
		SettingsPresenter = std::move(aPresenter);
	}

	void workbench_window::mount_settings(settings_window& aSettings)
	{
		if (&aSettings == SettingsWindow || MountedSettings == &aSettings) {
			return;
		}
		unmount_settings();
		SettingsWindow->hide();
		swap_settings_pages(*SettingsWindow, aSettings);
		MountedSettings = &aSettings;
		aSettings.setPalette(palette());
		aSettings.set_close_handler([panel = QPointer<appearance_settings_panel>{ AppearanceSettings }] {
			if (panel) {
				panel->cancel_preview();
			}
		});
	}

	void workbench_window::unmount_settings()
	{
		if (!MountedSettings) {
			return;
		}
		auto* shell     = MountedSettings.data();
		MountedSettings = nullptr;
		shell->set_close_handler({ });
		swap_settings_pages(*SettingsWindow, *shell);
		AppearanceSettings->cancel_preview();
	}

	void workbench_window::connect_github_profile(const core::host_profile_id aProfile)
	{
		select_github_profile(aProfile);
		GithubConnectAction->trigger();
	}

	/// RFC-BPR-0032 amendment r1 (owner, 2026-11-12). Every way in signs in
	/// through Home's one account setup: Home's first run, Settings' Add
	/// account and a card's Sign in, Use another account, and a pasted link
	/// that needs an account. Settings gives way to Home, where the setup is.
	void workbench_window::begin_account_setup(const std::optional<core::account_setup_server> aServer, std::string aHostname, const std::optional<core::account_setup_way> aWay)
	{
		if (!AccountSetupDispatch || AccountSetup == nullptr) {
			return;
		}
		if (SessionPanel != nullptr && SessionPanel->status() == core::github_status::establishing_session) {
			return;
		}
		const auto& state = AccountSetup->projection().State;
		if (aServer == core::account_setup_server::github_com) {
			aHostname = "github.com";
		}
		// What the setup is already doing is not begun again: a pasted link's
		// sign-in asks for the setup and then begins its own device flow, which
		// a second begin would cancel.
		const auto sameServer = aServer.has_value() && state.Server == aServer && (aServer == core::account_setup_server::github_com || state.Hostname == aHostname);
		using core::account_setup_phase;
		const auto running = state.Phase == account_setup_phase::preparing_server || state.Phase == account_setup_phase::requesting_code
			|| state.Phase == account_setup_phase::awaiting_browser || state.Phase == account_setup_phase::inspecting_cli
			|| state.Phase == account_setup_phase::choosing_account || state.Phase == account_setup_phase::entering_token
			|| state.Phase == account_setup_phase::connecting;
		const auto settled = sameServer && ((running && (!aWay || state.Way == aWay)) || (state.Phase == core::account_setup_phase::choosing_way && !aWay));
		settings()->hide();
		if (!showing_home()) {
			choose_home(true);
		}
		if (settled) {
			return;
		}
		auto event     = core::begin_account_setup{ };
		event.Server   = aServer;
		event.Hostname = std::move(aHostname);
		event.Way      = aWay;
		AccountSetupDispatch(std::move(event));
	}

	void workbench_window::open_sign_in(std::string aHostname, const bool aCliOnly)
	{
		if (aHostname.empty()) {
			begin_account_setup(std::nullopt, { }, aCliOnly ? std::optional{ core::account_setup_way::github_cli } : std::nullopt);
			return;
		}
		const auto server = aHostname == "github.com" ? core::account_setup_server::github_com : core::account_setup_server::enterprise;
		begin_account_setup(server, std::move(aHostname), aCliOnly ? std::optional{ core::account_setup_way::github_cli } : std::nullopt);
	}

	void workbench_window::open_settings(const std::optional<settings_page> aPage)
	{
		if (SettingsPresenter) {
			SettingsPresenter(aPage);
		} else if (SettingsWindow != nullptr && aPage) {
			SettingsWindow->present(*aPage);
		} else if (SettingsWindow != nullptr) {
			SettingsWindow->present_last_shown();
		}
	}

	auto workbench_window::settings() const noexcept -> settings_window*
	{
		return MountedSettings ? MountedSettings.data() : SettingsWindow;
	}

	auto workbench_window::keyboard_shortcuts_action() const noexcept -> QAction* { return KeyboardShortcutsAction; }

	void workbench_window::show_keyboard_shortcuts()
	{
		// Created on first use and kept: it reads a static table, and a
		// second press raises the same window rather than opening another.
		if (KeyboardShortcuts == nullptr) {
			KeyboardShortcuts = new keyboard_shortcuts_window{ this };
		}
		KeyboardShortcuts->show();
		KeyboardShortcuts->raise();
		KeyboardShortcuts->activateWindow();
	}

	auto workbench_window::keyboard_shortcuts() const noexcept -> keyboard_shortcuts_window* { return KeyboardShortcuts; }

	auto workbench_window::settings_action() const noexcept -> QAction*
	{
		return SettingsAction;
	}

	void workbench_window::dispatch_line_numbers_toggle()
	{
		// The widget never decides. Whatever Qt just did to the check mark is
		// undone by re-applying the projection, and the intent is what
		// eventually changes it.
		apply_line_numbers();
		if (!Dispatch) {
			return;
		}
		Dispatch(core::toggle_workbench_line_numbers_intent{ });
	}

	void workbench_window::apply_line_numbers()
	{
		const auto shown
			= LineNumberState.State == core::workbench_line_numbers::shown;
		LineNumbersAction->setChecked(shown);
		const auto projection
			= command(core::workbench_command_id::toggle_line_numbers);
		describe_action(
			LineNumbersAction,
			projection && projection->Enabled,
			shown
				? QStringLiteral(
					  "Hide the source line numbers and give the gutter's width "
					  "back to the code.")
				: QStringLiteral("Number each pane's own source lines."),
			drawer_reason_text(projection
								   ? projection->DisabledReason
								   : core::workbench_reason_code::no_active_workbench));
		if (ComparisonSurface != nullptr) {
			ComparisonSurface->set_line_numbers_visible(shown);
		}
	}

	void workbench_window::dispatch_one_pane_toggle()
	{
		if (LocalDraftShown) {
			OnePaneState.State = OnePaneState.State == core::workbench_one_pane::enabled ? core::workbench_one_pane::disabled : core::workbench_one_pane::enabled;
			apply_one_pane();
			return;
		}
		apply_one_pane();
		if (Dispatch) {
			Dispatch(core::toggle_workbench_one_pane_intent{ });
		}
	}

	void workbench_window::apply_one_pane()
	{
		const auto enabled = OnePaneState.State == core::workbench_one_pane::enabled;
		OnePaneAction->setChecked(enabled);
		const auto projection = command(core::workbench_command_id::toggle_one_pane);
		const auto offered    = projection && projection->Enabled;
		// [[BPR-1815]]. The tooltip's first line is what a press does and its
		// key, as the file and change arrows' are; the second says what that
		// layout is, or why the toggle is unavailable.
		const auto purpose = enabled
			? QStringLiteral("Show the comparison in two source panes.")
			: QStringLiteral("Show both sides in one document.");
		describe_navigation_action(
			OnePaneAction,
			enabled ? QStringLiteral("Two panes") : QStringLiteral("One pane"),
			offered,
			purpose,
			offered ? purpose
					: drawer_reason_text(projection
											 ? projection->DisabledReason
											 : core::workbench_reason_code::no_active_workbench),
			presented_key(OnePaneAction));
		// The glyph says the layout showing, as Hide drawers' says the drawers.
		if (OnePaneAction->icon().isNull() || OnePaneAction->property("bprOnePane").toBool() != enabled) {
			OnePaneAction->setProperty("bprOnePane", enabled);
			OnePaneAction->setIcon(strip_icon(enabled ? strip_glyph::one_pane : strip_glyph::two_panes, palette()));
		}
		if (ReviewViewPicker != nullptr) {
			// Author state's Edit stays picked until another view is.
			if (!(LocalDraftShown && ReviewViewPicker->view() == review_view::edit)) {
				ReviewViewPicker->set_view(enabled ? review_view::one_pane : review_view::two_panes);
			}
			const auto key    = presented_key(OnePaneAction);
			const auto reason = offered ? QString{ }
										: drawer_reason_text(projection ? projection->DisabledReason : core::workbench_reason_code::no_active_workbench);
			const auto named  = [&key](const QString& aName) { return key.isEmpty() ? aName : QStringLiteral("%1 (%2)").arg(aName, key); };
			for (const auto& [view, name, said] : { std::tuple{ review_view::two_panes, QStringLiteral("Two panes"), QStringLiteral("Show the comparison in two source panes.") },
													std::tuple{ review_view::one_pane, QStringLiteral("One pane"), QStringLiteral("Show both sides in one document.") } }) {
				auto* const segment = ReviewViewPicker->segment(view);
				segment->setEnabled(offered);
				segment->setToolTip(QStringLiteral("%1\n%2").arg(named(name), offered ? said : reason));
				segment->setAccessibleDescription(segment->toolTip());
			}
		}
		if (ComparisonSurface != nullptr) {
			ComparisonSurface->set_one_pane_enabled(enabled);
		}
	}

	void workbench_window::dispatch_drawers_toggle()
	{
		// The action flips its own check when triggered; the core decides,
		// so what it last decided is shown again and only the gesture leaves.
		apply_drawers_toggle();
		if (!ToggleDrawersAction->isEnabled()) {
			return;
		}
		// [[BPR-2645]]. A local draft's drawers are the window's own and
		// nothing of them reaches the core, so its Hide Drawers was never
		// offered: Command-B did nothing in a draft in any mode. The core
		// still decides: its own transition runs on the draft's drawers and
		// what it hid, and the window keeps what it decided.
		if (LocalDraftShown) {
			auto       drawers = local_drawers_state();
			const auto output  = core::transition(drawers, core::toggle_workbench_drawers_intent{ });
			if (output.Reason == core::workbench_reason_code::none) {
				auto* const held           = drawer_holding_focus();
				DrawerStates.Files         = drawers.FilesDrawer;
				DrawerStates.Conversations = drawers.ConversationsDrawer;
				LocalHiddenDrawers         = drawers.HiddenDrawers;
				apply_drawer_layout();
				keep_focus_out_of_hidden_drawers(held);
				update_action_state();
			}
			return;
		}
		if (Dispatch) {
			Dispatch(core::toggle_workbench_drawers_intent{ });
		}
	}

	auto workbench_window::local_drawers_state() const -> core::workbench_interaction_state
	{
		// A draft has Files and Comments; Repositories stay closed in it.
		auto state                = core::workbench_interaction_state{ };
		state.Modality            = core::workbench_modality::review;
		state.ReviewEntered       = true;
		state.FilesDrawer         = DrawerStates.Files;
		state.ConversationsDrawer = DrawerStates.Conversations;
		state.RepositoriesDrawer  = core::workbench_drawer_state::collapsed;
		state.HiddenDrawers       = LocalHiddenDrawers;
		return state;
	}

	void workbench_window::apply_drawers_toggle()
	{
		update_header_source_action();
		update_source_find_actions();
		if (ToggleDrawersAction == nullptr) {
			return;
		}
		const auto projection = command(core::workbench_command_id::toggle_drawers);
		// A new window's core is in Review before it has published a command,
		// and the drawers are the reviewer's then too ([[BPR-0675]]). Home has
		// no review, so nothing there to give the room to.
		const auto  offered   = !StripHome && (projection ? projection->Enabled : true);
		auto* const focused   = QApplication::focusWidget();
		const auto  composing = focused != nullptr && editable_multi_line(focused) && isAncestorOf(focused);
		const auto  enabled   = offered && !composing;
		const auto  open      = [](const core::workbench_drawer_state aState) {
			return aState == core::workbench_drawer_state::expanded;
		};
		const auto hidden = offered && !open(DrawerStates.Files) && !open(DrawerStates.Conversations)
			&& !open(DrawerStates.Repositories);
		ToggleDrawersAction->setChecked(hidden);
		// The tooltip names what Show brings back, left to right.
		const auto restore = LocalDraftShown ? core::project_workbench_drawer_restore(local_drawers_state()) : DrawerRestore;
		auto       names   = QStringList{ };
		if (open(restore.Drawers.Repositories)) {
			names.push_back(QStringLiteral("Repositories"));
		}
		if (open(restore.Drawers.Files)) {
			names.push_back(QStringLiteral("Files"));
		}
		if (open(restore.Drawers.Conversations)) {
			names.push_back(QStringLiteral("Comments"));
		}
		const auto last   = names.isEmpty() ? QStringLiteral("the drawers") : names.takeLast();
		const auto listed = names.isEmpty() ? last : QStringLiteral("%1 and %2").arg(names.join(QStringLiteral(", ")), last);
		const auto key    = ToggleDrawersAction->shortcut().toString(QKeySequence::NativeText);
		auto       name   = hidden ? QStringLiteral("Show %1").arg(listed) : QStringLiteral("Hide drawers");
		auto       reason = QStringLiteral("Open a pull request to hide and show its drawers.");
		if (offered && composing) {
			reason = QStringLiteral("The text you are writing keeps %1. Click the code first.").arg(key);
		} else if (projection && projection->DisabledReason == core::workbench_reason_code::overview_keeps_drawers_collapsed) {
			reason = QStringLiteral("Overview keeps every drawer closed");
		} else if (projection && projection->DisabledReason == core::workbench_reason_code::discuss_shows_the_conversation) {
			reason = QStringLiteral("In Discuss the thread is the page");
		}
		describe_action(ToggleDrawersAction, enabled, QStringLiteral("%1 (%2)").arg(name, key), reason);
		if (auto* const button = PrimaryToolbar != nullptr ? qobject_cast<QToolButton*>(PrimaryToolbar->widgetForAction(ToggleDrawersAction)) : nullptr;
			button != nullptr) {
			button->setAccessibleName(offered ? name : QStringLiteral("Hide drawers"));
			button->setAccessibleDescription(ToggleDrawersAction->toolTip());
		}
		// The glyph says the state: filled columns while the drawers show.
		if (ToggleDrawersAction->icon().isNull() || ToggleDrawersAction->property("bprDrawersHidden").toBool() != hidden) {
			ToggleDrawersAction->setProperty("bprDrawersHidden", hidden);
			ToggleDrawersAction->setIcon(strip_icon(hidden ? strip_glyph::drawers_hidden : strip_glyph::drawers_shown, palette()));
		}
	}

	auto workbench_window::drawer_holding_focus() const -> QWidget*
	{
		auto* const focused = QApplication::focusWidget();
		if (focused == nullptr) {
			return nullptr;
		}
		for (const auto& entry : Drawers) {
			if (entry.Panel != nullptr && entry.Panel->isAncestorOf(focused)) {
				return entry.Panel;
			}
		}
		return nullptr;
	}

	void workbench_window::keep_focus_out_of_hidden_drawers(QWidget* const aHeld)
	{
		// [[BPR-1295]]. Hiding the drawer that held focus would otherwise hand
		// it to whatever Qt finds next; the code is where the room went.
		if (aHeld == nullptr || aHeld->isVisible() || ComparisonSurface == nullptr) {
			return;
		}
		// [[BPR-2645]]. With a report's page in front the code is hidden, so
		// the page takes the keyboard: its scrolling list, where it reads.
		for (auto* const page : { static_cast<QWidget*>(ReportView), AuthorFeedbackPage }) {
			if (page == nullptr || !page->isVisible()) {
				continue;
			}
			const auto lists = page->findChildren<QAbstractScrollArea*>();
			const auto found = std::ranges::find_if(lists, [](const QAbstractScrollArea* aList) { return aList->isVisible() && aList->focusPolicy() != Qt::NoFocus; });
			(found != lists.end() ? static_cast<QWidget*>(*found) : page)->setFocus(Qt::OtherFocusReason);
			return;
		}
		for (auto* const pane : { static_cast<QWidget*>(ComparisonSurface->right_pane()), static_cast<QWidget*>(ComparisonSurface->left_pane()) }) {
			if (pane != nullptr && pane->isVisible()) {
				pane->setFocus(Qt::OtherFocusReason);
				return;
			}
		}
		ComparisonSurface->setFocus(Qt::OtherFocusReason);
	}

	void workbench_window::dispatch_updates_line_toggle()
	{
		// Whatever Qt just did to the check mark or the arrow is undone by
		// showing the fold the core holds; the intent is what changes it.
		apply_updates_line();
		if (Dispatch) {
			Dispatch(core::toggle_workbench_updates_line_intent{ });
		}
	}

	void workbench_window::apply_updates_line()
	{
		const auto open    = updates_line_open();
		auto*      line    = EpochSelectors != nullptr ? EpochSelectors->line() : nullptr;
		const auto marked  = line != nullptr && line->history_marked();
		const auto history = line != nullptr ? line->statement() : QString{ };
		const auto purpose = open
			? QStringLiteral("Fold the Updates line; the review bar still names the comparison and its dates.")
			: QStringLiteral("Open the Updates line: the pull request's updates, with the compared two marked.");
		if (UpdatesLineAction != nullptr) {
			UpdatesLineAction->setChecked(open);
			UpdatesLineAction->setToolTip(purpose);
			UpdatesLineAction->setStatusTip(purpose);
		}
		if (UpdatesDisclosure != nullptr) {
			UpdatesDisclosure->set_open(open);
			UpdatesDisclosure->set_history_marked(marked);
			// The line's statement travels with the disclosure, so a folded
			// line still says whether its history is complete.
			const auto tip = history.isEmpty() ? purpose : QStringLiteral("%1\n%2").arg(purpose, history);
			if (UpdatesDisclosure->toolTip() != tip) {
				UpdatesDisclosure->setToolTip(tip);
				UpdatesDisclosure->setStatusTip(purpose);
			}
			UpdatesDisclosure->setAccessibleName(marked ? QStringLiteral("Updates, history incomplete") : QStringLiteral("Updates"));
		}
		if (EpochSelectors != nullptr && line != nullptr) {
			// Folded, the timeline leaves no row; the control stays only for
			// the review details it also holds.
			EpochSelectors->set_readiness(EpochSelectors->readiness_text(), open);
			const auto shown = open || EpochSelectors->details_visible();
			if (EpochSelectors->isHidden() == shown) {
				EpochSelectors->setVisible(shown);
			}
		}
	}

	void workbench_window::dispatch_drawer_toggle(const std::size_t aIndex)
	{
		// A checkable action flips itself the moment it is triggered. The core owns
		// drawer state, so the last decided state is re-asserted immediately and
		// only the gesture leaves; the window never shows a state it decided.
		update_action_state();
		// A local draft's drawers open and close here; nothing reaches the core.
		if (LocalDraftShown && aIndex < 2U) {
			auto& state = aIndex == 0U ? DrawerStates.Files : DrawerStates.Conversations;
			state       = state == core::workbench_drawer_state::expanded ? core::workbench_drawer_state::collapsed : core::workbench_drawer_state::expanded;
			// As in the core: a drawer opened or closed by hand drops what
			// Hide Drawers hid ([[BPR-2645]]).
			LocalHiddenDrawers.reset();
			apply_drawer_layout();
			update_action_state();
			return;
		}
		if (!Dispatch) {
			return;
		}
		const auto drawer = [aIndex] {
			switch (aIndex) {
			case 0U:
				return core::workbench_drawer::files;
			case 1U:
				return core::workbench_drawer::conversations;
			default:
				return core::workbench_drawer::repositories;
			}
		}();
		Dispatch(core::toggle_workbench_drawer_intent{ .Drawer = drawer });
	}

	void workbench_window::dispatch_receipt(const std::size_t aIndex)
	{
		update_receipt_actions();
		if (!ReceiptDispatch || !Receipt.has_value()
			|| aIndex >= Receipt->Actions.size()
			|| !Receipt->Actions[aIndex].Enabled) {
			return;
		}
		++Statistics.ReceiptGestures;
		ReceiptDispatch(Receipt->Actions[aIndex].Command);
	}

	void workbench_window::observe_drawer_width(
		const core::workbench_drawer aDrawer,
		const std::uint32_t          aWidth)
	{
		// Geometry this window just applied is not a user resize. Reporting it
		// would let a width the window could merely grant overwrite the width the
		// host persisted.
		if (ApplyingLayout || !LayoutWidths) {
			return;
		}
		// An expanded chat's width is the room the window gives it, never a
		// width for the drawer: Restore puts the drawer back as it was.
		if (aDrawer == core::workbench_drawer::conversations && drawer_chat_expanded()) {
			return;
		}
		auto& retained = [this, aDrawer]() -> std::uint32_t& {
			switch (aDrawer) {
			case core::workbench_drawer::files:
				return LayoutWidths->FilesWidth;
			case core::workbench_drawer::conversations:
				return LayoutWidths->ConversationsWidth;
			case core::workbench_drawer::repositories:
				return LayoutWidths->RepositoriesWidth;
			}
			return LayoutWidths->FilesWidth;
		}();
		if (retained == aWidth) {
			return;
		}
		// The host owns and clamps the durable width. This local echo only keeps
		// one observed width from being reported twice before it is published back.
		retained = aWidth;
		if (WidthDispatch) {
			WidthDispatch(aDrawer, aWidth);
		}
	}

	void workbench_window::apply_drawer_layout()
	{
		ApplyingLayout = true;
		// [[BPR-0721]]. Whether a drawer shows its own controls is the
		// published preference's, applied before the state so a collapsed
		// drawer is presented the way the preference says.
		const auto controls = Behaviour.DrawerControls == application::review_drawer_controls::shown;
		auto       reshown  = false;
		for (auto& entry : Drawers) {
			reshown = reshown || (controls && !entry.Panel->controls_shown());
			entry.Panel->set_controls_shown(controls);
		}
		if (reshown) {
			// A panel that left the splitter comes back with the splitter's
			// record of the room it last had, which the rail cannot fill;
			// the sizes are set again so the centre takes the difference,
			// with the design's widths when the host has published none.
			CentralSplitter->refresh();
			if (!LayoutWidths) {
				CentralSplitter->setSizes(central_sizes());
			}
		}
		Drawers[0].Panel->adopt(presented_files_state());
		Drawers[1].Panel->adopt(DrawerStates.Conversations);
		Drawers[2].Panel->adopt(presented_repositories_state());
		// These full-content pages borrow the center width without changing the
		// retained drawer choices. Returning restores the same code arrangement.
		// The owner, rejecting the local draft's Overview on 2026-11-13: "the
		// other mode's drawers aren't being closed when going to overview." A
		// pull request's Overview has the core close them; a local draft's
		// Overview, which the core does not see, leaves them as Discuss does.
		const auto fullPage = CompositionPage != nullptr || local_overview()
			|| (Modality != nullptr
				&& Modality->current() == review_modality::discuss);
		for (auto& entry : Drawers) {
			entry.Panel->setVisible(
				!fullPage
				&& (controls
					|| entry.Panel->state()
						== core::workbench_drawer_state::expanded));
		}
		ApplyingLayout = false;
		apply_drawer_widths();
		update_dif_presentation();
		// [[BPR-1212]]. A new comment that asked for the drawer opens in it.
		if (PendingDraft.has_value()) {
			QTimer::singleShot(0, this, [this] { resume_pending_draft(); });
		}
	}

	void workbench_window::apply_drawer_widths()
	{
		if (!LayoutWidths || ApplyingLayout) {
			return;
		}
		ApplyingLayout = true;
		// A layout from before the repositories drawer carries no width
		// for it. The design's 300 is what the window grants, echoed here
		// so the grant is not reported back as a resize.
		if (LayoutWidths->RepositoriesWidth == 0U) {
			LayoutWidths->RepositoriesWidth = 300U;
		}
		// RFC-BPR-0133. One range for the drawer, whatever it holds: no chat
		// widens it by opening. A chat a person expands takes all the room up
		// to the drawers on the left.
		Drawers[1].Panel->set_expanded_width_bounds(conversation_drawer_minimum_width, drawer_chat_expanded() ? QWIDGETSIZE_MAX : conversation_drawer_maximum_width);
		CentralSplitter->setSizes(central_sizes());
		ApplyingLayout = false;
	}

	void workbench_window::observe_handle_drag()
	{
		// [[BPR-0662]]. The handle moved under the reviewer's hold: each
		// expanded drawer's width is now theirs, and the host persists it.
		if (ApplyingLayout || !LayoutWidths) {
			return;
		}
		const auto sizes = CentralSplitter->sizes();
		if (sizes.size() != 4) {
			return;
		}
		const auto report = [this, &sizes](const int aIndex, const core::workbench_drawer aDrawer,
										   const core::workbench_drawer_state aState) {
			if (aState == core::workbench_drawer_state::expanded && sizes[aIndex] > 0) {
				observe_drawer_width(aDrawer, static_cast<std::uint32_t>(sizes[aIndex]));
			}
		};
		report(0, core::workbench_drawer::repositories, presented_repositories_state());
		report(1, core::workbench_drawer::files, presented_files_state());
		report(3, core::workbench_drawer::conversations, DrawerStates.Conversations);
		update_dif_presentation();
	}

	workbench_central_splitter::workbench_central_splitter(QWidget* const aParent)
		: QSplitter{ Qt::Horizontal, aParent }
	{
	}

	void workbench_central_splitter::move_handle(const int aIndex, const int aPosition)
	{
		moveSplitter(aPosition, aIndex);
	}

	auto workbench_central_splitter::createHandle() -> QSplitterHandle*
	{
		return new workbench_splitter_handle{ orientation(), this };
	}

	workbench_splitter_handle::workbench_splitter_handle(
		const Qt::Orientation aOrientation,
		QSplitter* const      aParent)
		: QSplitterHandle{ aOrientation, aParent }
	{
		// [[BPR-1330]]. The same cursor hold as the Overview summary seam.
		hold_resize_cursor(*this);
	}

	auto workbench_splitter_handle::rule_edge() const -> int
	{
		// Keep aimable space on both sides of the one-pixel rule. For an even
		// style width, choose the left middle column; odd widths are symmetric.
		return (width() - 1) / 2;
	}

	void workbench_splitter_handle::paintEvent(QPaintEvent* const aEvent)
	{
		QSplitterHandle::paintEvent(aEvent);
		auto painter = QPainter{ this };
		painter.fillRect(rect(), palette().color(QPalette::Active, QPalette::Window));
		// One constant weight, as the accepted asset draws it: the owner's
		// answer in the v009 attended session. See the class doc comment.
		painter.setPen(palette().color(QPalette::Active, QPalette::Mid));
		const auto edge = rule_edge();
		painter.drawLine(edge, 0, edge, height());
	}

	auto workbench_window::presented_files_state() const
		-> core::workbench_drawer_state
	{
		// The core decides the drawer while it offers the drawer command. When
		// it offers none -- no workbench is active -- the files drawer holds
		// the sign-in, the host chrome and the queue that would make one, so it
		// presents expanded: a rail the reviewer could not reopen would shut
		// the way in. The core's state is untouched and returns with the
		// command.
		const auto toggle = command(core::workbench_command_id::toggle_files_drawer);
		if (!toggle || !toggle->Enabled) {
			return core::workbench_drawer_state::expanded;
		}
		return DrawerStates.Files;
	}

	auto workbench_window::local_overview() const -> bool
	{
		return LocalDraftShown && !showing_home() && Modality != nullptr && Modality->current() == review_modality::overview;
	}

	auto workbench_window::central_sizes() const -> QList<int>
	{
		if (CompositionPage != nullptr || local_overview()
			|| (Modality != nullptr
				&& Modality->current() == review_modality::discuss)) {
			return { 0, 0, CentralSplitter->width(), 0 };
		}
		const auto granted = [](const std::uint32_t aWidth, const std::uint32_t aDefault) {
			// An arithmetic guard on a host-owned value, not a second clamp: the
			// host already refuses to retain a width outside its own bound. A
			// width beneath the presented floor is a squeeze that was written
			// back, not a choice; the drawer opens at its design width.
			if (aWidth < minimum_presented_drawer_width) {
				return static_cast<int>(aDefault);
			}
			return static_cast<int>(
				std::min(aWidth, application::maximum_workbench_drawer_width));
		};
		const auto defaults = application::workbench_layout_settings{ };
		// Before the host publishes a layout the widths are the design's.
		const auto widths = LayoutWidths.value_or(application::workbench_layout_delta{ });
		// A collapsed drawer is its rail, so the rail's width is what it keeps;
		// [[BPR-0721]] with the drawer controls hidden it has left the
		// splitter, and neither it nor its handle takes any width.
		const auto collapsedWidth = Behaviour.DrawerControls == application::review_drawer_controls::shown
			? workbench_drawer_rail::width_pixels
			: 0;
		const auto files          = presented_files_state() == core::workbench_drawer_state::expanded
			? granted(widths.FilesWidth, defaults.FilesWidth)
			: collapsedWidth;
		// A saved width outside the drawer's range is held to it.
		const auto conversations
			= DrawerStates.Conversations != core::workbench_drawer_state::expanded ? collapsedWidth
																				   : std::clamp(granted(widths.ConversationsWidth, conversation_drawer_default_width), conversation_drawer_minimum_width, conversation_drawer_maximum_width);
		const auto repositories
			= presented_repositories_state() == core::workbench_drawer_state::expanded
			? granted(widths.RepositoriesWidth, defaults.RepositoriesWidth)
			: collapsedWidth;
		const auto handles = ((repositories > 0 ? 1 : 0) + (files > 0 ? 1 : 0) + (conversations > 0 ? 1 : 0))
			* CentralSplitter->handleWidth();
		// An expanded chat in the drawer covers the centre, which is hidden
		// and takes no handle: the drawer has all the room the drawers on the
		// left leave.
		// The drawers on the left keep the widths they had when it expanded
		// (a narrow window's squeeze among them), while they stay open.
		if (drawer_chat_expanded() && conversations > 0) {
			const auto kept = [this, collapsedWidth](const int aIndex, const int aGranted) {
				const auto had = ChatExpansionSizes.size() == 4 ? ChatExpansionSizes.at(aIndex) : 0;
				return aGranted > collapsedWidth && had > collapsedWidth ? had : aGranted;
			};
			const auto left = kept(0, repositories) + kept(1, files);
			return { kept(0, repositories), kept(1, files), 0, std::max(1, CentralSplitter->width() - left - handles + CentralSplitter->handleWidth()) };
		}
		const auto centre = std::max(
			1, CentralSplitter->width() - repositories - files - conversations - handles);
		return { repositories, files, centre, conversations };
	}

	void workbench_window::configure_tool_buttons()
	{
		for (const auto& entry : Navigation) {
			auto* const button = qobject_cast<QToolButton*>(
				ReviewBar->widgetForAction(entry.Action));
			if (button == nullptr) {
				continue;
			}
			button->setAccessibleName(entry.Accessible);
			button->setAccessibleDescription(entry.Purpose);
			button->setFocusPolicy(Qt::StrongFocus);
		}
		for (const auto& entry : Drawers) {
			auto* const button = qobject_cast<QToolButton*>(
				PrimaryToolbar->widgetForAction(entry.Toggle));
			if (button == nullptr) {
				continue;
			}
			button->setAccessibleName(entry.Accessible);
			button->setAccessibleDescription(entry.Collapse);
			button->setFocusPolicy(Qt::StrongFocus);
		}
		update_compose_mark();
		if (auto* const button = qobject_cast<QToolButton*>(
				PrimaryToolbar->widgetForAction(GithubRefreshAction));
			button != nullptr) {
			button->setAccessibleName(QStringLiteral("Refresh"));
			button->setAccessibleDescription(QStringLiteral(
				"Reload the open pull request from its host."));
			button->setFocusPolicy(Qt::StrongFocus);
		}
		if (auto* const button = qobject_cast<QToolButton*>(
				PrimaryToolbar->widgetForAction(HomeAction));
			button != nullptr) {
			button->setAccessibleName(QStringLiteral("Home"));
			button->setAccessibleDescription(HomeAction->toolTip());
			button->setFocusPolicy(Qt::StrongFocus);
		}
		if (auto* const button = qobject_cast<QToolButton*>(
				PrimaryToolbar->widgetForAction(SettingsAction));
			button != nullptr) {
			button->setAccessibleName(QStringLiteral("Settings"));
			button->setAccessibleDescription(QStringLiteral(
				"Open the Settings window."));
			button->setFocusPolicy(Qt::StrongFocus);
		}
		update_account_action();
		update_home_landing();
	}

	auto workbench_window::home_action_returns() const noexcept -> bool
	{
		return HomeActionReturns;
	}

	void workbench_window::present_home_action(const bool aHome)
	{
		if (HomeAction == nullptr) {
			return;
		}
		// The owner, 2026-11-11: "The Home button should turn into a return
		// button when you're on Home with a PR open." Over an open review the
		// button is that review's way back, as the Active review card's Back
		// to the review is, and names it. Its key stays Home's, which on Home
		// already returns. There it is a command rather than a place, so it is
		// not checkable: a checked Return would read as the place shown. A
		// setup destination that holds Home has no way back to offer.
		// [[BPR-2216]]. A pull request being opened offers the same way back
		// from the request on, once the core makes it the window's own.
		const auto loading     = !HasGithubPullRequest && IdentityText.isEmpty() && LoadingIdentity.has_value() && opening_presence().Active;
		const auto shownNumber = loading ? LoadingIdentity->Number : IdentityNumber;
		const auto shownOwner  = loading ? LoadingIdentity->Owner : IdentityOwner;
		const auto shownRepo   = loading ? LoadingIdentity->Repository : IdentityRepository;
		const auto shownTitle  = loading ? LoadingIdentity->Title : QString::fromStdString(OpenQueueTitle);
		const auto returns     = aHome && (HasGithubPullRequest || loading) && !SetupDestinationNeedsHome && !shownNumber.isEmpty();
		const auto key         = HomeAction->shortcut().toString(QKeySequence::NativeText);
		auto       name        = QStringLiteral("Home");
		auto       text        = QStringLiteral("&Home");
		auto       tip         = QStringLiteral("Show Home (%1): sign-in or the review queue, and the way back to the review.").arg(key);
		if (returns) {
			// The number always, then as much of the title as reads at a
			// glance; the tooltip carries the whole name.
			constexpr auto titleWidth = 280;
			const auto&    title      = shownTitle;
			const auto     number     = QStringLiteral("#%1").arg(shownNumber);
			const auto     metrics    = QFontMetrics{ PrimaryToolbar != nullptr ? PrimaryToolbar->font() : font() };
			name                      = QStringLiteral("Return to %1").arg(title.isEmpty() ? number : number + QLatin1Char{ ' ' } + metrics.elidedText(title, Qt::ElideRight, titleWidth));
			text                      = QString{ name }.replace(QLatin1Char{ '&' }, QStringLiteral("&&"));
			const auto whole          = shownOwner.isEmpty() || shownRepo.isEmpty()
				? number
				: QStringLiteral("%1/%2%3").arg(shownOwner, shownRepo, number);
			tip                       = title.isEmpty() ? QStringLiteral("Return to %1 (%2).").arg(whole, key)
														: QStringLiteral("Return to %1: %2 (%3).").arg(whole, title, key);
		}
		const auto flipped = returns != HomeActionReturns;
		HomeActionReturns  = returns;
		// Unchecked before it stops being checkable: QAction keeps the checked
		// flag of an uncheckable action and reports it with every trigger, so
		// the return would otherwise ask for Home again.
		if (returns) {
			HomeAction->setChecked(false);
			HomeAction->setCheckable(false);
		} else {
			HomeAction->setCheckable(true);
			if (HomeAction->isChecked() != aHome) {
				HomeAction->setChecked(aHome);
			}
		}
		if (HomeAction->text() != text) {
			HomeAction->setText(text);
			HomeAction->setIconText(returns ? QStringLiteral("Return") : QStringLiteral("Home"));
		}
		if (HomeAction->toolTip() != tip) {
			HomeAction->setToolTip(tip);
			HomeAction->setStatusTip(tip);
		}
		if (flipped) {
			HomeAction->setIcon(strip_icon(returns ? strip_glyph::return_to_review : strip_glyph::home, palette()));
		}
		if (PrimaryToolbar != nullptr) {
			if (auto* const button = qobject_cast<QToolButton*>(PrimaryToolbar->widgetForAction(HomeAction)); button != nullptr) {
				if (button->accessibleName() != name) {
					button->setAccessibleName(name);
				}
				if (button->accessibleDescription() != tip) {
					button->setAccessibleDescription(tip);
				}
			}
		}
	}

	void workbench_window::refresh_toolbar_icons()
	{
		auto* const nativeStyle = style();
		if (nativeStyle == nullptr) {
			return;
		}
		// [[BPR-0646]]. The strip's glyphs are painted in the live palette's
		// ink, so a theme change repaints them here exactly as the arrows were.
		const auto& ink = palette();
		if (HomeAction != nullptr) {
			HomeAction->setIcon(strip_icon(HomeActionReturns ? strip_glyph::return_to_review : strip_glyph::home, ink));
		}
#if defined(_WIN32)
		// [[BPR-1596]]. The menu control stands first in the Windows row; left
		// in the previous theme's ink it vanishes into the new ground and reads
		// as an empty space before Home.
		if (StripMenuButton != nullptr) {
			StripMenuButton->setIcon(windows_menu_icon(ink));
		}
#endif
		// [[BPR-1290]]. Next new reply's icon on the Comments tab row.
		if (NextNewCommentAction != nullptr) {
			NextNewCommentAction->setIcon(conversation_icon(conversation_glyph::next_new, ink));
		}
		if (PreviousCommentAction != nullptr && NextCommentAction != nullptr) {
			PreviousCommentAction->setIcon(conversation_icon(conversation_glyph::up, ink));
			NextCommentAction->setIcon(conversation_icon(conversation_glyph::down, ink));
		}
		Drawers[0].Toggle->setIcon(strip_icon(strip_glyph::files_drawer, ink));
		Drawers[2].Toggle->setIcon(strip_icon(strip_glyph::repositories_drawer, ink));
		Navigation[0].Action->setIcon(strip_icon(strip_glyph::previous_file, ink));
		Navigation[1].Action->setIcon(strip_icon(strip_glyph::next_file, ink));
		Navigation[2].Action->setIcon(strip_icon(strip_glyph::previous_change, ink));
		Navigation[3].Action->setIcon(strip_icon(strip_glyph::next_change, ink));
		ReviewDetailsAction->setIcon(strip_icon(strip_glyph::review_details, ink));
		// [[BPR-1331]]. The selected file's mark and the menu's marks, in the
		// new palette.
		refresh_progress_icons();
		if (ComposeReviewAction != nullptr && CommentAction != nullptr) {
			ComposeReviewAction->setIcon(strip_icon(strip_glyph::compose_review, ink));
			// The composition pages' Back and Restore follow the theme too.
			for (auto* const page : { ComposeReviewPage, ComposeInlinePage }) {
				if (page != nullptr) {
					for (auto* const back : page->findChildren<QPushButton*>(QString{ }, Qt::FindChildrenRecursively)) {
						if (back->objectName().endsWith(QStringLiteral("PageBack"))) {
							back->setIcon(conversation_icon(conversation_glyph::minimize, palette()));
						}
					}
				}
			}
			if (ReviewSheet != nullptr) {
				ReviewSheet->expand_button()->setIcon(conversation_icon(conversation_glyph::maximize, palette()));
				ReviewSheet->close_button()->setIcon(drawer_icon(drawer_glyph::close, palette()));
			}
			CommentAction->setIcon(strip_icon(strip_glyph::comment, ink));
		}
		// [[BPR-1338]]. One glyph for Open on GitHub wherever it is offered.
		if (OpenOnGithubAction != nullptr) {
			OpenOnGithubAction->setIcon(strip_icon(strip_glyph::open_on_github, ink));
			if (HomeList != nullptr) {
				HomeList->set_page_action(OpenOnGithubAction->icon(), OpenOnGithubAction->toolTip());
			}
		}
		Drawers[1].Toggle->setIcon(strip_icon(strip_glyph::comments_drawer, ink));
		// [[BPR-1815]]. The review bar's view controls.
		if (HeaderSourceAction != nullptr) {
			HeaderSourceAction->setIcon(strip_icon(strip_glyph::header_source, ink));
		}
		if (OnePaneAction != nullptr) {
			// Cleared so the layout pass paints it again in the new ink.
			OnePaneAction->setIcon(QIcon{ });
			apply_one_pane();
		}
		if (ToggleDrawersAction != nullptr) {
			// Painted again in the new ink by the next projection's pass.
			ToggleDrawersAction->setIcon(QIcon{ });
			apply_drawers_toggle();
		}
		if (GithubRefreshAction != nullptr) {
			GithubRefreshAction->setIcon(strip_icon(strip_glyph::refresh, ink));
		}
		if (QueueRefreshAction != nullptr) {
			QueueRefreshAction->setIcon(strip_icon(strip_glyph::refresh, ink));
		}
		// [[BPR-1575]]. A refresh under way keeps its own look in the new ink.
		present_refresh();
		if (AccountAction != nullptr) {
			AccountAction->setIcon(strip_icon(strip_glyph::account, ink));
		}
		if (SettingsAction != nullptr) {
			SettingsAction->setIcon(strip_icon(strip_glyph::settings, ink));
		}
	}

	void workbench_window::set_progress_mark_colours(const progress_mark_colours& aColours)
	{
		ProgressMarkColours = aColours;
		refresh_progress_icons();
	}

	auto workbench_window::shown_progress_mark_colours() const -> progress_mark_colours
	{
		if (ProgressMarkColours.has_value()) {
			return *ProgressMarkColours;
		}
		const auto dark = palette().color(QPalette::Active, QPalette::Window).lightness() < 128;
		return builtin_progress_mark_colours(dark ? core::appearance_variant::dark : core::appearance_variant::light);
	}

	void workbench_window::refresh_progress_icons()
	{
		// [[BPR-1331]] v003. The owner rejected two pictures of one state
		// ("Pick one. I think the circles here is probably better overall but
		// it should get some color. All green aint the best either."), so the
		// button and its menu paint the same marks Overview and the Files
		// drawer do. The menu is the family's legend: each action shows the
		// mark it is about, Seen, Read, Accepted and Excluded, whatever its
		// label says now.
		const auto colours  = shown_progress_mark_colours();
		const auto disabled = palette().color(QPalette::Disabled, QPalette::ButtonText);
		if (ReviewControlsButton != nullptr) {
			ReviewControlsButton->setIcon(progress_mark_icon(shown_progress_mark(Receipt, LedgerUnavailable), colours, disabled));
		}
		// [[BPR-1578]]. The track's marks and fills follow the theme's colours.
		update_progress_track();
		if (ReviewControlsMenu == nullptr) {
			return;
		}
		constexpr auto marks = std::array{
			core::file_progress_mark::seen,
			core::file_progress_mark::read,
			core::file_progress_mark::accepted,
			core::file_progress_mark::excluded,
		};
		const auto& menu = ReviewControlsMenu->palette();
		for (std::size_t index = 0U; index < ReceiptActions.size() && index < marks.size(); ++index) {
			if (ReceiptActions[index] != nullptr) {
				ReceiptActions[index]->setIcon(progress_mark_icon(marks[index], colours, menu.color(QPalette::Disabled, QPalette::Text), menu.color(QPalette::Active, QPalette::Window)));
			}
		}
	}

	void workbench_window::apply_focus_order()
	{
		const auto order = focus_order();
		if (order.isEmpty()) {
			return;
		}
		for (auto index = qsizetype{ 1 }; index < order.size(); ++index) {
			auto* const previous = order[index - 1];
			auto* const next     = order[index];
			// setTabOrder moves its second argument. A stop inside a composed
			// region is left exactly where RFC-BPR-0003 and RFC-BPR-0004 put it,
			// so the shell orders its own chrome around those regions rather than
			// replacing their internal order with one it decided.
			if (EpochSelectors->isAncestorOf(next)
				|| ComparisonSurface->isAncestorOf(next)) {
				continue;
			}
			QWidget::setTabOrder(previous, next);
		}
		++Statistics.FocusOrderUpdates;
	}

	void workbench_window::update_action_state()
	{
		update_header_source_action();
		update_source_find_actions();
		// One projection for all four primary actions. Entry `i` of the core's
		// delta decides action `i`; the window adds no legality of its own and
		// keeps no second carrier for the change actions.
		for (std::size_t index = 0U; index < Navigation.size(); ++index) {
			const auto projection
				= command(static_cast<core::workbench_command_id>(index));
			const auto reason = projection
				? projection->DisabledReason
				: core::workbench_reason_code::no_active_workbench;
			// [[BPR-1328]]. An arrow at its bound stays enabled and names the
			// bound on the tooltip's second line.
			// Owner amendment, 2026-12-09. While Discuss shows, the file
			// arrows step Discuss's own files.
			const auto discussing = index < file_navigation_entries && discuss_surface_shown();
			const auto enabled    = discussing ? discuss_file_position().second > 0U : projection && projection->Enabled;
			const auto shown      = projection && projection->Enabled ? projection->Bound : reason;
			const auto detail     = discussing ? QStringLiteral("Steps through the files Discuss lists") : index < file_navigation_entries ? reason_text(shown)
																																		   : change_reason_text(shown);
			describe_navigation_action(Navigation[index].Action,
									   Navigation[index].Name,
									   enabled,
									   Navigation[index].Purpose,
									   detail);
		}
		describe_change_ends();

		update_drawer_action(0U,
							 core::workbench_command_id::toggle_files_drawer,
							 DrawerStates.Files);
		// The presented files state depends on whether the command is offered.
		if (Drawers[0].Panel->state() != presented_files_state()) {
			apply_drawer_layout();
		}
		update_drawer_action(
			1U,
			core::workbench_command_id::toggle_conversations_drawer,
			DrawerStates.Conversations);
		update_drawer_action(
			2U,
			core::workbench_command_id::toggle_repositories_drawer,
			DrawerStates.Repositories);
		if (Drawers[2].Panel->state() != presented_repositories_state()) {
			apply_drawer_layout();
		}
		apply_line_numbers();
		apply_one_pane();
		apply_drawers_toggle();
		apply_updates_line();
		update_receipt_actions();
		update_new_comment_group();
		// Last, and deliberately. The mode is not a second opinion about a
		// command's legality; it is the answer that stands once the core's
		// projections have had theirs.
		apply_public_preview_availability();
	}

	void workbench_window::update_accept_file_shortcut()
	{
		// [[BPR-1515]]. Accept's retained action becomes Revoke after
		// persistence, without this binding. Removing it while editing also
		// yields native menu equivalents without changing receipt eligibility.
		// [[BPR-1531]]. The key is Option-A (Alt+A), the owner's replacement
		// for Command-Shift-A. Option-A types "å", so the binding steps aside
		// for every widget that takes typed text, not only line and text
		// edits: the Cocoa plugin offers the key to the shortcut map before
		// the text input system sees it.
		auto* const       action  = ReceiptActions[2];
		const auto* const focused = QApplication::focusWidget();
		const auto        editing = focused != nullptr && isAncestorOf(focused) && takes_typed_text(focused);
		const auto        accepts = !Receipt || Receipt->Actions[2].Command.Kind == core::file_receipt_command_kind::accept;
		action->setShortcut(accepts && !editing ? accept_file_key() : QKeySequence{ });
		const auto key = action->shortcut().toString(QKeySequence::NativeText);
		action->setToolTip(key.isEmpty() ? action->statusTip()
										 : QStringLiteral("Accept file (%1)\n%2").arg(key, action->statusTip()));
		if (AcceptFileButton != nullptr) {
			AcceptFileButton->setAccessibleDescription(action->toolTip());
		}
	}

	void workbench_window::update_typing_keys()
	{
		const auto* const focused = QApplication::focusWidget();
		const auto        typing  = focused != nullptr && isAncestorOf(focused) && takes_typed_text(focused);
		if (typing == TypingFocus) {
			return;
		}
		TypingFocus = typing;
		update_accept_file_shortcut();
		update_show_thread_actions();
		if (!option_types_text || PrimaryMenuBar == nullptr) {
			return;
		}
		// [[BPR-1536]]. AppKit fires a native menu item's key equivalent
		// before Qt sees the key, with no ShortcutOverride ([[BPR-1295]]), so
		// the menu bar's Option+character keys are lifted while the keyboard
		// is in a widget that takes typed text, and restored after.
		if (!TypingFocus) {
			for (const auto& [action, keys] : LiftedOptionKeys) {
				if (action != nullptr) {
					action->setShortcuts(keys);
				}
			}
			LiftedOptionKeys.clear();
			return;
		}
		auto pending = QList<QAction*>{ PrimaryMenuBar->actions() };
		while (!pending.isEmpty()) {
			auto* const action = pending.takeLast();
			if (auto* const menu = action->menu(); menu != nullptr) {
				pending.append(menu->actions());
				continue;
			}
			const auto keys = action->shortcuts();
			auto       kept = QList<QKeySequence>{ };
			std::ranges::copy_if(keys, std::back_inserter(kept), [](const QKeySequence& aKey) {
				return aKey.count() != 1 || !option_character_key(aKey[0]);
			});
			if (kept.size() != keys.size()) {
				LiftedOptionKeys.emplace_back(action, keys);
				action->setShortcuts(kept);
			}
		}
	}

	auto workbench_window::presented_key(const QAction* const aAction) const -> QString
	{
		const auto lifted = std::ranges::find_if(LiftedOptionKeys, [aAction](const auto& aLifted) { return aLifted.first == aAction; });
		const auto key    = lifted != LiftedOptionKeys.end() && !lifted->second.isEmpty() ? lifted->second.front() : aAction->shortcut();
		return key.toString(QKeySequence::NativeText);
	}

	void workbench_window::update_receipt_actions()
	{
		// [[BPR-2684]]. In a pull request's worktree the core says why the
		// steps rest (`settle_file_progress`).
		const auto disabled = LedgerUnavailable
			? QStringLiteral("Private review progress is unavailable.")
			: !ProgressWhy.isEmpty() ? ProgressWhy
									 : QStringLiteral("Select an available text comparison first.");
		for (std::size_t index = 0U; index < ReceiptActions.size(); ++index) {
			auto* const action = ReceiptActions[index];
			if (action == nullptr) {
				continue;
			}
			const auto projected = Receipt.has_value()
					&& index < Receipt->Actions.size()
				? &Receipt->Actions[index]
				: nullptr;
			const auto kind      = projected != nullptr
				? projected->Command.Kind
				: index == 0U
				? core::file_receipt_command_kind::mark_seen
				: index == 1U
				? core::file_receipt_command_kind::mark_read
				: index == 2U
				? core::file_receipt_command_kind::accept
				: core::file_receipt_command_kind::exclude;
			const auto label     = [&] {
				switch (kind) {
				case core::file_receipt_command_kind::mark_seen:
					return QStringLiteral("&Seen");
				case core::file_receipt_command_kind::mark_read:
					return QStringLiteral("&Read");
				// [[BPR-1701]]. Seen's inverse, which takes Read off too,
				// and Read's, which leaves the file seen.
				case core::file_receipt_command_kind::mark_unread:
					return QStringLiteral("Mark u&nseen");
				case core::file_receipt_command_kind::unmark_read:
					return QStringLiteral("Mark &unread");
				case core::file_receipt_command_kind::accept:
					return QStringLiteral("&Accept");
				case core::file_receipt_command_kind::revoke_acceptance:
					return QStringLiteral("Revoke &acceptance");
				case core::file_receipt_command_kind::exclude:
					return QStringLiteral("E&xclude");
				case core::file_receipt_command_kind::include:
					return QStringLiteral("&Include");
				// RFC-BPR-0140 ([[BPR-2558]]). A file kept as uninteresting.
				case core::file_receipt_command_kind::show_as_new:
					return QStringLiteral("Show as &new");
				}
				return QStringLiteral("Private progress");
			}();
			action->setText(label);
			action->setIconText(QString{ label }.remove(QLatin1Char{ '&' }));
			const auto checked = Receipt.has_value()
				&& (index == 0U
						? Receipt->Receipt.Read != core::file_read_state::unread
						: index == 1U
						? Receipt->Receipt.Read == core::file_read_state::read
						: index == 2U ? Receipt->Receipt.Accepted
									  : Receipt->Receipt.Excluded);
			action->setChecked(checked);
			const auto purpose = [&] {
				switch (kind) {
				case core::file_receipt_command_kind::mark_seen:
					return QStringLiteral("Mark this file seen.");
				case core::file_receipt_command_kind::mark_unread:
					return QStringLiteral("Mark this file unseen. Read comes off with it.");
				case core::file_receipt_command_kind::mark_read:
					return QStringLiteral("Mark this file read.");
				case core::file_receipt_command_kind::unmark_read:
					return QStringLiteral("Mark this file unread. It stays seen.");
				case core::file_receipt_command_kind::accept:
					return QStringLiteral("Accept this file privately.");
				case core::file_receipt_command_kind::revoke_acceptance:
					return QStringLiteral("Revoke private acceptance for this file.");
				case core::file_receipt_command_kind::show_as_new:
					return QStringLiteral("Show this file as new: it is unseen again.");
				case core::file_receipt_command_kind::exclude:
				case core::file_receipt_command_kind::include:
					break;
				}
				return QStringLiteral("Update private progress for the selected exact file material.");
			}();
			describe_action(
				action,
				projected != nullptr && projected->Enabled && !LedgerUnavailable,
				purpose,
				index == 2U && Receipt.has_value() && Receipt->Receipt.Excluded && !LedgerUnavailable
					? QStringLiteral("Include this file from Private progress before accepting it.")
					: disabled);
		}
		// RFC-BPR-0140 AC07. Offered only on a file babysitting carried.
		if (ReceiptShowAsNew != nullptr) {
			const auto carried = Receipt.has_value() && Receipt->Receipt.Origin.has_value() && !LedgerUnavailable;
			ReceiptShowAsNew->setVisible(carried);
			ReceiptShowAsNewSeparator->setVisible(carried);
			ReceiptShowAsNew->setEnabled(carried);
			const auto why = carried ? QStringLiteral("Babysitting kept your progress on this file: %1. Show it as new: unseen and not accepted.")
										   .arg(QString::fromUtf8(core::words(*Receipt->Receipt.Origin)))
									 : QStringLiteral("Only a file babysitting kept as not new to you can be shown as new.");
			ReceiptShowAsNew->setToolTip(why);
			ReceiptShowAsNew->setStatusTip(why);
		}
		update_accept_file_shortcut();
		if (AcceptFileButton != nullptr) {
			AcceptFileButton->setAccessibleName(ReceiptActions[2]->isChecked()
													? QStringLiteral("Revoke file acceptance")
													: QStringLiteral("Accept file"));
			AcceptFileButton->setAccessibleDescription(ReceiptActions[2]->toolTip());
		}
		// [[BPR-1129]] [[BPR-1331]]. The review bar's progress button shows the
		// selected file's mark, the one the core decided, as its icon, and says
		// it in its name and tooltip with the key and what a click offers. The
		// owner, 2026-10-08: "I think the toolbar for seen read accept needs to
		// update its icon to the current state".
		if (ReviewControlsButton != nullptr) {
			const auto mark  = shown_progress_mark(Receipt, LedgerUnavailable);
			auto       state = QString{ };
			auto       word  = QString{ };
			if (LedgerUnavailable) {
				state = QStringLiteral("Private review progress is unavailable.");
				word  = QStringLiteral("unavailable");
			} else if (!mark.has_value()) {
				state = QStringLiteral("No file comparison is selected.");
				word  = QStringLiteral("no file selected");
			} else {
				const auto& receipt = Receipt->Receipt;
				word                = QString::fromUtf8(core::name(*mark));
				auto facts          = QStringList{ QString::fromUtf8(core::name(receipt.Read)) };
				if (receipt.Accepted) {
					facts.push_back(QStringLiteral("accepted"));
				}
				if (receipt.Excluded) {
					facts.push_back(QStringLiteral("excluded"));
				}
				state = facts.size() == 1 ? QStringLiteral("This file is %1.").arg(facts.front())
										  : QStringLiteral("This file is %1 and %2.").arg(facts.mid(0, facts.size() - 1).join(QStringLiteral(", ")), facts.back());
				// RFC-BPR-0140 AC07. Where that progress came from.
				if (receipt.Origin) {
					state += QStringLiteral(" Carried by babysitting: %1.").arg(QString::fromUtf8(core::words(*receipt.Origin)));
				}
			}
			// What a click offers: the actions the core enabled, by their current
			// names; with none enabled, the four the menu holds.
			auto offered = QStringList{ };
			auto every   = QStringList{ };
			for (auto* const action : ReceiptActions) {
				if (action == nullptr) {
					continue;
				}
				const auto label = QString{ action->text() }.remove(QLatin1Char{ '&' });
				every.push_back(label);
				if (action->isEnabled()) {
					offered.push_back(label);
				}
			}
			const auto listed = [](const QStringList& aLabels) {
				return aLabels.size() <= 1 ? aLabels.join(QString{ })
										   : QStringLiteral("%1 or %2").arg(aLabels.mid(0, aLabels.size() - 1).join(QStringLiteral(", ")), aLabels.back());
			};
			const auto click = offered.isEmpty() ? QStringLiteral("Click to open %1, none available now.").arg(listed(every))
												 : QStringLiteral("Click to choose %1.").arg(listed(offered));
			const auto key   = ReviewControlsButton->shortcut().toString(QKeySequence::NativeText);
			ReviewControlsButton->setIcon(progress_mark_icon(mark, shown_progress_mark_colours(), palette().color(QPalette::Disabled, QPalette::ButtonText)));
			ReviewControlsButton->setAccessibleName(QStringLiteral("Private progress: %1").arg(word));
			ReviewControlsButton->setToolTip(QStringLiteral("Private progress: %1 (%2)\n%3\n%4").arg(word, key, state, click));
			ReviewControlsButton->setStatusTip(state);
			ReviewControlsButton->setAccessibleDescription(QStringLiteral("%1 %2").arg(state, click));
		}
		update_progress_track();
	}

	auto workbench_window::progress_step_offered(const std::size_t aIndex) const -> bool
	{
		// [[BPR-1578]]. The command is the one the core projected for that
		// action, never one the track makes up. [[BPR-1701]]. The owner,
		// 2026-10-21: "In the toolbar I can uncheck accepted by clicking the
		// accepted button. I should be able to do the same for read and
		// seen." A step not reached checks it (Mark seen, Mark read); a step
		// reached unchecks it (Mark unseen, Mark unread), as Accept toggles to
		// Revoke. An excluded file still rests the track.
		if (LedgerUnavailable || !Receipt.has_value() || Receipt->Receipt.Excluded || aIndex >= Receipt->Actions.size()) {
			return false;
		}
		const auto& action  = Receipt->Actions[aIndex];
		const auto  kind    = action.Command.Kind;
		const auto  stepped = aIndex == progress_track::seen_step
			? kind == core::file_receipt_command_kind::mark_seen || kind == core::file_receipt_command_kind::mark_unread
			: kind == core::file_receipt_command_kind::mark_read || kind == core::file_receipt_command_kind::unmark_read;
		return action.Enabled && stepped;
	}

	void workbench_window::take_progress_step(const std::size_t aIndex)
	{
		if ((aIndex == progress_track::seen_step || aIndex == progress_track::read_step) && progress_step_offered(aIndex)) {
			dispatch_receipt(aIndex);
			return;
		}
		// A checkable step toggles itself on a click. The receipt decides its
		// checked state, so a click that dispatched nothing puts it back.
		update_progress_track();
	}

	void workbench_window::update_progress_track()
	{
		if (ProgressTrack == nullptr) {
			return;
		}
		auto shown = progress_track::state{ };
		if (Receipt.has_value() && !LedgerUnavailable) {
			const auto& receipt = Receipt->Receipt;
			shown.Excluded      = receipt.Excluded;
			shown.Live          = !receipt.Excluded;
			shown.Seen          = receipt.Read != core::file_read_state::unread;
			shown.Read          = receipt.Read == core::file_read_state::read;
			shown.Accepted      = receipt.Accepted;
		}
		ProgressTrack->set_state(shown, shown_progress_mark_colours());
		const auto unavailable = LedgerUnavailable           ? QStringLiteral("Private review progress is unavailable.")
			: !Receipt.has_value() && !ProgressWhy.isEmpty() ? ProgressWhy
			: !Receipt.has_value()                           ? QStringLiteral("Select an available text comparison first.")
															 : QStringLiteral("Include this file from Private progress first.");
		const auto describe    = [&](QToolButton* const aStep, const std::size_t aIndex, const QString& aDone, const QString& aOffer) {
			if (aStep == nullptr) {
				return;
			}
			const auto offered = progress_step_offered(aIndex);
			const auto reached = aIndex == progress_track::seen_step ? shown.Seen : shown.Read;
			aStep->setEnabled(offered);
			// [[BPR-1701]]. Checked is the saved receipt's fact, so a
			// screen reader hears it too, and a click waits for persistence.
			aStep->setChecked(reached);
			const auto tip = !shown.Live ? unavailable : reached ? aDone
																 : aOffer;
			aStep->setToolTip(tip);
			aStep->setStatusTip(tip);
			aStep->setAccessibleDescription(tip);
		};
		describe(SeenStepButton,
				 progress_track::seen_step,
				 shown.Read ? QStringLiteral("This file is seen. Click to mark it unseen, which clears Read too.")
							: QStringLiteral("This file is seen. Click to mark it unseen."),
				 QStringLiteral("Mark this file seen."));
		describe(ReadStepButton, progress_track::read_step, QStringLiteral("This file is read. Click to mark it unread; it stays seen."), QStringLiteral("Mark this file read."));
	}

	void workbench_window::update_drawer_action(
		const std::size_t                  aIndex,
		const core::workbench_command_id   aId,
		const core::workbench_drawer_state aState)
	{
		const auto& entry      = Drawers[aIndex];
		const auto  projection = command(aId);
		const auto  expanded   = aState == core::workbench_drawer_state::expanded;
		entry.Toggle->setChecked(expanded);
		// [[BPR-0727]]. In Overview the toggle stays enabled, as the strip
		// requires, and says what the gesture will meet: the core keeps every
		// drawer collapsed until another modality is chosen.
		const auto enabledText = expanded ? entry.Collapse
			: current_modality() == review_modality::overview
			? reason_text(core::workbench_reason_code::overview_keeps_drawers_collapsed)
			: entry.Expand;
		// [[BPR-0675]]. A drawer's room is the reviewer's before the core has
		// published any command at all: a pull request whose comparison never
		// arrived publishes none, and the toggles were dead for exactly the
		// reviewer who most wanted the room back.
		describe_action(
			entry.Toggle,
			projection ? projection->Enabled : true,
			enabledText,
			drawer_reason_text(projection
								   ? projection->DisabledReason
								   : core::workbench_reason_code::no_active_workbench));
		if (auto* const button = qobject_cast<QToolButton*>(
				PrimaryToolbar->widgetForAction(entry.Toggle));
			button != nullptr) {
			button->setAccessibleDescription(entry.Toggle->toolTip());
		}
	}

	void workbench_window::update_status_text()
	{
		update_review_readiness();
		present_status_line();
		update_home_status();
		update_strip_positions();
		update_rail_summaries();
		update_home_landing();
	}

	void workbench_window::update_review_readiness()
	{
		if (EpochSelectors == nullptr || SessionPanel == nullptr) {
			return;
		}
		auto wording = QString{ };
		auto busy    = false;
		// [[BPR-2315]]. A quiet reread leaves the Updates line as the review
		// it has not replaced yet left it.
		const auto reading = SessionPanel->status() == core::github_status::loading_pull_request && !(HasGithubPullRequest && core::refresh_quiet(PullRefresh));
		if (reading) {
			busy       = true;
			auto stage = QStringLiteral("pull request details");
			if (ReadProgress) {
				switch (ReadProgress->Phase) {
				case application::github_read_phase::metadata:              break;
				case application::github_read_phase::files:                 stage = QStringLiteral("changed files"); break;
				case application::github_read_phase::commits:               stage = QStringLiteral("commits"); break;
				case application::github_read_phase::reviews:               stage = QStringLiteral("reviews"); break;
				case application::github_read_phase::review_threads:        stage = QStringLiteral("review threads"); break;
				case application::github_read_phase::comments:              stage = QStringLiteral("comments"); break;
				case application::github_read_phase::checks:                stage = QStringLiteral("checks"); break;
				case application::github_read_phase::related_pull_requests: stage = QStringLiteral("related pull requests"); break;
				case application::github_read_phase::update_history:        stage = QStringLiteral("update history"); break;
				}
			}
			wording = QStringLiteral("Loading %1…").arg(stage);
			if (ReadProgress && ReadProgress->PagesReceived != 0U) {
				wording += QStringLiteral(" %1 pages received.").arg(ReadProgress->PagesReceived);
			}
		} else if (HasGithubPullRequest) {
			const auto epochStatus = EpochSelectors->status();
			busy                   = HasEpochState && (epochStatus == core::epoch_status::loading_catalog || epochStatus == core::epoch_status::preparing || epochStatus == core::epoch_status::committing || epochStatus == core::epoch_status::resolving || epochStatus == core::epoch_status::maintaining);
			if (busy) {
				wording = QStringLiteral("Pull request loaded. Preparing file comparisons… %1").arg(EpochSelectors->status_text());
			} else if (EpochSelectors->comparison_available()) {
				wording = QStringLiteral("Ready to review. Select a file to load its comparison.");
			} else {
				wording = QStringLiteral("File comparisons unavailable. %1 Refresh to try again.").arg(EpochSelectors->status_text());
			}
		}
		// [[BPR-2216]]. While the pull request itself is read, the status bar
		// alone says what loads (the owner, 2026-11-16): the Updates line has
		// no comparison to prepare yet and does not repeat it.
		ReadWording = reading ? wording : QString{ };
		EpochSelectors->set_readiness(!reading && (busy || !EpochSelectors->comparison_available()) ? wording : QString{ }, updates_line_open());
		// [[BPR-1576]]. A wait on the Updates line turns before its words.
		EpochSelectors->set_readiness_busy(busy && !reading, pending_full_motion());
		// The line says what it waits for as the wait changes, not only when a
		// workbench projection lands.
		present_status_line();
	}

	void workbench_window::present_status_line()
	{
		if (StatusLabel == nullptr) {
			return;
		}
		// [[BPR-2180]]. The line turns the loading pattern's mark the Updates
		// line does while it says a load, as `status_line` decides with its
		// words. The words keep the mark's place whether it turns or not, so
		// they never move when a wait starts or ends. The line is made after
		// the window's panes, so its mark is made here.
		if (PendingPanes.Status == nullptr) {
			PendingPanes.Status = new pending_mark{ StatusLabel };
			PendingPanes.Status->setObjectName(QStringLiteral("workbenchStatusPendingMark"));
			PendingPanes.Status->setForegroundRole(QPalette::WindowText);
			PendingPanes.Status->lead(*StatusLabel);
			PendingPanes.Status->set_full_motion(pending_full_motion());
		}
		const auto line = status_line();
		if (StatusLabel->text() != line.Text) {
			StatusLabel->setText(line.Text);
		}
		PendingPanes.Status->set_turning(line.Waits && !line.Text.isEmpty());
	}

	auto workbench_window::status_line() const -> status_line_words
	{
		// Mockup A: a local draft's line is the window's status bar, as a
		// pull request's is: where you are, and what GitHub lacks.
		if (showing_local_draft() && LocalDraft != nullptr) {
			return { .Text = local_draft_status() };
		}
		auto status = QString{ };
		// [[BPR-2180]]. Whether the line leads with a load, decided by the
		// same branch that chooses its words.
		auto waits = false;
		// [[BPR-0775]]. On Home the line is the session's, and never that no
		// pull request is open: Home is what the window shows when none is. A
		// host's own failure is still said after it.
		const auto home = showing_home();
		// [[BPR-0668]]. A cursor is a position in a comparison, and commands
		// are a workbench; neither is a pull request. Saying nothing was open
		// while the strip, the drawer and the conversations all named one told
		// the owner the product was broken and gave them nothing to do.
		// [[BPR-2315]]. A quiet reread keeps the line as it was: it says what
		// the reviewer is reading, not what the application reads behind it.
		if (!home && SessionPanel->status() == core::github_status::loading_pull_request && !(HasGithubPullRequest && core::refresh_quiet(PullRefresh))) {
			status = ReadWording;
			waits  = true;
		} else if (!home && HasCachedOverview) {
			status = QStringLiteral("Cached review data; freshness unknown. Current review state is unavailable offline.");
		} else if (!home && HasGithubPullRequest && SessionPanel->status() == core::github_status::pull_request_failed) {
			// A failed refresh retains the accepted observation. State its
			// freshness beside the content, including when its diff is ready.
			status = QStringLiteral("Refresh failed. Showing previously loaded review data; freshness is unknown.");
		} else if (home) {
			status = home_session_line();
		} else if (HasGithubPullRequest && (!HasCommands || !Cursor)) {
			// [[BPR-0677]]. Work in progress is not failure. The owner'''s
			// comparison spent ninety-five seconds in revision_prepare while
			// the line told them to refresh, which would have thrown that
			// work away and started it again.
			const auto working = HasEpochState
				&& (EpochSelectors->status() == core::epoch_status::loading_catalog
					|| EpochSelectors->status() == core::epoch_status::preparing
					|| EpochSelectors->status() == core::epoch_status::committing
					|| EpochSelectors->status() == core::epoch_status::resolving
					|| EpochSelectors->status() == core::epoch_status::maintaining);
			waits  = working;
			status = working
				? QStringLiteral(
					  "This pull request is open. Its comparison is being prepared.")
				: QStringLiteral(
					  "This pull request is open. Its comparison is not ready; "
					  "Refresh to try again.");
		} else if (!HasCommands) {
			status = QStringLiteral("Open a pull request to begin reviewing.");
		} else if (!Cursor) {
			status = QStringLiteral("No pull request is open in the workbench.");
		} else if (Cursor->ActionableCount == 0U) {
			status = QStringLiteral("This pull request has no actionable files.");
		} else if (Cursor->Ordinal == 0U && !Cursor->File.has_value()) {
			// [[BPR-1287]]. Nothing is chosen, which is not a file outside the list.
			status = QStringLiteral("No file is open. Choose one of the %1 actionable file(s).")
						 .arg(Cursor->ActionableCount);
		} else if (Cursor->Ordinal == 0U) {
			status = QStringLiteral(
						 "The selected file is outside the %1 actionable file(s).")
						 .arg(Cursor->ActionableCount);
		} else {
			status = QStringLiteral("Actionable file %1 of %2.")
						 .arg(Cursor->Ordinal)
						 .arg(Cursor->ActionableCount);
		}
		if (Failure) {
			status.append(QStringLiteral(" %1").arg(failure_text(*Failure, EpochSelectors)));
		}
		// [[BPR-0742]]. Retained, so the projection that resets `Failure` does not
		// silence it; said once when a host failure already says the same.
		if (SavedLayoutUnavailable
			&& Failure != application::workbench_host_failure::settings_unavailable) {
			status.append(QStringLiteral(" %1").arg(failure_text(
				application::workbench_host_failure::settings_unavailable)));
		}
		// [[BPR-0777]]. A profile refusal is this window's to say on whatever it is
		// showing, because RFC-BPR-0033 routes it here instead of presenting the chooser.
		if (ProfileFailure) {
			status.append(QStringLiteral(" %1").arg(profile_management_failure_text(*ProfileFailure)));
		}
		// [[BPR-0817]]. Said on whatever the window shows, Home included, because
		// the agent panel, which also says it, is not showing at Home.
		if (AgentWorkspacesUnavailable) {
			status.append(QStringLiteral(" %1").arg(agent_workspaces_problem_text()));
		}
		if (home) {
			return { .Text = status, .Waits = waits };
		}
		if (LedgerUnavailable) {
			status.append(QStringLiteral(" Private review progress is unavailable."));
		} else if (ReceiptFailure.has_value()) {
			status.append(QStringLiteral(" %1").arg(receipt_failure_text(*ReceiptFailure)));
		} else if (Receipt.has_value()) {
			status.append(QStringLiteral(" Private progress: %1, %2%3.")
							  .arg(Receipt->Receipt.Read == core::file_read_state::read
									   ? QStringLiteral("read")
									   : Receipt->Receipt.Read == core::file_read_state::seen
									   ? QStringLiteral("seen")
									   : QStringLiteral("unread"))
							  .arg(Receipt->Receipt.Accepted
									   ? QStringLiteral("accepted")
									   : QStringLiteral("not accepted"))
							  .arg(Receipt->Receipt.Excluded
									   ? QStringLiteral(", excluded")
									   : QString{ }));
		}
		if (HasEpochState) {
			// Quoted, never restated. Review-history loading, failure,
			// cancellation, and empty history are decided and worded by the
			// composed control; the shell repeats that exact sentence so its one
			// status line states the whole workbench state in text rather than in
			// enabled state or colour alone.
			const auto epochs = EpochSelectors->status_text();
			if (!epochs.isEmpty()) {
				status.append(QStringLiteral(" %1").arg(epochs));
			}
		}
		return { .Text = status, .Waits = waits };
	}

	void workbench_window::announce_update()
	{
		const auto announcement = StatusLabel->text();
		if (announcement.isEmpty() || announcement == LastAnnouncement) {
			return;
		}
		LastAnnouncement = announcement;
		++Statistics.Announcements;
		QAccessibleAnnouncementEvent event{ this, announcement };
		event.setPoliteness(QAccessible::AnnouncementPoliteness::Polite);
		QAccessible::updateAccessibility(&event);
	}

	auto workbench_window::command(const core::workbench_command_id aId) const
		-> std::optional<core::workbench_command_projection>
	{
		// A local draft has no core workbench: its arrows, drawers and layout
		// are the window's own while it shows.
		if (LocalDraftShown) {
			using id = core::workbench_command_id;
			// [[BPR-2645]]. Hide Drawers is the draft's too, in Review and
			// Author; its Overview shows no drawer, as a pull request's keeps
			// every one closed.
			if (aId == id::toggle_drawers && local_overview()) {
				return core::workbench_command_projection{ .Id = aId, .Enabled = false, .DisabledReason = core::workbench_reason_code::overview_keeps_drawers_collapsed };
			}
			// [[BPR-2652]]. In the draft's Discuss, as in a pull request's,
			// the conversation is the page.
			if (aId == id::toggle_drawers && !showing_home() && Modality != nullptr && Modality->current() == review_modality::discuss) {
				return core::workbench_command_projection{ .Id = aId, .Enabled = false, .DisabledReason = core::workbench_reason_code::discuss_shows_the_conversation };
			}
			const auto local = aId == id::previous_file || aId == id::next_file || aId == id::previous_change || aId == id::next_change || aId == id::toggle_files_drawer
				|| aId == id::toggle_conversations_drawer || aId == id::toggle_drawers || aId == id::toggle_one_pane || aId == id::toggle_line_numbers
				|| ((aId == id::first_change || aId == id::last_change) && ComparisonSurface != nullptr && ComparisonSurface->current_result());
			return core::workbench_command_projection{ .Id = aId, .Enabled = local, .DisabledReason = local ? core::workbench_reason_code::none : core::workbench_reason_code::no_active_workbench };
		}
		if (!HasCommands) {
			return std::nullopt;
		}
		const auto index = static_cast<std::size_t>(aId);
		if (index >= Commands.Commands.size()
			|| Commands.Commands[index].Id != aId) {
			return std::nullopt;
		}
		return Commands.Commands[index];
	}
}
